// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8_bits.c: the boolean coder of VP8 and the tokens of a block, as sections 7 and 13 of RFC 6386 give them.
//
// One walk goes over the tokens of a block. It gives each branch with its place in the table of the chances. The put,
// the count and the price each do their own work with a branch, and the walk is the same for the three
#include "vp8_internal.h"

#include "clz/clz.h"

// an even chance, and the parts of a bit in a price
#define VP8_EVEN 128u
#define VP8_PRICE_BITS 8u
// the works of a walk over the tokens
#define VP8_WALK_PUT 0u
#define VP8_WALK_COUNT 1u
#define VP8_WALK_PRICE 2u
// the coefficients of a block
#define VP8_PLACES 16u

// the band of each place of a block. The last one is past the block
static const unsigned char s_bands[VP8_PLACES + 1u] = {0u, 1u, 2u, 3u, 6u, 4u, 5u, 6u, 6u,
                                                       6u, 6u, 6u, 6u, 6u, 6u, 7u, 0u};
// The ranges of the large levels: the first level of each, its bits, and the chances of the bits
static const unsigned char s_starts[6] = {5u, 7u, 11u, 19u, 35u, 67u};
static const unsigned char s_widths[6] = {1u, 2u, 3u, 4u, 5u, 11u};
static const unsigned char s_extras[6][11] = {{159u},
                                              {165u, 145u},
                                              {173u, 148u, 140u},
                                              {176u, 155u, 140u, 135u},
                                              {180u, 157u, 141u, 134u, 130u},
                                              {254u, 254u, 243u, 230u, 196u, 177u, 153u, 140u, 133u, 130u, 129u}};

// what a walk works with. Each caller gives the members of its own work
typedef struct
{
    unsigned int work;
    Vp8Bits *bits;
    const Vp8Chances *chances;
    Vp8Ways *ways;
    const unsigned short *prices;
    unsigned int kind;
    unsigned int price;
} Vp8Walk;

void vp8_bits_begun(Vp8Bits *bits, unsigned char *out, unsigned long long room)
{
    *bits = (Vp8Bits){.out = out, .room = room, .range = 255u, .count = -24};
}

// One more added to the bytes of the partition. The coder never carries past its first byte
static void vp8_carried(Vp8Bits *bits)
{
    unsigned long long at = bits->at;
    while ((at > 0ULL) && (bits->out[at - 1ULL] == 255u))
    {
        bits->out[at - 1ULL] = 0u;
        at -= 1ULL;
    }
    if (at > 0ULL)
    {
        bits->out[at - 1ULL] += 1u;
    }
}

void vp8_bit_put(Vp8Bits *bits, unsigned int bit, unsigned int chance)
{
    const unsigned int split = 1u + (((bits->range - 1u) * chance) >> 8u);
    bits->low += (bit != 0u) ? split : 0u;
    bits->range = (bit != 0u) ? (bits->range - split) : split;
    // the range goes back to 128 or more. It is 1 to 255, and the count of its zeros in 64 bits is 56 to 63
    unsigned int shift = (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = bits->range) - 56u;
    bits->range <<= shift;
    // a shift is at most 7
    bits->count += (int)shift;
    if (bits->count >= 0)
    {
        // the bits up to the byte, which is 1 or more
        const unsigned int before = shift - (unsigned int)bits->count;
        if (((bits->low << (before - 1u)) & 0x80000000u) != 0u)
        {
            vp8_carried(bits);
        }
        if (bits->at < bits->room)
        {
            // the mask leaves a byte
            bits->out[bits->at] = (unsigned char)((bits->low >> (24u - before)) & 255u);
            bits->at += 1ULL;
        }
        else
        {
            bits->overflow = 1;
        }
        bits->low = (bits->low << before) & 0xffffffu;
        // the count is 0 to 7
        shift = (unsigned int)bits->count;
        bits->count -= 8;
    }
    bits->low <<= shift;
}

void vp8_number_put(Vp8Bits *bits, unsigned int value, unsigned int count)
{
    for (unsigned int bit = count; bit > 0u; bit -= 1u)
    {
        vp8_bit_put(bits, (value >> (bit - 1u)) & 1u, VP8_EVEN);
    }
}

void vp8_bits_ended(Vp8Bits *bits)
{
    // the bits of the interval go out after 32 more
    vp8_number_put(bits, 0u, 32u);
}

void vp8_prices_filled(unsigned short *prices)
{
    prices[0] = 0u;
    for (unsigned int chance = 1u; chance <= 256u; chance += 1u)
    {
        // The logarithm of the chance to the base 2. The top bit gives its whole part, and each square one bit more
        const unsigned int top = 63u - (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = chance);
        unsigned long long part = ((unsigned long long)chance << 16u) >> top;
        unsigned int logarithm = top;
        for (unsigned int bit = 0u; bit < VP8_PRICE_BITS; bit += 1u)
        {
            part = (part * part) >> 16u;
            const unsigned int over = (part >= (2ULL << 16u)) ? 1u : 0u;
            part >>= over;
            logarithm = (logarithm << 1u) | over;
        }
        // the price is at most 8 bits, or 2048
        prices[chance] = (unsigned short)((8u << VP8_PRICE_BITS) - logarithm);
    }
}

