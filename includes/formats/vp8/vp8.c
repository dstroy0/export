// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8.c: a frame of VP8 (RFC 6386). An image is one key frame, and vp8_video.c calls the same work for a video. The
// pixels become one plane of luma and two of chroma at half the size. The frame goes by macroblocks of 16 by 16 pixels,
// row by row.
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
#include "vp8_tables.h"
#include "vp8_write.h"

// the bits that the size of the first partition has
#define VP8_PART_MOST ((1ULL << 19u) - 1ULL)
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

// the square error of the `side` by `side` pixels at `one` and at `other`
unsigned int vp8_error(const unsigned char *one, unsigned int one_stride, const unsigned char *other,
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
        const unsigned int place = vp8_zigzag[at];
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
const unsigned char *vp8_source(const Vp8Place *place, unsigned int plane)
{
    const unsigned int side = (plane == 0u) ? VP8_MACRO : VP8_HALF;
    const Vp8Plane *const from = &place->work->from[plane];
    return from->pixels + ((unsigned long long)place->y * side * from->stride) + ((unsigned long long)place->x * side);
}
unsigned char *vp8_target(const Vp8Place *place, unsigned int plane)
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

// the chances of the modes in a frame that takes pixels from the one before (section 16.1)
static const unsigned char s_inter_luma[4] = {112u, 86u, 140u, 37u};
static const unsigned char s_inter_chroma[3] = {162u, 101u, 204u};
static const unsigned char s_inter_blocks[VP8_BLOCK_BRANCHES] = {120u, 90u, 79u, 133u, 87u, 85u, 80u, 111u, 151u};

// the same as vp8_mode_prices for such a frame, whose luma has another tree
static void vp8_inter_prices(Vp8Work *work, unsigned int *luma, unsigned int *chroma)
{
    const unsigned short *const prices = work->prices;
    const unsigned int other = VP8_HERE_PRICE + prices[256u - s_inter_luma[0]];
    const unsigned int low = other + prices[s_inter_luma[1]];
    const unsigned int high = other + prices[256u - s_inter_luma[1]];
    luma[VP8_MODE_DC] = VP8_HERE_PRICE + prices[s_inter_luma[0]];
    luma[VP8_MODE_ABOVE] = low + prices[s_inter_luma[2]];
    luma[VP8_MODE_LEFT] = low + prices[256u - s_inter_luma[2]];
    luma[VP8_MODE_MOTION] = high + prices[s_inter_luma[3]];
    work->blocks_price = high + prices[256u - s_inter_luma[3]];
    chroma[VP8_MODE_DC] = prices[s_inter_chroma[0]];
    chroma[VP8_MODE_ABOVE] = prices[256u - s_inter_chroma[0]] + prices[s_inter_chroma[1]];
    const unsigned int last = prices[256u - s_inter_chroma[0]] + prices[256u - s_inter_chroma[1]];
    chroma[VP8_MODE_LEFT] = last + prices[s_inter_chroma[2]];
    chroma[VP8_MODE_MOTION] = last + prices[256u - s_inter_chroma[2]];
}

// The bits of the modes of a whole luma and of a chroma, in 256ths
static void vp8_mode_prices(Vp8Work *work, unsigned int *luma, unsigned int *chroma)
{
    if (work->inter != 0u)
    {
        vp8_inter_prices(work, luma, chroma);
        return;
    }
    const unsigned short *const prices = work->prices;
    work->blocks_price = prices[s_vp8_luma_modes[0]];
    const unsigned int whole = prices[256u - s_vp8_luma_modes[0]];
    const unsigned int low = whole + prices[s_vp8_luma_modes[1]];
    const unsigned int high = whole + prices[256u - s_vp8_luma_modes[1]];
    luma[VP8_MODE_DC] = low + prices[s_vp8_luma_modes[2]];
    luma[VP8_MODE_ABOVE] = low + prices[256u - s_vp8_luma_modes[2]];
    luma[VP8_MODE_LEFT] = high + prices[s_vp8_luma_modes[3]];
    luma[VP8_MODE_MOTION] = high + prices[256u - s_vp8_luma_modes[3]];
    chroma[VP8_MODE_DC] = prices[s_vp8_chroma_modes[0]];
    const unsigned int other = prices[256u - s_vp8_chroma_modes[0]];
    chroma[VP8_MODE_ABOVE] = other + prices[s_vp8_chroma_modes[1]];
    const unsigned int last = other + prices[256u - s_vp8_chroma_modes[1]];
    chroma[VP8_MODE_LEFT] = last + prices[s_vp8_chroma_modes[2]];
    chroma[VP8_MODE_MOTION] = last + prices[256u - s_vp8_chroma_modes[2]];
}

unsigned long long vp8_whole_coded(Vp8Place *place, short (*levels)[16], unsigned int price)
{
    const Vp8Work *const work = place->work;
    const unsigned char *const from = vp8_source(place, 0u);
    const unsigned int stride = work->from[0].stride;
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

// The luma of the macroblock `place` with one mode for all of it. Its pixels go into `kept`, and its levels into
// `levels`. The answer is its cost
static unsigned long long vp8_whole_made(Vp8Place *place, short (*levels)[16], unsigned int mode, unsigned int price)
{
    vp8_part_predicted(place->guess, vp8_target(place, 0u), place->work->made[0].stride, VP8_MACRO, mode,
                       place->y != 0u, place->x != 0u);
    return vp8_whole_coded(place, levels, price);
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
    if (place->work->inter != 0u)
    {
        // a frame that takes pixels from the one before has one table for all blocks
        return s_inter_blocks;
    }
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
static unsigned long long vp8_block_made(const Vp8Place *place, const Vp8Block *at, unsigned int mode, unsigned int price,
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
static unsigned int vp8_block_mode_picked(const Vp8Place *place, const Vp8Block *at, const unsigned char *chances)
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
    const Vp8Work *const work = place->work;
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
    unsigned long long cost = vp8_cost(work, 0ULL, work->blocks_price);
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

void vp8_chroma_coded(Vp8Place *place, unsigned int plane)
{
    const Vp8Work *const work = place->work;
    const unsigned char *const from = vp8_source(place, plane);
    unsigned char *const to = vp8_target(place, plane);
    const unsigned int from_stride = work->from[plane].stride;
    const unsigned int to_stride = work->made[plane].stride;
    for (unsigned int block = 0u; block < 4u; block += 1u)
    {
        const unsigned int x = 4u * (block % 2u);
        const unsigned int y = 4u * (block / 2u);
        const unsigned char *const guess = &place->guess[(y * VP8_MACRO) + x];
        short coefficients[16];
        vp8_forward(from + ((unsigned long long)y * from_stride) + x, from_stride, guess, coefficients);
        (void)vp8_quantized(&work->chroma, coefficients, 0u, place->macro->levels[16u + (4u * (plane - 1u)) + block],
                            coefficients);
        vp8_backward(coefficients, guess, to + ((unsigned long long)y * to_stride) + x, to_stride);
    }
}

// the chroma of the macroblock `place` with its nearest mode, its levels, and its pixels in the frame
static void vp8_chroma_made(Vp8Place *place, const unsigned int *prices)
{
    const unsigned int mode = vp8_mode_near(place, 1u, 2u, VP8_HALF, prices);
    // a mode is below VP8_MODE_BLOCKS
    place->macro->chroma = (unsigned char)mode;
    for (unsigned int plane = 1u; plane < 3u; plane += 1u)
    {
        vp8_part_predicted(place->guess, vp8_target(place, plane), place->work->made[plane].stride, VP8_HALF, mode,
                           place->y != 0u, place->x != 0u);
        vp8_chroma_coded(place, plane);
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

// the 256 pixels at `kept` put into the frame as the luma of the macroblock `place`
static void vp8_luma_put(const Vp8Place *place, const unsigned char *kept)
{
    unsigned char *const to = vp8_target(place, 0u);
    for (unsigned int row = 0u; row < VP8_MACRO; row += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to + ((unsigned long long)row * place->work->made[0].stride),
                   .src = &kept[row * VP8_MACRO], .bytes = VP8_MACRO);
    }
}

// The macroblock `place` with one mode for its luma: the mode, the 25 blocks `levels`, and the pixels `kept`
static void vp8_whole_taken(const Vp8Place *place, unsigned int mode, short (*levels)[16], const unsigned char *kept)
{
    Vp8Macro *const macro = place->macro;
    // a mode is below VP8_MODE_BLOCKS
    macro->mode = (unsigned char)mode;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = macro->blocks, .val = s_vp8_stands[mode], .bytes = 16u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = macro->levels, .src = levels, .bytes = 16u * EMBED_SIZEOF(levels[0]));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = macro->levels[VP8_FIRSTS], .src = levels[VP8_FIRSTS],
               .bytes = EMBED_SIZEOF(levels[0]));
    vp8_luma_put(place, kept);
}

// A macroblock whose colors do not show, in a frame that takes no pixels from the one before. It has the plain mode and
// no level
static void vp8_clear_made(Vp8Place *place)
{
    Vp8Macro *const macro = place->macro;
    const Vp8Work *const work = place->work;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = macro->levels, .val = 0, .bytes = EMBED_SIZEOF(macro->levels));
    vp8_part_predicted(place->guess, vp8_target(place, 0u), work->made[0].stride, VP8_MACRO, VP8_MODE_DC,
                       place->y != 0u, place->x != 0u);
    vp8_whole_taken(place, VP8_MODE_DC, macro->levels, place->guess);
    macro->chroma = VP8_MODE_DC;
    for (unsigned int plane = 1u; plane < 3u; plane += 1u)
    {
        unsigned char *const to = vp8_target(place, plane);
        vp8_part_predicted(place->guess, to, work->made[plane].stride, VP8_HALF, VP8_MODE_DC, place->y != 0u,
                           place->x != 0u);
        for (unsigned int row = 0u; row < VP8_HALF; row += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to + ((unsigned long long)row * work->made[plane].stride),
                       .src = &place->guess[row * VP8_MACRO], .bytes = VP8_HALF);
        }
    }
}

// The modes, the levels and the pixels of the macroblock `place` from this frame. A cost of `most` or above is no
// better than what the macroblock can take from the frame before. The answer is 0 there, and the caller makes the
// macroblock
static int vp8_here_made(Vp8Place *place, unsigned long long most, const unsigned int *luma, const unsigned int *chroma)
{
    const Vp8Work *const work = place->work;
    Vp8Macro *const macro = place->macro;
    const unsigned int mode = vp8_mode_near(place, 0u, 1u, VP8_MACRO, luma);
    short whole[VP8_BLOCKS][16];
    const unsigned long long cost = vp8_whole_made(place, whole, mode, luma[mode]);
    const unsigned long long least = (cost < most) ? cost : most;
    const int blocks = (work->effort >= VP8_EFFORT_BLOCKS) && (vp8_blocks_made(place, least) < least);
    if (!blocks && (cost >= most))
    {
        return 0;
    }
    macro->mode = VP8_MODE_BLOCKS;
    if (!blocks)
    {
        vp8_whole_taken(place, mode, whole, place->kept);
    }
    else
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = macro->levels[VP8_FIRSTS], .val = 0,
                   .bytes = EMBED_SIZEOF(macro->levels[0]));
    }
    vp8_chroma_made(place, chroma);
    return 1;
}

