// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_tokens.c: the coefficients of a transform as symbols, as section 5.11.39 of the specification reads them.
//
// The end of the levels goes out first. Then the levels follow from the last one to the first one, and the levels near
// a place give the chances of its level. The signs and the rests of the high levels come last. One walk puts the
// symbols or adds their prices, and thus the two always agree
#include "av1_internal.h"

#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"

// the levels that the first symbol and the steps after it can say
#define AV1_LEVEL_FIRST 2
#define AV1_LEVEL_SAID 14
#define AV1_LEVEL_STEPS 4u
// a level that the chances of a step still tell apart
#define AV1_LEVEL_SEEN 15
// the levels with a border of 0 to the right and below
#define AV1_LEVEL_STRIDE (AV1_CODED + 2u)
// the sum of the levels that a block tells the next ones, and the bit where its sign starts
#define AV1_SUM_MOST 63u

// the symbols of the kinds: the first row for a block from this frame, and the second one for another block
static const unsigned char s_kinds[2][10] = {{1u, 3u, 4u, 2u, 0u, 0u, 0u, 0u, 0u, 0u},
                                             {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}};
// The first row of the chances of a level by its place, for the first 5 rows and columns. The first table is that of a
// square. Then come those of a transform with more rows, and of one with more columns
static const unsigned char s_places[3][5][5] = {{{0u, 1u, 6u, 6u, 21u},
                                                 {1u, 6u, 6u, 21u, 21u},
                                                 {6u, 6u, 21u, 21u, 21u},
                                                 {6u, 21u, 21u, 21u, 21u},
                                                 {21u, 21u, 21u, 21u, 21u}},
                                                {{0u, 11u, 11u, 11u, 11u},
                                                 {11u, 11u, 11u, 11u, 11u},
                                                 {6u, 6u, 21u, 21u, 21u},
                                                 {6u, 21u, 21u, 21u, 21u},
                                                 {21u, 21u, 21u, 21u, 21u}},
                                                {{0u, 16u, 6u, 6u, 21u},
                                                 {16u, 16u, 6u, 21u, 21u},
                                                 {16u, 16u, 21u, 21u, 21u},
                                                 {16u, 16u, 21u, 21u, 21u},
                                                 {16u, 16u, 21u, 21u, 21u}}};

const unsigned short *av1_scan(unsigned int wide, unsigned int high)
{
    // a transform of 64 has the first 32 waves
    static const unsigned short *const s_scans[4][4] = {{av1_scan_4, av1_scan_4_8, EMBED_NULL, EMBED_NULL},
                                                        {av1_scan_8_4, av1_scan_8, av1_scan_8_16, EMBED_NULL},
                                                        {EMBED_NULL, av1_scan_16_8, av1_scan_16, av1_scan_16_32},
                                                        {EMBED_NULL, EMBED_NULL, av1_scan_32_16, av1_scan_32}};
    return s_scans[av1_lesser(wide, 5u) - AV1_LEAST][av1_lesser(high, 5u) - AV1_LEAST];
}

// the symbol put where there is a coder, else its price
EMBED_INLINE unsigned int av1_said(Av1Coder *coder, unsigned short *row, unsigned int count, unsigned int symbol)
{
    if (coder == EMBED_NULL)
    {
        return av1_price(row, symbol);
    }
    av1_symbol(coder, row, count, symbol);
    return 0u;
}

// `bits` bits of `value` put where there is a coder, else their price
EMBED_INLINE unsigned int av1_bits_said(Av1Coder *coder, unsigned int value, unsigned int bits)
{
    if (coder != EMBED_NULL)
    {
        av1_literal(coder, value, bits);
    }
    return bits * AV1_PRICE;
}

// the count of the bits of `value`, which is not 0
EMBED_INLINE unsigned int av1_bits(unsigned int value)
{
    // the count of the zeros is 32 to 63
    return 64u - (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = value);
}

