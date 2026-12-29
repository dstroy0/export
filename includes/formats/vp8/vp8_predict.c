// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8_predict.c: the predictions of a key frame of VP8 and the transforms of its differences, as sections 12 and 14 of
// RFC 6386 give them. A decoder does the predictions and the inverse transforms with the same rounding, bit for bit
#include "vp8_internal.h"

#include "memoria_operor/memoria_operor.h"

// the rows of a prediction are this far apart, and a block has this many pixels on a side
#define VP8_GUESS 16u
#define VP8_BLOCK 4u

// `value` between 0 and 255
EMBED_INLINE unsigned char vp8_byte(int value)
{
    // the value is 0 to 255 after the two tests
    return (unsigned char)((value < 0) ? 0 : ((value > 255) ? 255 : value));
}

// the mean of the `count` pixels at `pixel`, each `step` after the one before, added to `sum`
EMBED_INLINE unsigned int vp8_summed(const unsigned char *pixel, unsigned int step, unsigned int count)
{
    unsigned int sum = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        sum += pixel[at * step];
    }
    return sum;
}

// the prediction from the differences of the pixels above from the corner, each row from its pixel to the left
EMBED_INLINE void vp8_motion(unsigned char *out, const unsigned char *pixel, unsigned int stride, unsigned int side)
{
    const unsigned char *const above = pixel - stride;
    for (unsigned int y = 0u; y < side; y += 1u)
    {
        // three bytes, whose sums are far inside an int
        const int from = (int)pixel[((unsigned long long)y * stride) - 1ULL] - (int)above[-1];
        for (unsigned int x = 0u; x < side; x += 1u)
        {
            out[(y * VP8_GUESS) + x] = vp8_byte(from + (int)above[x]);
        }
    }
}

void vp8_part_predicted(unsigned char *out, const unsigned char *pixel, unsigned int stride, unsigned int side,
                        unsigned int mode, int above, int left)
{
    const unsigned char *const row = pixel - stride;
    if (mode == VP8_MODE_MOTION)
    {
        vp8_motion(out, pixel, stride, side);
        return;
    }
    unsigned int mean = 128u;
    if (above || left)
    {
        const unsigned int count = (above ? side : 0u) + (left ? side : 0u);
        const unsigned int sum =
            (above ? vp8_summed(row, 1u, side) : 0u) + (left ? vp8_summed(pixel - 1, stride, side) : 0u);
        mean = (sum + (count / 2u)) / count;
    }
    for (unsigned int y = 0u; y < side; y += 1u)
    {
        unsigned char *const to = &out[y * VP8_GUESS];
        if (mode == VP8_MODE_ABOVE)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = row, .bytes = side);
            continue;
        }
        const unsigned int value = (mode == VP8_MODE_LEFT) ? pixel[((unsigned long long)y * stride) - 1ULL] : mean;
        // the value is a byte
        EMBED_CALL(memor.set, MemoriaCfg, .dst = to, .val = (embed_u8)value, .bytes = side);
    }
}

// the mean of two pixels, and that of three with the middle one twice, each rounded
EMBED_INLINE unsigned char vp8_two(const unsigned char *edge, unsigned int at)
{
    // a mean of bytes is a byte
    return (unsigned char)((edge[at] + edge[at + 1u] + 1u) >> 1u);
}
EMBED_INLINE unsigned char vp8_three(const unsigned char *edge, unsigned int at)
{
    // a mean of bytes is a byte
    return (unsigned char)((edge[at - 1u] + (2u * edge[at]) + edge[at + 1u] + 2u) >> 2u);
}

// The places of the 16 pixels of each slanted mode in the row of values that the mode makes. The row of a mode goes
// along its slant, and pixels on one line have one place
static const unsigned char s_slants[6][16] = {{0u, 1u, 2u, 3u, 1u, 2u, 3u, 4u, 2u, 3u, 4u, 5u, 3u, 4u, 5u, 6u},
                                              {3u, 4u, 5u, 6u, 2u, 3u, 4u, 5u, 1u, 2u, 3u, 4u, 0u, 1u, 2u, 3u},
                                              {6u, 7u, 8u, 9u, 2u, 3u, 4u, 5u, 1u, 6u, 7u, 8u, 0u, 2u, 3u, 4u},
                                              {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 1u, 2u, 3u, 8u, 5u, 6u, 7u, 9u},
                                              {6u, 7u, 8u, 9u, 4u, 5u, 6u, 7u, 2u, 3u, 4u, 5u, 0u, 1u, 2u, 3u},
                                              {0u, 1u, 2u, 3u, 2u, 3u, 4u, 5u, 4u, 5u, 6u, 6u, 6u, 6u, 6u, 6u}};

