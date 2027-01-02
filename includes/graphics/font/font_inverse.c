// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_inverse.c: the inverse-mapped matrix rasterizer of the fonts (font_inverse.h). Each pixel goes back through the
// inverse of each curve's matrix. The draw then measures the curve itself at that point, in the curve's own units.
//
// The nearest point of a line is the foot of the pixel's center on it. The nearest point of a curve comes from seeds
// along the curve, then a golden section search around the best seed.
// The linear part of the matrix turns each distance into pixels. The winding of a fill counts the crossings of a ray
// from the pixel's center to the right. The half-open rule on pixel y counts each crossing once.
//
// The share of a pixel is the area inside the pixel of the half plane of the nearest edge. The edge is the signed
// distance in pixels from the pixel's center, at right angles to the way to the nearest point.
//
// Each number is whole. The exact integers of exact_types join the matrices, and give the inverse of each one and the
// hull of a mask. Each of these rounds one time. The measure of a pixel works in 64 bits with no division by a matrix.
//
// Each matrix has its entries at 26 bits. A unit of its curves has as many parts as make one of them about 2 to the
// power -20 of a pixel. The product of the two counts 2 to the power 46 parts of a pixel, and 64 bits hold it out to
// 32768 pixels. The matrices are a static array at a compile-time bound
#include "font_inverse.h"
#include "../../base/arith/arith.h"
#include "../../base/exact_types/integers/exact_integer.h"

// The seeds of a curve and of a line, and the steps of the golden section search. Then the inverse of the golden ratio
// as a share of FONT_INVERSE_WHOLE. Last, the share of a sweep's path, at its end, where the pen's width goes down to
// nothing
#define FONT_INVERSE_SEEDS 16u
#define FONT_INVERSE_LINE_SEEDS 4u
#define FONT_INVERSE_STEPS 16u
#define FONT_INVERSE_GOLDEN 10368890LL
#define FONT_INVERSE_SWEEP (FONT_INVERSE_WHOLE / 4)

// the bits of a share of a path, and one pixel in the parts that the draw measures in, with its bits
#define FONT_INVERSE_WHOLE_BITS 24u
#define FONT_INVERSE_PIXEL_BITS 20u
#define FONT_INVERSE_PIXEL (1LL << FONT_INVERSE_PIXEL_BITS)
// half the diagonal of a pixel, rounded up
#define FONT_INVERSE_HALF_DIAGONAL 741456LL
// what each box grows by, as the two ways to a place round apart. It is 1/256 of a pixel
#define FONT_INVERSE_MARGIN 4096LL
// the bits of the unit way of a line
#define FONT_INVERSE_UNIT_BITS 26u
// a way too short to tell where it goes, 1/256 of a pixel, and the share of a path to each side that tells it then
#define FONT_INVERSE_SHORT 4096LL
#define FONT_INVERSE_BESIDE (FONT_INVERSE_WHOLE / 1024)
// A distance that no pixel has, and the farthest place of a point. An exact ratio gives the first one at most
#define FONT_INVERSE_FAR (1LL << 61u)
#define FONT_INVERSE_PLACE (1LL << 37u)

// The bits of an entry of a matrix in a draw, and the bits of the fraction that the read of an entry takes. Then the
// bits that the greatest entry has at least and at most. An entry of one pixel a unit has 49 bits
#define FONT_INVERSE_ENTRY_BITS 26u
#define FONT_INVERSE_READ_BITS 48u
#define FONT_INVERSE_BITS_MIN 34u
#define FONT_INVERSE_BITS_MAX 60u
// the bits below a pixel's part of FONT_INVERSE_PIXEL in a product of an entry and a place
#define FONT_INVERSE_BELOW 26u
// the bits of a pixel's fraction in the numerator of the inverse, and the bits that the quotient takes after them
#define FONT_INVERSE_CENTER_BITS 18u
#define FONT_INVERSE_QUOTIENT 28u
// the most that an entry of an inverse is, and the most bits that it takes past FONT_INVERSE_QUOTIENT
#define FONT_INVERSE_TURNED (1LL << 30u)
#define FONT_INVERSE_TURNED_BITS 34u
// the bits of the fraction of a move, and the farthest one, 65536 pixels
#define FONT_INVERSE_MOVE_BITS 32u
#define FONT_INVERSE_MOVE (1LL << 48u)
// the most that a number of a matrix is
#define FONT_MATRIX_MOST (1LL << 60u)

