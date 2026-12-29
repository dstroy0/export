// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_transform.c: the transforms of AV1. The inverse has the butterflies of section 7.13 of the specification, step by
// step, with their rounding. Each reader does the same, and thus the writer knows the pixels that a reader makes.
//
// The specification leaves the forward transform to the writer. This one multiplies by the rows of a base, which has
// the same waves
#include "av1_internal.h"

#include "memoria_operor/memoria_operor.h"

// the bits after the point of a base, and of a cosine of the specification
#define AV1_BASE_BITS 13u
#define AV1_COSINE_BITS 12u
// the numbers of the inverse sines of 4
#define AV1_SINE_1 1321
#define AV1_SINE_2 2482
#define AV1_SINE_3 3344
#define AV1_SINE_4 3803
// the most size of a number between two steps
#define AV1_LINE_MOST 32767

// the root of 2 over each side, times 8192, which gives a base its size
static const int s_norms[AV1_SIZES] = {5793, 4096, 2896, 2048, 1448};
// the shift after the rows of a square, and that of a transform with two sides, by the greater one
static const unsigned char s_shifts[2][AV1_SIZES] = {{0u, 1u, 2u, 2u, 2u}, {0u, 0u, 1u, 1u, 1u}};
// the root of a half times 4096, which each number of a transform with two sides takes first
#define AV1_HALF_ROOT 2896
// the base of the sines of 4, which are those of ninths of a half turn
static const short s_fours[4][4] = {
    {2642, 4964, 6688, 7606}, {6688, 6688, 0, -6688}, {7606, -2642, -6688, 4964}, {4964, -7606, 6688, -2642}};

// the cosine of `angle` 128ths of a half turn, times 4096
EMBED_INLINE int av1_cosine(int angle)
{
    // the mask gives the angle in one turn
    const unsigned int turn = (unsigned int)angle & 255u;
    const unsigned int half = (turn > 128u) ? (256u - turn) : turn;
    return (half > 64u) ? -(int)av1_cosines[128u - half] : (int)av1_cosines[half];
}
EMBED_INLINE int av1_sine(int angle)
{
    return av1_cosine(angle - 64);
}

void av1_bases_made(Av1Bases *bases)
{
    for (unsigned int size = 0u; size < AV1_SIZES; size += 1u)
    {
        const unsigned int side = 4u << size;
        // an angle counts 128ths of a half turn, and a side of 64 has steps of one of them
        const int step = 16 >> size;
        for (unsigned int at = 0u; at < (side * side); at += 1u)
        {
            const int own = (int)(at / side);
            const int place = (int)(at % side);
            // the first wave is flat, and has the root of a half
            const int wave = (own == 0) ? 2896 : av1_cosine(((2 * place) + 1) * own * step);
            // a value is at most 5793
            bases->cosines[size][own][place] = (short)(((wave * s_norms[size]) + 2048) >> 12);
            if ((size == 1u) || (size == 2u))
            {
                const int rise = av1_sine(((2 * place) + 1) * ((2 * own) + 1) * (step / 2));
                bases->sines[size][own][place] = (short)(((rise * s_norms[size]) + 2048) >> 12);
            }
        }
    }
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        bases->sines[0][at / 4u][at % 4u] = s_fours[at / 4u][at % 4u];
    }
}

// the base of the table place `place` for the kind `kind`, down where `down` is 1, with the numbers of a row in `width`
static const short *av1_base(const Av1Bases *bases, unsigned int place, unsigned int kind, int down,
                             unsigned int *width)
{
    const int sines = (kind == AV1_SINES) || (kind == (down ? AV1_SINES_DOWN : AV1_SINES_ACROSS));
    *width = sines ? 16u : AV1_SIDE_MOST;
    return sines ? &bases->sines[place][0][0] : &bases->cosines[place][0][0];
}

