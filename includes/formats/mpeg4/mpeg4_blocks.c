// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mpeg4_blocks.c: the macroblocks of a frame of MPEG-4. The write looks for each one in the frame before, near the
// vectors that the frame before had there. Where no place is near enough, the macroblock is intra. The rest goes
// through the transform and the second quantizer of the format (section 7.3.4.2).
//
// A vector never brings a pixel that shows from outside the frame. Readers differ in what they put there, and each one
// thus gets the same pixels
#include "mpeg4_internal.h"

// the bits of the numbers of the transform, and the bits after the point between its two passes, both ways
#define MPEG4_POINT 13
#define MPEG4_FORWARD 6
#define MPEG4_BACKWARD 3
// the most halves of a pixel that a vector goes, and the most rounds of the search
#define MPEG4_REACH 126
#define MPEG4_ROUNDS 24u
// what a macroblock that stays saves, and what an intra one must save
#define MPEG4_STAYS 100u
#define MPEG4_INTRA 500u
// the frames after which a macroblock is intra again. The format asks for one in 132
#define MPEG4_AGE 100u

// the cosines of the transform, times 2 to the power 13
static const short s_basis[MPEG4_SIDE_BLOCK][MPEG4_SIDE_BLOCK] = {
    {2896, 2896, 2896, 2896, 2896, 2896, 2896, 2896},     {4017, 3406, 2276, 799, -799, -2276, -3406, -4017},
    {3784, 1567, -1567, -3784, -3784, -1567, 1567, 3784}, {3406, -799, -4017, -2276, 2276, 4017, 799, -3406},
    {2896, -2896, -2896, 2896, 2896, -2896, -2896, 2896}, {2276, -4017, 799, 3406, -3406, -799, 4017, -2276},
    {1567, -3784, 3784, -1567, -1567, 3784, -3784, 1567}, {799, -2276, 3406, -4017, 4017, -3406, 2276, -799}};

// a vector in halves of a pixel, with the first and the last one that the macroblock can take
typedef struct
{
    int low_y;
    int low_x;
    int high_y;
    int high_x;
    int y;
    int x;
    unsigned int cost;
} Mpeg4Search;

// the values at `values` through the transform, into coefficients
static void mpeg4_forward(const short *values, int *out)
{
    int middle[MPEG4_VALUES];
    for (unsigned int at = 0u; at < MPEG4_VALUES; at += 1u)
    {
        int sum = 1 << (MPEG4_POINT - MPEG4_FORWARD - 1);
        for (unsigned int part = 0u; part < MPEG4_SIDE_BLOCK; part += 1u)
        {
            sum += values[(at & 56u) + part] * s_basis[at & 7u][part];
        }
        middle[at] = sum >> (MPEG4_POINT - MPEG4_FORWARD);
    }
    for (unsigned int at = 0u; at < MPEG4_VALUES; at += 1u)
    {
        int sum = 1 << (MPEG4_POINT + MPEG4_FORWARD - 1);
        for (unsigned int part = 0u; part < MPEG4_SIDE_BLOCK; part += 1u)
        {
            sum += middle[(part * MPEG4_SIDE_BLOCK) + (at & 7u)] * s_basis[at >> 3u][part];
        }
        out[at] = sum >> (MPEG4_POINT + MPEG4_FORWARD);
    }
}

// the coefficients at `values` back into pixels
static void mpeg4_backward(const int *values, int *out)
{
    int middle[MPEG4_VALUES];
    for (unsigned int at = 0u; at < MPEG4_VALUES; at += 1u)
    {
        int sum = 1 << (MPEG4_POINT - MPEG4_BACKWARD - 1);
        for (unsigned int part = 0u; part < MPEG4_SIDE_BLOCK; part += 1u)
        {
            sum += values[(part * MPEG4_SIDE_BLOCK) + (at & 7u)] * s_basis[part][at >> 3u];
        }
        middle[at] = sum >> (MPEG4_POINT - MPEG4_BACKWARD);
    }
    for (unsigned int at = 0u; at < MPEG4_VALUES; at += 1u)
    {
        int sum = 1 << (MPEG4_POINT + MPEG4_BACKWARD - 1);
        for (unsigned int part = 0u; part < MPEG4_SIDE_BLOCK; part += 1u)
        {
            sum += middle[(at & 56u) + part] * s_basis[part][at & 7u];
        }
        out[at] = sum >> (MPEG4_POINT + MPEG4_BACKWARD);
    }
}

