// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_predict.c: the predictions of a block of AV1 from the pixels above it and to its left, as section 7.11.2 of the
// specification gives them. A reader makes the same pixels, bit for bit
#include "av1_internal.h"

#include "memoria_operor/memoria_operor.h"

// The pixels round a block: the row above it, the column to its left, and the corner. Where the tile has none, the
// others stand for them, or a gray
typedef struct
{
    unsigned char above[AV1_SIDE_MOST];
    unsigned char left[AV1_SIDE_MOST];
    unsigned char corner;
    // the last pixel of the column and that of the row
    unsigned char foot;
    unsigned char right;
} Av1Round;

static void av1_round_found(const Av1Beside *beside, Av1Round *round)
{
    const unsigned char *const to = beside->to;
    const unsigned char *const row = to - beside->stride;
    const unsigned int width = 1u << beside->wide;
    const unsigned int height = 1u << beside->high;
    const unsigned int across = av1_lesser(beside->across, width);
    if (beside->above)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = round->above, .src = row, .bytes = across);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &round->above[across], .val = row[across - 1u],
                   .bytes = width - across);
    }
    else
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = round->above, .val = beside->left ? to[-1] : 127, .bytes = width);
    }
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        const long long down = (y < beside->down) ? y : (beside->down - 1u);
        round->left[y] = beside->left ? to[(down * beside->stride) - 1LL] : (beside->above ? row[0] : 129u);
        round->foot = round->left[y];
    }
    round->right = beside->above ? row[across - 1u] : (beside->left ? to[-1] : 127u);
    round->corner =
        (beside->above && beside->left) ? row[-1] : (beside->above ? row[0] : (beside->left ? to[-1] : 128u));
}

// the mean of the pixels round the block that the tile has
static unsigned char av1_mean(const Av1Round *round, const Av1Beside *beside)
{
    const unsigned int width = beside->above ? (1u << beside->wide) : 0u;
    const unsigned int height = beside->left ? (1u << beside->high) : 0u;
    const unsigned int count = width + height;
    unsigned int sum = count / 2u;
    for (unsigned int at = 0u; at < width; at += 1u)
    {
        sum += round->above[at];
    }
    for (unsigned int at = 0u; at < height; at += 1u)
    {
        sum += round->left[at];
    }
    // the mean of bytes is a byte
    return (count != 0u) ? (unsigned char)(sum / count) : 128u;
}

// the pixels above the block, or to its left, from the corner on. A slanted prediction can go as far past the block as
// the other side of it is long
#define AV1_LINE_MOST_PIXELS ((2u * AV1_SIDE_MOST) + 2u)

// The line `line` of `side` + `other` pixels after its corner. `near` has the pixels beside the block, and `value`
// stands for them where the tile has none. `ready` counts those that a reader has, `step` bytes apart from `from` on
static void av1_line_found(unsigned char *line, const Av1Round *round, const unsigned char *near, unsigned int side,
                           unsigned int other, const unsigned char *from, long long step, unsigned int ready)
{
    line[0] = round->corner;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &line[1], .src = near, .bytes = side);
    unsigned int at = side;
    for (; (at < (side + other)) && (at < ready); at += 1u)
    {
        line[1u + at] = from[(long long)at * step];
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &line[1u + at], .val = line[at], .bytes = (side + other + 1u) - at);
}

// the pixel between the two at `line`, `part` parts of 32 after the first one
EMBED_INLINE unsigned char av1_between(const unsigned char *line, int part)
{
    // the weights have the sum 32, and the shift leaves a byte
    return (unsigned char)(((line[0] * (32 - part)) + (line[1] * part) + 16) >> 5);
}

// `count` pixels between those of `line`, each `part` parts of 32 after its own
EMBED_INLINE void av1_run_between(const unsigned char *line, int part, unsigned int count, unsigned char *out)
{
    // the two weights are 0 to 32
    const unsigned short after = (unsigned short)part;
    const unsigned short before = (unsigned short)(32 - part);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the weights have the sum 32, and the shift leaves a byte
        out[at] = (unsigned char)((unsigned short)((line[at] * before) + (line[at + 1u] * after) + 16u) >> 5u);
    }
}