void av1_forward(const Av1Bases *bases, const short *from, unsigned int wide, unsigned int high, unsigned int kind,
                 int *out)
{
    const unsigned int width = 1u << wide;
    const unsigned int height = 1u << high;
    const unsigned int coded = av1_lesser(width, AV1_CODED);
    const unsigned int coded_rows = av1_lesser(height, AV1_CODED);
    if (kind == AV1_NONE)
    {
        for (unsigned int at = 0u; at < (coded * coded_rows); at += 1u)
        {
            out[at] = 8 * from[((at / coded) * AV1_SIDE_MOST) + (at % coded)];
        }
        return;
    }
    unsigned int across = 0u;
    unsigned int down = 0u;
    const short *const rows = av1_base(bases, wide - AV1_LEAST, kind, 0, &across);
    const short *const columns = av1_base(bases, high - AV1_LEAST, kind, 1, &down);
    // The rows first, with 3 bits after the point. A value is at most 255 times the root of the side, and each sum
    // stays inside an int
    short middle[AV1_CODED][AV1_SIDE_MOST];
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        const short *const line = &from[y * AV1_SIDE_MOST];
        for (unsigned int own = 0u; own < coded; own += 1u)
        {
            const short *const base = &rows[own * across];
            int sum = 0;
            for (unsigned int x = 0u; x < width; x += 1u)
            {
                sum += line[x] * base[x];
            }
            // the value is at most 16320
            middle[own][y] = (short)((sum + (1 << (AV1_BASE_BITS - 4u))) >> (AV1_BASE_BITS - 3u));
        }
    }
    for (unsigned int own = 0u; own < coded_rows; own += 1u)
    {
        const short *const base = &columns[own * down];
        for (unsigned int x = 0u; x < coded; x += 1u)
        {
            int sum = 0;
            for (unsigned int y = 0u; y < height; y += 1u)
            {
                sum += middle[x][y] * base[y];
            }
            out[(own * coded) + x] = (sum + (1 << (AV1_BASE_BITS - 1u))) >> AV1_BASE_BITS;
        }
    }
}

// `value` with the bits after the point of a cosine rounded away
EMBED_INLINE int av1_rounded(long long value)
{
    // a value of a transform fits an int after the shift
    return (int)((value + (1LL << (AV1_COSINE_BITS - 1u))) >> AV1_COSINE_BITS);
}

// `value` inside the 16 bits of a number between two steps
EMBED_INLINE int av1_kept(int value)
{
    return (value > AV1_LINE_MOST) ? AV1_LINE_MOST : ((value < (-AV1_LINE_MOST - 1)) ? (-AV1_LINE_MOST - 1) : value);
}

// the butterfly B of the specification, whose two results change their places where `flips` is 1
EMBED_INLINE void av1_turned(int *line, unsigned int one, unsigned int other, int angle, int flips)
{
    const long long first = line[one];
    const long long second = line[other];
    const long long cosine = av1_cosine(angle);
    const long long sine = av1_sine(angle);
    const int low = av1_rounded((first * cosine) - (second * sine));
    const int high = av1_rounded((first * sine) + (second * cosine));
    line[one] = flips ? high : low;
    line[other] = flips ? low : high;
}

// the butterfly H of the specification, whose two places change where `flips` is not 0
EMBED_INLINE void av1_joined(int *line, unsigned int one, unsigned int other, unsigned int flips)
{
    const unsigned int up = (flips != 0u) ? other : one;
    const unsigned int down = (flips != 0u) ? one : other;
    const int first = line[up];
    const int second = line[down];
    line[up] = av1_kept(first + second);
    line[down] = av1_kept(first - second);
}

// the low `bits` bits of `value` in the other order
EMBED_INLINE unsigned int av1_reversed(unsigned int bits, unsigned int value)
{
    unsigned int turned = 0u;
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        turned |= ((value >> bit) & 1u) << (bits - 1u - bit);
    }
    return turned;
}