// A matrix of the draw: its linear part at FONT_INVERSE_ENTRY_BITS, its move in the parts of a pixel's center, and its
// determinant. `bits` is the length of its greatest entry, and `shift` takes a point to the parts of a unit of this
// matrix. `drawn` is 0 where no curve draws by it
typedef struct
{
    embed_i64 linear[4];
    embed_i64 move[2];
    embed_i64 pixel_move[2];
    embed_i64 determinant;
    embed_i64 inverse[4];
    unsigned int inverse_bits;
    unsigned int bits;
    unsigned int shift;
    int drawn;
} FontInverseMatrix;

static FontInverseMatrix s_inverse[FONT_INVERSE_MATRICES];

// one curve seen from one pixel: the pixel's center in the curve's units
typedef struct
{
    const FontInverseCurve *curve;
    const FontInverseMatrix *matrix;
    embed_i64 qx;
    embed_i64 qy;
} FontInverseView;

// the widest number of a matrix and its root is a square of two products, and a build can take 16 limbs for it
_Static_assert(ORIOR_EXACT_BITS >= 512ULL, "the matrices of the fonts fit the width of the exact integers");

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
// gives up its low 8 bits first
EMBED_INLINE embed_i64 whole_length(embed_i64 across, embed_i64 down)
{
    const embed_i64 most = whole_max(whole_abs(across), whole_abs(down));
    const unsigned int cut = (most < (1LL << 31u)) ? 0u : 8u;
    // Explicit casts read the lengths of the two sides, which are not negative
    const embed_u64 wide = (embed_u64)whole_abs(across) >> cut;
    const embed_u64 high = (embed_u64)whole_abs(down) >> cut;
    return (embed_i64)(arith_root_whole((wide * wide) + (high * high)) << cut);
}

