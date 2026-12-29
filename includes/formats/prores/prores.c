// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// prores.c: a frame of ProRes 4444 (SMPTE RDD 36). The frame goes by rows of macroblocks of 16 by 16 pixels, and a row
// by slices of 8 macroblocks. The last ones of a row have 4, 2 and 1.
//
// Each slice stands alone. Its pixels become luma and chroma by BT.709, and the cosine transform turns each block of 8
// by 8 into 64 coefficients. One step of a quantizer rounds them. The coefficients of all blocks of the slice with one
// frequency then stand side by side, and thus the zeros make long runs. The code of each number depends on the one
// before it. The alpha goes out as runs of one value, with no loss
#include "prores.h"

#include "../../base/arith/arith.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "clz/clz.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#define PRORES_MACRO 16u
#define PRORES_BLOCK 8u
#define PRORES_PLACES 64u
// the macroblocks of a slice at most, its power of 2, its pixels across, and the blocks of a macroblock of a color
#define PRORES_SLICE 8u
#define PRORES_SLICE_BITS 3u
#define PRORES_ACROSS (PRORES_SLICE * PRORES_MACRO)
#define PRORES_BLOCKS 4u
#define PRORES_COLORS 3u
// The bytes of the head of a frame, with its size and its name. Then come those of the head of a picture, and those of
// the head of a slice
#define PRORES_HEAD 28u
#define PRORES_PICTURE 8u
#define PRORES_SLICE_HEAD 8u
// the weight of each coefficient, which the format has where a frame gives none
#define PRORES_WEIGHT 4.0f
// the most bytes of a slice, and the longest run of an alpha
#define PRORES_SLICE_MOST 65535ULL
#define PRORES_RUN_MOST 2048u
// a coefficient rounds up from this share of a step. A little less than a half gives more zeros
#define PRORES_ROUND 0.46f
#define PRORES_PI 3.14159265358979323846

// a code of the format: small numbers through a code of Rice, and larger ones through an exponential code of Golomb
typedef struct
{
    unsigned char last;
    unsigned char rice;
    unsigned char golomb;
} ProresCode;

static const ProresCode s_first = {0u, 5u, 6u};
// the codes of the next number by the size of the one before it: of the first coefficients, the runs and the levels
static const ProresCode s_differences[4] = {{0u, 0u, 1u}, {0u, 1u, 2u}, {1u, 2u, 3u}, {0u, 3u, 4u}};
static const ProresCode s_runs[16] = {
    {2u, 0u, 1u}, {2u, 0u, 1u}, {1u, 0u, 1u}, {1u, 0u, 1u}, {0u, 0u, 1u}, {1u, 1u, 2u}, {1u, 1u, 2u}, {1u, 1u, 2u},
    {1u, 1u, 2u}, {0u, 1u, 2u}, {0u, 1u, 2u}, {0u, 1u, 2u}, {0u, 1u, 2u}, {0u, 1u, 2u}, {0u, 1u, 2u}, {0u, 2u, 3u}};
static const ProresCode s_levels[9] = {{2u, 0u, 2u}, {1u, 0u, 1u}, {2u, 0u, 1u}, {0u, 0u, 1u}, {0u, 1u, 2u},
                                       {0u, 1u, 2u}, {0u, 1u, 2u}, {0u, 1u, 2u}, {0u, 2u, 3u}};
// the place of each coefficient of a block in the order of the format, row by row (figure 4)
static const unsigned char s_scan[PRORES_PLACES] = {
    0u,  1u,  4u,  5u,  16u, 17u, 21u, 22u, 2u,  3u,  6u,  7u,  18u, 20u, 23u, 28u, 8u,  9u,  12u, 13u, 19u, 24u,
    27u, 29u, 10u, 11u, 14u, 15u, 25u, 26u, 30u, 31u, 32u, 33u, 37u, 38u, 45u, 46u, 53u, 54u, 34u, 36u, 39u, 44u,
    47u, 52u, 55u, 60u, 35u, 40u, 43u, 48u, 51u, 56u, 59u, 61u, 41u, 42u, 49u, 50u, 57u, 58u, 62u, 63u};