// The steps 2 to 11 of the inverse cosines of 2 to the power `n` numbers (section 7.13.2.3). Each angle is a small
// number
static void av1_cosines_opened(int *line, unsigned int n)
{
    for (unsigned int i = 0u; (n == 6u) && (i < 16u); i += 1u)
    {
        av1_turned(line, 32u + i, 63u - i, 63 - (4 * (int)av1_reversed(4u, i)), 0);
    }
    for (unsigned int i = 0u; (n >= 5u) && (i < 8u); i += 1u)
    {
        av1_turned(line, 16u + i, 31u - i, 6 + (8 * (int)av1_reversed(3u, 7u - i)), 0);
    }
    for (unsigned int i = 0u; (n == 6u) && (i < 16u); i += 1u)
    {
        av1_joined(line, 32u + (2u * i), 33u + (2u * i), i & 1u);
    }
    for (unsigned int i = 0u; (n >= 4u) && (i < 4u); i += 1u)
    {
        av1_turned(line, 8u + i, 15u - i, 12 + (16 * (int)av1_reversed(2u, 3u - i)), 0);
    }
    for (unsigned int i = 0u; (n >= 5u) && (i < 8u); i += 1u)
    {
        av1_joined(line, 16u + (2u * i), 17u + (2u * i), i & 1u);
    }
    for (unsigned int at = 0u; (n == 6u) && (at < 8u); at += 1u)
    {
        const unsigned int i = at / 2u;
        const unsigned int j = at % 2u;
        av1_turned(line, 62u - (4u * i) - j, 33u + (4u * i) + j, 60 - (16 * (int)av1_reversed(2u, i)) + (64 * (int)j),
                   1);
    }
    for (unsigned int i = 0u; (n >= 3u) && (i < 2u); i += 1u)
    {
        av1_turned(line, 4u + i, 7u - i, 56 - (32 * (int)i), 0);
    }
    for (unsigned int i = 0u; (n >= 4u) && (i < 4u); i += 1u)
    {
        av1_joined(line, 8u + (2u * i), 9u + (2u * i), i & 1u);
    }
    for (unsigned int at = 0u; (n >= 5u) && (at < 4u); at += 1u)
    {
        const unsigned int i = at / 2u;
        const unsigned int j = at % 2u;
        av1_turned(line, 30u - (4u * i) - j, 17u + (4u * i) + j, 24 + (64 * (int)j) + (32 * (1 - (int)i)), 1);
    }
    for (unsigned int at = 0u; (n == 6u) && (at < 16u); at += 1u)
    {
        const unsigned int i = at / 2u;
        const unsigned int j = at % 2u;
        av1_joined(line, 32u + (4u * i) + j, 35u + (4u * i) - j, i & 1u);
    }
}

// the steps 12 to 21 of the same
static void av1_cosines_middle(int *line, unsigned int n)
{
    for (unsigned int i = 0u; i < 2u; i += 1u)
    {
        av1_turned(line, 2u * i, (2u * i) + 1u, 32 + (16 * (int)i), (i == 0u) ? 1 : 0);
    }
    for (unsigned int i = 0u; (n >= 3u) && (i < 2u); i += 1u)
    {
        av1_joined(line, 4u + (2u * i), 5u + (2u * i), i);
    }
    for (unsigned int i = 0u; (n >= 4u) && (i < 2u); i += 1u)
    {
        av1_turned(line, 14u - i, 9u + i, 48 + (64 * (int)i), 1);
    }
    for (unsigned int at = 0u; (n >= 5u) && (at < 8u); at += 1u)
    {
        const unsigned int i = at / 2u;
        const unsigned int j = at % 2u;
        av1_joined(line, 16u + (4u * i) + j, 19u + (4u * i) - j, i & 1u);
    }
    for (unsigned int at = 0u; (n == 6u) && (at < 8u); at += 1u)
    {
        const unsigned int i = at / 4u;
        const unsigned int j = at % 4u;
        av1_turned(line, 61u - (8u * i) - j, 34u + (8u * i) + j, 56 - (32 * (int)i) + (64 * (int)(j / 2u)), 1);
    }
    for (unsigned int i = 0u; i < 2u; i += 1u)
    {
        av1_joined(line, i, 3u - i, 0u);
    }
    if (n >= 3u)
    {
        av1_turned(line, 6u, 5u, 32, 1);
    }
    for (unsigned int at = 0u; (n >= 4u) && (at < 4u); at += 1u)
    {
        const unsigned int i = at / 2u;
        const unsigned int j = at % 2u;
        av1_joined(line, 8u + (4u * i) + j, 11u + (4u * i) - j, i);
    }
    for (unsigned int i = 0u; (n >= 5u) && (i < 4u); i += 1u)
    {
        av1_turned(line, 29u - i, 18u + i, 48 + (64 * (int)(i / 2u)), 1);
    }
    for (unsigned int at = 0u; (n == 6u) && (at < 16u); at += 1u)
    {
        const unsigned int i = at / 4u;
        const unsigned int j = at % 4u;
        av1_joined(line, 32u + (8u * i) + j, 39u + (8u * i) - j, i & 1u);
    }
}

