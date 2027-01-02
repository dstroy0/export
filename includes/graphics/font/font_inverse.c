// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_inverse.c: the inverse-mapped matrix rasterizer of the fonts (font_inverse.h). Each pixel goes back through the
// matrix of each curve, and the draw measures the curve itself from that point. The matrix then turns the way to the
// curve into pixels. The matrix of a place less the matrix of another is the matrix of their difference. Thus the way
// in pixels is the curve's point in pixels less the pixel's center, and the exact numbers need no inverse for it.
//
// The numbers are the exact integers of exact_types. The way from a pixel's center to a point of a curve is a whole
// number over a whole number, and nothing rounds in it. The winding of a fill counts the crossings of a ray from the
// pixel's center to the right, by exact signs. The half-open rule on pixel y counts each crossing once.
//
// The nearest point of a line is the exact foot on it. The nearest point of a curve is where the slope of the square of
// the distance goes from below 0 to above it. The sign of that slope is exact. The share of a pixel is the area inside
// the pixel of the half plane of the nearest edge, and this last step rounds
#include "font_inverse.h"
#include "../../base/arith/arith.h"
#include "../../base/exact_types/integers/exact_integer.h"

_Static_assert(ORIOR_EXACT_BITS >= 2048ULL, "the squares of the ways of a curve fit the width of the exact integers");

// The parts of a curve that the draw searches for its nearest point. Then the seeds and the steps of the search along a
// pen, and the inverse of the golden ratio as a share of FONT_INVERSE_WHOLE. Last, the share of a sweep's path, at its
// end, where the pen's width goes down to nothing
#define FONT_INVERSE_PARTS 16
#define FONT_INVERSE_SEEDS 16u
#define FONT_INVERSE_LINE_SEEDS 4u
#define FONT_INVERSE_STEPS 16u
#define FONT_INVERSE_GOLDEN 10368890LL
#define FONT_INVERSE_SWEEP (FONT_INVERSE_WHOLE / 4)
// The halvings of a curve in the winding at most. A curve that they do not decide passes the pixel's center itself, and
// its share is a half from each side
#define FONT_INVERSE_HALVES 48u

// the bits of a share of a path, and one pixel in the parts that the draw rounds to, with its bits
#define FONT_INVERSE_WHOLE_BITS 24u
#define FONT_INVERSE_PIXEL_BITS 20u
#define FONT_INVERSE_PIXEL (1LL << FONT_INVERSE_PIXEL_BITS)
// half the diagonal of a pixel, rounded up
#define FONT_INVERSE_HALF_DIAGONAL 741456LL
// what each box grows by past the parts that it rounds to
#define FONT_INVERSE_MARGIN 16LL
// a distance that no pixel has, and the farthest place of a point, 32768 pixels
#define FONT_INVERSE_FAR (1LL << 61u)
#define FONT_INVERSE_PLACE (1LL << 35u)
// the most that a number of a matrix is
#define FONT_MATRIX_MOST (1LL << 60u)

EMBED_INLINE embed_i64 whole_abs(embed_i64 value)
{
    return (value < 0) ? -value : value;
}

EMBED_INLINE embed_i64 whole_min(embed_i64 one, embed_i64 other)
{
    return (one < other) ? one : other;
}

EMBED_INLINE embed_i64 whole_max(embed_i64 one, embed_i64 other)
{
    return (one > other) ? one : other;
}

// The length of the way (across, down), rounded down. The two squares fit 64 bits below 2 to the power 31. A longer way
// is far from each pixel that takes a share, and it gives up its low 8 bits first
EMBED_INLINE embed_i64 whole_length(embed_i64 across, embed_i64 down)
{
    const embed_i64 most = whole_max(whole_abs(across), whole_abs(down));
    const unsigned int cut = (most < (1LL << 31u)) ? 0u : 8u;
    // Explicit casts read the lengths of the two sides, which are not negative
    const embed_u64 wide = (embed_u64)whole_abs(across) >> cut;
    const embed_u64 high = (embed_u64)whole_abs(down) >> cut;
    return (embed_i64)(arith_root_whole((wide * wide) + (high * high)) << cut);
}

// The exact integers by their value. The width has room for each number of a draw, as the assert above asks, and a call
// of these thus refuses none
EMBED_INLINE OriorExactInteger exact_of(embed_i64 number)
{
    OriorExactInteger value;
    orior_exact_from_i64(number, &value);
    return value;
}

EMBED_INLINE OriorExactInteger exact_sum(const OriorExactInteger *one, const OriorExactInteger *other)
{
    OriorExactInteger value;
    (void)orior_exact_add(one, other, &value);
    return value;
}

EMBED_INLINE OriorExactInteger exact_less(const OriorExactInteger *one, const OriorExactInteger *other)
{
    OriorExactInteger value;
    (void)orior_exact_subtract(one, other, &value);
    return value;
}

EMBED_INLINE OriorExactInteger exact_product(const OriorExactInteger *one, const OriorExactInteger *other)
{
    OriorExactInteger value;
    (void)orior_exact_multiply(one, other, &value);
    return value;
}

EMBED_INLINE OriorExactInteger exact_times(const OriorExactInteger *one, embed_i64 number)
{
    const OriorExactInteger by = exact_of(number);
    return exact_product(one, &by);
}

// one * left + other * right
EMBED_INLINE OriorExactInteger exact_products(const OriorExactInteger *one, const OriorExactInteger *left,
                                              const OriorExactInteger *other, const OriorExactInteger *right)
{
    const OriorExactInteger first = exact_product(one, left);
    const OriorExactInteger second = exact_product(other, right);
    return exact_sum(&first, &second);
}