// the bits of a slice, the high one first
typedef struct
{
    unsigned char *out;
    unsigned long long room;
    unsigned long long at;
    unsigned long long value;
    unsigned int count;
    int over;
} ProresBits;

// The work of a frame. `cosines` is the transform, and `scale` what a coefficient of the frame counts. `values` has the
// three colors of a slice, and `alpha` its alpha. `levels` has the coefficients of a color in the order of the slice
typedef struct
{
    float cosines[PRORES_BLOCK][PRORES_BLOCK];
    float scale;
    float values[PRORES_COLORS][PRORES_MACRO][PRORES_ACROSS];
    unsigned char alpha[PRORES_MACRO][PRORES_ACROSS];
    int levels[PRORES_SLICE * PRORES_BLOCKS * PRORES_PLACES];
} ProresWork;

// a slice in work: its first pixel, its macroblocks, and its rows that the frame has
typedef struct
{
    unsigned int left;
    unsigned int top;
    unsigned int macros;
    unsigned int rows;
} ProresSlice;

// the low `count` bits of `value`, 32 at most
static void prores_put(ProresBits *bits, unsigned int value, unsigned int count)
{
    // at most 7 bits wait, and 32 more fit
    bits->value = (bits->value << count) | value;
    bits->count += count;
    while (bits->count >= 8u)
    {
        bits->count -= 8u;
        if (bits->at < bits->room)
        {
            // the mask leaves a byte
            bits->out[bits->at] = (unsigned char)((bits->value >> bits->count) & 255ULL);
            bits->at += 1ULL;
        }
        else
        {
            bits->over = 1;
        }
    }
    bits->value &= (1ULL << bits->count) - 1ULL;
}

// the last bits with zeros up to a byte
static void prores_filled(ProresBits *bits)
{
    if (bits->count != 0u)
    {
        prores_put(bits, 0u, 8u - bits->count);
    }
}

// the number `number` through the code `code`
static void prores_coded(ProresBits *bits, const ProresCode *code, unsigned int number)
{
    const unsigned int rices = (code->last + 1u) << code->rice;
    if (number < rices)
    {
        // some zeros, a one, and the low bits
        prores_put(bits, (1u << code->rice) | (number & ((1u << code->rice) - 1u)),
                   (number >> code->rice) + 1u + code->rice);
        return;
    }
    // the zeros of the code of Rice that the number passes, then as many zeros as the number has bits past the order
    const unsigned int value = (number - rices) + (1u << code->golomb);
    const unsigned int width = 64u - (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = value);
    prores_put(bits, 0u, code->last + 1u);
    prores_put(bits, 0u, width - 1u - code->golomb);
    prores_put(bits, value, width);
}

// `value` as a number of a code: 0, -1, 1, -2, 2 and so on are 0, 1, 2, 3, 4
EMBED_INLINE unsigned int prores_mapped(int value)
{
    // twice a coefficient is far inside an int
    return (value < 0) ? (unsigned int)((-2 * value) - 1) : (unsigned int)(2 * value);
}

EMBED_INLINE unsigned int prores_size(int value)
{
    // a size is not below 0
    return (unsigned int)((value < 0) ? -value : value);
}

// the coefficients of a color of a slice of `blocks` blocks
static void prores_levels_put(ProresBits *bits, const int *levels, unsigned int blocks)
{
    prores_coded(bits, &s_first, prores_mapped(levels[0]));
    int before = 3;
    for (unsigned int at = 1u; at < blocks; at += 1u)
    {
        // a difference has the sign of the one before it as its own 0 side
        const int apart = levels[at] - levels[at - 1u];
        const unsigned int size = prores_size(before);
        prores_coded(bits, &s_differences[(size < 3u) ? size : 3u], prores_mapped((before < 0) ? -apart : apart));
        before = apart;
    }
    unsigned int run = 0u;
    unsigned int run_before = 4u;
    unsigned int level_before = 1u;
    for (unsigned int at = blocks; at < (blocks * PRORES_PLACES); at += 1u)
    {
        if (levels[at] == 0)
        {
            run += 1u;
            continue;
        }
        const unsigned int size = prores_size(levels[at]) - 1u;
        prores_coded(bits, &s_runs[(run_before < 15u) ? run_before : 15u], run);
        prores_coded(bits, &s_levels[(level_before < 8u) ? level_before : 8u], size);
        prores_put(bits, (levels[at] < 0) ? 1u : 0u, 1u);
        run_before = run;
        level_before = size;
        run = 0u;
    }
    prores_filled(bits);
}