// The bit `bit` of the branch `branch` of a walk, at the place of the band `band` and the context `context`
EMBED_INLINE void vp8_branch(Vp8Walk *walk, unsigned int band, unsigned int context, unsigned int branch,
                             unsigned int bit)
{
    if (walk->work == VP8_WALK_COUNT)
    {
        walk->ways->ways[walk->kind][band][context][branch][bit] += 1u;
        return;
    }
    const unsigned int chance = walk->chances->chances[walk->kind][band][context][branch];
    if (walk->work == VP8_WALK_PUT)
    {
        vp8_bit_put(walk->bits, bit, chance);
        return;
    }
    walk->price += walk->prices[(bit != 0u) ? (256u - chance) : chance];
}

// a bit of a walk whose chance does not change
EMBED_INLINE void vp8_plain(Vp8Walk *walk, unsigned int bit, unsigned int chance)
{
    if (walk->work == VP8_WALK_PUT)
    {
        vp8_bit_put(walk->bits, bit, chance);
    }
    else if (walk->work == VP8_WALK_PRICE)
    {
        walk->price += walk->prices[(bit != 0u) ? (256u - chance) : chance];
    }
}

// the branches of a level of 5 or more, after the branch that says so, and its bits
EMBED_INLINE void vp8_large(Vp8Walk *walk, unsigned int band, unsigned int context, unsigned int size)
{
    unsigned int range = 0u;
    if (size < s_starts[2])
    {
        range = (size >= s_starts[1]) ? 1u : 0u;
        vp8_branch(walk, band, context, 6u, 0u);
        vp8_branch(walk, band, context, 7u, range);
    }
    else
    {
        const unsigned int high = (size >= s_starts[4]) ? 1u : 0u;
        const unsigned int more = (size >= s_starts[3u + (2u * high)]) ? 1u : 0u;
        range = 2u + (2u * high) + more;
        vp8_branch(walk, band, context, 6u, 1u);
        vp8_branch(walk, band, context, 8u, high);
        vp8_branch(walk, band, context, 9u + high, more);
    }
    const unsigned int over = size - s_starts[range];
    for (unsigned int bit = 0u; bit < s_widths[range]; bit += 1u)
    {
        vp8_plain(walk, (over >> (s_widths[range] - 1u - bit)) & 1u, s_extras[range][bit]);
    }
}

// The tokens of the block `levels`, each branch through the work of `walk`. The answer is 1 where a level is not 0.
// Each caller has a constant work, and keeps that work alone
EMBED_INLINE unsigned int vp8_walked(Vp8Walk *walk, const short *levels, unsigned int context)
{
    unsigned int place = (walk->kind == VP8_LUMA_REST) ? 1u : 0u;
    unsigned int end = VP8_PLACES;
    while ((end > place) && (levels[end - 1u] == 0))
    {
        end -= 1u;
    }
    if (end == place)
    {
        vp8_branch(walk, s_bands[place], context, 0u, 0u);
        return 0u;
    }
    // no end comes after a level of 0, and its branch then does not go out
    unsigned int ends = 1u;
    while (place < end)
    {
        const unsigned int band = s_bands[place];
        const int level = levels[place];
        // a level is at most 2047 either way
        const unsigned int size = (unsigned int)((level < 0) ? -level : level);
        if (ends != 0u)
        {
            vp8_branch(walk, band, context, 0u, 1u);
        }
        vp8_branch(walk, band, context, 1u, (size != 0u) ? 1u : 0u);
        if (size != 0u)
        {
            vp8_branch(walk, band, context, 2u, (size > 1u) ? 1u : 0u);
        }
        if (size > 1u)
        {
            vp8_branch(walk, band, context, 3u, (size > 4u) ? 1u : 0u);
        }
        if ((size > 1u) && (size < 5u))
        {
            vp8_branch(walk, band, context, 4u, (size > 2u) ? 1u : 0u);
            if (size > 2u)
            {
                vp8_branch(walk, band, context, 5u, (size > 3u) ? 1u : 0u);
            }
        }
        if (size > 4u)
        {
            vp8_large(walk, band, context, size);
        }
        if (size != 0u)
        {
            vp8_plain(walk, (level < 0) ? 1u : 0u, VP8_EVEN);
        }
        ends = (size != 0u) ? 1u : 0u;
        context = (size > 1u) ? 2u : size;
        place += 1u;
    }
    if (place < VP8_PLACES)
    {
        vp8_branch(walk, s_bands[place], context, 0u, 0u);
    }
    return 1u;
}

unsigned int vp8_block_put(Vp8Bits *bits, const Vp8Chances *chances, const short *levels, unsigned int kind,
                           unsigned int context)
{
    Vp8Walk walk = {.work = VP8_WALK_PUT, .bits = bits, .chances = chances, .kind = kind};
    return vp8_walked(&walk, levels, context);
}

unsigned int vp8_block_counted(Vp8Ways *ways, const short *levels, unsigned int kind, unsigned int context)
{
    Vp8Walk walk = {.work = VP8_WALK_COUNT, .ways = ways, .kind = kind};
    return vp8_walked(&walk, levels, context);
}

unsigned int vp8_block_price(const unsigned short *prices, const Vp8Chances *chances, const short *levels,
                             unsigned int kind, unsigned int context)
{
    Vp8Walk walk = {.work = VP8_WALK_PRICE, .prices = prices, .chances = chances, .kind = kind};
    (void)vp8_walked(&walk, levels, context);
    return walk.price;
}