// The levels of a block from its coefficients, and the coefficients that a reader gets from them. The answer is 1 where
// a level is not 0, the first one of an intra block apart
static unsigned int mpeg4_quantized(int *values, short *levels, unsigned int block, unsigned int step, int intra)
{
    // a quantizer is 1 to 31
    const int now = (int)step;
    const int less = intra ? 0 : (now / 2);
    const int odd = now - (((now & 1) != 0) ? 0 : 1);
    int any = 0;
    const int first = values[0];
    for (unsigned int at = 0u; at < MPEG4_VALUES; at += 1u)
    {
        const int size = (values[at] < 0) ? -values[at] : values[at];
        const int level = (size > less) ? ((size - less) / (2 * now)) : 0;
        const int kept = (level > 2047) ? 2047 : level;
        const int back = (kept == 0) ? 0 : ((2 * now * kept) + odd);
        const int most = (back > 2047) ? 2047 : back;
        // a level is at most 2047
        levels[at] = (short)((values[at] < 0) ? -kept : kept);
        any |= ((at != 0u) || !intra) ? kept : 0;
        values[at] = (values[at] < 0) ? -most : most;
    }
    if (intra)
    {
        const int scaler = mpeg4_scaler(block, step);
        // the first coefficient of pixels is 0 to 2040
        levels[0] = (short)((first + (scaler / 2)) / scaler);
        values[0] = levels[0] * scaler;
    }
    return (any != 0) ? 1u : 0u;
}

// `size` by `size` pixels of `plane` at `x`, `y` moved by a vector in halves of a pixel, into rows 16 apart
static void mpeg4_moved(const Mpeg4Plane *plane, int x, int y, const int *vector, unsigned int size,
                        unsigned int rounding, unsigned char *out)
{
    const long long stride = plane->stride;
    const unsigned char *const from = &plane->pixels[((y + (vector[0] >> 1)) * stride) + (x + (vector[1] >> 1))];
    const long long right = vector[1] & 1;
    const long long below = (vector[0] & 1) * stride;
    // the bit of the frame takes a little from the mean
    const unsigned int two = 1u - rounding;
    const unsigned int four = 2u - rounding;
    const int both = (right != 0) && (below != 0);
    for (unsigned int row = 0u; row < size; row += 1u)
    {
        const unsigned char *const line = &from[row * stride];
        unsigned char *const to = &out[row * MPEG4_MACRO];
        for (unsigned int at = 0u; !both && (at < size); at += 1u)
        {
            // with no half, both pixels are the same one, and a mean of bytes is a byte
            to[at] = (unsigned char)((line[at] + line[at + right + below] + two) >> 1u);
        }
        for (unsigned int at = 0u; both && (at < size); at += 1u)
        {
            // a mean of four bytes is a byte
            to[at] =
                (unsigned char)((line[at] + line[at + right] + line[at + below] + line[at + right + below] + four) >>
                                2u);
        }
    }
}

// the sum of what 16 by 16 pixels are apart
static unsigned int mpeg4_apart(const unsigned char *one, long long one_stride, const unsigned char *two,
                                long long two_stride)
{
    unsigned int sum = 0u;
    for (unsigned int row = 0u; row < MPEG4_MACRO; row += 1u)
    {
        for (unsigned int at = 0u; at < MPEG4_MACRO; at += 1u)
        {
            const int apart = (int)one[(row * one_stride) + at] - two[(row * two_stride) + at];
            // the size of a difference is not negative
            sum += (unsigned int)((apart < 0) ? -apart : apart);
        }
    }
    return sum;
}

// the bits that a vector takes at about, for its step from the one beside it
static unsigned int mpeg4_vector_price(int apart)
{
    // the size of a step is not negative
    unsigned int rest = (unsigned int)((apart < 0) ? -apart : apart);
    unsigned int bits = 1u;
    for (; rest != 0u; rest >>= 1u)
    {
        bits += 2u;
    }
    return bits;
}

// The vector `y`, `x` tried for the macroblock `column`, `row`, where it is in its range. `beside` is the vector of the
// macroblock before it
static void mpeg4_tried(const Mpeg4Work *work, const Mpeg4Search *range, const Mpeg4Unit *beside, const int *place,
                        int y, int x, Mpeg4Search *best)
{
    if ((y < range->low_y) || (y > range->high_y) || (x < range->low_x) || (x > range->high_x))
    {
        return;
    }
    const Mpeg4Plane *const from = &work->from[0];
    const unsigned char *const pixels = &from->pixels[((long long)place[0] * from->stride) + place[1]];
    unsigned int cost = work->step * (mpeg4_vector_price(y - beside->y) + mpeg4_vector_price(x - beside->x));
    if (((y | x) & 1) == 0)
    {
        const Mpeg4Plane *const last = &work->last[0];
        cost += mpeg4_apart(pixels, from->stride,
                            &last->pixels[((long long)(place[0] + (y / 2)) * last->stride) + place[1] + (x / 2)],
                            last->stride);
    }
    else
    {
        unsigned char moved[MPEG4_MACRO * MPEG4_MACRO];
        const int vector[2] = {y, x};
        mpeg4_moved(&work->last[0], place[1], place[0], vector, MPEG4_MACRO, work->rounding, moved);
        cost += mpeg4_apart(pixels, from->stride, moved, MPEG4_MACRO);
    }
    const unsigned int saved = ((y | x) == 0) ? MPEG4_STAYS : 0u;
    cost = (cost > saved) ? (cost - saved) : 0u;
    if (cost < best->cost)
    {
        best->cost = cost;
        best->y = y;
        best->x = x;
    }
}