// the macroblock at `x`, `y` made in the way that costs the least
static void vp8_macro_made(Vp8Work *work, unsigned int x, unsigned int y, const unsigned int *luma,
                           const unsigned int *chroma)
{
    const unsigned long long index = ((unsigned long long)y * work->across) + x;
    Vp8Macro *const macro = &work->macros[index];
    Vp8Place place = {.work = work, .macro = macro, .x = x, .y = y, .above = &work->above[x * VP8_FULLS]};
    Vp8Moved moved = {.cost = ~0ULL};
    if (work->inter != 0u)
    {
        vp8_moved_made(&place, &moved);
    }
    macro->moved = 0u;
    macro->vector = (Vp8Vector){0, 0};
    const int clear = (work->video != 0u) && (work->clear[index] != 0u);
    if ((work->inter == 0u) && clear)
    {
        vp8_clear_made(&place);
    }
    else if ((moved.settled != 0u) || !vp8_here_made(&place, moved.cost, luma, chroma))
    {
        macro->moved = 1u;
        // a way is at most VP8_MOVED_NEW
        macro->how = (unsigned char)moved.how;
        macro->vector = moved.vector;
        vp8_whole_taken(&place, VP8_MODE_DC, moved.levels, moved.kept);
        vp8_moved_chroma(&place);
        vp8_moved_put(work, EMBED_NULL, x, y);
    }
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
    vp8_mode_prices(work, luma, chroma);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &work->ways, .val = 0, .bytes = EMBED_SIZEOF(work->ways));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work->vector_ways, .val = 0, .bytes = EMBED_SIZEOF(work->vector_ways));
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