// 1 where the exact integer is FONT_MATRIX_MOST at most in magnitude, with its value in `held`, else 0
static int exact_held(const OriorExactInteger *value, embed_i64 *held)
{
    const OriorExactInteger most = exact_of(FONT_MATRIX_MOST);
    OriorExactInteger size = *value;
    size.sign = (size.sign != 0) ? 1 : 0;
    if (orior_exact_compare(&size, &most) > 0)
    {
        return 0;
    }
    // Explicit cast reads a number of 61 bits at most
    const embed_i64 whole = (embed_i64)(((embed_u64)value->limb[1] << 32u) | value->limb[0]);
    *held = (value->sign < 0) ? -whole : whole;
    return 1;
}

// `over` times 2 to the power `bits`, by `under` above 0, rounded down, as a number of 64 bits. A result past
// FONT_INVERSE_FAR is that number with the sign of the result
static embed_i64 exact_ratio(const OriorExactInteger *over, const OriorExactInteger *under, embed_u32 bits)
{
    OriorExactInteger quotient = *over;
    OriorExactInteger left;
    (void)orior_exact_shift_left(&quotient, bits);
    (void)orior_exact_divide(&quotient, under, &quotient, &left);
    // the division rounds to zero, and a remainder below 0 takes the quotient down to the next number
    const OriorExactInteger step = exact_of((left.sign < 0) ? 1 : 0);
    quotient = exact_less(&quotient, &step);
    const OriorExactInteger far = exact_of(FONT_INVERSE_FAR);
    OriorExactInteger size = quotient;
    size.sign = (size.sign != 0) ? 1 : 0;
    const embed_u64 whole = ((embed_u64)quotient.limb[1] << 32u) | quotient.limb[0];
    // Explicit cast reads a number below 2 to the power 61
    const embed_i64 held = (orior_exact_compare(&size, &far) < 0) ? (embed_i64)whole : FONT_INVERSE_FAR;
    return (quotient.sign < 0) ? -held : held;
}

// One curve seen from one pixel. `way` has the way from the pixel's center to each point of the curve, over two times
// the `over` of the curve
typedef struct
{
    const FontInverseCurve *curve;
    OriorExactInteger way[4][2];
} FontInverseView;

// the view of `curve` from the pixel whose center is at (twice_x / 2, twice_y / 2) in pixels
static void inverse_view_made(FontInverseView *view, const FontInverseCurve *curve, embed_i64 twice_x,
                              embed_i64 twice_y)
{
    view->curve = curve;
    const OriorExactInteger over = exact_of(curve->over);
    const OriorExactInteger center[2] = {exact_times(&over, twice_x), exact_times(&over, twice_y)};
    for (unsigned int point = 0u; point <= curve->degree; point += 1u)
    {
        const OriorExactInteger place[2] = {exact_of(2 * curve->place_x[point]), exact_of(2 * curve->place_y[point])};
        view->way[point][0] = exact_less(&place[0], &center[0]);
        view->way[point][1] = exact_less(&place[1], &center[1]);
    }
}

// The way from the pixel's center to a place on a curve: `x` and `y` over `under` times two times the `over` of the
// curve. `square` is the square of its length, and `under_square` the square of `under`
typedef struct
{
    OriorExactInteger x;
    OriorExactInteger y;
    OriorExactInteger under;
    OriorExactInteger square;
    OriorExactInteger under_square;
    int there;
} FontInverseWay;

// the way `from` put in `best` where it is the shorter one. Both are over the same `over`
static void inverse_way_kept(FontInverseWay *best, const OriorExactInteger *x, const OriorExactInteger *y,
                             const OriorExactInteger *under)
{
    const OriorExactInteger square = exact_products(x, x, y, y);
    const OriorExactInteger under_square = exact_product(under, under);
    if (best->there)
    {
        const OriorExactInteger own = exact_product(&square, &best->under_square);
        const OriorExactInteger had = exact_product(&best->square, &under_square);
        if (orior_exact_compare(&own, &had) >= 0)
        {
            return;
        }
    }
    *best = (FontInverseWay){*x, *y, *under, square, under_square, 1};
}

// The root of `square` by `under`, rounded down to 2 to the power `bits` parts. The bits are as many as 64 have room
// for. A root is not a ratio of whole numbers, and a length rounds here alone
static embed_i64 exact_root(const OriorExactInteger *square, const OriorExactInteger *under, unsigned int *bits)
{
    unsigned int down = 30u;
    embed_i64 held = exact_ratio(square, under, 2u * down);
    while ((held >= FONT_INVERSE_FAR) && (down > 0u))
    {
        down -= 5u;
        held = exact_ratio(square, under, 2u * down);
    }
    *bits = down;
    // Explicit casts read a square as a number with no sign, and its root as one with a sign
    return (embed_i64)arith_root_whole((embed_u64)held);
}

// the square of the denominator of the way `from` in pixels, over the `over` of its curve
static OriorExactInteger inverse_way_under(const FontInverseWay *from, embed_i64 over)
{
    const OriorExactInteger twice = exact_of(2 * over);
    const OriorExactInteger under = exact_product(&from->under, &twice);
    return exact_product(&under, &under);
}

// the length of the way `from`, rounded down to the parts of a pixel that the search along a pen compares
static embed_i64 inverse_way_length(const FontInverseWay *from, embed_i64 over)
{
    const OriorExactInteger under = inverse_way_under(from, over);
    unsigned int bits = 0u;
    const embed_i64 length = exact_root(&from->square, &under, &bits);
    return (bits >= FONT_INVERSE_PIXEL_BITS) ? (length >> (bits - FONT_INVERSE_PIXEL_BITS))
                                             : (length * (1LL << (FONT_INVERSE_PIXEL_BITS - bits)));
}