// The prediction along the direction `angle` in degrees, which is not 90 and not 180 (section 7.11.2.4). The edge of
// the block has no filter
static void av1_slanted(const Av1Beside *beside, const Av1Round *round, int angle, unsigned char *out)
{
    // the slope of each angle by its degrees, in parts of 64. No mode has an angle with a 0
    static const unsigned short s_slopes[90] = {
        0u,  0u,  0u,   1023u, 0u,  0u,   547u, 0u,  0u,   372u, 0u,  0u,   0u,  0u,  273u, 0u,  0u,  215u,
        0u,  0u,  178u, 0u,    0u,  151u, 0u,   0u,  132u, 0u,   0u,  116u, 0u,  0u,  102u, 0u,  0u,  0u,
        90u, 0u,  0u,   80u,   0u,  0u,   71u,  0u,  0u,   64u,  0u,  0u,   57u, 0u,  0u,   51u, 0u,  0u,
        45u, 0u,  0u,   0u,    40u, 0u,   0u,   35u, 0u,   0u,   31u, 0u,   0u,  27u, 0u,   0u,  23u, 0u,
        0u,  19u, 0u,   0u,    15u, 0u,   0u,   0u,  0u,   11u,  0u,  0u,   7u,  0u,  0u,   3u,  0u,  0u};
    const unsigned int width = 1u << beside->wide;
    const unsigned int height = 1u << beside->high;
    unsigned char above[AV1_LINE_MOST_PIXELS];
    unsigned char left[AV1_LINE_MOST_PIXELS];
    const unsigned int across = beside->above ? av1_lesser(beside->across, beside->right ? (2u * width) : width) : 0u;
    const unsigned int down = beside->left ? av1_lesser(beside->down, beside->foot ? (2u * height) : height) : 0u;
    av1_line_found(above, round, round->above, width, height, beside->to - beside->stride, 1LL, across);
    av1_line_found(left, round, round->left, height, width, beside->to - 1, beside->stride, down);
    // an angle is 36 to 212
    const int rise = (angle < 180) ? s_slopes[(angle < 90) ? angle : (180 - angle)] : 0;
    const int fall = (angle > 90) ? s_slopes[(angle < 180) ? (angle - 90) : (270 - angle)] : 0;
    // the place along a line moves by one pixel for each pixel of a row, and thus a row has one part
    if (angle > 180)
    {
        // each column goes down along the pixels to the left
        unsigned char columns[AV1_SIDE_MOST][AV1_SIDE_MOST];
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            const int place = ((int)x + 1) * fall;
            av1_run_between(&left[1 + (place >> 6)], (place >> 1) & 31, height, columns[x]);
        }
        for (unsigned int at = 0u; at < (width * height); at += 1u)
        {
            out[((at / width) * AV1_SIDE_MOST) + (at % width)] = columns[at % width][at / width];
        }
        return;
    }
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        unsigned char *const line = &out[y * AV1_SIDE_MOST];
        const int place = ((int)y + 1) * rise;
        if (angle < 90)
        {
            // the last pixel stands for those past the end of the line
            const unsigned int last = width + height - 1u;
            // the place is not below 0
            const unsigned int from = av1_lesser((unsigned int)place >> 6u, last);
            const unsigned int count = av1_lesser(last - from, width);
            av1_run_between(&above[1u + from], (place >> 1) & 31, count, line);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &line[count], .val = above[1u + last], .bytes = width - count);
            continue;
        }
        // the first pixels of the row come from the left, up to the one whose place is at the corner
        const int from = -place >> 6;
        // the count is not below 0, as the place is above 0
        const unsigned int lefts = av1_lesser((unsigned int)(-1 - from), width);
        for (unsigned int x = 0u; x < lefts; x += 1u)
        {
            const int lower = ((int)y * 64) - (((int)x + 1) * fall);
            line[x] = av1_between(&left[1 + (lower >> 6)], (lower >> 1) & 31);
        }
        if (lefts < width)
        {
            // the first place here is not before the corner
            av1_run_between(&above[1 + from + (int)lefts], (-place >> 1) & 31, width - lefts, &line[lefts]);
        }
    }
}

EMBED_INLINE int av1_apart(int one, int other)
{
    return (one > other) ? (one - other) : (other - one);
}