// the alpha of the slice `slice` as runs of one value
static void prores_alpha_put(const ProresWork *work, ProresBits *bits, const ProresSlice *slice)
{
    const unsigned int across = slice->macros * PRORES_MACRO;
    const unsigned int count = across * slice->rows;
    int before = -1;
    unsigned int at = 0u;
    while (at < count)
    {
        const unsigned char value = work->alpha[at / across][at % across];
        unsigned int run = 1u;
        while ((run < PRORES_RUN_MOST) && ((at + run) < count) &&
               (work->alpha[(at + run) / across][(at + run) % across] == value))
        {
            run += 1u;
        }
        // both are bytes, or -1 at the start
        const int apart = (int)value - before;
        const unsigned int size = prores_size(apart);
        if ((size >= 1u) && (size <= 8u))
        {
            prores_put(bits, ((size - 1u) << 1u) | ((apart < 0) ? 1u : 0u), 5u);
        }
        else
        {
            // the difference in one byte, after a bit that says so
            prores_put(bits, 0x100u | ((unsigned int)apart & 255u), 9u);
        }
        if (run == 1u)
        {
            prores_put(bits, 1u, 1u);
        }
        else
        {
            prores_put(bits, run - 1u, (run <= 16u) ? 5u : 16u);
        }
        before = value;
        at += run;
    }
    prores_filled(bits);
}

// The mean color of the pixels of the macroblock at `left`, `top` that show. It is black where none does
static Color prores_mean(const Raster *raster, unsigned int left, unsigned int top)
{
    unsigned int sums[4] = {0u, 0u, 0u, 0u};
    for (unsigned int y = top; (y < (top + PRORES_MACRO)) && (y < raster->height); y += 1u)
    {
        const Color *const row = &raster->pixels[(unsigned long long)y * raster->width];
        for (unsigned int x = left; (x < (left + PRORES_MACRO)) && (x < raster->width); x += 1u)
        {
            const unsigned int shows = (ALPHA_OF(row[x]) != 0u) ? 1u : 0u;
            sums[0] += shows;
            sums[1] += shows * RED_OF(row[x]);
            sums[2] += shows * GREEN_OF(row[x]);
            sums[3] += shows * BLUE_OF(row[x]);
        }
    }
    const unsigned int count = (sums[0] != 0u) ? sums[0] : 1u;
    return ((sums[1] / count) << 16u) | ((sums[2] / count) << 8u) | (sums[3] / count);
}

// The colors and the alpha of the slice `slice` from the raster. A pixel past the raster is its last one again
static void prores_slice_read(ProresWork *work, const Raster *raster, const ProresSlice *slice)
{
    for (unsigned int macro = 0u; macro < slice->macros; macro += 1u)
    {
        const unsigned int left = slice->left + (macro * PRORES_MACRO);
        const Color mean = prores_mean(raster, left, slice->top);
        for (unsigned int at = 0u; at < (PRORES_MACRO * PRORES_MACRO); at += 1u)
        {
            const unsigned int y = at / PRORES_MACRO;
            const unsigned int across = (macro * PRORES_MACRO) + (at % PRORES_MACRO);
            const unsigned int row = ((slice->top + y) < raster->height) ? (slice->top + y) : (raster->height - 1u);
            const unsigned int column =
                ((slice->left + across) < raster->width) ? (slice->left + across) : (raster->width - 1u);
            const Color pixel = raster->pixels[((unsigned long long)row * raster->width) + column];
            const Color color = (ALPHA_OF(pixel) != 0u) ? pixel : mean;
            work->alpha[y][across] = (unsigned char)ALPHA_OF(pixel);
            // each channel is a byte, and a float holds it whole
            const float red = (float)RED_OF(color) / 255.0f;
            const float green = (float)GREEN_OF(color) / 255.0f;
            const float blue = (float)BLUE_OF(color) / 255.0f;
            const float luma = (0.2126f * red) + (0.7152f * green) + (0.0722f * blue);
            // the values go from -256 to 256. A luma from 16 to 235 and a chroma from 16 to 240 lie inside them
            work->values[0][y][across] = (2.0f * (16.0f + (219.0f * luma))) - 256.0f;
            work->values[1][y][across] = 448.0f * (blue - luma) / 1.8556f;
            work->values[2][y][across] = 448.0f * (red - luma) / 1.5748f;
        }
    }
}