// The nearest place of a line. It is the foot of the pixel's center on the line, or the end that the foot is past
static void inverse_line_nearest(const FontInverseView *view, FontInverseWay *best)
{
    const OriorExactInteger(*const way)[2] = view->way;
    const OriorExactInteger one = exact_of(1);
    const OriorExactInteger along[2] = {exact_less(&way[1][0], &way[0][0]), exact_less(&way[1][1], &way[0][1])};
    const OriorExactInteger length = exact_products(&along[0], &along[0], &along[1], &along[1]);
    OriorExactInteger foot = exact_products(&way[0][0], &along[0], &way[0][1], &along[1]);
    // the foot lies this far along the line, over the square of its length
    foot.sign = -foot.sign;
    if ((foot.sign <= 0) || (orior_exact_compare(&foot, &length) >= 0))
    {
        const unsigned int end = (foot.sign <= 0) ? 0u : 1u;
        inverse_way_kept(best, &way[end][0], &way[end][1], &one);
        return;
    }
    const OriorExactInteger x = exact_products(&way[0][0], &length, &along[0], &foot);
    const OriorExactInteger y = exact_products(&way[0][1], &length, &along[1], &foot);
    inverse_way_kept(best, &x, &y, &length);
}

// The polynomials of a curve from one pixel, the constant first: its x, its y, and half the slope of the square of its
// distance. The slope has one degree less than two times the degree of the curve
typedef struct
{
    OriorExactInteger side[2][4];
    OriorExactInteger slope[6];
    unsigned int degree;
} FontInversePowers;

static void inverse_powers_made(const FontInverseView *view, FontInversePowers *powers, int sloped)
{
    // the weight of each point in each power of the share of the path
    static const embed_i32 s_weights[4][4][4] = {
        {{0}}, {{1}, {-1, 1}}, {{1}, {-2, 2}, {1, -2, 1}}, {{1}, {-3, 3}, {3, -6, 3}, {-1, 3, -3, 1}}};
    const unsigned int degree = view->curve->degree;
    powers->degree = degree;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        for (unsigned int power = 0u; power <= degree; power += 1u)
        {
            OriorExactInteger sum = exact_of(0);
            for (unsigned int point = 0u; point <= power; point += 1u)
            {
                const OriorExactInteger part = exact_times(&view->way[point][side], s_weights[degree][power][point]);
                sum = exact_sum(&sum, &part);
            }
            powers->side[side][power] = sum;
        }
    }
    for (unsigned int power = 0u; sloped && (power < (2u * degree)); power += 1u)
    {
        powers->slope[power] = exact_of(0);
    }
    // the product of each power with the slope of each other one
    for (unsigned int one = 0u; sloped && (one <= degree); one += 1u)
    {
        for (unsigned int other = 1u; other <= degree; other += 1u)
        {
            const OriorExactInteger both = exact_products(&powers->side[0][one], &powers->side[0][other],
                                                          &powers->side[1][one], &powers->side[1][other]);
            const OriorExactInteger part = exact_times(&both, other);
            powers->slope[(one + other) - 1u] = exact_sum(&powers->slope[(one + other) - 1u], &part);
        }
    }
}

// the polynomial `power` of the degree `degree` at the share `at`, times FONT_INVERSE_WHOLE to the power `degree`
static OriorExactInteger inverse_power_at(const OriorExactInteger *power, unsigned int degree, embed_i64 at)
{
    OriorExactInteger sum = power[degree];
    for (unsigned int down = degree; down > 0u; down -= 1u)
    {
        OriorExactInteger part = power[down - 1u];
        (void)orior_exact_shift_left(&part, FONT_INVERSE_WHOLE_BITS * ((degree - down) + 1u));
        sum = exact_times(&sum, at);
        sum = exact_sum(&sum, &part);
    }
    return sum;
}

// the way to the place at the share `at` of a curve put in `best` where it is the shorter one
static void inverse_share_kept(const FontInversePowers *powers, embed_i64 at, FontInverseWay *best)
{
    const OriorExactInteger x = inverse_power_at(powers->side[0], powers->degree, at);
    const OriorExactInteger y = inverse_power_at(powers->side[1], powers->degree, at);
    OriorExactInteger under = exact_of(1);
    (void)orior_exact_shift_left(&under, FONT_INVERSE_WHOLE_BITS * powers->degree);
    inverse_way_kept(best, &x, &y, &under);
}

// The nearest place of a curve. It is one of its ends, or a place where half the slope of the square goes up past 0.
// The halves of a part of the path go on to two shares with no share between them
static void inverse_curve_nearest(const FontInverseView *view, FontInverseWay *best)
{
    FontInversePowers powers;
    inverse_powers_made(view, &powers, 1);
    const unsigned int degree = (2u * powers.degree) - 1u;
    inverse_share_kept(&powers, 0, best);
    inverse_share_kept(&powers, FONT_INVERSE_WHOLE, best);
    int before = powers.slope[0].sign;
    for (embed_i64 part = 0; part < FONT_INVERSE_PARTS; part += 1)
    {
        embed_i64 lo = part * (FONT_INVERSE_WHOLE / FONT_INVERSE_PARTS);
        embed_i64 hi = lo + (FONT_INVERSE_WHOLE / FONT_INVERSE_PARTS);
        const int after = inverse_power_at(powers.slope, degree, hi).sign;
        const int turns = (before < 0) && (after >= 0);
        before = after;
        while (turns && ((hi - lo) > 1))
        {
            const embed_i64 middle = lo + ((hi - lo) / 2);
            const int below = inverse_power_at(powers.slope, degree, middle).sign < 0;
            lo = below ? middle : lo;
            hi = below ? hi : middle;
        }
        if (turns)
        {
            inverse_share_kept(&powers, hi, best);
        }
    }
}

// The crossings of the hull of `count` ways with the ray to the right. Where the signs of the hull tell them, the count
// goes into `crossed`, and the return is 1. Else the return is 0. A hull above the ray, below it or to its left crosses
// it nowhere. A hull to the right of the center crosses it as its two ends do
static int inverse_hull_crossed(const OriorExactInteger way[4][2], unsigned int count, int *crossed)
{
    unsigned int below = 0u;
    unsigned int right = 0u;
    for (unsigned int point = 0u; point < count; point += 1u)
    {
        below += (way[point][1].sign < 0) ? 1u : 0u;
        right += (way[point][0].sign > 0) ? 1u : 0u;
    }
    const int from = way[0][1].sign < 0;
    const int to = way[count - 1u][1].sign < 0;
    const int apart = (below == 0u) || (below == count) || (right == 0u);
    *crossed = apart ? 0 : (from - to);
    return apart || (right == count);
}