// The values of the slanted mode `mode` into `values`. `edge` has the pixels round the block in turn. They are the four
// to the left from the foot up, the corner, the four above, and the four after those
static void vp8_slant_filled(unsigned char *values, const unsigned char *edge, unsigned int mode)
{
    // the first pixel above the block
    const unsigned int above = 5u;
    switch (mode)
    {
    case VP8_BLOCK_LEFT_DOWN:
        for (unsigned int at = 0u; at < 7u; at += 1u)
        {
            values[at] = vp8_three(edge, above + 1u + at);
        }
        break;
    case VP8_BLOCK_RIGHT_DOWN:
        for (unsigned int at = 0u; at < 7u; at += 1u)
        {
            values[at] = vp8_three(edge, 1u + at);
        }
        break;
    case VP8_BLOCK_VERTICAL_RIGHT:
        for (unsigned int at = 0u; at < 6u; at += 1u)
        {
            values[at] = vp8_three(edge, 2u + at);
        }
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            values[6u + at] = vp8_two(edge, 4u + at);
        }
        break;
    case VP8_BLOCK_VERTICAL_LEFT:
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            values[at] = vp8_two(edge, above + at);
            values[4u + at] = vp8_three(edge, above + 1u + at);
        }
        values[8] = vp8_three(edge, above + 5u);
        values[9] = vp8_three(edge, above + 6u);
        break;
    case VP8_BLOCK_HORIZONTAL_DOWN:
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            values[2u * at] = vp8_two(edge, at);
            values[(2u * at) + 1u] = vp8_three(edge, 1u + at);
        }
        values[8] = vp8_three(edge, 5u);
        values[9] = vp8_three(edge, 6u);
        break;
    default: {
        // the pixels to the left from the top down, and the last one twice more
        const unsigned char down[6] = {edge[3], edge[2], edge[1], edge[0], edge[0], edge[0]};
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            values[2u * at] = vp8_two(down, at);
            values[(2u * at) + 1u] = vp8_three(down, 1u + at);
        }
        values[6] = down[3];
        break;
    }
    }
}

void vp8_block_predicted(unsigned char *out, const unsigned char *pixel, unsigned int stride,
                         const unsigned char *beyond, unsigned int mode)
{
    if (mode == VP8_BLOCK_MOTION)
    {
        vp8_motion(out, pixel, stride, VP8_BLOCK);
        return;
    }
    // One pixel more at each end, as the smooth values read past the last pixel
    unsigned char edge[14];
    for (unsigned int at = 0u; at < VP8_BLOCK; at += 1u)
    {
        edge[at] = pixel[((unsigned long long)(VP8_BLOCK - 1u - at) * stride) - 1ULL];
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &edge[4], .src = pixel - stride - 1, .bytes = 5u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &edge[9], .src = beyond, .bytes = 4u);
    edge[13] = edge[12];
    if (mode >= VP8_BLOCK_LEFT_DOWN)
    {
        unsigned char values[10] = {0u};
        vp8_slant_filled(values, edge, mode);
        for (unsigned int at = 0u; at < 16u; at += 1u)
        {
            out[((at / 4u) * VP8_GUESS) + (at % 4u)] = values[s_slants[mode - VP8_BLOCK_LEFT_DOWN][at]];
        }
        return;
    }
    const unsigned int mean = (vp8_summed(edge, 1u, VP8_BLOCK) + vp8_summed(&edge[5], 1u, VP8_BLOCK) + VP8_BLOCK) >> 3u;
    // the pixels to the left with the corner before them and the last one twice
    const unsigned char down[6] = {edge[4], edge[3], edge[2], edge[1], edge[0], edge[0]};
    for (unsigned int y = 0u; y < VP8_BLOCK; y += 1u)
    {
        for (unsigned int x = 0u; x < VP8_BLOCK; x += 1u)
        {
            // each value is a byte
            out[(y * VP8_GUESS) + x] = (mode == VP8_BLOCK_ABOVE)  ? vp8_three(edge, 5u + x)
                                       : (mode == VP8_BLOCK_LEFT) ? vp8_three(down, 1u + y)
                                                                  : (unsigned char)mean;
        }
    }
}

void vp8_forward(const unsigned char *from, unsigned int from_stride, const unsigned char *guess, short *out)
{
    int rows[16];
    for (unsigned int y = 0u; y < VP8_BLOCK; y += 1u)
    {
        int apart[4];
        for (unsigned int x = 0u; x < VP8_BLOCK; x += 1u)
        {
            // both are bytes
            apart[x] = (int)from[((unsigned long long)y * from_stride) + x] - (int)guess[(y * VP8_GUESS) + x];
        }
        const int outer = (apart[0] + apart[3]) * 8;
        const int inner = (apart[1] + apart[2]) * 8;
        const int narrow = (apart[1] - apart[2]) * 8;
        const int wide = (apart[0] - apart[3]) * 8;
        rows[4u * y] = outer + inner;
        rows[(4u * y) + 2u] = outer - inner;
        // the two products are the cosine of the inverse in 4096ths
        rows[(4u * y) + 1u] = ((narrow * 2217) + (wide * 5352) + 2048) >> 12;
        rows[(4u * y) + 3u] = ((wide * 2217) - (narrow * 5352) + 2048) >> 12;
    }
    for (unsigned int x = 0u; x < VP8_BLOCK; x += 1u)
    {
        const int outer = rows[x] + rows[12u + x];
        const int inner = rows[4u + x] + rows[8u + x];
        const int narrow = rows[4u + x] - rows[8u + x];
        const int wide = rows[x] - rows[12u + x];
        // a coefficient of differences of bytes is far inside a short
        out[x] = (short)((outer + inner + 7) >> 4);
        out[8u + x] = (short)((outer - inner + 7) >> 4);
        out[4u + x] = (short)(((narrow * 2217) + (wide * 5352) + 32768) >> 16);
        out[12u + x] = (short)(((wide * 2217) - (narrow * 5352) + 32768) >> 16);
    }
}

