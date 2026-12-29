// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8_filter.c: the filter of the edges of a frame of VP8, as section 15 of RFC 6386 gives it. It goes by macroblocks,
// row by row. Each one filters the edge to its left and then the upright edges inside it. The edge over it and the
// level edges inside it come after those.
//
// An edge has eight pixels across it for each place along it. A filter changes the pixels where the steps between them
// are small, as those come from the quantizer. A large step is a part of the picture and stays. The sums and the picks
// have no branch for a pixel
#include "vp8_internal.h"

// the pixels along an edge of a macroblock of luma, and the pixels between two edges inside it
#define VP8_ALONG 16u
#define VP8_INSIDE 4u

// The limits of an edge. `outer` is that of the step over the edge, and `inner` that of the steps beside it. A step
// next to the edge above `sharp` keeps the pixels one place away as they are
typedef struct
{
    int outer;
    int inner;
    int sharp;
} Vp8Limits;

// the size of `value`
EMBED_INLINE int vp8_size(int value)
{
    return (value < 0) ? -value : value;
}

// the larger of the sizes of `one` and `other`
EMBED_INLINE int vp8_larger(int one, int other)
{
    return (vp8_size(one) > vp8_size(other)) ? vp8_size(one) : vp8_size(other);
}

// `value` between -128 and 127
EMBED_INLINE int vp8_small(int value)
{
    return (value < -128) ? -128 : ((value > 127) ? 127 : value);
}

// the pixel of the value `value`, which is 128 less than the pixel
EMBED_INLINE unsigned char vp8_pixel(int value)
{
    // the value is 0 to 255 after the sum
    return (unsigned char)(vp8_small(value) + 128);
}

// The four pixels round an edge at `at`, `step` apart, as values from -128 to 127: the two before it, and the two after
typedef struct
{
    int before_one;
    int before;
    int after;
    int after_one;
} Vp8Round;

EMBED_INLINE Vp8Round vp8_round(const unsigned char *at, long long step)
{
    // each pixel is a byte
    return (Vp8Round){(int)at[-2 * step] - 128, (int)at[-step] - 128, (int)at[0] - 128, (int)at[step] - 128};
}

// whether the step over the edge is inside `limit`
EMBED_INLINE int vp8_level(const Vp8Round *round, int limit)
{
    return ((vp8_size(round->before - round->after) * 2) + (vp8_size(round->before_one - round->after_one) / 2)) <=
           limit;
}

// The two pixels at the edge brought together, where `on` is 1. The pixels one place away give their step where `wide`
// is 1. The answer is what the pixel after the edge lost
EMBED_INLINE int vp8_joined(unsigned char *at, long long step, const Vp8Round *round, int wide, int on)
{
    const int far = wide ? vp8_small(round->before_one - round->after_one) : 0;
    const int apart = on ? vp8_small(far + (3 * (round->after - round->before))) : 0;
    // the shifts go down, as the format has them
    const int more = vp8_small(apart + 3) >> 3;
    const int less = vp8_small(apart + 4) >> 3;
    at[-step] = vp8_pixel(round->before + more);
    at[0] = vp8_pixel(round->after - less);
    return less;
}

// The simple filter of the `count` places of an edge at `at`. `step` goes over the edge, and `next` along it
static void vp8_simple_edge(unsigned char *at, long long step, long long next, unsigned int count, int limit)
{
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        const Vp8Round round = vp8_round(at, step);
        (void)vp8_joined(at, step, &round, 1, vp8_level(&round, limit));
        at += next;
    }
}

// Whether the filter takes the place at `at`: the step over the edge is inside `outer`, and each of the three steps on
// both sides is inside `inner`
EMBED_INLINE int vp8_taken(const unsigned char *at, long long step, const Vp8Round *round, const Vp8Limits *limits)
{
    // each pixel is a byte
    const int before_three = (int)at[-4 * step] - 128;
    const int before_two = (int)at[-3 * step] - 128;
    const int after_two = (int)at[2 * step] - 128;
    const int after_three = (int)at[3 * step] - 128;
    const int before = vp8_larger(vp8_larger(before_three - before_two, before_two - round->before_one),
                                  round->before_one - round->before);
    const int after =
        vp8_larger(vp8_larger(after_three - after_two, after_two - round->after_one), round->after_one - round->after);
    // each comparison gives 0 or 1
    return vp8_level(round, limits->outer) & (int)(vp8_larger(before, after) <= limits->inner);
}

// whether a step next to the edge is above the limit of a sharp one
EMBED_INLINE int vp8_sharp(const Vp8Round *round, const Vp8Limits *limits)
{
    return vp8_larger(round->before_one - round->before, round->after_one - round->after) > limits->sharp;
}

// the filter of an edge inside a macroblock, which changes two pixels on each side at most
static void vp8_inner_edge(unsigned char *at, long long step, long long next, unsigned int count,
                           const Vp8Limits *limits)
{
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        const Vp8Round round = vp8_round(at, step);
        const int taken = vp8_taken(at, step, &round, limits);
        const int sharp = vp8_sharp(&round, limits);
        const int lost = (vp8_joined(at, step, &round, sharp, taken) + 1) >> 1;
        const int half = (taken && !sharp) ? lost : 0;
        at[step] = vp8_pixel(round.after_one - half);
        at[-2 * step] = vp8_pixel(round.before_one + half);
        at += next;
    }
}

