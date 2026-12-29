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

void av1_predicted(const Av1Beside *beside, unsigned int mode, unsigned char *out)
{
    // where the weights of each side start
    static const unsigned char s_starts[AV1_SIZES] = {0u, 4u, 12u, 28u, 60u};
    const unsigned int width = 1u << beside->wide;
    const unsigned int height = 1u << beside->high;
    Av1Round round;
    av1_round_found(beside, &round);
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
