// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8.c: a key frame of VP8 (RFC 6386). The pixels become one plane of luma and two of chroma at half the size. The
// frame goes by macroblocks of 16 by 16 pixels, row by row.
//
// Each macroblock takes the modes that give it the least cost. The cost is the square error of its pixels, and its bits
// times a factor that grows with the step of the quantizer. The choice makes the pixels of the macroblock as a decoder
// makes them, because the next macroblocks predict from those.
//
// After the last macroblock, the count of the branches gives the chances of the tokens. The first partition then has
// the header and the modes, and the second one the tokens
#include "vp8.h"

#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "vp8_internal.h"
#include "vp8_tables.h"

// the pixels of a macroblock across, and of its chroma
#define VP8_MACRO 16u
#define VP8_HALF 8u
// The blocks of a macroblock: 16 of luma, 4 of each chroma, and the one of the first coefficients. `full` of a
// macroblock has a place for each column of blocks: 4 of luma, 2 of each chroma, and that last one
#define VP8_BLOCKS 25u
#define VP8_FIRSTS 24u
#define VP8_FULLS 9u
#define VP8_FULL_FIRSTS 8u
// the bytes of the frame before its first partition, and the bits that the size of that partition has
#define VP8_HEAD_BYTES 10ULL
#define VP8_PART_MOST ((1ULL << 19u) - 1ULL)
// the room round the pixels of a frame that the predictions read: the column to the left, and four pixels to the right
#define VP8_BORDER 32u
// the most size of a level
#define VP8_LEVEL_MOST 2047
// The effort from which the blocks of 4 by 4 have modes. The next one is that from which the choice makes a block in
// each mode
#define VP8_EFFORT_BLOCKS 2u
#define VP8_EFFORT_FULL 5u

// the step of the quantizer for each quality. The cube root of the quality gives it, and a quality near 100 goes faster
static const unsigned char s_steps[VP8_QUALITY_MOST + 1u] = {
    127u, 103u, 97u, 93u, 89u, 86u, 84u, 81u, 79u, 77u, 76u, 74u, 72u, 71u, 69u, 68u, 67u, 66u, 64u, 63u, 62u,
    61u,  60u,  59u, 58u, 57u, 56u, 55u, 54u, 54u, 53u, 52u, 51u, 50u, 50u, 49u, 48u, 47u, 47u, 46u, 45u, 45u,
    44u,  43u,  43u, 42u, 41u, 41u, 40u, 40u, 39u, 38u, 38u, 37u, 37u, 36u, 36u, 35u, 34u, 34u, 33u, 33u, 32u,
    32u,  31u,  31u, 30u, 30u, 29u, 29u, 28u, 28u, 28u, 27u, 27u, 26u, 25u, 24u, 22u, 21u, 20u, 19u, 18u, 16u,
    15u,  14u,  13u, 12u, 11u, 10u, 9u,  8u,  7u,  6u,  5u,  4u,  3u,  3u,  2u,  1u,  0u};
// the places of the coefficients of a block in the order of the tokens
static const unsigned char s_zigzag[16] = {0u, 1u, 4u, 8u, 5u, 2u, 3u, 6u, 9u, 12u, 13u, 10u, 7u, 11u, 14u, 15u};
// the chances of the modes of a key frame: luma, then chroma
static const unsigned char s_luma_modes[4] = {145u, 156u, 163u, 128u};
static const unsigned char s_chroma_modes[3] = {142u, 114u, 183u};
// the mode of a block that a mode of the whole luma stands for
static const unsigned char s_stands[4] = {VP8_BLOCK_DC, VP8_BLOCK_ABOVE, VP8_BLOCK_LEFT, VP8_BLOCK_MOTION};
// The mode of a block as the format puts it: its bits from the first branch on, their count, and the branch of each
typedef struct
{
    unsigned char bits;
    unsigned char count;
    unsigned char branches[7];
} Vp8BlockMode;
static const Vp8BlockMode s_block_modes[VP8_BLOCK_MODES] = {{0u, 1u, {0u}},
                                                            {2u, 2u, {0u, 1u}},
                                                            {6u, 3u, {0u, 1u, 2u}},
                                                            {28u, 5u, {0u, 1u, 2u, 3u, 4u}},
                                                            {30u, 5u, {0u, 1u, 2u, 3u, 6u}},
                                                            {58u, 6u, {0u, 1u, 2u, 3u, 4u, 5u}},
                                                            {59u, 6u, {0u, 1u, 2u, 3u, 4u, 5u}},
                                                            {62u, 6u, {0u, 1u, 2u, 3u, 6u, 7u}},
                                                            {126u, 7u, {0u, 1u, 2u, 3u, 6u, 7u, 8u}},
                                                            {127u, 7u, {0u, 1u, 2u, 3u, 6u, 7u, 8u}}};

// One step of the quantizer. `reciprocal` is 65536 over the step, and `added` goes to a size before the divide
typedef struct
{
    int step;
    int reciprocal;
    int added;
} Vp8Step;

// the steps of a kind of block: its first coefficient, and the others
typedef struct
{
    Vp8Step first;
    Vp8Step rest;
} Vp8Steps;

// A macroblock. `levels` has the levels of its blocks in the order of the tokens. `mode` is the mode of its luma,
// `blocks` those of its blocks, and `chroma` that of its chroma. `empty` is 1 where each level is 0
typedef struct
{
    short levels[VP8_BLOCKS][16];
    unsigned char mode;
    unsigned char chroma;
    unsigned char empty;
    unsigned char blocks[16];
} Vp8Macro;