// the mode `mode` of a luma in a frame that takes pixels from the one before
static void vp8_inter_mode_put(Vp8Bits *bits, unsigned int mode)
{
    vp8_bit_put(bits, (mode != VP8_MODE_DC) ? 1u : 0u, s_inter_luma[0]);
    if (mode != VP8_MODE_DC)
    {
        const unsigned int high = (mode >= VP8_MODE_MOTION) ? 1u : 0u;
        vp8_bit_put(bits, high, s_inter_luma[1]);
        vp8_bit_put(bits, ((mode == VP8_MODE_LEFT) || (mode == VP8_MODE_BLOCKS)) ? 1u : 0u, s_inter_luma[2u + high]);
    }
}

// The modes of the macroblock `macro` at `x`, `y` put into the first partition. `skip` is the chance of a macroblock
// with a level, and `here` that of one with no pixels from the frame before
static void vp8_modes_put(Vp8Work *work, Vp8Bits *bits, unsigned int x, unsigned int y, unsigned int skip,
                          unsigned int here)
{
    Vp8Macro *const macro = &work->macros[((unsigned long long)y * work->across) + x];
    const Vp8Place place = {.work = work, .macro = macro, .x = x, .y = y};
    vp8_bit_put(bits, macro->empty, skip);
    if (work->inter != 0u)
    {
        vp8_bit_put(bits, macro->moved, here);
    }
    if (macro->moved != 0u)
    {
        vp8_moved_put(work, bits, x, y);
        return;
    }
    const unsigned int whole = (macro->mode != VP8_MODE_BLOCKS) ? 1u : 0u;
    const unsigned char *const chroma = (work->inter != 0u) ? s_inter_chroma : s_vp8_chroma_modes;
    if (work->inter != 0u)
    {
        vp8_inter_mode_put(bits, macro->mode);
    }
    else
    {
        vp8_bit_put(bits, whole, s_vp8_luma_modes[0]);
    }
    if ((whole != 0u) && (work->inter == 0u))
    {
        const unsigned int high = macro->mode >> 1u;
        vp8_bit_put(bits, high, s_vp8_luma_modes[1]);
        vp8_bit_put(bits, macro->mode & 1u, s_vp8_luma_modes[2u + high]);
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
    vp8_bit_put(bits, (macro->chroma != VP8_MODE_DC) ? 1u : 0u, chroma[0]);
    if (macro->chroma != VP8_MODE_DC)
    {
        vp8_bit_put(bits, (macro->chroma != VP8_MODE_ABOVE) ? 1u : 0u, chroma[1]);
    }
    if (macro->chroma >= VP8_MODE_LEFT)
    {
        vp8_bit_put(bits, (macro->chroma == VP8_MODE_MOTION) ? 1u : 0u, chroma[2]);
    }
}

// the share `part` of `whole` as a chance out of 256, and the least chance for a whole of 0
static unsigned int vp8_share(unsigned int part, unsigned int whole)
{
    // the part is at most the whole, and the share at most 256
    const unsigned int share = (whole != 0u) ? (unsigned int)(((unsigned long long)part * 256ULL) / whole) : 0u;
    return (share < 1u) ? 1u : ((share > 255u) ? 255u : share);
}

unsigned int vp8_filter_level(const Vp8Work *work)
{
    // the filter of the edges is as strong as a quarter of the step, and a little more
    const unsigned int strength = ((unsigned int)(s_vp8_ac[work->step] / 4u) * 300u) / 256u;
    return (strength < 2u) ? 0u : ((strength > 63u) ? 63u : strength);
}

// The changes of the filter. A macroblock at the same place as in the frame before has no filter. Its pixels went
// through one there, and a filter in each frame would wear them
static void vp8_changes_put(const Vp8Work *work, Vp8Bits *bits)
{
    vp8_number_put(bits, work->inter, 1u);
    if (work->inter == 0u)
    {
        return;
    }
    // new changes: none for the four frames, then 63 less for the second of the four modes
    vp8_number_put(bits, 1u, 1u);
    vp8_number_put(bits, 0u, 5u);
    vp8_number_put(bits, 1u, 1u);
    vp8_number_put(bits, 63u, 6u);
    vp8_number_put(bits, 1u, 1u);
    vp8_number_put(bits, 0u, 2u);
}

// the first partition: the header of the frame, then the modes of each macroblock
static void vp8_first_put(Vp8Work *work, Vp8Bits *bits)
{
    const unsigned int count = work->across * work->down;
    unsigned int full = 0u;
    unsigned int moved = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        full += 1u - work->macros[at].empty;
        moved += work->macros[at].moved;
    }
    if (work->inter == 0u)
    {
        // the color space and the clamp
        vp8_number_put(bits, 0u, 2u);
    }
    // no segments, the normal filter, its level, no sharpness, and its changes
    vp8_number_put(bits, 0u, 2u);
    vp8_number_put(bits, vp8_filter_level(work), 6u);
    vp8_number_put(bits, 0u, 3u);
    vp8_changes_put(work, bits);
    // one partition of tokens, the step, and no change of the step for any kind of block
    vp8_number_put(bits, 0u, 2u);
    vp8_number_put(bits, work->step, 7u);
    vp8_number_put(bits, 0u, 5u);
    if (work->inter != 0u)
    {
        // the two other frames of a decoder stay as they are
        vp8_number_put(bits, 0u, 8u);
    }
    // the chances of an image are for that frame alone, and those of a video stay for the next frame
    vp8_number_put(bits, work->video, 1u);
    if (work->inter != 0u)
    {
        // the next frame takes its pixels from this one
        vp8_number_put(bits, 1u, 1u);
    }
    vp8_chances_put(work, bits);
    // an empty macroblock says so, and this is the chance that it does not
    const unsigned int skip = vp8_share(full, count);
    const unsigned int here = vp8_share(count - moved, count);
    vp8_number_put(bits, 1u, 1u);
    vp8_number_put(bits, skip, 8u);
    if (work->inter != 0u)
    {
        // each macroblock with a vector takes the last frame, and the chances of the modes stay
        vp8_number_put(bits, here, 8u);
        vp8_number_put(bits, 255u, 8u);
        vp8_number_put(bits, 128u, 8u);
        vp8_number_put(bits, 0u, 2u);
        vp8_vectors_put(work, bits);
    }
    for (unsigned int y = 0u; y < work->down; y += 1u)
    {
        for (unsigned int x = 0u; x < work->across; x += 1u)
        {
            vp8_modes_put(work, bits, x, y, skip, here);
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
    if (args->mask != 0u)
    {
        // the alpha goes into the luma as it is, and the chroma stays at its middle
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            luma[x] = (unsigned char)ALPHA_OF(row[(x < args->width) ? x : (args->width - 1u)]);
        }
        return;
    }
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

void vp8_raster_read(const Vp8Cfg *args, Vp8Work *work)
{
    for (unsigned int y = 0u; y < (work->down * VP8_MACRO); y += 1u)
    {
        vp8_row_read(args, work, y);
    }
    for (unsigned int plane = 1u; (args->mask != 0u) && (plane < 3u); plane += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = work->from[plane].pixels, .val = 128,
                   .bytes = (embed_word)work->from[plane].stride * work->down * VP8_HALF);
    }
}

void vp8_work_begun(Vp8Work *work)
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
    vp8_chances_begun(work);
}