// The crossings of a curve with the ray to the right of the pixel's center. Each that goes up counts 1, and each that
// goes down counts -1. Each half of a curve is a curve whose points are whole again, at 2 to the power of its degree
// times the size. The halves wait on a stack, and a half that waits is one level above those after it
static int inverse_curve_crossed(const FontInverseView *view)
{
    static OriorExactInteger s_half[FONT_INVERSE_HALVES + 2u][4][2];
    static unsigned int s_level[FONT_INVERSE_HALVES + 2u];
    const unsigned int count = view->curve->degree + 1u;
    int winding = 0;
    for (unsigned int point = 0u; point < count; point += 1u)
    {
        s_half[0][point][0] = view->way[point][0];
        s_half[0][point][1] = view->way[point][1];
    }
    s_level[0] = 0u;
    unsigned int waiting = 1u;
    while (waiting > 0u)
    {
        waiting -= 1u;
        OriorExactInteger(*const own)[2] = s_half[waiting];
        const unsigned int level = s_level[waiting];
        int crossed = 0;
        if (inverse_hull_crossed((const OriorExactInteger(*)[2])own, count, &crossed) || (level == FONT_INVERSE_HALVES))
        {
            winding += crossed;
            continue;
        }
        // The sums of neighbors, row after row. The first of each row is a point of the first half, and the last of
        // each row is a point of the second half. A row that comes sooner takes more doublings to the one size
        OriorExactInteger(*const second)[2] = s_half[waiting + 1u];
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            OriorExactInteger row[4];
            OriorExactInteger first[4];
            for (unsigned int point = 0u; point < count; point += 1u)
            {
                row[point] = own[point][side];
            }
            for (unsigned int step = 0u; step < count; step += 1u)
            {
                const unsigned int last = count - 1u - step;
                first[step] = row[0];
                second[last][side] = row[last];
                (void)orior_exact_shift_left(&first[step], last);
                (void)orior_exact_shift_left(&second[last][side], last);
                for (unsigned int point = 0u; point < last; point += 1u)
                {
                    row[point] = exact_sum(&row[point], &row[point + 1u]);
                }
            }
            for (unsigned int point = 0u; point < count; point += 1u)
            {
                own[point][side] = first[point];
            }
        }
        s_level[waiting] = level + 1u;
        s_level[waiting + 1u] = level + 1u;
        waiting += 2u;
    }
    return winding;
}

// The crossing of a line with the ray to the right of the pixel's center. The side of the line that has the center
// tells it
static int inverse_line_crossed(const FontInverseView *view)
{
    int crossed = 0;
    if (inverse_hull_crossed(view->way, 2u, &crossed))
    {
        return crossed;
    }
    const int from = view->way[0][1].sign < 0;
    const int to = view->way[1][1].sign < 0;
    const OriorExactInteger one = exact_product(&view->way[0][0], &view->way[1][1]);
    const OriorExactInteger other = exact_product(&view->way[1][0], &view->way[0][1]);
    // the line goes up past the ray where this is above 0 and it crosses to the right, and down where it is below 0
    const int side = orior_exact_compare(&one, &other);
    return (from && (side > 0)) ? 1 : ((to && (side < 0)) ? -1 : 0);
}

// The crossings of a curve with the ray to the right of the pixel at (x, y) in parts of a pixel. The center lies on
// whole parts. Thus a point is below the center where its place rounded down is, and right of it where its place
// rounded up is. The view comes only where those signs do not tell
static int inverse_crossed(const FontInverseCurve *curve, FontInverseView *view, embed_i64 x, embed_i64 y)
{
    const unsigned int count = curve->degree + 1u;
    unsigned int below = 0u;
    unsigned int right = 0u;
    for (unsigned int point = 0u; point < count; point += 1u)
    {
        below += (curve->low_y[point] < y) ? 1u : 0u;
        right += (curve->high_x[point] > x) ? 1u : 0u;
    }
    if ((below == 0u) || (below == count) || (right == 0u))
    {
        return 0;
    }
    if (right == count)
    {
        return (curve->low_y[0] < y) - (curve->low_y[curve->degree] < y);
    }
    if (view->curve != curve)
    {
        inverse_view_made(view, curve, x / (FONT_INVERSE_PIXEL / 2), y / (FONT_INVERSE_PIXEL / 2));
    }
    return (curve->degree == 1u) ? inverse_line_crossed(view) : inverse_curve_crossed(view);
}

// The half width of the pen at `at`, in pixels, less the distance in pixels from the pixel's center to the curve's
// point at `at`. The way there goes into `way`, and the half width into `half_out`
static embed_i64 inverse_value(const FontInverseCurve *curve, const FontInversePowers *powers, embed_i64 at,
                               FontInverseWay *way, embed_i64 *half_out)
{
    way->there = 0;
    inverse_share_kept(powers, at, way);
    embed_i64 half = curve->pen_from + (((curve->pen_to - curve->pen_from) * at) / FONT_INVERSE_WHOLE);
    if ((curve->sweep != 0u) && (at > (FONT_INVERSE_WHOLE - FONT_INVERSE_SWEEP)))
    {
        half = (half * (FONT_INVERSE_WHOLE - at)) / FONT_INVERSE_SWEEP;
    }
    *half_out = half;
    return half - inverse_way_length(way, curve->over);
}