// a plane: its pixels, and the bytes from a row to the next
typedef struct
{
    unsigned char *pixels;
    unsigned int stride;
} Vp8Plane;

// The work of a frame. `from` holds the planes of the raster, and `made` the planes that a decoder makes. `above` has
// for each column of macroblocks which columns of blocks end in a block with a level, and `left` the same for the rows
typedef struct
{
    unsigned int across;
    unsigned int down;
    unsigned int effort;
    Vp8Plane from[3];
    Vp8Plane made[3];
    Vp8Macro *macros;
    unsigned char *above;
    unsigned char left[VP8_FULLS];
    Vp8Steps luma;
    Vp8Steps firsts;
    Vp8Steps chroma;
    unsigned int step;
    unsigned int factor;
    unsigned int near_factor;
    Vp8Chances chances;
    Vp8Ways ways;
    unsigned short prices[257];
} Vp8Work;

// a macroblock in work: its place, its levels, and the pixels of the frame at its first pixel
typedef struct
{
    Vp8Work *work;
    Vp8Macro *macro;
    unsigned int x;
    unsigned int y;
    unsigned char *above;
    unsigned char guess[VP8_MACRO * VP8_MACRO];
    unsigned char kept[VP8_MACRO * VP8_MACRO];
} Vp8Place;

// the square error of the `side` by `side` pixels at `one` and at `other`
static unsigned int vp8_error(const unsigned char *one, unsigned int one_stride, const unsigned char *other,
                              unsigned int other_stride, unsigned int side)
{
    unsigned int sum = 0u;
    for (unsigned int y = 0u; y < side; y += 1u)
    {
        const unsigned char *const row = &one[(unsigned long long)y * one_stride];
        const unsigned char *const line = &other[(unsigned long long)y * other_stride];
        for (unsigned int x = 0u; x < side; x += 1u)
        {
            // both are bytes
            const int apart = (int)row[x] - (int)line[x];
            // a square is above 0
            sum += (unsigned int)(apart * apart);
        }
    }
    return sum;
}

// a step of the quantizer, whose sizes round up from `share` of 256 below the step
static Vp8Step vp8_step(unsigned int step, unsigned int share)
{
    // a step is 4 to 440
    const int size = (int)step;
    return (Vp8Step){.step = size,
                     .reciprocal = (65536 + size - 1) / size,
                     // the share is at most half of the step
                     .added = (int)((step * share) / 256u)};
}

// The coefficients `in` as levels in the order of the tokens into `levels`, from the place `start` on. `back` takes the
// coefficients that a decoder reads. The answer is 1 where a level is not 0
static unsigned int vp8_quantized(const Vp8Steps *steps, const short *in, unsigned int start, short *levels,
                                  short *back)
{
    unsigned int full = 0u;
    for (unsigned int at = start; at < 16u; at += 1u)
    {
        const unsigned int place = s_zigzag[at];
        const Vp8Step *const step = (at == 0u) ? &steps->first : &steps->rest;
        const int value = in[place];
        const int size = (((value < 0) ? -value : value) + step->added) * step->reciprocal / 65536;
        const int kept = (size > VP8_LEVEL_MOST) ? VP8_LEVEL_MOST : size;
        const int level = (value < 0) ? -kept : kept;
        // a level is at most VP8_LEVEL_MOST, and its product is near the coefficient, which a short holds
        levels[at] = (short)level;
        back[place] = (short)(level * step->step);
        full |= (level != 0) ? 1u : 0u;
    }
    return full;
}

// the first pixel of the plane `plane` of the macroblock `place`, in the planes of the raster and in those of the frame
static const unsigned char *vp8_source(const Vp8Place *place, unsigned int plane)
{
    const unsigned int side = (plane == 0u) ? VP8_MACRO : VP8_HALF;
    const Vp8Plane *const from = &place->work->from[plane];
    return from->pixels + ((unsigned long long)place->y * side * from->stride) + ((unsigned long long)place->x * side);
}
static unsigned char *vp8_target(const Vp8Place *place, unsigned int plane)
{
    const unsigned int side = (plane == 0u) ? VP8_MACRO : VP8_HALF;
    const Vp8Plane *const made = &place->work->made[plane];
    return made->pixels + ((unsigned long long)place->y * side * made->stride) + ((unsigned long long)place->x * side);
}

// The mode of a `side` by `side` part whose prediction is nearest to the pixels, over the planes from `first` on,
// `count` of them. `prices` has the bits of each mode in 256ths
static unsigned int vp8_mode_near(Vp8Place *place, unsigned int first, unsigned int count, unsigned int side,
                                  const unsigned int *prices)
{
    unsigned int best = VP8_MODE_DC;
    unsigned long long least = ~0ULL;
    for (unsigned int mode = VP8_MODE_DC; mode <= VP8_MODE_MOTION; mode += 1u)
    {
        unsigned long long cost = (unsigned long long)place->work->near_factor * prices[mode];
        for (unsigned int plane = first; plane < (first + count); plane += 1u)
        {
            const unsigned int stride = place->work->from[plane].stride;
            const unsigned char *const from = vp8_source(place, plane);
            vp8_part_predicted(place->guess, vp8_target(place, plane), place->work->made[plane].stride, side, mode,
                               place->y != 0u, place->x != 0u);
            for (unsigned int y = 0u; y < side; y += 4u)
            {
                for (unsigned int x = 0u; x < side; x += 4u)
                {
                    cost += 256ULL * vp8_difference(from + ((unsigned long long)y * stride) + x, stride,
                                                    &place->guess[(y * VP8_MACRO) + x]);
                }
            }
        }
        best = (cost < least) ? mode : best;
        least = (cost < least) ? cost : least;
    }
    return best;
}