// The transform of the 64 values at `from`, whose rows are PRORES_ACROSS apart, into `out`. `back` is 1 for the
// inverse, whose values have rows of 8
static void prores_transformed(const ProresWork *work, const float *from, unsigned int stride, int back, float *out)
{
    float rows[PRORES_BLOCK][PRORES_BLOCK];
    for (unsigned int y = 0u; y < PRORES_BLOCK; y += 1u)
    {
        for (unsigned int u = 0u; u < PRORES_BLOCK; u += 1u)
        {
            float sum = 0.0f;
            for (unsigned int x = 0u; x < PRORES_BLOCK; x += 1u)
            {
                sum += from[(y * stride) + x] * (back ? work->cosines[x][u] : work->cosines[u][x]);
            }
            rows[y][u] = sum;
        }
    }
    for (unsigned int v = 0u; v < PRORES_BLOCK; v += 1u)
    {
        for (unsigned int u = 0u; u < PRORES_BLOCK; u += 1u)
        {
            float sum = 0.0f;
            for (unsigned int y = 0u; y < PRORES_BLOCK; y += 1u)
            {
                sum += rows[y][u] * (back ? work->cosines[y][v] : work->cosines[v][y]);
            }
            out[(v * PRORES_BLOCK) + u] = sum;
        }
    }
}

// The coefficients of the color `color` of a slice into `levels`. With `shows` at 1, the values of the slice become
// those that a reader makes
static void prores_color_made(ProresWork *work, unsigned int color, unsigned int macros, int shows)
{
    const unsigned int blocks = macros * PRORES_BLOCKS;
    for (unsigned int block = 0u; block < blocks; block += 1u)
    {
        // the blocks of a macroblock go by rows for the luma, and by columns for the chroma
        const unsigned int own = block % PRORES_BLOCKS;
        const unsigned int right = (color == 0u) ? (own % 2u) : (own / 2u);
        const unsigned int low = (color == 0u) ? (own / 2u) : (own % 2u);
        const unsigned int across = ((block / PRORES_BLOCKS) * PRORES_MACRO) + (right * PRORES_BLOCK);
        float *const from = &work->values[color][low * PRORES_BLOCK][across];
        float coefficients[PRORES_PLACES];
        prores_transformed(work, from, PRORES_ACROSS, 0, coefficients);
        for (unsigned int at = 0u; at < PRORES_PLACES; at += 1u)
        {
            const float steps = coefficients[at] / work->scale;
            const float round = (at == 0u) ? 0.5f : PRORES_ROUND;
            // a coefficient is at most 2048 either way
            const int size = (int)(((steps < 0.0f) ? -steps : steps) + round);
            const int level = (steps < 0.0f) ? -size : size;
            work->levels[(s_scan[at] * blocks) + block] = level;
            coefficients[at] = (float)level * work->scale;
        }
        if (shows)
        {
            float values[PRORES_PLACES];
            prores_transformed(work, coefficients, PRORES_BLOCK, 1, values);
            for (unsigned int at = 0u; at < PRORES_PLACES; at += 1u)
            {
                from[((at / PRORES_BLOCK) * PRORES_ACROSS) + (at % PRORES_BLOCK)] = values[at];
            }
        }
    }
}

// `value` from 0 to 1 as a byte
EMBED_INLINE unsigned int prores_byte(float value)
{
    const float kept = (value < 0.0f) ? 0.0f : ((value > 1.0f) ? 1.0f : value);
    // the value is 0 to 255
    return (unsigned int)((kept * 255.0f) + 0.5f);
}