// of the three pixels, the nearest one to the first two less the corner
EMBED_INLINE unsigned char av1_nearest(int above, int left, int corner)
{
    const int base = above + left - corner;
    const int to_left = av1_apart(base, left);
    const int to_above = av1_apart(base, above);
    const int to_corner = av1_apart(base, corner);
    const int side = (to_left <= to_above) && (to_left <= to_corner);
    // each one is a byte
    return (unsigned char)(side ? left : ((to_above <= to_corner) ? above : corner));
}

void av1_predicted(const Av1Beside *beside, unsigned int turned, unsigned char *out)
{
    // the degrees of each mode with a direction
    static const unsigned char s_angles[AV1_SMOOTH] = {0u, 90u, 180u, 45u, 135u, 113u, 157u, 203u, 67u};
    const unsigned int mode = AV1_MODE(turned);
    // where the weights of each side start
    static const unsigned char s_starts[AV1_SIZES] = {0u, 4u, 12u, 28u, 60u};
    const unsigned int width = 1u << beside->wide;
    const unsigned int height = 1u << beside->high;
    Av1Round round;
    av1_round_found(beside, &round);
    const int angle = AV1_HAS_DIRECTION(mode) ? (s_angles[mode] + (3 * av1_turn(turned))) : 0;
    if ((angle != 0) && (angle != 90) && (angle != 180))
    {
        av1_slanted(beside, &round, angle, out);
        return;
    }
    const unsigned char *const weights = &av1_smooth[s_starts[beside->wide - AV1_LEAST]];
    const unsigned char *const weights_down = &av1_smooth[s_starts[beside->high - AV1_LEAST]];
    const unsigned int foot = round.foot;
    const unsigned int right = round.right;
    const unsigned char mean = (mode == AV1_DC) ? av1_mean(&round, beside) : 0u;
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        unsigned char *const line = &out[y * AV1_SIDE_MOST];
        if ((mode == AV1_DC) || (mode == AV1_ACROSS))
        {
            const unsigned char value = (mode == AV1_DC) ? mean : round.left[y];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = line, .val = value, .bytes = width);
            continue;
        }
        if (mode == AV1_UP)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line, .src = round.above, .bytes = width);
            continue;
        }
        for (unsigned int x = 0u; (mode == AV1_PAETH) && (x < width); x += 1u)
        {
            line[x] = av1_nearest(round.above[x], round.left[y], round.corner);
        }
        const unsigned int down = weights_down[y];
        for (unsigned int x = 0u; (mode != AV1_PAETH) && (x < width); x += 1u)
        {
            const unsigned int across = weights[x];
            const unsigned int upright = (down * round.above[x]) + ((256u - down) * foot);
            const unsigned int level = (across * round.left[y]) + ((256u - across) * right);
            // the weights of a pixel have the sum 256 or 512, and the shift leaves a byte
            line[x] = (unsigned char)((mode == AV1_SMOOTH)      ? ((upright + level + 256u) >> 9u)
                                      : (mode == AV1_SMOOTH_UP) ? ((upright + 128u) >> 8u)
                                                                : ((level + 128u) >> 8u));
        }
    }
}

void av1_luma_added(const unsigned char *luma, unsigned int stride, unsigned int wide, unsigned int high, int alpha,
                    unsigned char *out)
{
    const unsigned int width = 1u << wide;
    const unsigned int height = 1u << high;
    // the mean of four pixels with 3 bits after the point
    short means[AV1_CODED][AV1_CODED];
    int sum = 0;
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        const unsigned char *const row = &luma[2ULL * y * stride];
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            const int four = row[2u * x] + row[(2u * x) + 1u] + row[stride + (2u * x)] + row[stride + (2u * x) + 1u];
            // twice the sum of four bytes is below 2048
            means[y][x] = (short)(2 * four);
            sum += 2 * four;
        }
    }
    const int mean = (sum + (1 << (wide + high - 1u))) >> (wide + high);
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        unsigned char *const line = &out[y * AV1_SIDE_MOST];
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            const int apart = alpha * (means[y][x] - mean);
            const int more = (apart < 0) ? -((-apart + 32) >> 6) : ((apart + 32) >> 6);
            const int value = (int)line[x] + more;
            // the value is 0 to 255 after the two tests
            line[x] = (unsigned char)((value < 0) ? 0 : ((value > 255) ? 255 : value));
        }
    }
}