// `value` times the square root of 2 and the cosine of an eighth of pi, and times the sine of it
EMBED_INLINE int vp8_cosine(int value)
{
    // a damaged frame gives values past 2^16, whose product needs 64 bits. The shift brings it back into an int
    return value + (int)(((long long)value * 20091LL) >> 16u);
}
EMBED_INLINE int vp8_sine(int value)
{
    // the same as for the cosine
    return (int)(((long long)value * 35468LL) >> 16u);
}

void vp8_backward(const short *in, const unsigned char *guess, unsigned char *to, unsigned int to_stride)
{
    int columns[16];
    for (unsigned int x = 0u; x < VP8_BLOCK; x += 1u)
    {
        const int sum = in[x] + in[8u + x];
        const int apart = in[x] - in[8u + x];
        const int inner = vp8_sine(in[4u + x]) - vp8_cosine(in[12u + x]);
        const int outer = vp8_cosine(in[4u + x]) + vp8_sine(in[12u + x]);
        columns[x] = sum + outer;
        columns[12u + x] = sum - outer;
        columns[4u + x] = apart + inner;
        columns[8u + x] = apart - inner;
    }
    for (unsigned int y = 0u; y < VP8_BLOCK; y += 1u)
    {
        const int *const row = &columns[4u * y];
        const int sum = row[0] + row[2] + 4;
        const int apart = row[0] - row[2] + 4;
        const int inner = vp8_sine(row[1]) - vp8_cosine(row[3]);
        const int outer = vp8_cosine(row[1]) + vp8_sine(row[3]);
        const unsigned char *const from = &guess[y * VP8_GUESS];
        unsigned char *const line = &to[(unsigned long long)y * to_stride];
        line[0] = vp8_byte(from[0] + ((sum + outer) >> 3));
        line[1] = vp8_byte(from[1] + ((apart + inner) >> 3));
        line[2] = vp8_byte(from[2] + ((apart - inner) >> 3));
        line[3] = vp8_byte(from[3] + ((sum - outer) >> 3));
    }
}

// The transform of four values in each of four lines. It is its own inverse, four times as large. `step` is between two
// values of a line, and `next` between two lines
EMBED_INLINE void vp8_walsh(int *values, unsigned int step, unsigned int next)
{
    for (unsigned int line = 0u; line < 4u; line += 1u)
    {
        int *const at = &values[line * next];
        const int outer = at[0] + at[3u * step];
        const int inner = at[step] + at[2u * step];
        const int narrow = at[step] - at[2u * step];
        const int wide = at[0] - at[3u * step];
        at[0] = outer + inner;
        at[step] = narrow + wide;
        at[2u * step] = outer - inner;
        at[3u * step] = wide - narrow;
    }
}

void vp8_firsts_forward(const short *in, short *out)
{
    int values[16];
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        values[at] = in[at];
    }
    vp8_walsh(values, 1u, 4u);
    vp8_walsh(values, 4u, 1u);
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        // a first coefficient is at most 2040 either way, and half of the sum of 16 fits a short
        out[at] = (short)((values[at] + ((values[at] > 0) ? 1 : 0)) >> 1);
    }
}

void vp8_firsts_backward(const short *in, short *out)
{
    int values[16];
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        values[at] = in[at];
    }
    vp8_walsh(values, 4u, 1u);
    vp8_walsh(values, 1u, 4u);
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        // the format gives each value in a short
        out[at] = (short)((values[at] + 3) >> 3);
    }
}

unsigned int vp8_difference(const unsigned char *from, unsigned int from_stride, const unsigned char *guess)
{
    int values[16];
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        // both are bytes
        values[at] = (int)from[((unsigned long long)(at / 4u) * from_stride) + (at % 4u)] -
                     (int)guess[((at / 4u) * VP8_GUESS) + (at % 4u)];
    }
    vp8_walsh(values, 1u, 4u);
    vp8_walsh(values, 4u, 1u);
    unsigned int sum = 0u;
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        // a size is at most 16 times 255
        sum += (unsigned int)((values[at] < 0) ? -values[at] : values[at]);
    }
    return sum;
}

void vp8_plane_begun(Vp8Plane *plane, unsigned char *pixels, unsigned int width, unsigned int height)
{
    plane->stride = width + VP8_BORDER;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 127, .bytes = plane->stride);
    plane->pixels = pixels + plane->stride + (VP8_BORDER / 2u);
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        plane->pixels[((unsigned long long)y * plane->stride) - 1ULL] = 129u;
    }
}
