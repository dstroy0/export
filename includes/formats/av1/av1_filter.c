// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_filter.c: the filter of the edges between the blocks of AV1, as section 7.14 of the specification gives it.
//
// Each plane has its upright edges first and its level ones after them. The strength of an edge says how big a step
// across it can be before the filter takes it for art. Where both sides are flat, a wide filter takes the step away.
// The next frame starts from the filtered pixels, and thus a reader needs the same ones, bit for bit
#include "av1_internal.h"

// the pixels that a filter can take on one side of an edge
#define AV1_EDGE_MOST 7

// an edge in work: the distance from a pixel to the next one across it, and its limits
typedef struct
{
    long long step;
    int limit;
    int across;
    int high;
    // the pixels that the filter can look at on each side: 4 for the narrow one, then 6, 8 or 16
    unsigned int length;
} Av1Cut;

EMBED_INLINE int av1_off(int one, int other)
{
    return (one > other) ? (one - other) : (other - one);
}

// `value` inside the 8 bits with a sign that the narrow filter has
EMBED_INLINE int av1_signed(int value)
{
    return (value > 127) ? 127 : ((value < -128) ? -128 : value);
}

// 1 where the pixels from the place `from` to the place `to` on both sides are within 1 of the first ones
static int av1_flat(const unsigned char *pixel, long long step, int from, int to)
{
    int most = 0;
    for (int at = from; at <= to; at += 1)
    {
        const int right = av1_off(pixel[at * step], pixel[0]);
        const int left = av1_off(pixel[-(at + 1) * step], pixel[-step]);
        most = (right > most) ? right : most;
        most = (left > most) ? left : most;
    }
    return most <= 1;
}

// the narrow filter, which changes one pixel on each side, or two where the sides are calm
static void av1_narrow(unsigned char *pixel, const Av1Cut *cut)
{
    const long long step = cut->step;
    const int right = pixel[0] - 128;
    const int right_next = pixel[step] - 128;
    const int left = pixel[-step] - 128;
    const int left_next = pixel[-2 * step] - 128;
    const int busy = (av1_off(left_next, left) > cut->high) || (av1_off(right_next, right) > cut->high);
    const int base = av1_signed((busy ? av1_signed(left_next - right_next) : 0) + (3 * (right - left)));
    const int first = av1_signed(base + 4) >> 3;
    const int second = av1_signed(base + 3) >> 3;
    // each value is -128 to 127, and 128 more makes a byte
    pixel[0] = (unsigned char)(av1_signed(right - first) + 128);
    pixel[-step] = (unsigned char)(av1_signed(left + second) + 128);
    if (!busy)
    {
        const int half = (first + 1) >> 1;
        // the same holds here
        pixel[step] = (unsigned char)(av1_signed(right_next - half) + 128);
        pixel[-2 * step] = (unsigned char)(av1_signed(left_next + half) + 128);
    }
}

// The wide filter over `reach` pixels on each side: the mean of the pixels round each one. `twice` is 1 where the
// nearest three count twice, and else the pixel alone does
static void av1_wide(unsigned char *pixel, long long step, int reach, int twice, unsigned int shift)
{
    int taken[2 * AV1_EDGE_MOST];
    for (int at = -(reach + 1); at <= reach; at += 1)
    {
        taken[at + reach + 1] = pixel[at * step];
    }
    for (int at = -reach; at < reach; at += 1)
    {
        int sum = 0;
        for (int near = -reach; near <= reach; near += 1)
        {
            const int place = at + near;
            const int kept = (place < -(reach + 1)) ? -(reach + 1) : ((place > reach) ? reach : place);
            sum += taken[kept + reach + 1] * (((near >= -twice) && (near <= twice)) ? 2 : 1);
        }
        // the mean of bytes is a byte
        pixel[at * step] = (unsigned char)((sum + (1 << (shift - 1u))) >> shift);
    }
}