// the place `end` after the last level that is not 0, for a transform of 2 to the power `twice` coefficients
static unsigned int av1_end_said(Av1Coder *coder, Av1TokenChances *tokens, const Av1Around *around, unsigned int twice,
                                 unsigned int end)
{
    // the ranges of the end are 1, 2, 3 to 4, 5 to 8 and so on
    const unsigned int range = (end < 2u) ? 0u : av1_bits(end - 1u);
    unsigned short *const row = (twice == 4u)   ? tokens->ends_16[around->chroma][0]
                                : (twice == 5u) ? tokens->ends_32[around->chroma][0]
                                : (twice == 6u) ? tokens->ends_64[around->chroma][0]
                                : (twice == 7u) ? tokens->ends_128[around->chroma][0]
                                : (twice == 8u) ? tokens->ends_256[around->chroma][0]
                                : (twice == 9u) ? tokens->ends_512[around->chroma]
                                                : tokens->ends_1024[around->chroma];
    unsigned int price = av1_said(coder, row, twice + 1u, range);
    if (range >= 2u)
    {
        const unsigned int low = range - 2u;
        const unsigned int rest = end - 1u - (1u << (range - 1u));
        price += av1_said(coder, tokens->ends_more[around->size - AV1_LEAST][around->chroma][low], 2u, rest >> low);
        price += av1_bits_said(coder, rest & ((1u << low) - 1u), low);
    }
    return price;
}

// one level of a transform and what stands round it. `near` is its place in the levels with the border
typedef struct
{
    const unsigned char *near;
    unsigned int row;
    unsigned int column;
    int level;
    // 1 for the last level, and which row of its chances it has
    unsigned int last;
    unsigned int last_row;
} Av1Level;

static unsigned int av1_level_said(Av1Coder *coder, Av1TokenChances *tokens, const Av1Around *around,
                                   const Av1Level *level)
{
    const unsigned int size = around->size - AV1_LEAST;
    const unsigned char *const near = level->near;
    const int first = (level->level > AV1_LEVEL_FIRST) ? (AV1_LEVEL_FIRST + 1) : level->level;
    unsigned int price = 0u;
    if (level->last != 0u)
    {
        // the last level is 1 to 3
        price = av1_said(coder, tokens->last[size][around->chroma][level->last_row], 3u, (unsigned int)first - 1u);
    }
    else
    {
        const unsigned int sum = av1_lesser(near[1], 3u) + av1_lesser(near[AV1_LEVEL_STRIDE], 3u) +
                                 av1_lesser(near[AV1_LEVEL_STRIDE + 1u], 3u) + av1_lesser(near[2], 3u) +
                                 av1_lesser(near[2u * AV1_LEVEL_STRIDE], 3u);
        const unsigned int place =
            s_places[(around->wide == around->high) ? 0u : ((around->wide < around->high) ? 1u : 2u)]
                    [av1_lesser(level->row, 4u)][av1_lesser(level->column, 4u)];
        const int start = (level->row + level->column) == 0u;
        const unsigned int row = start ? av1_lesser((sum + 1u) >> 1u, 4u) : (place + av1_lesser((sum + 1u) >> 1u, 4u));
        // a level is not below 0
        price = av1_said(coder, tokens->levels[size][around->chroma][start ? 0u : row], 4u, (unsigned int)first);
    }
    if (level->level <= AV1_LEVEL_FIRST)
    {
        return price;
    }
    const unsigned int sum = near[1] + near[AV1_LEVEL_STRIDE] + near[AV1_LEVEL_STRIDE + 1u];
    const unsigned int first_place =
        ((level->row + level->column) == 0u) ? 0u : (((level->row < 2u) && (level->column < 2u)) ? 7u : 14u);
    unsigned short *const more =
        tokens->more[av1_lesser(size, 3u)][around->chroma][first_place + av1_lesser((sum + 1u) >> 1u, 6u)];
    int left = level->level - (AV1_LEVEL_FIRST + 1);
    for (unsigned int step = 0u; step < AV1_LEVEL_STEPS; step += 1u)
    {
        const int part = (left > 3) ? 3 : left;
        // a part is 0 to 3
        price += av1_said(coder, more, 4u, (unsigned int)part);
        left -= part;
        if (part < 3)
        {
            break;
        }
    }
    return price;
}

// the levels of a transform with their border, each at most AV1_LEVEL_SEEN
static void av1_levels_bordered(const short *levels, const unsigned short *scan, unsigned int end, unsigned int coded,
                                unsigned int rows, unsigned char *out)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .val = 0, .bytes = AV1_LEVEL_STRIDE * (rows + 2u));
    for (unsigned int at = 0u; at < end; at += 1u)
    {
        const unsigned int place = scan[at];
        const int size = (levels[place] < 0) ? -levels[place] : levels[place];
        // the level is at most 15
        out[((place / coded) * AV1_LEVEL_STRIDE) + (place % coded)] =
            (unsigned char)((size > AV1_LEVEL_SEEN) ? AV1_LEVEL_SEEN : size);
    }
}