// The greatest value of a stroke of the pen from its start to its end. The seeds find the best part of the path, and
// the golden section search closes on the best point inside that part. The way from the pixel's center to the curve's
// point there goes in `way`, and the half width of the pen there in `half`
static embed_i64 inverse_pen_best(const FontInverseView *view, FontInverseWay *way, embed_i64 *half)
{
    const FontInverseCurve *const curve = view->curve;
    FontInversePowers powers;
    inverse_powers_made(view, &powers, 0);
    const unsigned int seeds = (curve->degree == 1u) ? FONT_INVERSE_LINE_SEEDS : FONT_INVERSE_SEEDS;
    const embed_i64 end = curve->end;
    embed_i64 best = -FONT_INVERSE_FAR;
    unsigned int best_seed = 0u;
    for (unsigned int seed = 0u; seed <= seeds; seed += 1u)
    {
        const embed_i64 value = inverse_value(curve, &powers, (end * seed) / seeds, way, half);
        best_seed = (value > best) ? seed : best_seed;
        best = whole_max(best, value);
    }
    embed_i64 lo = (end * ((best_seed > 0u) ? (best_seed - 1u) : 0u)) / seeds;
    embed_i64 hi = (end * ((best_seed < seeds) ? (best_seed + 1u) : seeds)) / seeds;
    embed_i64 first = hi - ((FONT_INVERSE_GOLDEN * (hi - lo)) / FONT_INVERSE_WHOLE);
    embed_i64 second = lo + ((FONT_INVERSE_GOLDEN * (hi - lo)) / FONT_INVERSE_WHOLE);
    embed_i64 first_value = inverse_value(curve, &powers, first, way, half);
    embed_i64 second_value = inverse_value(curve, &powers, second, way, half);
    for (unsigned int step = 0u; step < FONT_INVERSE_STEPS; step += 1u)
    {
        if (first_value < second_value)
        {
            lo = first;
            first = second;
            first_value = second_value;
            second = lo + ((FONT_INVERSE_GOLDEN * (hi - lo)) / FONT_INVERSE_WHOLE);
            second_value = inverse_value(curve, &powers, second, way, half);
        }
        else
        {
            hi = second;
            second = first;
            second_value = first_value;
            first = hi - ((FONT_INVERSE_GOLDEN * (hi - lo)) / FONT_INVERSE_WHOLE);
            first_value = inverse_value(curve, &powers, first, way, half);
        }
    }
    embed_i64 at = (end * best_seed) / seeds;
    at = (first_value > best) ? first : at;
    best = whole_max(best, first_value);
    at = (second_value > best) ? second : at;
    return inverse_value(curve, &powers, at, way, half);
}

// The share of a pixel, of 255, that the half plane of an edge covers. The way `way` goes from the pixel's center to
// the nearest place of the edge, over the `over` of its curve. The edge is as far from the center as that way is long.
// `side` is 1 where the ink has the center, and -1 where it does not. The ink goes on past the edge by `more` parts of
// a pixel.
//
// The share is the area of the half plane inside the pixel, a ratio of whole numbers. M is the longer side of the way
// and L its shorter side. A is the distance of the edge by the length of the way. An edge that cuts two sides across
// from each other leaves 1/2 + A / M. An edge that cuts a corner leaves (2 A + M + L)^2 / (8 M L).
//
// A is exact where `more` is 0, as the length is then a square in it. A half of a step goes up
static unsigned int inverse_plane_share(const FontInverseWay *way, embed_i64 over, int side, embed_i64 more)
{
    OriorExactInteger most = way->x;
    OriorExactInteger least = way->y;
    most.sign = (most.sign != 0) ? 1 : 0;
    least.sign = (least.sign != 0) ? 1 : 0;
    if (orior_exact_compare(&most, &least) < 0)
    {
        const OriorExactInteger had = most;
        most = least;
        least = had;
    }
    // every number here is over the square of the denominator of the way, times the parts of `more` and of the root
    const OriorExactInteger under_square = inverse_way_under(way, over);
    const OriorExactInteger twice = exact_of(2 * over);
    const OriorExactInteger under = exact_product(&way->under, &twice);
    unsigned int bits = 0u;
    const embed_i64 length = (more != 0) ? exact_root(&way->square, &under_square, &bits) : 0;
    const embed_u32 parts = FONT_INVERSE_PIXEL_BITS + bits;
    if (most.sign == 0)
    {
        // the edge passes the center, and its normal takes the axis. Then the share is a half and `more`
        const embed_i64 held = whole_max(whole_min((FONT_INVERSE_PIXEL / 2) + more, FONT_INVERSE_PIXEL), 0);
        return (unsigned int)(((held * 510) + FONT_INVERSE_PIXEL) / (2 * FONT_INVERSE_PIXEL));
    }
    OriorExactInteger area = exact_times(&way->square, 2 * side);
    (void)orior_exact_shift_left(&area, parts);
    const OriorExactInteger further = exact_of(more);
    const OriorExactInteger moved = exact_times(&further, 2 * length);
    const OriorExactInteger added = exact_product(&moved, &under_square);
    area = exact_sum(&area, &added);
    most = exact_product(&most, &under);
    least = exact_product(&least, &under);
    (void)orior_exact_shift_left(&most, parts);
    (void)orior_exact_shift_left(&least, parts);
    const OriorExactInteger outer = exact_sum(&most, &least);
    const OriorExactInteger inner = exact_less(&most, &least);
    OriorExactInteger size = area;
    size.sign = (size.sign != 0) ? 1 : 0;
    if (orior_exact_compare(&size, &outer) >= 0)
    {
        return (area.sign > 0) ? 255u : 0u;
    }
    OriorExactInteger share = exact_sum(&most, &area);
    OriorExactInteger whole = exact_times(&most, 2);
    if (orior_exact_compare(&size, &inner) > 0)
    {
        // the edge cuts a corner, and the part past it is the smaller one where the center is in the ink
        const OriorExactInteger left = exact_less(&outer, &size);
        const OriorExactInteger corner = exact_product(&left, &left);
        whole = exact_product(&most, &least);
        whole = exact_times(&whole, 8);
        share = (area.sign > 0) ? exact_less(&whole, &corner) : corner;
    }
    share = exact_times(&share, 510);
    share = exact_sum(&share, &whole);
    const OriorExactInteger steps = exact_times(&whole, 2);
    // a share is from 0 to 1, and its step from 0 to 255
    return (unsigned int)exact_ratio(&share, &steps, 0u);
}