// the values of the slice `slice` back as the pixels of `shown`
static void prores_slice_shown(const ProresWork *work, const Raster *shown, const ProresSlice *slice)
{
    for (unsigned int y = 0u; y < slice->rows; y += 1u)
    {
        Color *const row = &shown->pixels[((unsigned long long)(slice->top + y) * shown->width) + slice->left];
        for (unsigned int x = 0u; (x < (slice->macros * PRORES_MACRO)) && ((slice->left + x) < shown->width); x += 1u)
        {
            const float luma = (((work->values[0][y][x] + 256.0f) / 2.0f) - 16.0f) / 219.0f;
            const float blue = luma + (1.8556f * work->values[1][y][x] / 448.0f);
            const float red = luma + (1.5748f * work->values[2][y][x] / 448.0f);
            const float green = (luma - (0.2126f * red) - (0.0722f * blue)) / 0.7152f;
            const unsigned int alpha = work->alpha[y][x];
            row[x] = (alpha == 0u) ? 0u : RGBA(prores_byte(red), prores_byte(green), prores_byte(blue), alpha);
        }
    }
}

// The slice `slice` at the end of `bits`, whose place is at a byte. The answer is the count of its bytes
static unsigned long long prores_slice_put(ProresWork *work, const ProresCfg *args, const ProresSlice *slice,
                                           unsigned int index, ProresBits *bits)
{
    prores_slice_read(work, args->raster, slice);
    const unsigned long long start = bits->at;
    prores_put(bits, PRORES_SLICE_HEAD << 3u, 8u);
    prores_put(bits, index, 8u);
    prores_put(bits, 0u, 32u);
    prores_put(bits, 0u, 16u);
    unsigned long long sizes[PRORES_COLORS] = {0ULL, 0ULL, 0ULL};
    for (unsigned int color = 0u; color < PRORES_COLORS; color += 1u)
    {
        const unsigned long long before = bits->at;
        prores_color_made(work, color, slice->macros, args->shown != EMBED_NULL);
        prores_levels_put(bits, work->levels, slice->macros * PRORES_BLOCKS);
        sizes[color] = bits->at - before;
    }
    prores_alpha_put(work, bits, slice);
    for (unsigned int color = 0u; !bits->over && (color < PRORES_COLORS); color += 1u)
    {
        (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = bits->out + start + 2ULL + (2ULL * color),
                         .val = sizes[color], .width = MMGR_ENDIAN_16);
    }
    if (args->shown != EMBED_NULL)
    {
        prores_slice_shown(work, args->shown, slice);
    }
    return bits->at - start;
}

unsigned long long prores_bound(const ProresCfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > PRORES_SIDE) || (args->height > PRORES_SIDE))
    {
        return 0ULL;
    }
    const unsigned long long across = (args->width + PRORES_MACRO - 1u) / PRORES_MACRO;
    const unsigned long long down = (args->height + PRORES_MACRO - 1u) / PRORES_MACRO;
    // two bytes for each of the four values of a pixel, and the heads of the slices
    return (across * down * ((8ULL * PRORES_MACRO * PRORES_MACRO) + PRORES_SLICE_HEAD + 2ULL)) + PRORES_HEAD +
           PRORES_PICTURE;
}

// the step of the quantizer for `quality`. The best quality has the least step, and the step then grows faster
static unsigned int prores_step(unsigned int quality)
{
    const unsigned int below = PRORES_QUALITY_MOST - quality;
    return 1u + (below / 4u) + ((below * below) / 200u);
}

// the head of the frame, whose whole size is `bytes`
static void prores_head_put(const ProresCfg *args, unsigned long long bytes)
{
    ProresBits bits = {.out = args->out, .room = PRORES_HEAD};
    // a frame of the format counts its bytes in 32 bits
    prores_put(&bits, (unsigned int)bytes, 32u);
    prores_put(&bits, 0x69637066u, 32u);
    prores_put(&bits, PRORES_HEAD - 8u, 16u);
    // the version that has 4:4:4 and an alpha
    prores_put(&bits, 1u, 16u);
    prores_put(&bits, 0x65787074u, 32u);
    prores_put(&bits, args->raster->width, 16u);
    prores_put(&bits, args->raster->height, 16u);
    // 4:4:4 and a whole frame, then square pixels and no rate
    prores_put(&bits, 0xc0u, 8u);
    prores_put(&bits, 0x10u, 8u);
    // the colors, the curve and the matrix of BT.709, and an alpha of 8 bits
    prores_put(&bits, 1u, 8u);
    prores_put(&bits, 1u, 8u);
    prores_put(&bits, 1u, 8u);
    prores_put(&bits, 1u, 8u);
    // the weights of the format
    prores_put(&bits, 0u, 16u);
}