// the steps 22 to 31 of the same
static void av1_cosines_closed(int *line, unsigned int n)
{
    for (unsigned int i = 0u; (n >= 3u) && (i < 4u); i += 1u)
    {
        av1_joined(line, i, 7u - i, 0u);
    }
    for (unsigned int i = 0u; (n >= 4u) && (i < 2u); i += 1u)
    {
        av1_turned(line, 13u - i, 10u + i, 32, 1);
    }
    for (unsigned int at = 0u; (n >= 5u) && (at < 8u); at += 1u)
    {
        const unsigned int i = at / 4u;
        const unsigned int j = at % 4u;
        av1_joined(line, 16u + (8u * i) + j, 23u + (8u * i) - j, i);
    }
    for (unsigned int i = 0u; (n == 6u) && (i < 8u); i += 1u)
    {
        av1_turned(line, 59u - i, 36u + i, (i < 4u) ? 48 : 112, 1);
    }
    for (unsigned int i = 0u; (n >= 4u) && (i < 8u); i += 1u)
    {
        av1_joined(line, i, 15u - i, 0u);
    }
    for (unsigned int i = 0u; (n >= 5u) && (i < 4u); i += 1u)
    {
        av1_turned(line, 27u - i, 20u + i, 32, 1);
    }
    for (unsigned int i = 0u; (n == 6u) && (i < 8u); i += 1u)
    {
        av1_joined(line, 32u + i, 47u - i, 0u);
        av1_joined(line, 48u + i, 63u - i, 1u);
    }
    for (unsigned int i = 0u; (n >= 5u) && (i < 16u); i += 1u)
    {
        av1_joined(line, i, 31u - i, 0u);
    }
    for (unsigned int i = 0u; (n == 6u) && (i < 8u); i += 1u)
    {
        av1_turned(line, 55u - i, 40u + i, 32, 1);
    }
    for (unsigned int i = 0u; (n == 6u) && (i < 32u); i += 1u)
    {
        av1_joined(line, i, 63u - i, 0u);
    }
}

// the inverse cosines of 2 to the power `n` numbers
static void av1_cosines_back(int *line, unsigned int n)
{
    int copy[AV1_SIDE_MOST];
    const unsigned int count = 1u << n;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = line, .bytes = count * EMBED_SIZEOF(int));
    for (unsigned int i = 0u; i < count; i += 1u)
    {
        line[i] = copy[av1_reversed(n, i)];
    }
    av1_cosines_opened(line, n);
    av1_cosines_middle(line, n);
    av1_cosines_closed(line, n);
}

// the inverse sines of 4 numbers (section 7.13.2.6)
static void av1_sines_back_4(int *line)
{
    const long long in[4] = {line[0], line[1], line[2], line[3]};
    const long long first = (AV1_SINE_1 * in[0]) + (AV1_SINE_4 * in[2]) + (AV1_SINE_2 * in[3]);
    const long long second = (AV1_SINE_2 * in[0]) - (AV1_SINE_1 * in[2]) - (AV1_SINE_4 * in[3]);
    const long long third = AV1_SINE_3 * in[1];
    line[0] = av1_rounded(first + third);
    line[1] = av1_rounded(second + third);
    line[2] = av1_rounded(AV1_SINE_3 * (in[0] - in[2] + in[3]));
    line[3] = av1_rounded(first + second - third);
}

// The numbers of the inverse sines in the order of their first step, or in that of their last one where `last` is 1
// (sections 7.13.2.4 and 7.13.2.5)
static void av1_sines_ordered(int *line, unsigned int n, int last)
{
    int copy[16];
    // n is 3 or 4
    const unsigned int count = (n > 3u) ? 16u : 8u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = line, .bytes = count * EMBED_SIZEOF(int));
    for (unsigned int i = 0u; i < count; i += 1u)
    {
        if (!last)
        {
            line[i] = copy[((i & 1u) != 0u) ? (i - 1u) : (count - i - 1u)];
            continue;
        }
        const unsigned int high = (i >> 3u) & 1u;
        const unsigned int second = ((i >> 2u) ^ (i >> 3u)) & 1u;
        const unsigned int third = ((i >> 1u) ^ (i >> 2u)) & 1u;
        const unsigned int low = (i ^ (i >> 1u)) & 1u;
        const unsigned int from = ((low << 3u) | (third << 2u) | (second << 1u) | high) >> (4u - n);
        line[i] = ((i & 1u) != 0u) ? -copy[from] : copy[from];
    }
}