// The bits of the modes of a whole luma and of a chroma, in 256ths
static void vp8_mode_prices(const unsigned short *prices, unsigned int *luma, unsigned int *chroma)
{
    const unsigned int whole = prices[256u - s_luma_modes[0]];
    const unsigned int low = whole + prices[s_luma_modes[1]];
    const unsigned int high = whole + prices[256u - s_luma_modes[1]];
    luma[VP8_MODE_DC] = low + prices[s_luma_modes[2]];
    luma[VP8_MODE_ABOVE] = low + prices[256u - s_luma_modes[2]];
    luma[VP8_MODE_LEFT] = high + prices[s_luma_modes[3]];
    luma[VP8_MODE_MOTION] = high + prices[256u - s_luma_modes[3]];
    chroma[VP8_MODE_DC] = prices[s_chroma_modes[0]];
    const unsigned int other = prices[256u - s_chroma_modes[0]];
    chroma[VP8_MODE_ABOVE] = other + prices[s_chroma_modes[1]];
    const unsigned int last = other + prices[256u - s_chroma_modes[1]];
    chroma[VP8_MODE_LEFT] = last + prices[s_chroma_modes[2]];
    chroma[VP8_MODE_MOTION] = last + prices[256u - s_chroma_modes[2]];
}

// the cost of `error` with `price` bits in 256ths
EMBED_INLINE unsigned long long vp8_cost(const Vp8Work *work, unsigned long long error, unsigned long long price)
{
    return (error * 256ULL) + (work->factor * price);
}

// The luma of the macroblock `place` with one mode for all of it. Its pixels go into `kept`, and its levels into
// `levels`. The answer is its cost
static unsigned long long vp8_whole_made(Vp8Place *place, short (*levels)[16], unsigned int mode, unsigned int price)
{
    Vp8Work *const work = place->work;
    const unsigned char *const from = vp8_source(place, 0u);
    const unsigned int stride = work->from[0].stride;
    vp8_part_predicted(place->guess, vp8_target(place, 0u), work->made[0].stride, VP8_MACRO, mode, place->y != 0u,
                       place->x != 0u);
    short parts[16][16];
    short firsts[16];
    for (unsigned int block = 0u; block < 16u; block += 1u)
    {
        const unsigned int x = 4u * (block % 4u);
        const unsigned int y = 4u * (block / 4u);
        vp8_forward(from + ((unsigned long long)y * stride) + x, stride, &place->guess[(y * VP8_MACRO) + x],
                    parts[block]);
        firsts[block] = parts[block][0];
    }
    short sums[16];
    short back[16] = {0};
    vp8_firsts_forward(firsts, sums);
    (void)vp8_quantized(&work->firsts, sums, 0u, levels[VP8_FIRSTS], back);
    vp8_firsts_backward(back, firsts);
    unsigned int above[4];
    unsigned int left[4];
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        above[at] = place->above[at];
        left[at] = work->left[at];
    }
    unsigned long long bits = price;
    bits += vp8_block_price(work->prices, &work->chances, levels[VP8_FIRSTS], VP8_LUMA_FIRST,
                            (unsigned int)place->above[VP8_FULL_FIRSTS] + work->left[VP8_FULL_FIRSTS]);
    for (unsigned int block = 0u; block < 16u; block += 1u)
    {
        const unsigned int column = block % 4u;
        const unsigned int row = block / 4u;
        short coefficients[16];
        const unsigned int full = vp8_quantized(&work->luma, parts[block], 1u, levels[block], coefficients);
        levels[block][0] = 0;
        coefficients[0] = firsts[block];
        const unsigned int at = (4u * row * VP8_MACRO) + (4u * column);
        vp8_backward(coefficients, &place->guess[at], &place->kept[at], VP8_MACRO);
        bits += vp8_block_price(work->prices, &work->chances, levels[block], VP8_LUMA_REST, above[column] + left[row]);
        above[column] = full;
        left[row] = full;
    }
    return vp8_cost(work, vp8_error(from, stride, place->kept, VP8_MACRO, VP8_MACRO), bits);
}

// the bits of the mode `mode` of a block in 256ths, by the chances `chances`
static unsigned int vp8_block_mode_price(const unsigned short *prices, const unsigned char *chances, unsigned int mode)
{
    const Vp8BlockMode *const put = &s_block_modes[mode];
    unsigned int price = 0u;
    for (unsigned int at = 0u; at < put->count; at += 1u)
    {
        const unsigned int bit = ((unsigned int)put->bits >> (put->count - 1u - at)) & 1u;
        const unsigned int chance = chances[put->branches[at]];
        price += prices[(bit != 0u) ? (256u - chance) : chance];
    }
    return price;
}

// the modes round the block `block` of the macroblock `place`: above it, and to its left
static const unsigned char *vp8_block_chances(const Vp8Place *place, unsigned int block)
{
    const Vp8Macro *const macro = place->macro;
    const unsigned int above = (block >= 4u)      ? macro->blocks[block - 4u]
                               : (place->y != 0u) ? (macro - place->work->across)->blocks[12u + block]
                                                  : VP8_BLOCK_DC;
    const unsigned int left = ((block % 4u) != 0u) ? macro->blocks[block - 1u]
                              : (place->x != 0u)   ? (macro - 1)->blocks[block + 3u]
                                                   : VP8_BLOCK_DC;
    return s_vp8_block_modes[above][left];
}