// The macroblocks of the next slice of a row that has `left` of them: 8, or the largest power of 2 that fits
static unsigned int prores_slice_macros(unsigned int left)
{
    unsigned int macros = PRORES_SLICE;
    while (macros > left)
    {
        macros /= 2u;
    }
    return macros;
}

unsigned int prores_frame(const ProresCfg *args)
{
    const Raster *const raster = args->raster;
    const ProresCfg sides = {.width = raster->width, .height = raster->height};
    if ((prores_bound(&sides) == 0ULL) || (args->quality > PRORES_QUALITY_MOST))
    {
        return PRORES_RANGE;
    }
    const unsigned int across = (raster->width + PRORES_MACRO - 1u) / PRORES_MACRO;
    const unsigned int down = (raster->height + PRORES_MACRO - 1u) / PRORES_MACRO;
    unsigned int slices = 0u;
    for (unsigned int left = across; left != 0u; left -= prores_slice_macros(left))
    {
        slices += 1u;
    }
    // the sizes of the slices stand before the first one
    const unsigned long long table = (unsigned long long)PRORES_HEAD + PRORES_PICTURE;
    const unsigned long long start = table + (2ULL * slices * down);
    if (args->room < start)
    {
        return PRORES_LARGE;
    }
    ProresWork *const work = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(ProresWork), args->owner);
    if (work == EMBED_NULL)
    {
        return PRORES_NO_CELL;
    }
    for (unsigned int at = 0u; at < (PRORES_BLOCK * PRORES_BLOCK); at += 1u)
    {
        const unsigned int own = at / PRORES_BLOCK;
        const double turn = (((2.0 * (double)(at % PRORES_BLOCK)) + 1.0) * (double)own * PRORES_PI) / 16.0;
        work->cosines[own][at % PRORES_BLOCK] = (float)(0.5 * arith_cos(turn) * ((own == 0u) ? arith_root(0.5) : 1.0));
    }
    const unsigned int step = prores_step(args->quality);
    // a step of the format is an eighth of the weight times the step of the quantizer
    work->scale = PRORES_WEIGHT * (float)step / 8.0f;
    ProresBits bits = {.out = args->out, .room = args->room, .at = start};
    unsigned long long place = table;
    int fits = 1;
    for (unsigned int row = 0u; fits && (row < down); row += 1u)
    {
        const unsigned int top = row * PRORES_MACRO;
        const unsigned int rows = ((raster->height - top) < PRORES_MACRO) ? (raster->height - top) : PRORES_MACRO;
        for (unsigned int macro = 0u; fits && (macro < across);)
        {
            const ProresSlice slice = {
                .left = macro * PRORES_MACRO, .top = top, .macros = prores_slice_macros(across - macro), .rows = rows};
            const unsigned long long bytes = prores_slice_put(work, args, &slice, step, &bits);
            fits = !bits.over && (bytes <= PRORES_SLICE_MOST);
            place += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = args->out + place, .val = bytes,
                                .width = MMGR_ENDIAN_16);
            macro += slice.macros;
        }
    }
    g_platform_guard->buf_release(work, args->owner);
    if (!fits || (bits.at > 0xffffffffULL))
    {
        return PRORES_LARGE;
    }
    prores_head_put(args, bits.at);
    ProresBits picture = {.out = args->out + PRORES_HEAD, .room = PRORES_PICTURE};
    prores_put(&picture, PRORES_PICTURE << 3u, 8u);
    // the size of the picture is below that of the frame
    prores_put(&picture, (unsigned int)(bits.at - PRORES_HEAD), 32u);
    prores_put(&picture, ((slices * down) <= 0xffffu) ? (slices * down) : 0u, 16u);
    prores_put(&picture, PRORES_SLICE_BITS << 4u, 8u);
    *args->size_out = bits.at;
    return PRORES_WRITTEN;
}