// one * left + other * right. Each product can pass 64 bits where the two have other signs, and their sum does not. The
// sum of whole numbers with no sign is then right, as it wraps back
EMBED_INLINE embed_i64 whole_sum(embed_i64 one, embed_i64 left, embed_i64 other, embed_i64 right)
{
    return (embed_i64)(((embed_u64)one * (embed_u64)left) + ((embed_u64)other * (embed_u64)right));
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

// `over` times 2 to the power `bits`, by `under`, rounded down, into `ratio`. The return is 1, or 0 where `under` is
// not above 0 or the ratio is FONT_INVERSE_FAR or more in magnitude
static int matrix_ratio(embed_i64 over, embed_i64 under, unsigned int bits, embed_i64 *ratio)
{
    const OriorExactInteger top = exact_of(over);
    const OriorExactInteger bottom = exact_of(under);
    if (under <= 0)
    {
        return 0;
    }
    *ratio = exact_ratio(&top, &bottom, bits);
    return whole_abs(*ratio) < FONT_INVERSE_FAR;
}

// The place of a pixel's center in a curve's units along the axis `axis`, 0 for x and 1 for y. The center is at (x, y)
// past the move of the matrix. An entry has 30 bits and the center 32, and the sum of the two products fits 64
EMBED_INLINE embed_i64 inverse_place(const FontInverseMatrix *matrix, unsigned int axis, embed_i64 x, embed_i64 y)
{
    return whole_sum(matrix->inverse[axis], x, matrix->inverse[axis + 2u], y) >> matrix->inverse_bits;
}

// the point of the curve at `at` into `point`, in the parts of a unit of its matrix. Each step goes from each point
// toward the next one by the share `at`, and the start and the end come out exact
EMBED_INLINE void inverse_point(const FontInverseCurve *curve, embed_i64 at, embed_i64 point[2])
{
    embed_i64 x[4];
    embed_i64 y[4];
    for (unsigned int control = 0u; control <= curve->degree; control += 1u)
    {
        x[control] = curve->place_x[control];
        y[control] = curve->place_y[control];
    }
    for (unsigned int level = curve->degree; level > 0u; level -= 1u)
    {
        for (unsigned int control = 0u; control < level; control += 1u)
        {
            x[control] += ((x[control + 1u] - x[control]) * at) >> FONT_INVERSE_WHOLE_BITS;
            y[control] += ((y[control + 1u] - y[control]) * at) >> FONT_INVERSE_WHOLE_BITS;
        }
    }
    point[0] = x[0];
    point[1] = y[0];
}

// the way in pixels from the pixel's center to the curve's point at `at`
EMBED_INLINE void inverse_toward(const FontInverseView *view, embed_i64 at, embed_i64 way[2])
{
    embed_i64 point[2];
    inverse_point(view->curve, at, point);
    const embed_i64 *const linear = view->matrix->linear;
    const embed_i64 vx = point[0] - view->qx;
    const embed_i64 vy = point[1] - view->qy;
    way[0] = whole_sum(linear[0], vx, linear[2], vy) >> FONT_INVERSE_BELOW;
    way[1] = whole_sum(linear[1], vx, linear[3], vy) >> FONT_INVERSE_BELOW;
}

// The half width of the pen at `at`, in pixels, less the distance in pixels from the pixel's center to the curve's
// point at `at`. A fill has no pen, and the value is the negative distance
EMBED_INLINE embed_i64 inverse_value(const FontInverseView *view, embed_i64 at)
{
    const FontInverseCurve *const curve = view->curve;
    embed_i64 way[2];
    inverse_toward(view, at, way);
    embed_i64 half = curve->pen_from + (((curve->pen_to - curve->pen_from) * at) >> FONT_INVERSE_WHOLE_BITS);
    if ((curve->sweep != 0u) && (at > (FONT_INVERSE_WHOLE - FONT_INVERSE_SWEEP)))
    {
        half = (half * (FONT_INVERSE_WHOLE - at)) / FONT_INVERSE_SWEEP;
    }
    return half - whole_length(way[0], way[1]);
}

// The nearest point of a line from its start to its end, as inverse_best gives one, with no search. It is the foot of
// the pixel's center on the line, or the end that the foot is past. The pen has one width along the line, or the line
// is an edge. The normal of the line goes in `way` where the foot is on it. A short distance has too few parts to tell
// a way
static embed_i64 inverse_line_best(const FontInverseView *view, embed_i64 way[2])
{
    embed_i64 from[2];
    embed_i64 to[2];
    inverse_toward(view, 0, from);
    inverse_toward(view, view->curve->end, to);
    const embed_i64 length = whole_length(to[0] - from[0], to[1] - from[1]);
    const embed_i64 one = 1LL << FONT_INVERSE_UNIT_BITS;
    // the unit way of the line. A line is 65536 pixels long at most, which has 36 bits
    const embed_i64 unit_x = (length > 0) ? (((to[0] - from[0]) * one) / length) : one;
    const embed_i64 unit_y = (length > 0) ? (((to[1] - from[1]) * one) / length) : 0;
    const embed_i64 foot = -(whole_sum(from[0], unit_x, from[1], unit_y) >> FONT_INVERSE_UNIT_BITS);
    const embed_i64 side = whole_sum(from[0], unit_y, -from[1], unit_x) >> FONT_INVERSE_UNIT_BITS;
    const int inside = (foot > 0) && (foot < length);
    const embed_i64 *const end = (foot <= 0) ? from : to;
    way[0] = inside ? unit_y : end[0];
    way[1] = inside ? -unit_x : end[1];
    return view->curve->pen_from - (inside ? whole_abs(side) : whole_length(end[0], end[1]));
}

// The way `way` from the pixel's center to the curve's point at `at`, or the normal of the curve there where the way is
// shorter than FONT_INVERSE_SHORT. A short way has too few parts to tell where it goes
EMBED_INLINE void inverse_normal(const FontInverseView *view, embed_i64 at, embed_i64 way[2])
{
    inverse_toward(view, at, way);
    if (whole_length(way[0], way[1]) >= FONT_INVERSE_SHORT)
    {
        return;
    }
    embed_i64 before[2];
    embed_i64 after[2];
    inverse_toward(view, whole_max(at - FONT_INVERSE_BESIDE, 0), before);
    inverse_toward(view, whole_min(at + FONT_INVERSE_BESIDE, FONT_INVERSE_WHOLE), after);
    way[0] = after[1] - before[1];
    way[1] = before[0] - after[0];
}

// The greatest value of the curve from its start to its end. The seeds find the best part of the path, and the golden
// section search closes on the best point inside that part. The way in pixels from the pixel's center to the curve's
// point there goes in `way`
EMBED_INLINE embed_i64 inverse_best(const FontInverseView *view, embed_i64 way[2])
{
    const FontInverseCurve *const curve = view->curve;
    const unsigned int seeds = (curve->degree == 1u) ? FONT_INVERSE_LINE_SEEDS : FONT_INVERSE_SEEDS;
    const embed_i64 end = curve->end;
    embed_i64 best = -FONT_INVERSE_FAR;
    unsigned int best_seed = 0u;
    for (unsigned int seed = 0u; seed <= seeds; seed += 1u)
    {
        const embed_i64 value = inverse_value(view, (end * seed) / seeds);
        best_seed = (value > best) ? seed : best_seed;
        best = whole_max(best, value);
    }
    embed_i64 lo = (end * ((best_seed > 0u) ? (best_seed - 1u) : 0u)) / seeds;
    embed_i64 hi = (end * ((best_seed < seeds) ? (best_seed + 1u) : seeds)) / seeds;
    embed_i64 first = hi - ((FONT_INVERSE_GOLDEN * (hi - lo)) >> FONT_INVERSE_WHOLE_BITS);
    embed_i64 second = lo + ((FONT_INVERSE_GOLDEN * (hi - lo)) >> FONT_INVERSE_WHOLE_BITS);
    embed_i64 first_value = inverse_value(view, first);
    embed_i64 second_value = inverse_value(view, second);
    for (unsigned int step = 0u; step < FONT_INVERSE_STEPS; step += 1u)
    {
        if (first_value < second_value)
        {
            lo = first;
            first = second;
            first_value = second_value;
            second = lo + ((FONT_INVERSE_GOLDEN * (hi - lo)) >> FONT_INVERSE_WHOLE_BITS);
            second_value = inverse_value(view, second);
        }
        else
        {
            hi = second;
            second = first;
            second_value = first_value;
            first = hi - ((FONT_INVERSE_GOLDEN * (hi - lo)) >> FONT_INVERSE_WHOLE_BITS);
            first_value = inverse_value(view, first);
        }
    }
    embed_i64 at = (end * best_seed) / seeds;
    at = (first_value > best) ? first : at;
    best = whole_max(best, first_value);
    at = (second_value > best) ? second : at;
    best = whole_max(best, second_value);
    inverse_normal(view, at, way);
    return best;
}

// The share of a pixel that the half plane of an edge covers, of FONT_INVERSE_PIXEL. The edge is a line at `at` from
// the pixel's center, and its normal goes along `way`. The share is the area of the half plane inside the pixel. A
// normal of no length takes the axis
EMBED_INLINE embed_i64 inverse_box_share(embed_i64 at, const embed_i64 way[2])
{
    const embed_i64 length = whole_length(way[0], way[1]);
    const embed_i64 most = whole_max(whole_abs(way[0]), whole_abs(way[1]));
    const embed_i64 least = whole_min(whole_abs(way[0]), whole_abs(way[1]));
    const embed_i64 wide = (length > 0) ? ((most * FONT_INVERSE_PIXEL) / length) : FONT_INVERSE_PIXEL;
    const embed_i64 narrow = (length > 0) ? ((least * FONT_INVERSE_PIXEL) / length) : 0;
    const embed_i64 outer = (wide + narrow) / 2;
    const embed_i64 inner = (wide - narrow) / 2;
    if (at <= -outer)
    {
        return 0;
    }
    if (at >= outer)
    {
        return FONT_INVERSE_PIXEL;
    }
    // where `narrow` is 0, `inner` is `outer`, and no place is between the two
    if (at < -inner)
    {
        return ((at + outer) * (at + outer) * (FONT_INVERSE_PIXEL / 2)) / (wide * narrow);
    }
    if (at > inner)
    {
        return FONT_INVERSE_PIXEL - (((outer - at) * (outer - at) * (FONT_INVERSE_PIXEL / 2)) / (wide * narrow));
    }
    return (FONT_INVERSE_PIXEL / 2) + ((at * FONT_INVERSE_PIXEL) / wide);
}

// the pixel y of the curve's point at `at`, less the pixel y of the pixel's center. Its sign is the sign of the whole
// product, with no bit cut
EMBED_INLINE embed_i64 inverse_height(const FontInverseView *view, embed_i64 at)
{
    embed_i64 point[2];
    inverse_point(view->curve, at, point);
    return whole_sum(view->matrix->linear[1], point[0] - view->qx, view->matrix->linear[3], point[1] - view->qy);
}

// The crossing of one part of the curve, from `lo` to `hi`, with the ray to the right of the pixel's center. The part
// goes one way in pixel y. The result is 1 where it crosses up, -1 where it crosses down, and 0 where it does not cross
EMBED_INLINE int inverse_part_crossed(const FontInverseView *view, embed_i64 lo, embed_i64 hi)
{
    const embed_i64 from = inverse_height(view, lo);
    const embed_i64 to = inverse_height(view, hi);
    if ((from < 0) == (to < 0))
    {
        return 0;
    }
    // the halves end where no share lies between the two
    while ((hi - lo) > 1)
    {
        const embed_i64 middle = lo + ((hi - lo) / 2);
        const int below = (inverse_height(view, middle) < 0) == (from < 0);
        lo = below ? middle : lo;
        hi = below ? hi : middle;
    }
    embed_i64 way[2];
    inverse_toward(view, lo, way);
    if (way[0] <= 0)
    {
        return 0;
    }
    return (to > from) ? 1 : -1;
}

// `over` by `under` as a share of the path, or FONT_INVERSE_WHOLE where it is not inside the path
EMBED_INLINE embed_i32 inverse_root_share(embed_i64 over, embed_i64 under)
{
    const embed_i64 share = (under != 0) ? ((over * FONT_INVERSE_WHOLE) / under) : FONT_INVERSE_WHOLE;
    return ((share > 0) && (share < FONT_INVERSE_WHOLE)) ? (embed_i32)share : FONT_INVERSE_WHOLE;
}

// The extrema of the pixel y of the curve into its `split`, in their order along the curve. They are the roots of the
// slope inside the curve. The slope of a quadratic curve has one root, and the slope of a cubic curve has two at most
EMBED_INLINE void inverse_split(FontInverseCurve *curve, const FontInverseMatrix *matrix)
{
    // the steps of the pixel y from each point to the next, all cut alike to 29 bits, so that a product of two fits
    embed_i64 step[3] = {0, 0, 0};
    embed_i64 most = 0;
    for (unsigned int at = 0u; at < curve->degree; at += 1u)
    {
        step[at] = whole_sum(matrix->linear[1], curve->place_x[at + 1u] - curve->place_x[at], matrix->linear[3],
                             curve->place_y[at + 1u] - curve->place_y[at]);
        most = whole_max(most, whole_abs(step[at]));
    }
    while (most >= (1LL << 29u))
    {
        most >>= 1u;
        step[0] /= 2;
        step[1] /= 2;
        step[2] /= 2;
    }
    embed_i32 first = FONT_INVERSE_WHOLE;
    embed_i32 second = FONT_INVERSE_WHOLE;
    if (curve->degree == 2u)
    {
        first = inverse_root_share(step[0], step[0] - step[1]);
    }
    else if (curve->degree == 3u)
    {
        // The slope is bend t^2 + 2 turn t + step[0]. Each root comes from the sum whose two parts have one sign
        const embed_i64 bend = step[0] - (2 * step[1]) + step[2];
        const embed_i64 turn = step[1] - step[0];
        const embed_i64 inside = (turn * turn) - (bend * step[0]);
        if (inside > 0)
        {
            // Explicit casts read a number above 0 as one with no sign, and its root as one with a sign
            const embed_i64 root = (embed_i64)arith_root_whole((embed_u64)inside);
            const embed_i64 sum = (turn < 0) ? (root - turn) : (-root - turn);
            first = inverse_root_share(step[0], sum);
            second = inverse_root_share(sum, bend);
        }
    }
    curve->split[0] = (first < second) ? first : second;
    curve->split[1] = (first < second) ? second : first;
    curve->split[2] = FONT_INVERSE_WHOLE;
}

// The curve made ready for its matrix: its points, its pen and its two boxes in pixels, and the extrema of its pixel y.
// The hull of a Bezier curve's points holds the curve, and each box holds the hull. The first box lies along the pixel
// axes. The second box lies along the line from the first point to the last point. A curve whose first and last points
// are one point takes the pixel x axis for that line. Each box of a stroke grows by the widest half of its pen
EMBED_INLINE void inverse_prepared(FontInverseCurve *curve, const FontInverseMatrix *matrix)
{
    curve->drawn = 0;
    embed_i64 pixel_x[4];
    embed_i64 pixel_y[4];
    for (unsigned int at = 0u; at <= curve->degree; at += 1u)
    {
        curve->place_x[at] = (embed_i64)curve->x[at] * (1LL << matrix->shift);
        curve->place_y[at] = (embed_i64)curve->y[at] * (1LL << matrix->shift);
        if ((whole_abs(curve->place_x[at]) > FONT_INVERSE_PLACE) ||
            (whole_abs(curve->place_y[at]) > FONT_INVERSE_PLACE))
        {
            return;
        }
        pixel_x[at] = (whole_sum(matrix->linear[0], curve->place_x[at], matrix->linear[2], curve->place_y[at]) >>
                       FONT_INVERSE_BELOW) +
                      matrix->pixel_move[0];
        pixel_y[at] = (whole_sum(matrix->linear[1], curve->place_x[at], matrix->linear[3], curve->place_y[at]) >>
                       FONT_INVERSE_BELOW) +
                      matrix->pixel_move[1];
    }
    curve->drawn = 1;
    // The root of the determinant is the scale of the area. Its parts of a pixel are as many bits below as the entries
    // of the matrix have
    const embed_i64 scale = (embed_i64)arith_root_whole((embed_u64)whole_abs(matrix->determinant));
    const unsigned int down =
        FONT_INVERSE_READ_BITS + FONT_INVERSE_ENTRY_BITS + 16u - FONT_INVERSE_PIXEL_BITS - matrix->bits;
    curve->pen_from = (curve->half_from * scale) >> down;
    curve->pen_to = (curve->half_to * scale) >> down;
    const embed_i64 chord_x = pixel_x[curve->degree] - pixel_x[0];
    const embed_i64 chord_y = pixel_y[curve->degree] - pixel_y[0];
    const embed_i64 chord = whole_length(chord_x, chord_y);
    curve->frame[0] = pixel_x[0];
    curve->frame[1] = pixel_y[0];
    curve->frame[2] = (chord > 0) ? ((chord_x * FONT_INVERSE_PIXEL) / chord) : FONT_INVERSE_PIXEL;
    curve->frame[3] = (chord > 0) ? ((chord_y * FONT_INVERSE_PIXEL) / chord) : 0;
    const embed_i64 half = whole_max(curve->pen_from, curve->pen_to) + FONT_INVERSE_MARGIN;
    for (unsigned int at = 0u; at <= curve->degree; at += 1u)
    {
        const embed_i64 from_x = pixel_x[at] - curve->frame[0];
        const embed_i64 from_y = pixel_y[at] - curve->frame[1];
        const embed_i64 along = ((from_x * curve->frame[2]) + (from_y * curve->frame[3])) >> FONT_INVERSE_PIXEL_BITS;
        const embed_i64 across = ((from_y * curve->frame[2]) - (from_x * curve->frame[3])) >> FONT_INVERSE_PIXEL_BITS;
        const int begins = at == 0u;
        curve->box[0] = begins ? (pixel_x[at] - half) : whole_min(curve->box[0], pixel_x[at] - half);
        curve->box[1] = begins ? (pixel_y[at] - half) : whole_min(curve->box[1], pixel_y[at] - half);
        curve->box[2] = begins ? (pixel_x[at] + half) : whole_max(curve->box[2], pixel_x[at] + half);
        curve->box[3] = begins ? (pixel_y[at] + half) : whole_max(curve->box[3], pixel_y[at] + half);
        curve->span[0] = begins ? (along - half) : whole_min(curve->span[0], along - half);
        curve->span[1] = begins ? (along + half) : whole_max(curve->span[1], along + half);
        curve->span[2] = begins ? (across - half) : whole_min(curve->span[2], across - half);
        curve->span[3] = begins ? (across + half) : whole_max(curve->span[3], across + half);
    }
    inverse_split(curve, matrix);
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
    const embed_i64 along = ((from_x * frame[2]) + (from_y * frame[3])) >> FONT_INVERSE_PIXEL_BITS;
    const embed_i64 across = ((from_y * frame[2]) - (from_x * frame[3])) >> FONT_INVERSE_PIXEL_BITS;
    const embed_i64 span_low[2] = {curve->span[0], curve->span[2]};
    const embed_i64 span_high[2] = {curve->span[1], curve->span[3]};
    return inverse_box_near(along, across, span_low, span_high, near);
}

// One shape of edges at one pixel: its winding, the value of its nearest edge, and the way to that edge
typedef struct
{
    int winding;
    embed_i64 best;
    embed_i64 way[2];
} FontInverseShape;

// The share of one pixel that the shape covers, with each edge moved `reach` away from the ink. The value of an edge is
// the negative distance to it, and the winding gives its side
EMBED_INLINE embed_i64 inverse_shape_share(const FontInverseShape *shape, embed_i64 reach)
{
    const embed_i64 distance = (shape->winding != 0) ? -shape->best : shape->best;
    return inverse_box_share(distance + reach, shape->way);
}

// The share of one pixel, the one at `column` and `row` of the cover. A run of edges with one matrix is one shape, with
// its own winding and its own distance to its nearest edge. Thus the edge of a shape inside another shape leaves no
// seam. The strokes give the greatest value of all of them. The share is the greatest of the shapes and the strokes. A
// draw whose `fill` is 1 takes each curve as an edge
EMBED_INLINE embed_i64 inverse_share(const FontInverseCfg *draw, embed_i64 column, embed_i64 row)
{
    const embed_i64 reach = (embed_i64)draw->reach * (FONT_INVERSE_PIXEL / 65536LL);
    // a half plane covers part of a pixel out to half the pixel's diagonal from its center
    const embed_i64 near = whole_max(FONT_INVERSE_HALF_DIAGONAL + reach, 0);
    const embed_i64 pixel_x = ((draw->origin_x + column) * FONT_INVERSE_PIXEL) + (FONT_INVERSE_PIXEL / 2);
    const embed_i64 pixel_y = ((draw->origin_y - row) * FONT_INVERSE_PIXEL) - (FONT_INVERSE_PIXEL / 2);
    embed_i64 filled = 0;
    int open = 0;
    unsigned int open_place = 0u;
    FontInverseShape shape = {0, -FONT_INVERSE_FAR, {0, 0}};
    embed_i64 best = -FONT_INVERSE_FAR;
    embed_i64 way[2] = {0, 0};
    FontInverseView view = {EMBED_NULL, EMBED_NULL, 0, 0};
    for (unsigned int at = 0u; at < draw->count; at += 1u)
    {
        const FontInverseCurve *const curve = &draw->curves[at];
        const unsigned int place = curve->matrix;
        if (!curve->drawn)
        {
            continue;
        }
        const int edge = (draw->fill != 0) || (curve->outline != 0u);
        // an edge with a new matrix ends the shape before it
        if (edge && open && (place != open_place))
        {
            filled = whole_max(filled, inverse_shape_share(&shape, reach));
            shape = (FontInverseShape){0, -FONT_INVERSE_FAR, {0, 0}};
        }
        open = open || edge;
        open_place = edge ? place : open_place;
        const embed_i64 *const box = curve->box;
        const int beside = edge && (pixel_y >= box[1]) && (pixel_y <= box[3]) && (pixel_x < box[2]);
        // Each box holds the curve with its pen. A pixel far from either box takes no share from the curve
        const int near_curve = inverse_curve_near(curve, pixel_x, pixel_y, near);
        if (!beside && !near_curve)
        {
            continue;
        }
        // the curves of one matrix come one after the other, and the pixel goes back through it one time for them
        const FontInverseMatrix *const matrix = &s_inverse[place];
        if (view.matrix != matrix)
        {
            const embed_i64 x = (pixel_x >> (FONT_INVERSE_PIXEL_BITS - FONT_INVERSE_CENTER_BITS)) - matrix->move[0];
            const embed_i64 y = (pixel_y >> (FONT_INVERSE_PIXEL_BITS - FONT_INVERSE_CENTER_BITS)) - matrix->move[1];
            view.matrix = matrix;
            view.qx = inverse_place(matrix, 0u, x, y);
            view.qy = inverse_place(matrix, 1u, x, y);
        }
        view.curve = curve;
        // each part between two extrema goes one way, and the last part ends at the end of the path
        embed_i64 lo = beside ? 0 : FONT_INVERSE_WHOLE;
        for (unsigned int part = 0u; lo < FONT_INVERSE_WHOLE; part += 1u)
        {
            shape.winding += inverse_part_crossed(&view, lo, curve->split[part]);
            lo = curve->split[part];
        }
        if (!near_curve)
        {
            continue;
        }
        embed_i64 toward[2];
        // a pen whose width changes along a line has its best point beside the foot
        const int straight = (curve->degree == 1u) && (curve->sweep == 0u) && (curve->pen_from == curve->pen_to);
        const embed_i64 value = straight ? inverse_line_best(&view, toward) : inverse_best(&view, toward);
        embed_i64 *const kept = edge ? shape.way : way;
        embed_i64 *const kept_best = edge ? &shape.best : &best;
        kept[0] = (value > *kept_best) ? toward[0] : kept[0];
        kept[1] = (value > *kept_best) ? toward[1] : kept[1];
        *kept_best = whole_max(*kept_best, value);
        // A pixel whose center lies a pixel inside a pen is whole. No share is more than whole. The curves after
        // this one cannot change the share
        if (!edge && ((best + reach) >= FONT_INVERSE_PIXEL))
        {
            return FONT_INVERSE_PIXEL;
        }
    }
    const embed_i64 stroked = inverse_box_share(best + reach, way);
    const embed_i64 last = open ? inverse_shape_share(&shape, reach) : 0;
    return whole_max(stroked, whole_max(filled, last));
}

// The inverse of the linear part of the matrix, each entry rounded one time from its exact ratio. All of them have as
// many bits as leave the greatest one below FONT_INVERSE_TURNED. The return is 1, or 0 where no count of bits does
static int inverse_turned(FontInverseMatrix *matrix)
{
    const embed_i64 *const linear = matrix->linear;
    const embed_i64 under = whole_abs(matrix->determinant);
    const embed_i64 way = (matrix->determinant < 0) ? -1 : 1;
    const embed_i64 entry[4] = {way * linear[3], -way * linear[1], -way * linear[2], way * linear[0]};
    for (unsigned int bits = FONT_INVERSE_TURNED_BITS + 1u; bits > 0u; bits -= 1u)
    {
        int fits = 1;
        for (unsigned int at = 0u; fits && (at < 4u); at += 1u)
        {
            fits = matrix_ratio(entry[at], under, (FONT_INVERSE_QUOTIENT + bits) - 1u, &matrix->inverse[at]) &&
                   (whole_abs(matrix->inverse[at]) < FONT_INVERSE_TURNED);
        }
        if (fits)
        {
            matrix->inverse_bits = bits - 1u;
            return 1;
        }
    }
    return 0;
}

// the matrix `from` made ready for the draw, with `drawn` 0 where no curve can draw by it
EMBED_INLINE void inverse_matrix_made(FontInverseMatrix *matrix, const FontMatrix *from)
{
    matrix->drawn = 0;
    const embed_i64 entry[4] = {from->a, from->b, from->c, from->d};
    embed_i64 read[4];
    embed_i64 move[2];
    embed_i64 most = 0;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (!matrix_ratio(entry[at], from->over, FONT_INVERSE_READ_BITS, &read[at]))
        {
            return;
        }
        most = whole_max(most, whole_abs(read[at]));
    }
    if (!matrix_ratio(from->e, from->over, FONT_INVERSE_MOVE_BITS, &move[0]) ||
        !matrix_ratio(from->f, from->over, FONT_INVERSE_MOVE_BITS, &move[1]) ||
        (whole_abs(move[0]) >= FONT_INVERSE_MOVE) || (whole_abs(move[1]) >= FONT_INVERSE_MOVE))
    {
        return;
    }
    matrix->bits = 0u;
    while ((most >> matrix->bits) != 0)
    {
        matrix->bits += 1u;
    }
    if ((matrix->bits < FONT_INVERSE_BITS_MIN) || (matrix->bits > FONT_INVERSE_BITS_MAX))
    {
        return;
    }
    const unsigned int cut = matrix->bits - FONT_INVERSE_ENTRY_BITS;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        matrix->linear[at] = (read[at] + ((1LL << cut) / 2)) >> cut;
    }
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        matrix->move[at] = move[at] >> (FONT_INVERSE_MOVE_BITS - FONT_INVERSE_CENTER_BITS);
        matrix->pixel_move[at] = move[at] >> (FONT_INVERSE_MOVE_BITS - FONT_INVERSE_PIXEL_BITS);
    }
    // The product of an entry and a place counts 2 to the power 46 parts of a pixel. A point has 6 bits of its unit
    matrix->shift = matrix->bits - FONT_INVERSE_BITS_MIN;
    matrix->determinant = (matrix->linear[0] * matrix->linear[3]) - (matrix->linear[1] * matrix->linear[2]);
    matrix->drawn = (matrix->determinant != 0) && inverse_turned(matrix);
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

void font_inverse_draw(const FontInverseCfg *args)
{
    const unsigned int matrices = (args->matrices < FONT_INVERSE_MATRICES) ? args->matrices : FONT_INVERSE_MATRICES;
    for (unsigned int place = 0u; place < matrices; place += 1u)
    {
        inverse_matrix_made(&s_inverse[place], &args->matrix[place]);
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        FontInverseCurve *const curve = &args->curves[at];
        curve->drawn = 0;
        if ((curve->matrix < matrices) && s_inverse[curve->matrix].drawn)
        {
            inverse_prepared(curve, &s_inverse[curve->matrix]);
        }
    }
    for (unsigned long long row = 0ULL; row < args->height; row += 1ULL)
    {
        for (unsigned long long column = 0ULL; column < args->width; column += 1ULL)
        {
            // a mask is far smaller than what a signed number counts, and a share of 255 is a byte
            const embed_i64 share = inverse_share(args, (embed_i64)column, (embed_i64)row);
            args->cover[(row * args->width) + column] =
                (unsigned char)(((share * 255) + (FONT_INVERSE_PIXEL / 2)) >> FONT_INVERSE_PIXEL_BITS);
        }
    }
}
