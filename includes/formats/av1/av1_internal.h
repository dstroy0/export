// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_internal.h: what the sources of the writer of AV1 share. That is the symbols, the transforms, the predictions,
// the tokens and the filter of the edges. The section numbers are those of the specification of the Alliance for Open
// Media
#ifndef AV1_INTERNAL_H
#define AV1_INTERNAL_H
#include "av1.h"
#include "av1_chances.h"
#include "av1_tables.h"

// The width and the height of a block or of a transform are powers of 2: 2 for 4 pixels up to 6 for 64. They are equal,
// or one is the other and one more. The greater one less AV1_LEAST is the place of a transform in the tables
#define AV1_LEAST 2u
#define AV1_BLOCK_LEAST 3u
#define AV1_BLOCK_MOST 6u
#define AV1_SIDE_MOST 64u
#define AV1_SIZES 5u
// the coefficients of a side that a transform of 64 has
#define AV1_CODED 32u
// a unit of the frame has 4 pixels of luma, and a superblock 16 units
#define AV1_UNIT 4u
#define AV1_SUPER 16u
#define AV1_PLANES 3u

// the modes of a prediction from this frame, in the order of the format, and that of chroma from the luma
#define AV1_DC 0u
#define AV1_UP 1u
#define AV1_ACROSS 2u
#define AV1_SMOOTH 9u
#define AV1_SMOOTH_UP 10u
#define AV1_SMOOTH_ACROSS 11u
#define AV1_PAETH 12u
#define AV1_FROM_LUMA 13u
#define AV1_MODES 13u

// The kinds of a transform: the cosines, the sines down, the sines across, the sines both ways, and no transform
#define AV1_COSINES 0u
#define AV1_SINES_DOWN 1u
#define AV1_SINES_ACROSS 2u
#define AV1_SINES 3u
#define AV1_NONE 9u

// a price counts 256ths of a bit
#define AV1_PRICE 256u

// a plane of a frame: its first pixel, and the bytes from a row to the next
typedef struct
{
    unsigned char *pixels;
    unsigned int stride;
} Av1Plane;

// The coder of the symbols of a tile. `low` and `range` are its interval, and `waits` counts the bits over the 15
// lowest that did not go out. `over` is 1 where the bytes passed the room
typedef struct
{
    unsigned char *out;
    unsigned long long room;
    unsigned long long at;
    unsigned long long low;
    unsigned int range;
    unsigned int waits;
    int over;
} Av1Coder;