// The half width `half` of a pen, in 65536 parts of a unit, in parts of a pixel. The scale of a matrix is the root of
// its determinant. The square of the half width is exact, and its root rounds
static embed_i64 inverse_pen_pixels(embed_i64 half, const FontMatrix *matrix)
{
    const OriorExactInteger number[4] = {exact_of(matrix->a), exact_of(matrix->b), exact_of(matrix->c),
                                         exact_of(matrix->d)};
    const OriorExactInteger one = exact_product(&number[0], &number[3]);
    const OriorExactInteger other = exact_product(&number[1], &number[2]);
    OriorExactInteger area = exact_less(&one, &other);
    area.sign = (area.sign != 0) ? 1 : 0;
    const OriorExactInteger wide = exact_of(half);
    const OriorExactInteger square = exact_product(&wide, &wide);
    const OriorExactInteger over = exact_of(matrix->over);
    const OriorExactInteger under = exact_product(&over, &over);
    area = exact_product(&area, &square);
    // a half width has 16 bits below a unit, and its square 32
    const OriorExactInteger unit = exact_of(1LL << 32u);
    const OriorExactInteger parts = exact_product(&under, &unit);
    unsigned int bits = 0u;
    const embed_i64 root = exact_root(&area, &parts, &bits);
    return (bits >= FONT_INVERSE_PIXEL_BITS) ? (root >> (bits - FONT_INVERSE_PIXEL_BITS))
                                             : (root * (1LL << (FONT_INVERSE_PIXEL_BITS - bits)));
}

// whether the matrix has an inverse
static int inverse_matrix_turns(const FontMatrix *matrix)
{
    const OriorExactInteger number[4] = {exact_of(matrix->a), exact_of(matrix->b), exact_of(matrix->c),
                                         exact_of(matrix->d)};
    const OriorExactInteger one = exact_product(&number[0], &number[3]);
    const OriorExactInteger other = exact_product(&number[1], &number[2]);
    return orior_exact_compare(&one, &other) != 0;
}

// one * left + other * right + more * by, of numbers of 64 bits
static OriorExactInteger exact_sum_of(const embed_i64 number[6])
{
    const OriorExactInteger part[6] = {exact_of(number[0]), exact_of(number[1]), exact_of(number[2]),
                                       exact_of(number[3]), exact_of(number[4]), exact_of(number[5])};
    const OriorExactInteger both = exact_products(&part[0], &part[1], &part[2], &part[3]);
    const OriorExactInteger more = exact_product(&part[4], &part[5]);
    return exact_sum(&both, &more);
}

int font_matrix_joined(const FontMatrix *outer, const FontMatrix *inner, FontMatrix *joined)
{
    if ((outer->over <= 0) || (inner->over <= 0))
    {
        return 0;
    }
    const embed_i64 terms[7][6] = {{outer->a, inner->a, outer->c, inner->b, 0, 0},
                                   {outer->b, inner->a, outer->d, inner->b, 0, 0},
                                   {outer->a, inner->c, outer->c, inner->d, 0, 0},
                                   {outer->b, inner->c, outer->d, inner->d, 0, 0},
                                   {outer->a, inner->e, outer->c, inner->f, outer->e, inner->over},
                                   {outer->b, inner->e, outer->d, inner->f, outer->f, inner->over},
                                   {outer->over, inner->over, 0, 0, 0, 0}};
    OriorExactInteger number[7];
    OriorExactInteger common = exact_of(0);
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        number[at] = exact_sum_of(terms[at]);
        (void)orior_exact_gcd(&common, &number[at], &common);
    }
    embed_i64 held[7];
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        OriorExactInteger least;
        // the common divisor leaves no remainder, and it is not 0, as the last number is above 0
        (void)orior_exact_divide_exact(&number[at], &common, &least);
        if (!exact_held(&least, &held[at]))
        {
            return 0;
        }
    }
    *joined = (FontMatrix){held[0], held[1], held[2], held[3], held[4], held[5], held[6]};
    return 1;
}

// The point (x, y), in FONT_INVERSE_UNIT parts of a unit, in pixels as the two numbers `number` over `over`. Then the
// two rounded down to 2 to the power `bits` parts of a pixel in `place`, and rounded up after them. The return is 1, or
// 0 where a number is past FONT_MATRIX_MOST
static int matrix_placed(const FontMatrix *matrix, const embed_i64 point[2], unsigned int bits, embed_i64 number[2],
                         embed_i64 *over, embed_i64 place[4])
{
    const OriorExactInteger exact[2] = {
        exact_sum_of((const embed_i64[6]){matrix->a, point[0], matrix->c, point[1], matrix->e, FONT_INVERSE_UNIT}),
        exact_sum_of((const embed_i64[6]){matrix->b, point[0], matrix->d, point[1], matrix->f, FONT_INVERSE_UNIT})};
    const OriorExactInteger under = exact_sum_of((const embed_i64[6]){matrix->over, FONT_INVERSE_UNIT, 0, 0, 0, 0});
    if ((matrix->over <= 0) || !exact_held(&exact[0], &number[0]) || !exact_held(&exact[1], &number[1]) ||
        !exact_held(&under, over))
    {
        return 0;
    }
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        OriorExactInteger turned = exact[side];
        turned.sign = -turned.sign;
        place[side] = exact_ratio(&exact[side], &under, bits);
        // the number below 0 rounded down is the number rounded up
        place[side + 2u] = -exact_ratio(&turned, &under, bits);
    }
    return 1;
}

embed_i64 font_matrix_length(const FontMatrix *matrix, embed_i64 x, embed_i64 y, embed_i64 parts)
{
    const OriorExactInteger across = exact_sum_of((const embed_i64[6]){matrix->a, x, matrix->c, y, 0, 0});
    const OriorExactInteger down = exact_sum_of((const embed_i64[6]){matrix->b, x, matrix->d, y, 0, 0});
    const OriorExactInteger square = exact_products(&across, &across, &down, &down);
    const OriorExactInteger over = exact_sum_of((const embed_i64[6]){matrix->over, parts, 0, 0, 0, 0});
    const OriorExactInteger under = exact_product(&over, &over);
    if (over.sign <= 0)
    {
        return 0;
    }
    unsigned int bits = 0u;
    const embed_i64 length = exact_root(&square, &under, &bits);
    return (bits >= FONT_INVERSE_PIXEL_BITS) ? (length >> (bits - FONT_INVERSE_PIXEL_BITS))
                                             : (length * (1LL << (FONT_INVERSE_PIXEL_BITS - bits)));
}