void vp8_chances_begun(Vp8Work *work)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &work->chances, .src = s_vp8_tokens, .bytes = EMBED_SIZEOF(work->chances));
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

// The head of the frame at `out`: its kind, that it shows, and the bytes of its first partition. A key frame has its
// size too
static void vp8_head_put(const Vp8Cfg *args, const Vp8Work *work, unsigned long long first)
{
    unsigned char *const out = args->out;
    // the size of the partition has 19 bits after the 5 bits of the kind of the frame
    const unsigned int tag = work->inter | (1u << 4u) | ((unsigned int)first << 5u);
    out[0] = (unsigned char)(tag & 255u);
    out[1] = (unsigned char)((tag >> 8u) & 255u);
    out[2] = (unsigned char)((tag >> 16u) & 255u);
    if (work->inter != 0u)
    {
        return;
    }
    out[3] = 0x9du;
    out[4] = 0x01u;
    out[5] = 0x2au;
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out + 6u, .val = work->width, .width = MMGR_ENDIAN_16);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out + 8u, .val = work->height, .width = MMGR_ENDIAN_16);
}

unsigned int vp8_frame_put(const Vp8Cfg *args, Vp8Work *work)
{
    if (args->room < VP8_HEAD_BYTES)
    {
        return VP8_LARGE;
    }
    const unsigned long long head = (work->inter != 0u) ? VP8_TAG_BYTES : VP8_HEAD_BYTES;
    vp8_macros_made(work);
    Vp8Bits first;
    vp8_bits_begun(&first, args->out + head, args->room - head);
    vp8_first_put(work, &first);
    Vp8Bits second;
    vp8_bits_begun(&second, first.out + first.at, first.room - first.at);
    vp8_second_put(work, &second);
    if (first.overflow || second.overflow || (first.at > VP8_PART_MOST))
    {
        return VP8_LARGE;
    }
    vp8_head_put(args, work, first.at);
    *args->size_out = head + first.at + second.at;
    return VP8_WRITTEN;
}

