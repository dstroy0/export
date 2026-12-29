// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8_internal.h: what the sources of the writer and of the reader of VP8 share. That is the boolean coder, the tokens
// of a block, the predictions, the transforms and the planes of a frame
#ifndef VP8_INTERNAL_H
#define VP8_INTERNAL_H
#include "embed_dispatch_layout.h"
#include "vp8.h"

// the pixels of a macroblock across, and of its chroma
#define VP8_MACRO 16u
#define VP8_HALF 8u
// The blocks of a macroblock: 16 of luma, 4 of each chroma, and the one of the first coefficients. `full` of a
// macroblock has a place for each column of blocks: 4 of luma, 2 of each chroma, and that last one
#define VP8_BLOCKS 25u
#define VP8_FIRSTS 24u
#define VP8_FULLS 9u
#define VP8_FULL_FIRSTS 8u
// the bytes of the frame before its first partition
#define VP8_HEAD_BYTES 10ULL
// the room round the pixels of a frame that the predictions read: the column to the left, and four pixels to the right
#define VP8_BORDER 32u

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

// a plane: its pixels, and the bytes from a row to the next
typedef struct
{
    unsigned char *pixels;
    unsigned int stride;
} Vp8Plane;

// What the filter knows of a macroblock: its strength, 0 for none, and whether the edges inside it have one
typedef struct
{
    unsigned char strength;
    unsigned char inner;
} Vp8Edge;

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

// The reader of a partition. `value` has the bits that wait, the next one at the top, and `count` is their count
// less 8. `at` counts the bytes that went into it, those past the end too, which are 0
typedef struct
{
    const unsigned char *in;
    unsigned long long size;
    unsigned long long at;
    unsigned long long value;
    unsigned int range;
    int count;
} Vp8Reader;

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

// a reader over the `size` bytes at `in`
void vp8_reader_begun(Vp8Reader *reader, const unsigned char *in, unsigned long long size);
// the next bit, whose chance of a 0 is `chance` out of 256
unsigned int vp8_bit_read(Vp8Reader *reader, unsigned int chance);
// the number of the next `count` bits, the highest one first, each with an even chance
unsigned int vp8_number_read(Vp8Reader *reader, unsigned int count);
// whether the reader took more bits than its bytes have
int vp8_reader_past(const Vp8Reader *reader);
// The tokens of a block of the kind `kind`, whose neighbors give the context `context`. Each level times its step goes
// to its place in `out`, which has zeros before the call. The first of `steps` is that of the first coefficient, and
// the second that of the others. The answer is the place after the last token, or the first place for a block with none
unsigned int vp8_block_read(Vp8Reader *reader, const Vp8Chances *chances, unsigned int kind, unsigned int context,
                            const int *steps, short *out);
// the place in a block of each coefficient in the order of the tokens
extern const unsigned char vp8_zigzag[16];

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

// The plane `plane` that a read makes, over `pixels`. The row over it is 127, and the column to its left 129
void vp8_plane_begun(Vp8Plane *plane, unsigned char *pixels, unsigned int width, unsigned int height);
// The edges of the frame of `across` by `down` macroblocks filtered in its three planes. `edges` has the strength of
// each macroblock. Where `simple` is 1, the simple filter goes over luma alone. `inter` is 1 for a
// frame that takes pixels from the one before (vp8_filter.c)
void vp8_filtered(const Vp8Plane *planes, const Vp8Edge *edges, unsigned int across, unsigned int down,
                  unsigned int simple, unsigned int sharpness, unsigned int inter);
// the colors of the three planes into the pixels of `raster`, each one opaque (vp8_colors.c)
void vp8_colored(const Vp8Plane *planes, const Raster *raster);

#endif