int font_matrix_place(const FontMatrix *matrix, embed_i64 x, embed_i64 y, embed_i64 place[4])
{
    embed_i64 number[2];
    embed_i64 over = 0;
    return matrix_placed(matrix, (const embed_i64[2]){x, y}, 16u, number, &over, place);
}

// The curve made ready for its matrix: its points and its pen in pixels, and its two boxes. The hull of a Bezier
// curve's points holds the curve, and each box holds the hull. The first box lies along the pixel axes. The second box
// lies along the line from the first point to the last point. A curve whose first and last points are one point takes
// the pixel x axis for that line. Each box of a stroke grows by the widest half of its pen
static void inverse_prepared(FontInverseCurve *curve, const FontMatrix *matrix)
{
    curve->drawn = 0;
    for (unsigned int at = 0u; at <= curve->degree; at += 1u)
    {
        embed_i64 number[2];
        embed_i64 place[4];
        if (!matrix_placed(matrix, (const embed_i64[2]){curve->x[at], curve->y[at]}, FONT_INVERSE_PIXEL_BITS, number,
                           &curve->over, place) ||
            (whole_abs(place[0]) >= FONT_INVERSE_PLACE) || (whole_abs(place[1]) >= FONT_INVERSE_PLACE))
        {
            return;
        }
        curve->place_x[at] = number[0];
        curve->place_y[at] = number[1];
        curve->low_x[at] = place[0];
        curve->low_y[at] = place[1];
        curve->high_x[at] = place[2];
        curve->high_y[at] = place[3];
    }
    curve->drawn = 1;
    const int pen = (curve->half_from | curve->half_to) != 0;
    curve->pen_from = pen ? inverse_pen_pixels(curve->half_from, matrix) : 0;
    curve->pen_to = pen ? inverse_pen_pixels(curve->half_to, matrix) : 0;
    const embed_i64 chord_x = curve->low_x[curve->degree] - curve->low_x[0];
    const embed_i64 chord_y = curve->low_y[curve->degree] - curve->low_y[0];
    const embed_i64 chord = whole_length(chord_x, chord_y);
    curve->frame[0] = curve->low_x[0];
    curve->frame[1] = curve->low_y[0];
    curve->frame[2] = (chord > 0) ? ((chord_x * FONT_INVERSE_PIXEL) / chord) : FONT_INVERSE_PIXEL;
    curve->frame[3] = (chord > 0) ? ((chord_y * FONT_INVERSE_PIXEL) / chord) : 0;
    // the unit way of the second box rounds, and its error grows along the curve
    const embed_i64 half = whole_max(curve->pen_from, curve->pen_to) + FONT_INVERSE_MARGIN + (chord >> 16u);
    for (unsigned int at = 0u; at <= curve->degree; at += 1u)
    {
        const embed_i64 from_x = curve->low_x[at] - curve->frame[0];
        const embed_i64 from_y = curve->low_y[at] - curve->frame[1];
        const embed_i64 along = ((from_x * curve->frame[2]) + (from_y * curve->frame[3])) / FONT_INVERSE_PIXEL;
        const embed_i64 across = ((from_y * curve->frame[2]) - (from_x * curve->frame[3])) / FONT_INVERSE_PIXEL;
        const int begins = at == 0u;
        curve->box[0] = begins ? (curve->low_x[at] - half) : whole_min(curve->box[0], curve->low_x[at] - half);
        curve->box[1] = begins ? (curve->low_y[at] - half) : whole_min(curve->box[1], curve->low_y[at] - half);
        curve->box[2] = begins ? (curve->high_x[at] + half) : whole_max(curve->box[2], curve->high_x[at] + half);
        curve->box[3] = begins ? (curve->high_y[at] + half) : whole_max(curve->box[3], curve->high_y[at] + half);
        curve->span[0] = begins ? (along - half) : whole_min(curve->span[0], along - half);
        curve->span[1] = begins ? (along + half) : whole_max(curve->span[1], along + half);
        curve->span[2] = begins ? (across - half) : whole_min(curve->span[2], across - half);
        curve->span[3] = begins ? (across + half) : whole_max(curve->span[3], across + half);
    }
}

// 1 where the place (x, y) is `near` or less from the box from `low` to `high` on two axes, and 0 where it is farther
EMBED_INLINE int inverse_box_near(embed_i64 x, embed_i64 y, const embed_i64 low[2], const embed_i64 high[2],
                                  embed_i64 near)
{
    const embed_i64 dx = whole_max(whole_max(low[0] - x, x - high[0]), 0);
    const embed_i64 dy = whole_max(whole_max(low[1] - y, y - high[1]), 0);
    // neither square passes 64 bits after the first two compares
    return (dx <= near) && (dy <= near) && (((dx * dx) + (dy * dy)) <= (near * near));
}

// whether the pixel's center (x, y) is near enough to both boxes of the curve to take a share from it
EMBED_INLINE int inverse_curve_near(const FontInverseCurve *curve, embed_i64 x, embed_i64 y, embed_i64 near)
{
    const embed_i64 low[2] = {curve->box[0], curve->box[1]};
    const embed_i64 high[2] = {curve->box[2], curve->box[3]};
    if (!inverse_box_near(x, y, low, high, near))
    {
        return 0;
    }
    const embed_i64 *const frame = curve->frame;
    const embed_i64 from_x = x - frame[0];
    const embed_i64 from_y = y - frame[1];
    const embed_i64 along = ((from_x * frame[2]) + (from_y * frame[3])) / FONT_INVERSE_PIXEL;
    const embed_i64 across = ((from_y * frame[2]) - (from_x * frame[3])) / FONT_INVERSE_PIXEL;
    const embed_i64 span_low[2] = {curve->span[0], curve->span[2]};
    const embed_i64 span_high[2] = {curve->span[1], curve->span[3]};
    return inverse_box_near(along, across, span_low, span_high, near);
}