// The best vector for the macroblock `column`, `row`. The search starts from the vectors round it in the frame before
// and from the one beside it. It goes on with steps that halve, down to half a pixel
static Mpeg4Search mpeg4_searched(const Mpeg4Work *work, unsigned int column, unsigned int row)
{
    static const Mpeg4Unit s_none = {0, 0, 0u, 0u, 0u, 0u};
    // a side is at most 8191 pixels
    const int place[2] = {(int)(row * MPEG4_MACRO), (int)(column * MPEG4_MACRO)};
    const int right = place[1] + (int)MPEG4_MACRO;
    const int below = place[0] + (int)MPEG4_MACRO;
    const int width = (int)work->width;
    const int height = (int)work->height;
    Mpeg4Search best = {.low_y = -2 * place[0],
                        .low_x = -2 * place[1],
                        .high_y = (below < height) ? (2 * (height - below)) : 0,
                        .high_x = (right < width) ? (2 * (width - right)) : 0,
                        .cost = 0xffffffffu};
    best.low_y = (best.low_y < -MPEG4_REACH) ? -MPEG4_REACH : best.low_y;
    best.low_x = (best.low_x < -MPEG4_REACH) ? -MPEG4_REACH : best.low_x;
    best.high_y = (best.high_y > MPEG4_REACH) ? MPEG4_REACH : best.high_y;
    best.high_x = (best.high_x > MPEG4_REACH) ? MPEG4_REACH : best.high_x;
    const Mpeg4Search range = best;
    const unsigned int at = (row * work->across) + column;
    const Mpeg4Unit *const beside = (column != 0u) ? &work->units[at - 1u] : &s_none;
    mpeg4_tried(work, &range, beside, place, 0, 0, &best);
    mpeg4_tried(work, &range, beside, place, beside->y & ~1, beside->x & ~1, &best);
    const Mpeg4Unit *const round[4] = {&work->before[at],
                                       (column + 1u < work->across) ? &work->before[at + 1u] : &s_none,
                                       (row + 1u < work->down) ? &work->before[at + work->across] : &s_none,
                                       (row != 0u) ? &work->before[at - work->across] : &s_none};
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        mpeg4_tried(work, &range, beside, place, round[each]->y & ~1, round[each]->x & ~1, &best);
    }
    int step = 16;
    for (unsigned int turn = 0u; (step != 0) && (turn < MPEG4_ROUNDS); turn += 1u)
    {
        const int y = best.y;
        const int x = best.x;
        for (int each = 0; each < 9; each += 1)
        {
            const int down = (each / 3) - 1;
            const int across = (each % 3) - 1;
            // the first steps go along one side alone, and the last one goes to each neighbor
            if (((down != 0) || (across != 0)) && ((step == 1) || (down == 0) || (across == 0)))
            {
                mpeg4_tried(work, &range, beside, place, y + (down * step), x + (across * step), &best);
            }
        }
        step = ((best.y == y) && (best.x == x)) || (step == 1) ? (step / 2) : step;
    }
    return best;
}

// what the luma of a macroblock is apart from its mean
static unsigned int mpeg4_spread(const Mpeg4Plane *plane, unsigned int column, unsigned int row)
{
    const unsigned char *const pixels =
        &plane->pixels[((unsigned long long)row * MPEG4_MACRO * plane->stride) + (column * MPEG4_MACRO)];
    unsigned int sum = 0u;
    for (unsigned int at = 0u; at < (MPEG4_MACRO * MPEG4_MACRO); at += 1u)
    {
        sum += pixels[((unsigned long long)(at / MPEG4_MACRO) * plane->stride) + (at % MPEG4_MACRO)];
    }
    unsigned char mean[MPEG4_MACRO];
    for (unsigned int at = 0u; at < MPEG4_MACRO; at += 1u)
    {
        // a mean of bytes is a byte
        mean[at] = (unsigned char)(sum / (MPEG4_MACRO * MPEG4_MACRO));
    }
    return mpeg4_apart(pixels, plane->stride, mean, 0);
}