// the inverse sines of 4, 8 or 16 numbers (sections 7.13.2.7 and 7.13.2.8)
static void av1_sines_back(int *line, unsigned int n)
{
    if (n == 2u)
    {
        av1_sines_back_4(line);
        return;
    }
    const unsigned int count = 1u << n;
    av1_sines_ordered(line, n, 0);
    for (unsigned int i = 0u; i < (count / 2u); i += 1u)
    {
        av1_turned(line, 2u * i, (2u * i) + 1u, (n == 3u) ? (60 - (16 * (int)i)) : (62 - (8 * (int)i)), 1);
    }
    for (unsigned int i = 0u; i < (count / 2u); i += 1u)
    {
        av1_joined(line, i, (count / 2u) + i, 0u);
    }
    for (unsigned int i = 0u; (n == 4u) && (i < 2u); i += 1u)
    {
        av1_turned(line, 8u + (2u * i), 9u + (2u * i), 56 - (32 * (int)i), 1);
        av1_turned(line, 13u + (2u * i), 12u + (2u * i), 8 + (32 * (int)i), 1);
    }
    for (unsigned int at = 0u; (n == 4u) && (at < 8u); at += 1u)
    {
        const unsigned int from = (8u * (at / 4u)) + (at % 4u);
        av1_joined(line, from, from + 4u, 0u);
    }
    for (unsigned int at = 0u; at < (count / 4u); at += 1u)
    {
        const unsigned int from = 8u * (at / 2u);
        const unsigned int i = at % 2u;
        av1_turned(line, from + 4u + (3u * i), from + 5u + i, 48 - (32 * (int)i), 1);
    }
    for (unsigned int at = 0u; at < (count / 2u); at += 1u)
    {
        const unsigned int from = (4u * (at / 2u)) + (at % 2u);
        av1_joined(line, from, from + 2u, 0u);
    }
    for (unsigned int i = 0u; i < (count / 4u); i += 1u)
    {
        av1_turned(line, 2u + (4u * i), 3u + (4u * i), 32, 1);
    }
    av1_sines_ordered(line, n, 1);
}

// the numbers of a line with no transform, at the size that the others have
static void av1_plain_back(int *line, unsigned int n)
{
    for (unsigned int i = 0u; i < (1u << n); i += 1u)
    {
        const long long value = line[i];
        // The factors are the root of 2 for each step of the size. A number has 16 bits, and four times it fits an int
        line[i] = (n == 2u)   ? av1_rounded(value * 5793)
                  : (n == 3u) ? (int)(value * 2)
                  : (n == 4u) ? av1_rounded(value * 11586)
                              : (int)(value * 4);
    }
}

// the line of a transform of the kind `kind` back, down where `down` is 1
static void av1_line_back(int *line, unsigned int n, unsigned int kind, int down)
{
    if (kind == AV1_NONE)
    {
        av1_plain_back(line, n);
    }
    else if ((kind == AV1_SINES) || (kind == (down ? AV1_SINES_DOWN : AV1_SINES_ACROSS)))
    {
        av1_sines_back(line, n);
    }
    else
    {
        av1_cosines_back(line, n);
    }
}

void av1_backward(const int *in, unsigned int wide, unsigned int high, unsigned int kind, unsigned char *to,
                  unsigned int stride)
{
    const unsigned int width = 1u << wide;
    const unsigned int height = 1u << high;
    const unsigned int coded = av1_lesser(width, AV1_CODED);
    const unsigned int coded_rows = av1_lesser(height, AV1_CODED);
    const int apart = wide != high;
    const unsigned int shift = s_shifts[apart ? 1u : 0u][av1_greater(wide, high) - AV1_LEAST];
    const int half = (shift != 0u) ? (1 << (shift - 1u)) : 0;
    const embed_word bytes = coded * EMBED_SIZEOF(int);
    int middle[AV1_SIDE_MOST][AV1_SIDE_MOST];
    int line[AV1_SIDE_MOST];
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = line, .val = 0, .bytes = width * EMBED_SIZEOF(int));
        // a row of zeros stays one
        if ((y < coded_rows) &&
            (EMBED_CALL(memor.run, MemoriaCfg, .src = &in[y * coded], .bytes = bytes, .val = 0) != bytes))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line, .src = &in[y * coded], .bytes = bytes);
            for (unsigned int x = 0u; apart && (x < coded); x += 1u)
            {
                line[x] = av1_rounded((long long)line[x] * AV1_HALF_ROOT);
            }
            av1_line_back(line, wide, kind, 0);
        }
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            middle[x][y] = av1_kept((line[x] + half) >> shift);
        }
    }
    for (unsigned int x = 0u; x < width; x += 1u)
    {
        av1_line_back(middle[x], high, kind, 1);
        for (unsigned int y = 0u; y < height; y += 1u)
        {
            unsigned char *const pixel = &to[((unsigned long long)y * stride) + x];
            const int value = (int)*pixel + ((middle[x][y] + 8) >> 4);
            // the value is 0 to 255 after the two tests
            *pixel = (unsigned char)((value < 0) ? 0 : ((value > 255) ? 255 : value));
        }
    }
}