// the signs of the levels, and the rests of the high ones
static unsigned int av1_signs_said(Av1Coder *coder, Av1TokenChances *tokens, const Av1Around *around,
                                   const short *levels, unsigned int end)
{
    const unsigned short *const scan = av1_scan(around->wide, around->high);
    unsigned int price = 0u;
    for (unsigned int at = 0u; at < end; at += 1u)
    {
        const int level = levels[scan[at]];
        const int size = (level < 0) ? -level : level;
        if (level == 0)
        {
            continue;
        }
        const unsigned int below = (level < 0) ? 1u : 0u;
        price += (at == 0u) ? av1_said(coder, tokens->signs[around->chroma][around->sign], 2u, below)
                            : av1_bits_said(coder, below, 1u);
        if (size > AV1_LEVEL_SAID)
        {
            // a number of n bits goes out as n - 1 zeros and then its bits
            const unsigned int rest = (unsigned int)(size - AV1_LEVEL_SAID);
            const unsigned int bits = av1_bits(rest);
            price += av1_bits_said(coder, 0u, bits - 1u);
            price += av1_bits_said(coder, rest, bits);
        }
    }
    return price;
}

// each symbol of a transform, put or priced
static unsigned int av1_tokens_said(Av1Coder *coder, Av1Chances *chances, const Av1Around *around, const short *levels,
                                    unsigned int end)
{
    Av1TokenChances *const tokens = &chances->tokens;
    unsigned int price =
        av1_said(coder, tokens->empty[around->size - AV1_LEAST][around->empty], 2u, (end == 0u) ? 1u : 0u);
    if (end == 0u)
    {
        return price;
    }
    // the kind of a transform has its chances by the lesser side
    const unsigned int least = av1_lesser(around->wide, around->high) - AV1_LEAST;
    if (around->named != 0u)
    {
        const unsigned int symbol = s_kinds[(around->mode < AV1_MODES) ? 0u : 1u][around->kind];
        price += (around->mode < AV1_MODES) ? av1_said(coder, chances->modes.turned[least][around->mode], 5u, symbol)
                                            : av1_said(coder, chances->modes.turned_moved[least], 2u, symbol);
    }
    const unsigned int coded = 1u << av1_lesser(around->wide, 5u);
    const unsigned int rows = 1u << av1_lesser(around->high, 5u);
    const unsigned short *const scan = av1_scan(around->wide, around->high);
    unsigned char bordered[AV1_LEVEL_STRIDE * AV1_LEVEL_STRIDE];
    av1_levels_bordered(levels, scan, end, coded, rows, bordered);
    price += av1_end_said(coder, tokens, around, av1_lesser(around->wide, 5u) + av1_lesser(around->high, 5u), end);
    for (unsigned int at = end; at > 0u; at -= 1u)
    {
        const unsigned int here = scan[at - 1u];
        const unsigned int row = here / coded;
        const unsigned int column = here % coded;
        const int level = levels[here];
        const unsigned int part = coded * rows;
        const Av1Level one = {.near = &bordered[(row * AV1_LEVEL_STRIDE) + column],
                              .row = row,
                              .column = column,
                              .level = (level < 0) ? -level : level,
                              .last = (at == end) ? 1u : 0u,
                              .last_row = ((at > 1u) ? 1u : 0u) + (((at - 1u) > (part / 8u)) ? 1u : 0u) +
                                          (((at - 1u) > (part / 4u)) ? 1u : 0u)};
        price += av1_level_said(coder, tokens, around, &one);
    }
    return price + av1_signs_said(coder, tokens, around, levels, end);
}

void av1_tokens_put(Av1Coder *coder, Av1Chances *chances, const Av1Around *around, const short *levels,
                    unsigned int end)
{
    (void)av1_tokens_said(coder, chances, around, levels, end);
}

unsigned int av1_tokens_price(Av1Chances *chances, const Av1Around *around, const short *levels, unsigned int end)
{
    return av1_tokens_said(EMBED_NULL, chances, around, levels, end);
}

unsigned int av1_tokens_sum(const short *levels, unsigned int wide, unsigned int high, unsigned int end)
{
    const unsigned short *const scan = av1_scan(wide, high);
    unsigned int sum = 0u;
    for (unsigned int at = 0u; (at < end) && (sum < AV1_SUM_MOST); at += 1u)
    {
        const int level = levels[scan[at]];
        // the size of a level is not below 0
        sum += (unsigned int)((level < 0) ? -level : level);
    }
    const unsigned int sign = ((end == 0u) || (levels[0] == 0)) ? 0u : ((levels[0] < 0) ? 1u : 2u);
    return av1_lesser(sum, AV1_SUM_MOST) | (sign << AV1_SUM_BITS);
}
