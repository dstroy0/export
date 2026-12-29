// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_symbols.c: the coder of the symbols of AV1, whose reader is in section 8 of the specification.
//
// The interval of the coder has a range from 32768 to 65535, and a symbol takes its share of it. The bits that no later
// symbol can change go out in bytes. A carry can still go into the bytes before them. After each symbol its row learns:
// the chance of that value rises, and the others fall
#include "av1_internal.h"

#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"

#define AV1_WHOLE 32768u
// the least part of the range that a value has, and the bits of a chance that the coder leaves out
#define AV1_PART_LEAST 4u
#define AV1_CHANCE_SHIFT 6u
// the most counts of a row
#define AV1_COUNT_MOST 32u

void av1_coder_begun(Av1Coder *coder, unsigned char *out, unsigned long long room)
{
    *coder = (Av1Coder){.out = out, .room = room, .range = AV1_WHOLE};
}

// The byte `byte` put after the others. A value above 255 has a carry for them, which is 1 or 2, as the interval can be
// twice as wide as the bits that wait
static void av1_byte_put(Av1Coder *coder, unsigned int byte)
{
    unsigned int carry = byte >> 8u;
    // the first byte never carries out of the tile
    for (unsigned long long at = coder->at; (carry != 0u) && (at > 0ULL); at -= 1ULL)
    {
        const unsigned int sum = coder->out[at - 1ULL] + carry;
        // the mask leaves a byte
        coder->out[at - 1ULL] = (unsigned char)(sum & 255u);
        carry = sum >> 8u;
    }
    if (coder->at < coder->room)
    {
        // the mask leaves a byte
        coder->out[coder->at] = (unsigned char)(byte & 255u);
        coder->at += 1ULL;
    }
    else
    {
        coder->over = 1;
    }
}

// the interval of the coder cut to the part of its range from `from` down to `to`, with its range over 32768 again
static void av1_cut(Av1Coder *coder, unsigned int from, unsigned int to)
{
    coder->low += coder->range - from;
    const unsigned int range = from - to;
    // the range is 1 to 65535, and the count of its zeros in 64 bits is 48 to 63
    const unsigned int shift = (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = range) - 48u;
    coder->range = range << shift;
    coder->low <<= shift;
    coder->waits += shift;
    while (coder->waits >= 8u)
    {
        const unsigned int below = 15u + coder->waits - 8u;
        // ten bits at most, with the carry
        av1_byte_put(coder, (unsigned int)(coder->low >> below));
        coder->low &= (1ULL << below) - 1ULL;
        coder->waits -= 8u;
    }
}

// the part of the range for the values after one whose sum of chances is `sum`, with `after` values after it
EMBED_INLINE unsigned int av1_part(unsigned int range, unsigned int sum, unsigned int after)
{
    const unsigned int chance = (AV1_WHOLE - sum) >> AV1_CHANCE_SHIFT;
    return (((range >> 8u) * chance) >> 1u) + (AV1_PART_LEAST * after);
}

void av1_symbol(Av1Coder *coder, unsigned short *row, unsigned int count, unsigned int symbol)
{
    const unsigned int from = (symbol == 0u) ? coder->range : av1_part(coder->range, row[symbol - 1u], count - symbol);
    av1_cut(coder, from, av1_part(coder->range, row[symbol], count - symbol - 1u));
    // the row learns by a share that gets smaller with its count
    const unsigned int seen = row[count];
    const unsigned int rate =
        3u + ((seen > 15u) ? 1u : 0u) + ((seen > 31u) ? 1u : 0u) + ((count >= 4u) ? 2u : ((count >= 2u) ? 1u : 0u));
    for (unsigned int at = 0u; at < (count - 1u); at += 1u)
    {
        const unsigned int now = row[at];
        // both stay from 0 to 32768
        row[at] = (unsigned short)((at >= symbol) ? (now + ((AV1_WHOLE - now) >> rate)) : (now - (now >> rate)));
    }
    row[count] = (unsigned short)(seen + ((seen < AV1_COUNT_MOST) ? 1u : 0u));
}

void av1_chance(Av1Coder *coder, unsigned int chance, unsigned int symbol)
{
    const unsigned int part = av1_part(coder->range, chance, 1u);
    av1_cut(coder, (symbol == 0u) ? coder->range : part, (symbol == 0u) ? part : 0u);
}

void av1_literal(Av1Coder *coder, unsigned int value, unsigned int bits)
{
    for (unsigned int bit = bits; bit > 0u; bit -= 1u)
    {
        av1_chance(coder, AV1_WHOLE / 2u, (value >> (bit - 1u)) & 1u);
    }
}

unsigned long long av1_coder_ended(Av1Coder *coder)
{
    // A number in the interval whose last bit that is 1 stands right after the bits of the symbols. At most 7 bits
    // wait, and thus one byte has them with that bit
    const unsigned long long mask = 0x3fffULL;
    const unsigned long long last = ((coder->low + mask) & ~mask) | (mask + 1ULL);
    av1_byte_put(coder, (unsigned int)(last >> (7u + coder->waits)));
    return coder->at;
}

// the last number of each row of the struct at `first` back at 0
static void av1_rows_rested(unsigned short *first, const Av1Rows *rows, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        for (unsigned int row = 1u; row <= rows[at].count; row += 1u)
        {
            first[rows[at].first + (row * rows[at].length) - 1u] = 0u;
        }
    }
}

void av1_chances_rested(Av1Chances *chances)
{
    // each struct has shorts alone, one after another
    av1_rows_rested((unsigned short *)(void *)&chances->modes, av1_mode_rows, AV1_MODE_ROWS);
    av1_rows_rested((unsigned short *)(void *)&chances->tokens, av1_token_rows, AV1_TOKEN_ROWS);
}