// the block of luma in work: its pixels in the raster and in the frame, and the pixels beyond those above it
typedef struct
{
    const unsigned char *from;
    unsigned char *to;
    const unsigned char *beyond;
    unsigned int context;
} Vp8Block;

// The block `at` with the mode `mode`: its levels, its pixels into `to` and its cost, with `price` bits for the mode
static unsigned long long vp8_block_made(Vp8Place *place, const Vp8Block *at, unsigned int mode, unsigned int price,
                                         short *levels, unsigned char *to, unsigned int to_stride)
{
    const Vp8Work *const work = place->work;
    unsigned char guess[4u * VP8_MACRO];
    short coefficients[16];
    vp8_block_predicted(guess, at->to, work->made[0].stride, at->beyond, mode);
    vp8_forward(at->from, work->from[0].stride, guess, coefficients);
    (void)vp8_quantized(&work->luma, coefficients, 0u, levels, coefficients);
    vp8_backward(coefficients, guess, to, to_stride);
    const unsigned int bits =
        price + vp8_block_price(work->prices, &work->chances, levels, VP8_LUMA_WHOLE, at->context);
    return vp8_cost(work, vp8_error(at->from, work->from[0].stride, to, to_stride, 4u), bits);
}

// The mode of the block `at`. A full effort makes the block with each mode, and else the nearest prediction wins
static unsigned int vp8_block_mode_picked(Vp8Place *place, const Vp8Block *at, const unsigned char *chances)
{
    const Vp8Work *const work = place->work;
    unsigned int best = VP8_BLOCK_DC;
    unsigned long long least = ~0ULL;
    for (unsigned int mode = 0u; mode < VP8_BLOCK_MODES; mode += 1u)
    {
        const unsigned int price = vp8_block_mode_price(work->prices, chances, mode);
        unsigned long long cost = 0ULL;
        if (work->effort >= VP8_EFFORT_FULL)
        {
            short levels[16];
            unsigned char pixels[16];
            cost = vp8_block_made(place, at, mode, price, levels, pixels, 4u);
        }
        else
        {
            unsigned char guess[4u * VP8_MACRO];
            vp8_block_predicted(guess, at->to, work->made[0].stride, at->beyond, mode);
            cost = ((unsigned long long)work->near_factor * price) +
                   (256ULL * vp8_difference(at->from, work->from[0].stride, guess));
        }
        best = (cost < least) ? mode : best;
        least = (cost < least) ? cost : least;
    }
    return best;
}

// The luma of the macroblock `place` with a mode for each block. The pixels go into the frame, as the next block reads
// them. The answer is its cost, or a cost past `most` where it stopped
static unsigned long long vp8_blocks_made(Vp8Place *place, unsigned long long most)
{
    Vp8Work *const work = place->work;
    Vp8Macro *const macro = place->macro;
    const unsigned int stride = work->made[0].stride;
    unsigned char *const target = vp8_target(place, 0u);
    const unsigned char *const source = vp8_source(place, 0u);
    unsigned int above[4];
    unsigned int left[4];
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        above[at] = place->above[at];
        left[at] = work->left[at];
    }
    unsigned long long cost = vp8_cost(work, 0ULL, work->prices[s_luma_modes[0]]);
    for (unsigned int block = 0u; (block < 16u) && (cost < most); block += 1u)
    {
        const unsigned int column = block % 4u;
        const unsigned int row = block / 4u;
        unsigned char *const to = target + ((unsigned long long)row * 4ULL * stride) + (4u * column);
        // the blocks at the right edge all read the row over the macroblock
        const unsigned char *const beyond = (column == 3u) ? (target - stride + VP8_MACRO) : (to - stride + 4);
        const Vp8Block at = {.from = source + ((unsigned long long)row * 4ULL * work->from[0].stride) + (4u * column),
                             .to = to,
                             .beyond = beyond,
                             .context = above[column] + left[row]};
        const unsigned char *const chances = vp8_block_chances(place, block);
        const unsigned int mode = vp8_block_mode_picked(place, &at, chances);
        // a mode is below VP8_BLOCK_MODES
        macro->blocks[block] = (unsigned char)mode;
        cost += vp8_block_made(place, &at, mode, vp8_block_mode_price(work->prices, chances, mode),
                               macro->levels[block], to, stride);
        unsigned int full = 0u;
        for (unsigned int level = 0u; level < 16u; level += 1u)
        {
            full |= (macro->levels[block][level] != 0) ? 1u : 0u;
        }
        above[column] = full;
        left[row] = full;
    }
    return cost;
}

// the chroma of the macroblock `place` with its nearest mode, its levels, and its pixels in the frame
static void vp8_chroma_made(Vp8Place *place, const unsigned int *prices)
{
    Vp8Work *const work = place->work;
    const unsigned int mode = vp8_mode_near(place, 1u, 2u, VP8_HALF, prices);
    // a mode is below VP8_MODE_BLOCKS
    place->macro->chroma = (unsigned char)mode;
    for (unsigned int plane = 1u; plane < 3u; plane += 1u)
    {
        const unsigned char *const from = vp8_source(place, plane);
        unsigned char *const to = vp8_target(place, plane);
        const unsigned int from_stride = work->from[plane].stride;
        const unsigned int to_stride = work->made[plane].stride;
        vp8_part_predicted(place->guess, to, to_stride, VP8_HALF, mode, place->y != 0u, place->x != 0u);
        for (unsigned int block = 0u; block < 4u; block += 1u)
        {
            const unsigned int x = 4u * (block % 2u);
            const unsigned int y = 4u * (block / 2u);
            const unsigned char *const guess = &place->guess[(y * VP8_MACRO) + x];
            short coefficients[16];
            vp8_forward(from + ((unsigned long long)y * from_stride) + x, from_stride, guess, coefficients);
            (void)vp8_quantized(&work->chroma, coefficients, 0u,
                                place->macro->levels[16u + (4u * (plane - 1u)) + block], coefficients);
            vp8_backward(coefficients, guess, to + ((unsigned long long)y * to_stride) + x, to_stride);
        }
    }
}