// the bytes of a plane of `width` by `height` pixels with the border of a video
static unsigned long long vp8_wide_bytes(unsigned int width, unsigned int height)
{
    return ((unsigned long long)width + (2ULL * VP8_WIDE)) * (height + (2ULL * VP8_WIDE));
}

unsigned long long vp8_work_bytes(unsigned int across, unsigned int down, unsigned int video)
{
    const unsigned int width = across * VP8_MACRO;
    const unsigned int height = down * VP8_MACRO;
    const unsigned long long macros = (unsigned long long)across * down;
    // the work, the macroblocks and the contexts, then the planes of the raster
    const unsigned long long from = ((unsigned long long)width * height * 3ULL) / 2ULL;
    const unsigned long long both =
        EMBED_SIZEOF(Vp8Work) + (macros * EMBED_SIZEOF(Vp8Macro)) + from + ((unsigned long long)across * VP8_FULLS);
    if (video != 0u)
    {
        // the planes of the raster before, two frames of a decoder with their borders, and three values a macroblock
        const unsigned long long made =
            vp8_wide_bytes(width, height) + (2ULL * vp8_wide_bytes(width / 2u, height / 2u));
        return both + from + (2ULL * made) + (macros * (EMBED_SIZEOF(Color) + EMBED_SIZEOF(Vp8Edge) + 1ULL));
    }
    return both + (((unsigned long long)width + VP8_BORDER) * (height + 1ULL)) +
           (2ULL * ((width / 2ULL) + VP8_BORDER) * ((height / 2ULL) + 1ULL));
}