// The levels of the macroblock `column`, `row` at the vector `vector`, and the pixels that a reader makes. `intra` is 1
// where it takes nothing from the frame before. The answer has a bit for each block with levels
static unsigned int mpeg4_macro_made(const Mpeg4Work *work, unsigned int column, unsigned int row, const int *vector,
                                     int intra)
{
    unsigned char moved[MPEG4_PLANES][MPEG4_MACRO * MPEG4_MACRO];
    // the vector of the chroma: a fourth of a pixel goes to the half beside it
    const int half[2] = {(vector[0] >> 1) | (vector[0] & 1), (vector[1] >> 1) | (vector[1] & 1)};
    for (unsigned int plane = 0u; !intra && (plane < MPEG4_PLANES); plane += 1u)
    {
        const unsigned int side = (plane == 0u) ? MPEG4_MACRO : MPEG4_SIDE_BLOCK;
        // a side is at most 8191 pixels
        mpeg4_moved(&work->last[plane], (int)(column * side), (int)(row * side), (plane == 0u) ? vector : half, side,
                    work->rounding, moved[plane]);
    }
    unsigned int pattern = 0u;
    for (unsigned int block = 0u; block < MPEG4_BLOCKS; block += 1u)
    {
        const unsigned int plane = (block < 4u) ? 0u : (block - 3u);
        const unsigned int side = (plane == 0u) ? MPEG4_MACRO : MPEG4_SIDE_BLOCK;
        const unsigned int inside_x = (plane == 0u) ? ((block & 1u) * MPEG4_SIDE_BLOCK) : 0u;
        const unsigned int inside_y = (plane == 0u) ? ((block >> 1u) * MPEG4_SIDE_BLOCK) : 0u;
        const unsigned int stride = work->from[plane].stride;
        const unsigned long long at =
            ((unsigned long long)((row * side) + inside_y) * stride) + (column * side) + inside_x;
        const unsigned char *const from = &work->from[plane].pixels[at];
        unsigned char *const made = &work->made[plane].pixels[at];
        const unsigned char *const guess = &moved[plane][(inside_y * MPEG4_MACRO) + inside_x];
        short rest[MPEG4_VALUES];
        for (unsigned int value = 0u; value < MPEG4_VALUES; value += 1u)
        {
            const unsigned int y = value / MPEG4_SIDE_BLOCK;
            const unsigned int x = value % MPEG4_SIDE_BLOCK;
            const int less = intra ? 0 : guess[(y * MPEG4_MACRO) + x];
            // two bytes are at most 255 apart
            rest[value] = (short)(from[((unsigned long long)y * stride) + x] - less);
        }
        int values[MPEG4_VALUES];
        int back[MPEG4_VALUES];
        mpeg4_forward(rest, values);
        pattern = (pattern << 1u) |
                  mpeg4_quantized(values, work->levels[(row * work->across) + column][block], block, work->step, intra);
        mpeg4_backward(values, back);
        for (unsigned int value = 0u; value < MPEG4_VALUES; value += 1u)
        {
            const unsigned int y = value / MPEG4_SIDE_BLOCK;
            const unsigned int x = value % MPEG4_SIDE_BLOCK;
            const int whole = back[value] + (intra ? 0 : guess[(y * MPEG4_MACRO) + x]);
            // the pixel is 0 to 255 after the two tests
            made[((unsigned long long)y * stride) + x] =
                (unsigned char)((whole < 0) ? 0 : ((whole > 255) ? 255 : whole));
        }
    }
    return pattern;
}

void mpeg4_row_chosen(const Mpeg4Work *work, unsigned int row)
{
    for (unsigned int column = 0u; column < work->across; column += 1u)
    {
        const unsigned int at = (row * work->across) + column;
        Mpeg4Unit *const unit = &work->units[at];
        const unsigned int age = work->before[at].age + 1u;
        Mpeg4Search best = {.cost = 0u};
        int intra = work->inter == 0u;
        if (!intra)
        {
            best = mpeg4_searched(work, column, row);
            // the macroblocks take turns, and no frame has all of them intra
            intra = (age > (MPEG4_AGE + (at % 31u))) ||
                    (best.cost > (mpeg4_spread(&work->from[0], column, row) + MPEG4_INTRA));
        }
        const int vector[2] = {intra ? 0 : best.y, intra ? 0 : best.x};
        const unsigned int pattern = mpeg4_macro_made(work, column, row, vector, intra);
        // a vector is at most 126, a pattern has 6 bits, and an age is at most 132
        *unit = (Mpeg4Unit){.y = (short)vector[0],
                            .x = (short)vector[1],
                            .intra = intra ? 1u : 0u,
                            .pattern = (unsigned char)pattern,
                            .age = (unsigned char)(intra ? 0u : age)};
    }
}