// a tile begun over the room at `out`
void av1_coder_begun(Av1Coder *coder, unsigned char *out, unsigned long long room);
// the symbol `symbol` of `count` through the chances `row`, which then learn it
void av1_symbol(Av1Coder *coder, unsigned short *row, unsigned int count, unsigned int symbol);
// a symbol of two, whose 0 has the chance `chance` out of 32768
void av1_chance(Av1Coder *coder, unsigned int chance, unsigned int symbol);
// the low `bits` bits of `value`, the high one first, each with an even chance
void av1_literal(Av1Coder *coder, unsigned int value, unsigned int bits);
// the last bits of the tile. The answer is the count of its bytes
unsigned long long av1_coder_ended(Av1Coder *coder);
// the price of the symbol `symbol` through `row`
EMBED_INLINE unsigned int av1_price(const unsigned short *row, unsigned int symbol)
{
    const unsigned int before = (symbol != 0u) ? row[symbol - 1u] : 0u;
    // a chance is at most 32767, as each other value of the row has some of it
    return av1_prices[(((unsigned int)row[symbol] - before) >> 6u) & 511u];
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
// the counts of the rows of `chances` back at 0, as a new frame starts from them
void av1_chances_rested(Av1Chances *chances);

// The bases of the transforms for the writer: the cosines for the sides from 4 to 64, and the sines from 4 to 16. A row
// has the wave of one coefficient times 8192. The sum of its squares stands for 1
typedef struct
{
    short cosines[AV1_SIZES][AV1_SIDE_MOST][AV1_SIDE_MOST];
    short sines[3][16][16];
} Av1Bases;
void av1_bases_made(Av1Bases *bases);
// The coefficients of the differences at `from`, whose rows are AV1_SIDE_MOST apart, for the kind `kind`. They are 8
// times those of a transform that keeps the sum of the squares. A side of 64 gives the first 32 by 32 of them
void av1_forward(const Av1Bases *bases, const short *from, unsigned int wide, unsigned int high, unsigned int kind,
                 int *out);
// The coefficients `in`, after the steps of the quantizer, back into differences and added to the pixels at `to`. The
// arithmetic is that of each reader, bit for bit
void av1_backward(const int *in, unsigned int wide, unsigned int high, unsigned int kind, unsigned char *to,
                  unsigned int stride);
// the lesser of two numbers, and the greater one
EMBED_INLINE unsigned int av1_lesser(unsigned int one, unsigned int other)
{
    return (one < other) ? one : other;
}
EMBED_INLINE unsigned int av1_greater(unsigned int one, unsigned int other)
{
    return (one > other) ? one : other;
}

// The pixels of a block that a prediction starts from. `to` is the first pixel of the block, and `above` and `left` are
// 1 where the tile has pixels there. The frame has `across` columns and `down` rows of the block, and its last pixels
// stand for those past them.
//
// A reader can have pixels past the block too. `right` is 1 where it has those of the row above, to the right of the
// block. `foot` is 1 where it has those of the column to the left, below the block
typedef struct
{
    const unsigned char *to;
    unsigned int stride;
    unsigned int wide;
    unsigned int high;
    int above;
    int left;
    unsigned int across;
    unsigned int down;
    int right;
    int foot;
} Av1Beside;
// A mode with a direction can turn by 3 steps of 3 degrees each way. Such a mode has the symbol of its turn above its
// low 4 bits. The symbol counts from the least turn, and its two low bits are the other way round there. Thus a mode
// with no turn is the mode alone, and each value of the three bits has its place in a row of chances
#define AV1_TURNED(mode_, turn_) ((mode_) | (((unsigned int)((turn_) + 3) ^ 3u) << 4u))
#define AV1_MODE(turned_) ((turned_) & 15u)
EMBED_INLINE unsigned int av1_turn_symbol(unsigned int turned)
{
    return ((turned >> 4u) & 7u) ^ 3u;
}
EMBED_INLINE int av1_turn(unsigned int turned)
{
    // the symbol is 0 to 6
    return (int)av1_turn_symbol(turned) - 3;
}
// 1 where the mode `mode_` has a direction. A mode before the first of them wraps to a great number
#define AV1_HAS_DIRECTION(mode_) (((mode_) - AV1_UP) < (AV1_SMOOTH - AV1_UP))
// the prediction of the mode `mode` with its turn into `out`, whose rows are AV1_SIDE_MOST apart
void av1_predicted(const Av1Beside *beside, unsigned int mode, unsigned char *out);
// the prediction `out` of a chroma with the shape of the luma at `luma` added, times `alpha` eighths
void av1_luma_added(const unsigned char *luma, unsigned int stride, unsigned int wide, unsigned int high, int alpha,
                    unsigned char *out);

// What the coder knows of a transform before its tokens. That is its width and its height, the greater of the two in
// `size`, its kind, and 1 in `chroma` for a chroma.
// The blocks round it give the rows for `empty` and for the sign of the first level. `mode` is the luma mode of its
// block, or AV1_MODES for a block from another frame. With `named` at 1 the kind of the transform goes out too
typedef struct
{
    unsigned int wide;
    unsigned int high;
    unsigned int size;
    unsigned int chroma;
    unsigned int kind;
    unsigned int empty;
    unsigned int sign;
    unsigned int mode;
    unsigned int named;
} Av1Around;

// The tokens of the levels `levels` of a transform. Its last level that is not 0 stands before the place `end` of the
// scan, and `end` is 0 where each level is. The first call puts them. The second gives their price and
// leaves the chances as they are
void av1_tokens_put(Av1Coder *coder, Av1Chances *chances, const Av1Around *around, const short *levels,
                    unsigned int end);
unsigned int av1_tokens_price(Av1Chances *chances, const Av1Around *around, const short *levels, unsigned int end);
// What the levels tell the blocks after them. The low AV1_SUM_BITS bits have their sum, up to 63. Over them, 1 stands
// for a first level below 0 and 2 for one above it
#define AV1_SUM_BITS 6u
unsigned int av1_tokens_sum(const short *levels, unsigned int wide, unsigned int high, unsigned int end);
// the places of the coefficients of a transform in the order of the tokens
const unsigned short *av1_scan(unsigned int wide, unsigned int high);

// What the filter knows of a unit of 8 by 8 pixels. That is the width and the height of its block, and 1 in `stays`
// where its edges have the strength 0
typedef struct
{
    unsigned char wide;
    unsigned char high;
    unsigned char stays;
} Av1Edge;
// the strengths of a frame: the upright edges of the luma, its level ones, and the edges of the two chromas
#define AV1_STRENGTHS 4u
#define AV1_STRENGTH_MOST 63u
// The filter over the rows of units `top` to `bottom` of the plane `plane`, which stand in `out` from its first pixel
// on. `strengths` has that of the upright edges and that of the level ones. `edges` has a row of `across` units for
// each row of the frame
typedef struct
{
    Av1Plane out;
    unsigned int plane;
    unsigned int strengths[2];
    const Av1Edge *edges;
    unsigned int across;
    unsigned int top;
    unsigned int bottom;
} Av1Filter;
// each edge between two units of the rows of `args` filtered, the upright ones first
void av1_filtered(const Av1Filter *args);

#endif
