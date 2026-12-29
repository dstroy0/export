// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8_internal.h: what the sources of the VP8 writer share: the boolean coder, the tokens of a block, the predictions
// and the transforms
#ifndef VP8_INTERNAL_H
#define VP8_INTERNAL_H
#include "embed_dispatch_layout.h"
#include "vp8.h"

// The kinds of a block of coefficients. The first is luma whose own first coefficients went apart, and the second is
// those first coefficients. Then come chroma, and luma with all of its coefficients
#define VP8_LUMA_REST 0u
#define VP8_LUMA_FIRST 1u
#define VP8_CHROMA 2u
#define VP8_LUMA_WHOLE 3u

// The modes of a whole luma or chroma part of a macroblock. The last one gives each block of 4 by 4 a mode of its own
#define VP8_MODE_DC 0u
#define VP8_MODE_ABOVE 1u
#define VP8_MODE_LEFT 2u
#define VP8_MODE_MOTION 3u
#define VP8_MODE_BLOCKS 4u

// the modes of a block of 4 by 4 pixels in the order of the format
#define VP8_BLOCK_DC 0u
#define VP8_BLOCK_MOTION 1u
#define VP8_BLOCK_ABOVE 2u
#define VP8_BLOCK_LEFT 3u
#define VP8_BLOCK_LEFT_DOWN 4u
#define VP8_BLOCK_RIGHT_DOWN 5u
#define VP8_BLOCK_VERTICAL_RIGHT 6u
#define VP8_BLOCK_VERTICAL_LEFT 7u
#define VP8_BLOCK_HORIZONTAL_DOWN 8u
#define VP8_BLOCK_HORIZONTAL_UP 9u

// The writer of a partition through the boolean coder. `low` and `range` are its interval, and `count` the bits to the
// next byte, less 8 times that. `overflow` is 1 where the bytes went past `room`
typedef struct
{
    unsigned char *out;
    unsigned long long room;
    unsigned long long at;
    unsigned int low;
    unsigned int range;
    int count;
    int overflow;
} Vp8Bits;

// the probabilities of the branches of a token, and the count of the two ways of each branch
typedef struct
{
    unsigned char chances[4][8][3][11];
} Vp8Chances;
typedef struct
{
    unsigned int ways[4][8][3][11][2];
} Vp8Ways;

// an empty partition over `out`, of `room` bytes
void vp8_bits_begun(Vp8Bits *bits, unsigned char *out, unsigned long long room);
// the bit `bit`, 0 or 1, whose chance of a 0 is `chance` out of 256
void vp8_bit_put(Vp8Bits *bits, unsigned int bit, unsigned int chance);
// the low `count` bits of `value`, the highest one first, each with an even chance
void vp8_number_put(Vp8Bits *bits, unsigned int value, unsigned int count);
// the last bytes of the partition
void vp8_bits_ended(Vp8Bits *bits);

// The bits of a branch in 256ths, by the chance of the way that it takes, from 1 to 256
void vp8_prices_filled(unsigned short *prices);

// The tokens of the block `levels` of the kind `kind`, whose neighbors give the context `context`. The levels are in
// the order of the zigzag. The first call puts them, the second counts their branches, and the third gives their bits
// in 256ths. The answer of the first two is 1 where a level is not 0
unsigned int vp8_block_put(Vp8Bits *bits, const Vp8Chances *chances, const short *levels, unsigned int kind,
                           unsigned int context);
unsigned int vp8_block_counted(Vp8Ways *ways, const short *levels, unsigned int kind, unsigned int context);
unsigned int vp8_block_price(const unsigned short *prices, const Vp8Chances *chances, const short *levels,
                             unsigned int kind, unsigned int context);

// The prediction of the mode `mode` for the `side` by `side` pixels at `pixel`, 16 for luma and 8 for chroma, into
// `out`. The pixels of the frame lie round `pixel`, each row `stride` after the one before. `above` and `left` are 0
// where the frame has no macroblock there
void vp8_part_predicted(unsigned char *out, const unsigned char *pixel, unsigned int stride, unsigned int side,
                        unsigned int mode, int above, int left);
// The prediction of the mode `mode` for the 4 by 4 pixels at `pixel` into `out`, whose rows are 16 apart. `beyond` is
// the four pixels after those above the block
void vp8_block_predicted(unsigned char *out, const unsigned char *pixel, unsigned int stride,
                         const unsigned char *beyond, unsigned int mode);

// The coefficients of the difference of the 4 by 4 pixels `from` and `guess`, whose rows are 16 apart
void vp8_forward(const unsigned char *from, unsigned int from_stride, const unsigned char *guess, short *out);
// the pixels of `guess` with the difference that the coefficients `in` give, into `to`
void vp8_backward(const short *in, const unsigned char *guess, unsigned char *to, unsigned int to_stride);
// the transform of the 16 first coefficients of a macroblock, and its inverse
void vp8_firsts_forward(const short *in, short *out);
void vp8_firsts_backward(const short *in, short *out);
// The sum of the sizes of the Hadamard transform of the difference of 4 by 4 pixels. It is near the bits that they take
unsigned int vp8_difference(const unsigned char *from, unsigned int from_stride, const unsigned char *guess);

#endif