// The kinds and the contexts of the blocks of a macroblock, in the order of the tokens. `place` is the place of the
// block in the levels, and `above` and `left` its columns in `full`
typedef struct
{
    unsigned int place;
    unsigned int kind;
    unsigned int above;
    unsigned int left;
} Vp8Part;

// the part `at` of a macroblock in the order of its tokens. `whole` is 1 where its luma has one mode
static Vp8Part vp8_part(unsigned int at, unsigned int whole)
{
    if ((whole != 0u) && (at == 0u))
    {
        return (Vp8Part){VP8_FIRSTS, VP8_LUMA_FIRST, VP8_FULL_FIRSTS, VP8_FULL_FIRSTS};
    }
    const unsigned int block = at - whole;
    if (block < 16u)
    {
        return (Vp8Part){block, (whole != 0u) ? VP8_LUMA_REST : VP8_LUMA_WHOLE, block % 4u, block / 4u};
    }
    const unsigned int start = (block < 20u) ? 4u : 6u;
    return (Vp8Part){block, VP8_CHROMA, start + (block % 2u), start + ((block / 2u) % 2u)};
}

// The tokens of the macroblock `macro` counted where `bits` is EMBED_NULL, and else put. `above` and `left` have what
// the blocks round it left, and take what it leaves. The answer is 1 where a level is not 0
static unsigned int vp8_macro_walked(Vp8Work *work, const Vp8Macro *macro, unsigned char *above, Vp8Bits *bits)
{
    const unsigned int whole = (macro->mode != VP8_MODE_BLOCKS) ? 1u : 0u;
    if (macro->empty != 0u)
    {
        // a macroblock with a mode for each block has no first coefficients, and leaves their place as it is
        const unsigned int bytes = whole ? VP8_FULLS : VP8_FULL_FIRSTS;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = above, .val = 0, .bytes = bytes);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = work->left, .val = 0, .bytes = bytes);
        return 0u;
    }
    unsigned int any = 0u;
    for (unsigned int at = 0u; at < (24u + whole); at += 1u)
    {
        const Vp8Part part = vp8_part(at, whole);
        const unsigned int context = (unsigned int)above[part.above] + work->left[part.left];
        const short *const levels = macro->levels[part.place];
        const unsigned int full = (bits != EMBED_NULL) ? vp8_block_put(bits, &work->chances, levels, part.kind, context)
                                                       : vp8_block_counted(&work->ways, levels, part.kind, context);
        // the answer is 0 or 1
        above[part.above] = (unsigned char)full;
        work->left[part.left] = (unsigned char)full;
        any |= full;
    }
    return any;
}

// 1 where each level of `macro` is 0
static unsigned int vp8_macro_empty(const Vp8Macro *macro)
{
    const unsigned int whole = (macro->mode != VP8_MODE_BLOCKS) ? 1u : 0u;
    const unsigned long long bytes = (24ULL + whole) * EMBED_SIZEOF(macro->levels[0]);
    // the run of the zeros then has all the bytes of the levels
    return (EMBED_CALL(memor.run, MemoriaCfg, .src = macro->levels, .bytes = (embed_word)bytes, .val = 0) == bytes)
               ? 1u
               : 0u;
}

// the modes, the levels and the pixels of the macroblock at `x`, `y`
static void vp8_macro_made(Vp8Work *work, unsigned int x, unsigned int y, const unsigned int *luma,
                           const unsigned int *chroma)
{
    Vp8Macro *const macro = &work->macros[((unsigned long long)y * work->across) + x];
    Vp8Place place = {.work = work, .macro = macro, .x = x, .y = y, .above = &work->above[x * VP8_FULLS]};
    const unsigned int mode = vp8_mode_near(&place, 0u, 1u, VP8_MACRO, luma);
    short whole[VP8_BLOCKS][16];
    const unsigned long long cost = vp8_whole_made(&place, whole, mode, luma[mode]);
    const int blocks = (work->effort >= VP8_EFFORT_BLOCKS) && (vp8_blocks_made(&place, cost) < cost);
    macro->mode = VP8_MODE_BLOCKS;
    if (!blocks)
    {
        // a mode is below VP8_MODE_BLOCKS
        macro->mode = (unsigned char)mode;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = macro->blocks, .val = s_stands[mode], .bytes = 16u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = macro->levels, .src = whole, .bytes = 16u * EMBED_SIZEOF(whole[0]));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = macro->levels[VP8_FIRSTS], .src = whole[VP8_FIRSTS],
                   .bytes = EMBED_SIZEOF(whole[0]));
        unsigned char *const to = vp8_target(&place, 0u);
        for (unsigned int row = 0u; row < VP8_MACRO; row += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to + ((unsigned long long)row * work->made[0].stride),
                       .src = &place.kept[row * VP8_MACRO], .bytes = VP8_MACRO);
        }
    }
    else
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = macro->levels[VP8_FIRSTS], .val = 0,
                   .bytes = EMBED_SIZEOF(macro->levels[0]));
    }
    vp8_chroma_made(&place, chroma);
    // the answer is 0 or 1
    macro->empty = (unsigned char)vp8_macro_empty(macro);
    (void)vp8_macro_walked(work, macro, place.above, EMBED_NULL);
}