// One shape of edges at one pixel: its winding, and the way to its nearest edge, over the `over` of its curves
typedef struct
{
    int winding;
    embed_i64 over;
    FontInverseWay nearest;
} FontInverseShape;

// The share of one pixel that the shape covers, of 255, with each edge moved `reach` away from the ink. The winding
// gives the side of the nearest edge. A pixel with no edge near it is whole or has none
static unsigned int inverse_shape_share(const FontInverseShape *shape, embed_i64 reach)
{
    const int inside = shape->winding != 0;
    return shape->nearest.there ? inverse_plane_share(&shape->nearest, shape->over, inside ? 1 : -1, reach)
                                : (inside ? 255u : 0u);
}

// The share of one pixel, the one at `column` and `row` of the cover. A run of edges with one matrix is one shape, with
// its own winding and its own distance to its nearest edge. Thus the edge of a shape inside another shape leaves no
// seam. The strokes give the greatest value of all of them. The share is the greatest of the shapes and the strokes, of
// 255. A draw whose `fill` is 1 takes each curve as an edge
static unsigned int inverse_share(const FontInverseCfg *draw, embed_i64 column, embed_i64 row)
{
    const embed_i64 reach = (embed_i64)draw->reach * (FONT_INVERSE_PIXEL / 65536LL);
    // a half plane covers part of a pixel out to half the pixel's diagonal from its center
    const embed_i64 near = whole_max(FONT_INVERSE_HALF_DIAGONAL + FONT_INVERSE_MARGIN + reach, 0);
    const embed_i64 pixel_x = ((draw->origin_x + column) * FONT_INVERSE_PIXEL) + (FONT_INVERSE_PIXEL / 2);
    const embed_i64 pixel_y = ((draw->origin_y - row) * FONT_INVERSE_PIXEL) - (FONT_INVERSE_PIXEL / 2);
    static FontInverseView s_view;
    static FontInverseShape s_shape;
    s_view.curve = EMBED_NULL;
    s_shape.winding = 0;
    s_shape.nearest.there = 0;
    unsigned int filled = 0u;
    int open = 0;
    unsigned int open_place = 0u;
    embed_i64 best = -FONT_INVERSE_FAR;
    unsigned int stroked = 0u;
    for (unsigned int at = 0u; at < draw->count; at += 1u)
    {
        const FontInverseCurve *const curve = &draw->curves[at];
        if (!curve->drawn)
        {
            continue;
        }
        const int edge = (draw->fill != 0) || (curve->outline != 0u);
        // an edge with a new matrix ends the shape before it
        if (edge && open && (curve->matrix != open_place))
        {
            const unsigned int ended = inverse_shape_share(&s_shape, reach);
            filled = (ended > filled) ? ended : filled;
            s_shape.winding = 0;
            s_shape.nearest.there = 0;
        }
        open = open || edge;
        open_place = edge ? curve->matrix : open_place;
        s_shape.winding += edge ? inverse_crossed(curve, &s_view, pixel_x, pixel_y) : 0;
        // Each box holds the curve with its pen. A pixel far from either box takes no share from the curve
        if (!inverse_curve_near(curve, pixel_x, pixel_y, near))
        {
            continue;
        }
        if (s_view.curve != curve)
        {
            inverse_view_made(&s_view, curve, pixel_x / (FONT_INVERSE_PIXEL / 2), pixel_y / (FONT_INVERSE_PIXEL / 2));
        }
        if (edge)
        {
            s_shape.over = curve->over;
            if (curve->degree == 1u)
            {
                inverse_line_nearest(&s_view, &s_shape.nearest);
            }
            else
            {
                inverse_curve_nearest(&s_view, &s_shape.nearest);
            }
            continue;
        }
        static FontInverseWay s_way;
        embed_i64 half = 0;
        const embed_i64 value = inverse_pen_best(&s_view, &s_way, &half);
        // the ink of a stroke goes on from its path by the half width of the pen
        stroked = (value > best) ? inverse_plane_share(&s_way, curve->over, -1, half + reach) : stroked;
        best = whole_max(best, value);
        // A pixel whose center lies a pixel inside a pen is whole. No share is more than whole. The curves after
        // this one cannot change the share
        if ((best + reach) >= FONT_INVERSE_PIXEL)
        {
            return 255u;
        }
    }
    const unsigned int last = open ? inverse_shape_share(&s_shape, reach) : 0u;
    const unsigned int shaped = (last > filled) ? last : filled;
    return (stroked > shaped) ? stroked : shaped;
}

void font_inverse_draw(const FontInverseCfg *args)
{
    const unsigned int matrices = (args->matrices < FONT_INVERSE_MATRICES) ? args->matrices : FONT_INVERSE_MATRICES;
    static int s_turns[FONT_INVERSE_MATRICES];
    for (unsigned int place = 0u; place < matrices; place += 1u)
    {
        s_turns[place] = inverse_matrix_turns(&args->matrix[place]);
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        FontInverseCurve *const curve = &args->curves[at];
        curve->drawn = 0;
        if ((curve->matrix < matrices) && s_turns[curve->matrix])
        {
            inverse_prepared(curve, &args->matrix[curve->matrix]);
        }
    }
    for (unsigned long long row = 0ULL; row < args->height; row += 1ULL)
    {
        for (unsigned long long column = 0ULL; column < args->width; column += 1ULL)
        {
            // a mask is far smaller than what a signed number counts, and a share of 255 is a byte
            args->cover[(row * args->width) + column] =
                (unsigned char)inverse_share(args, (embed_i64)column, (embed_i64)row);
        }
    }
}