// three planes of `width` by `height` with chroma at half the size, side by side at `next`. The answer is the byte
// after them
static unsigned char *vp8_planes_placed(Vp8Plane *planes, unsigned char *next, unsigned int width, unsigned int height)
{
    const unsigned long long luma = (unsigned long long)width * height;
    planes[0] = (Vp8Plane){next, width};
    planes[1] = (Vp8Plane){next + luma, width / 2u};
    planes[2] = (Vp8Plane){next + luma + (luma / 4ULL), width / 2u};
    return next + luma + (luma / 2ULL);
}

// the same with the border of a video round each plane
static unsigned char *vp8_wide_placed(Vp8Plane *planes, unsigned char *next, unsigned int width, unsigned int height)
{
    for (unsigned int plane = 0u; plane < 3u; plane += 1u)
    {
        const unsigned int half = (plane != 0u) ? 1u : 0u;
        const unsigned int stride = (width >> half) + (2u * VP8_WIDE);
        planes[plane] = (Vp8Plane){next + ((unsigned long long)VP8_WIDE * stride) + VP8_WIDE, stride};
        next += vp8_wide_bytes(width >> half, height >> half);
    }
    return next;
}

Vp8Work *vp8_work_placed(const Vp8Cfg *args, unsigned char *cell, unsigned int video)
{
    // the cell starts at a multiple of the widest type, and the macroblocks and the means are whole numbers
    Vp8Work *const work = (Vp8Work *)(void *)cell;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work, .val = 0, .bytes = EMBED_SIZEOF(Vp8Work));
    work->across = (args->width + VP8_MACRO - 1u) / VP8_MACRO;
    work->down = (args->height + VP8_MACRO - 1u) / VP8_MACRO;
    work->width = args->width;
    work->height = args->height;
    work->effort = args->effort;
    work->step = s_steps[args->quality];
    work->video = video;
    const unsigned int width = work->across * VP8_MACRO;
    const unsigned int height = work->down * VP8_MACRO;
    const unsigned long long macros = (unsigned long long)work->across * work->down;
    unsigned char *next = cell + EMBED_SIZEOF(Vp8Work);
    if (video != 0u)
    {
        // the means are the widest of these values, and go first
        work->means = (Color *)(void *)next;
        next += macros * EMBED_SIZEOF(Color);
    }
    work->macros = (Vp8Macro *)(void *)next;
    next += macros * EMBED_SIZEOF(Vp8Macro);
    if (video != 0u)
    {
        work->edges = (Vp8Edge *)(void *)next;
        next += macros * EMBED_SIZEOF(Vp8Edge);
        work->clear = next;
        next += macros;
    }
    work->above = next;
    next += (unsigned long long)work->across * VP8_FULLS;
    next = vp8_planes_placed(work->from, next, width, height);
    if (video != 0u)
    {
        next = vp8_planes_placed(work->before, next, width, height);
        next = vp8_wide_placed(work->made, next, width, height);
        (void)vp8_wide_placed(work->last, next, width, height);
        return work;
    }
    for (unsigned int plane = 0u; plane < 3u; plane += 1u)
    {
        const unsigned int half = (plane != 0u) ? 1u : 0u;
        vp8_plane_begun(&work->made[plane], next, width >> half, height >> half);
        next += ((unsigned long long)(width >> half) + VP8_BORDER) * ((height >> half) + 1ULL);
    }
    return work;
}

unsigned int vp8_frame(const Vp8Cfg *args)
{
    if ((vp8_bound(args) == 0ULL) || (args->quality > VP8_QUALITY_MOST) || (args->effort > VP8_EFFORT_MOST))
    {
        return VP8_RANGE;
    }
    const unsigned int across = (args->width + VP8_MACRO - 1u) / VP8_MACRO;
    const unsigned int down = (args->height + VP8_MACRO - 1u) / VP8_MACRO;
    // a side is at most 16383, and the bytes fit a size
    const embed_word bytes = (embed_word)vp8_work_bytes(across, down, 0u);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (cell == EMBED_NULL)
    {
        return VP8_NO_CELL;
    }
    Vp8Work *const work = vp8_work_placed(args, cell, 0u);
    vp8_work_begun(work);
    vp8_raster_read(args, work);
    const unsigned int answer = vp8_frame_put(args, work);
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