// the frame begun again at its first macroblock, with no block round it
static void vp8_contexts_cleared(Vp8Work *work)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work->above, .val = 0, .bytes = (embed_word)work->across * VP8_FULLS);
}

// each macroblock of the frame made, with the count of the branches of its tokens
static void vp8_macros_made(Vp8Work *work)
{
    unsigned int luma[4];
    unsigned int chroma[4];
    vp8_mode_prices(work->prices, luma, chroma);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &work->ways, .val = 0, .bytes = EMBED_SIZEOF(work->ways));
    vp8_contexts_cleared(work);
    const unsigned int stride = work->made[0].stride;
    for (unsigned int y = 0u; y < work->down; y += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = work->left, .val = 0, .bytes = VP8_FULLS);
        for (unsigned int x = 0u; x < work->across; x += 1u)
        {
            vp8_macro_made(work, x, y, luma, chroma);
        }
        // the four pixels past the last row of the macroblocks are its last pixel again
        unsigned char *const last = work->made[0].pixels +
                                    (((((unsigned long long)y + 1ULL) * VP8_MACRO) - 1ULL) * stride) +
                                    ((unsigned long long)work->across * VP8_MACRO);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = last, .val = last[-1], .bytes = 4u);
    }
}

// The chances of the tokens from the count of their branches. The header `bits` says for each chance whether it has a
// new value, and gives it. A new value goes out where it saves more bits than it takes
static void vp8_chances_put(Vp8Work *work, Vp8Bits *bits)
{
    const unsigned int count = VP8_KINDS * VP8_BANDS * VP8_CONTEXTS * VP8_BRANCHES;
    unsigned char *const chances = &work->chances.chances[0][0][0][0];
    const unsigned char *const updates = &s_vp8_updates[0][0][0][0];
    const unsigned int *const ways = &work->ways.ways[0][0][0][0][0];
    const unsigned short *const prices = work->prices;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long zeros = ways[2u * at];
        const unsigned long long ones = ways[(2u * at) + 1u];
        const unsigned long long sum = zeros + ones;
        // the share of the zeros is at most 256
        const unsigned int share = (sum != 0ULL) ? (unsigned int)(((zeros * 256ULL) + (sum / 2ULL)) / sum) : 128u;
        const unsigned int next = (share < 1u) ? 1u : ((share > 255u) ? 255u : share);
        const unsigned int now = chances[at];
        const unsigned long long before = (zeros * prices[now]) + (ones * prices[256u - now]) + prices[updates[at]];
        const unsigned long long after =
            (zeros * prices[next]) + (ones * prices[256u - next]) + prices[256u - updates[at]] + (8ULL * 256ULL);
        const int changes = after < before;
        vp8_bit_put(bits, changes ? 1u : 0u, updates[at]);
        if (changes)
        {
            vp8_number_put(bits, next, 8u);
            // the value is 1 to 255
            chances[at] = (unsigned char)next;
        }
    }
}

// the modes of the macroblock `macro` at `x`, `y` put into the first partition
static void vp8_modes_put(Vp8Work *work, Vp8Bits *bits, unsigned int x, unsigned int y, unsigned int skip)
{
    Vp8Macro *const macro = &work->macros[((unsigned long long)y * work->across) + x];
    const Vp8Place place = {.work = work, .macro = macro, .x = x, .y = y};
    vp8_bit_put(bits, macro->empty, skip);
    const unsigned int whole = (macro->mode != VP8_MODE_BLOCKS) ? 1u : 0u;
    vp8_bit_put(bits, whole, s_luma_modes[0]);
    if (whole != 0u)
    {
        const unsigned int high = macro->mode >> 1u;
        vp8_bit_put(bits, high, s_luma_modes[1]);
        vp8_bit_put(bits, macro->mode & 1u, s_luma_modes[2u + high]);
    }
    for (unsigned int block = 0u; (whole == 0u) && (block < 16u); block += 1u)
    {
        const unsigned char *const chances = vp8_block_chances(&place, block);
        const Vp8BlockMode *const put = &s_block_modes[macro->blocks[block]];
        for (unsigned int at = 0u; at < put->count; at += 1u)
        {
            vp8_bit_put(bits, ((unsigned int)put->bits >> (put->count - 1u - at)) & 1u, chances[put->branches[at]]);
        }
    }
    vp8_bit_put(bits, (macro->chroma != VP8_MODE_DC) ? 1u : 0u, s_chroma_modes[0]);
    if (macro->chroma != VP8_MODE_DC)
    {
        vp8_bit_put(bits, (macro->chroma != VP8_MODE_ABOVE) ? 1u : 0u, s_chroma_modes[1]);
    }
    if (macro->chroma >= VP8_MODE_LEFT)
    {
        vp8_bit_put(bits, (macro->chroma == VP8_MODE_MOTION) ? 1u : 0u, s_chroma_modes[2]);
    }
}