// one pixel of an edge
static void av1_edge_pixel(unsigned char *pixel, const Av1Cut *cut)
{
    const long long step = cut->step;
    const int limit = cut->limit;
    const int middle = (av1_off(pixel[-step], pixel[0]) * 2) + (av1_off(pixel[-2 * step], pixel[step]) / 2);
    int steep = (middle > cut->across) || (av1_off(pixel[-2 * step], pixel[-step]) > limit) ||
                (av1_off(pixel[step], pixel[0]) > limit);
    if (cut->length >= 6u)
    {
        steep = steep || (av1_off(pixel[-3 * step], pixel[-2 * step]) > limit) ||
                (av1_off(pixel[2 * step], pixel[step]) > limit);
    }
    if (cut->length >= 8u)
    {
        steep = steep || (av1_off(pixel[-4 * step], pixel[-3 * step]) > limit) ||
                (av1_off(pixel[3 * step], pixel[2 * step]) > limit);
    }
    if (steep)
    {
        return;
    }
    if ((cut->length == 4u) || !av1_flat(pixel, step, 1, (cut->length >= 8u) ? 3 : 2))
    {
        av1_narrow(pixel, cut);
    }
    else if ((cut->length == 16u) && av1_flat(pixel, step, 4, 6))
    {
        av1_wide(pixel, step, 6, 1, 4u);
    }
    else if (cut->length == 6u)
    {
        av1_wide(pixel, step, 2, 1, 3u);
    }
    else
    {
        av1_wide(pixel, step, 3, 0, 3u);
    }
}

// The edge of the unit at `pixel`, whose pixels stand `along` apart. `side` is the least power of 2 of the two sizes
static void av1_edge_filtered(unsigned char *pixel, long long step, long long along, unsigned int plane,
                              unsigned int side, int strength)
{
    const unsigned int luma = (side == 2u) ? 4u : ((side == 3u) ? 8u : 16u);
    const Av1Cut cut = {.step = step,
                        .limit = (strength > 1) ? strength : 1,
                        .across = (2 * (strength + 2)) + ((strength > 1) ? strength : 1),
                        .high = strength >> 4,
                        .length = (plane == 0u) ? luma : ((side == 2u) ? 4u : 6u)};
    const long long count = (plane == 0u) ? 8 : 4;
    for (long long at = 0; at < count; at += 1)
    {
        av1_edge_pixel(&pixel[at * along], &cut);
    }
}

void av1_filtered(const Av1Filter *args)
{
    const unsigned int unit = (args->plane == 0u) ? 8u : 4u;
    const long long stride = args->out.stride;
    for (unsigned int level = 0u; level < 2u; level += 1u)
    {
        // a strength is at most 63
        const int strength = (int)args->strengths[level];
        const unsigned int end = args->bottom * args->across;
        for (unsigned int at = args->top * args->across; (strength != 0) && (at < end); at += 1u)
        {
            const unsigned int row = at / args->across;
            const unsigned int column = at % args->across;
            const Av1Edge *const here = &args->edges[at];
            const unsigned int place = (level != 0u) ? row : column;
            const unsigned int first = (level != 0u) ? args->top : 0u;
            const unsigned int own = (level != 0u) ? here->high : here->wide;
            // a block starts at a multiple of its own side
            if ((place == first) || ((place & ((1u << (own - 3u)) - 1u)) != 0u))
            {
                continue;
            }
            const Av1Edge *const before = (level != 0u) ? (here - args->across) : (here - 1);
            if ((here->stays != 0u) && (before->stays != 0u))
            {
                continue;
            }
            const unsigned int side =
                av1_lesser(own, (level != 0u) ? before->high : before->wide) - ((args->plane != 0u) ? 1u : 0u);
            unsigned char *const pixel = &args->out.pixels[((row - args->top) * unit * stride) + (column * unit)];
            av1_edge_filtered(pixel, (level != 0u) ? stride : 1, (level != 0u) ? 1 : stride, args->plane, side,
                              strength);
        }
    }
}