// the filter of an edge between two macroblocks, which changes three pixels on each side at most
static void vp8_outer_edge(unsigned char *at, long long step, long long next, unsigned int count,
                           const Vp8Limits *limits)
{
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        const Vp8Round round = vp8_round(at, step);
        const int taken = vp8_taken(at, step, &round, limits);
        const int sharp = vp8_sharp(&round, limits);
        if (taken && !sharp)
        {
            // each pixel is a byte
            const int before_two = (int)at[-3 * step] - 128;
            const int after_two = (int)at[2 * step] - 128;
            const int apart =
                vp8_small(vp8_small(round.before_one - round.after_one) + (3 * (round.after - round.before)));
            // about three, two and one sevenths of the step
            const int three = vp8_small(((27 * apart) + 63) >> 7);
            const int two = vp8_small(((18 * apart) + 63) >> 7);
            const int one = vp8_small(((9 * apart) + 63) >> 7);
            at[0] = vp8_pixel(round.after - three);
            at[-step] = vp8_pixel(round.before + three);
            at[step] = vp8_pixel(round.after_one - two);
            at[-2 * step] = vp8_pixel(round.before_one + two);
            at[2 * step] = vp8_pixel(after_two - one);
            at[-3 * step] = vp8_pixel(before_two + one);
        }
        else
        {
            (void)vp8_joined(at, step, &round, 1, taken);
        }
        at += next;
    }
}

// The limits of a macroblock of the strength `strength`. The first are those of an edge between two macroblocks, and
// the second those of an edge inside one
static void vp8_limits_made(Vp8Limits *limits, int strength, unsigned int sharpness, unsigned int inter)
{
    int inner = strength;
    if (sharpness != 0u)
    {
        inner >>= (sharpness > 4u) ? 2 : 1;
        // the sharpness is 1 to 7
        const int most = 9 - (int)sharpness;
        inner = (inner > most) ? most : inner;
    }
    inner = (inner < 1) ? 1 : inner;
    // a frame that takes pixels from the one before has one more limit
    const int middle = ((inter != 0u) && (strength >= 20)) ? 1 : 0;
    const int sharp = ((strength >= 40) ? 2 : ((strength >= 15) ? 1 : 0)) + middle;
    limits[0] = (Vp8Limits){((strength + 2) * 2) + inner, inner, sharp};
    limits[1] = (Vp8Limits){(strength * 2) + inner, inner, sharp};
}

// The edges of one macroblock in one direction of the plane at `at`, `side` pixels along. The edge before it is there
// where `outer` is 1, and those inside it where `within` is 1
static void vp8_edges_filtered(unsigned char *at, long long step, long long next, unsigned int side, int outer,
                               int within, const Vp8Limits *limits)
{
    if (outer)
    {
        vp8_outer_edge(at, step, next, side, &limits[0]);
    }
    for (unsigned int inside = VP8_INSIDE; within && (inside < side); inside += VP8_INSIDE)
    {
        vp8_inner_edge(at + ((long long)inside * step), step, next, side, &limits[1]);
    }
}

// the same through the simple filter, which goes over luma alone
static void vp8_edges_simple(unsigned char *at, long long step, long long next, int outer, int within,
                             const Vp8Limits *limits)
{
    if (outer)
    {
        vp8_simple_edge(at, step, next, VP8_ALONG, limits[0].outer);
    }
    for (unsigned int inside = VP8_INSIDE; within && (inside < VP8_ALONG); inside += VP8_INSIDE)
    {
        vp8_simple_edge(at + ((long long)inside * step), step, next, VP8_ALONG, limits[1].outer);
    }
}

void vp8_filtered(const Vp8Plane *planes, const Vp8Edge *edges, unsigned int across, unsigned int down,
                  unsigned int simple, unsigned int sharpness, unsigned int inter)
{
    for (unsigned int y = 0u; y < down; y += 1u)
    {
        for (unsigned int x = 0u; x < across; x += 1u)
        {
            const Vp8Edge edge = edges[((unsigned long long)y * across) + x];
            if (edge.strength == 0u)
            {
                continue;
            }
            Vp8Limits limits[2];
            vp8_limits_made(limits, edge.strength, sharpness, inter);
            const int within = edge.inner != 0u;
            const unsigned int count = (simple != 0u) ? 1u : 3u;
            for (unsigned int plane = 0u; plane < count; plane += 1u)
            {
                const unsigned int side = (plane == 0u) ? VP8_ALONG : (VP8_ALONG / 2u);
                // a stride is below 2^15
                const long long stride = (long long)planes[plane].stride;
                unsigned char *const at = planes[plane].pixels + ((long long)y * side * stride) + ((long long)x * side);
                if (simple != 0u)
                {
                    vp8_edges_simple(at, 1LL, stride, x != 0u, within, limits);
                    vp8_edges_simple(at, stride, 1LL, y != 0u, within, limits);
                    continue;
                }
                vp8_edges_filtered(at, 1LL, stride, side, x != 0u, within, limits);
                vp8_edges_filtered(at, stride, 1LL, side, y != 0u, within, limits);
            }
        }
    }
}