// the first partition: the header of the frame, then the modes of each macroblock
static void vp8_first_put(Vp8Work *work, Vp8Bits *bits)
{
    const unsigned int count = work->across * work->down;
    unsigned int full = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        full += 1u - work->macros[at].empty;
    }
    // the filter of the edges is as strong as a quarter of the step, and a little more
    const unsigned int strength = ((unsigned int)(s_vp8_ac[work->step] / 4u) * 300u) / 256u;
    const unsigned int level = (strength < 2u) ? 0u : ((strength > 63u) ? 63u : strength);
    // the color space and the clamp, no segments, the normal filter, its level, no sharpness, no changes of the filter
    vp8_number_put(bits, 0u, 4u);
    vp8_number_put(bits, level, 6u);
    vp8_number_put(bits, 0u, 4u);
    // one partition of tokens, the step, and no change of the step for any kind of block
    vp8_number_put(bits, 0u, 2u);
    vp8_number_put(bits, work->step, 7u);
    vp8_number_put(bits, 0u, 5u);
    // the chances of this frame are for this frame alone
    vp8_number_put(bits, 0u, 1u);
    vp8_chances_put(work, bits);
    // an empty macroblock says so, and this is the chance that it does not
    const unsigned int share = (unsigned int)(((unsigned long long)full * 256ULL) / count);
    const unsigned int skip = (share < 1u) ? 1u : ((share > 255u) ? 255u : share);
    vp8_number_put(bits, 1u, 1u);
    vp8_number_put(bits, skip, 8u);
    for (unsigned int y = 0u; y < work->down; y += 1u)
    {
        for (unsigned int x = 0u; x < work->across; x += 1u)
        {
            vp8_modes_put(work, bits, x, y, skip);
        }
    }
    vp8_bits_ended(bits);
}

// the second partition: the tokens of each macroblock
static void vp8_second_put(Vp8Work *work, Vp8Bits *bits)
{
    vp8_contexts_cleared(work);
    for (unsigned int y = 0u; y < work->down; y += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = work->left, .val = 0, .bytes = VP8_FULLS);
        for (unsigned int x = 0u; x < work->across; x += 1u)
        {
            (void)vp8_macro_walked(work, &work->macros[((unsigned long long)y * work->across) + x],
                                   &work->above[x * VP8_FULLS], bits);
        }
    }
    vp8_bits_ended(bits);
}

// The luma of the row `y` of the raster, and at each second row its chroma with the row after it. The pixels past the
// raster are its last ones again
static void vp8_row_read(const Vp8Cfg *args, Vp8Work *work, unsigned int y)
{
    const unsigned int width = work->across * VP8_MACRO;
    const unsigned int here = (y < args->height) ? y : (args->height - 1u);
    const unsigned int next = ((here + 1u) < args->height) ? (here + 1u) : here;
    const Color *const row = &args->raster->pixels[(unsigned long long)here * args->raster->width];
    const Color *const below = &args->raster->pixels[(unsigned long long)next * args->raster->width];
    unsigned char *const luma = &work->from[0].pixels[(unsigned long long)y * work->from[0].stride];
    for (unsigned int x = 0u; x < width; x += 1u)
    {
        const Color pixel = row[(x < args->width) ? x : (args->width - 1u)];
        // the parts of luma of BT.601 in 65536ths, from 16 to 235
        const unsigned int value =
            (16839u * RED_OF(pixel)) + (33059u * GREEN_OF(pixel)) + (6420u * BLUE_OF(pixel)) + (16u << 16u) + 32768u;
        luma[x] = (unsigned char)(value >> 16u);
    }
    if ((y & 1u) != 0u)
    {
        return;
    }
    unsigned char *const blue = &work->from[1].pixels[(unsigned long long)(y / 2u) * work->from[1].stride];
    unsigned char *const red = &work->from[2].pixels[(unsigned long long)(y / 2u) * work->from[2].stride];
    for (unsigned int x = 0u; x < width; x += 2u)
    {
        const unsigned int one = (x < args->width) ? x : (args->width - 1u);
        const unsigned int two = ((x + 1u) < args->width) ? (x + 1u) : (args->width - 1u);
        const Color pixels[4] = {row[one], row[two], below[one], below[two]};
        int sums[3] = {0, 0, 0};
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            // each channel is a byte
            sums[0] += (int)RED_OF(pixels[at]);
            sums[1] += (int)GREEN_OF(pixels[at]);
            sums[2] += (int)BLUE_OF(pixels[at]);
        }
        // the parts of chroma of BT.601 in 262144ths, from 16 to 240 round 128
        const int middle = (128 << 18) + (1 << 17);
        const int blues = (-9719 * sums[0]) - (19081 * sums[1]) + (28800 * sums[2]) + middle;
        const int reds = (28800 * sums[0]) - (24116 * sums[1]) - (4684 * sums[2]) + middle;
        blue[x / 2u] = (unsigned char)(blues >> 18);
        red[x / 2u] = (unsigned char)(reds >> 18);
    }
}

// the steps of the quantizer, the factors of the costs and the first chances of `work`
static void vp8_work_begun(Vp8Work *work)
{
    const unsigned int first = s_vp8_dc[work->step];
    const unsigned int rest = s_vp8_ac[work->step];
    const unsigned int second = (rest * 155u) / 100u;
    work->luma = (Vp8Steps){vp8_step(first, 112u), vp8_step(rest, 92u)};
    work->firsts = (Vp8Steps){vp8_step(first * 2u, 112u), vp8_step((second < 8u) ? 8u : second, 100u)};
    work->chroma = (Vp8Steps){vp8_step((first > 132u) ? 132u : first, 112u), vp8_step(rest, 100u)};
    work->factor = (rest * rest * 9u) / 256u;
    work->near_factor = (rest * 96u) / 256u;
    vp8_prices_filled(work->prices);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &work->chances, .src = s_vp8_tokens, .bytes = EMBED_SIZEOF(work->chances));
}

// The plane `plane` that a decoder makes, over `pixels`. The row over it is 127, and the column to its left 129
static void vp8_plane_begun(Vp8Plane *plane, unsigned char *pixels, unsigned int width, unsigned int height)
{
    plane->stride = width + VP8_BORDER;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 127, .bytes = plane->stride);
    plane->pixels = pixels + plane->stride + (VP8_BORDER / 2u);
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        plane->pixels[((unsigned long long)y * plane->stride) - 1ULL] = 129u;
    }
}

unsigned long long vp8_bound(const Vp8Cfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > VP8_SIDE) || (args->height > VP8_SIDE))
    {
        return 0ULL;
    }
    // one and a half values for each pixel, each two bytes at most
    const unsigned long long across = (args->width + VP8_MACRO - 1u) / VP8_MACRO;
    const unsigned long long down = (args->height + VP8_MACRO - 1u) / VP8_MACRO;
    return (across * down * VP8_MACRO * VP8_MACRO * 3ULL) + 8192ULL;
}

// The head of the frame at `out`: a key frame that shows, the bytes of its first partition, and its size
static void vp8_head_put(const Vp8Cfg *args, unsigned long long first)
{
    unsigned char *const out = args->out;
    // the size of the partition has 19 bits after the 5 bits of the kind of the frame
    const unsigned int tag = (1u << 4u) | ((unsigned int)first << 5u);
    out[0] = (unsigned char)(tag & 255u);
    out[1] = (unsigned char)((tag >> 8u) & 255u);
    out[2] = (unsigned char)((tag >> 16u) & 255u);
    out[3] = 0x9du;
    out[4] = 0x01u;
    out[5] = 0x2au;
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out + 6u, .val = args->width, .width = MMGR_ENDIAN_16);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out + 8u, .val = args->height, .width = MMGR_ENDIAN_16);
}

unsigned int vp8_frame(const Vp8Cfg *args)
{
    if ((vp8_bound(args) == 0ULL) || (args->quality > VP8_QUALITY_MOST) || (args->effort > VP8_EFFORT_MOST))
    {
        return VP8_RANGE;
    }
    if (args->room < VP8_HEAD_BYTES)
    {
        return VP8_LARGE;
    }
    const unsigned int across = (args->width + VP8_MACRO - 1u) / VP8_MACRO;
    const unsigned int down = (args->height + VP8_MACRO - 1u) / VP8_MACRO;
    const unsigned int width = across * VP8_MACRO;
    const unsigned int height = down * VP8_MACRO;
    // the work and the macroblocks, then the planes of the raster, the planes of a decoder, and the contexts
    const unsigned long long macros = (unsigned long long)across * down * EMBED_SIZEOF(Vp8Macro);
    const unsigned long long from = ((unsigned long long)width * height * 3ULL) / 2ULL;
    const unsigned long long made_luma = ((unsigned long long)width + VP8_BORDER) * (height + 1ULL);
    const unsigned long long made_chroma = ((width / 2ULL) + VP8_BORDER) * ((height / 2ULL) + 1ULL);
    const unsigned long long bytes = EMBED_SIZEOF(Vp8Work) + macros + from + made_luma + (2ULL * made_chroma) +
                                     ((unsigned long long)across * VP8_FULLS);
    // a side is at most 16383, and the bytes fit a size
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc((embed_word)bytes, args->owner);
    if (cell == EMBED_NULL)
    {
        return VP8_NO_CELL;
    }
    // the cell starts at a multiple of the widest type, and the macroblocks hold whole shorts
    Vp8Work *const work = (Vp8Work *)(void *)cell;
    work->across = across;
    work->down = down;
    work->effort = args->effort;
    work->step = s_steps[args->quality];
    work->macros = (Vp8Macro *)(void *)(cell + EMBED_SIZEOF(Vp8Work));
    unsigned char *next = cell + EMBED_SIZEOF(Vp8Work) + macros;
    work->from[0] = (Vp8Plane){next, width};
    next += (unsigned long long)width * height;
    work->from[1] = (Vp8Plane){next, width / 2u};
    next += ((unsigned long long)width * height) / 4ULL;
    work->from[2] = (Vp8Plane){next, width / 2u};
    next += ((unsigned long long)width * height) / 4ULL;
    vp8_plane_begun(&work->made[0], next, width, height);
    next += made_luma;
    vp8_plane_begun(&work->made[1], next, width / 2u, height / 2u);
    next += made_chroma;
    vp8_plane_begun(&work->made[2], next, width / 2u, height / 2u);
    next += made_chroma;
    work->above = next;
    vp8_work_begun(work);
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        vp8_row_read(args, work, y);
    }
    vp8_macros_made(work);

    Vp8Bits first;
    vp8_bits_begun(&first, args->out + VP8_HEAD_BYTES, args->room - VP8_HEAD_BYTES);
    vp8_first_put(work, &first);
    Vp8Bits second;
    vp8_bits_begun(&second, first.out + first.at, first.room - first.at);
    vp8_second_put(work, &second);
    g_platform_guard->buf_release(cell, args->owner);
    if (first.overflow || second.overflow || (first.at > VP8_PART_MOST))
    {
        return VP8_LARGE;
    }
    vp8_head_put(args, first.at);
    *args->size_out = VP8_HEAD_BYTES + first.at + second.at;
    return VP8_WRITTEN;
}
