// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8_write.h: what the sources of the writer of VP8 share. That is the work of a frame and its macroblocks. A frame
// comes from vp8.c, and a macroblock from the frame before comes from vp8_motion.c. The frames of a video in a row come
// from vp8_video.c
#ifndef VP8_WRITE_H
#define VP8_WRITE_H
#include "vp8_internal.h"

// The ways to the vector of a macroblock: none, the two of the macroblocks round it, and one of its own
#define VP8_MOVED_ZERO 0u
#define VP8_MOVED_NEAREST 1u
#define VP8_MOVED_NEAR 2u
#define VP8_MOVED_NEW 3u
// the chances of a component of a vector
#define VP8_VECTOR_CHANCES 19u
// The pixels round each plane of a video. A vector stays inside them with the pixels that its filter reads
#define VP8_WIDE 48u
// the bytes of a frame before its first partition, where it is not a key frame
#define VP8_TAG_BYTES 3ULL
// the price of a macroblock from this frame in a frame that has few of them, and of one from the frame before
#define VP8_HERE_PRICE 850u
#define VP8_MOVED_PRICE 40u

// a step of a macroblock from its place in the frame before, in quarters of a pixel of luma
typedef struct
{
    short x;
    short y;
} Vp8Vector;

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
// `blocks` those of its blocks, and `chroma` that of its chroma. `empty` is 1 where each level is 0.
//
// `moved` is 1 where the pixels come from the frame before through `vector`, and `how` is then one of VP8_MOVED_*
typedef struct
{
    short levels[VP8_BLOCKS][16];
    unsigned char mode;
    unsigned char chroma;
    unsigned char empty;
    unsigned char blocks[16];
    unsigned char moved;
    unsigned char how;
    Vp8Vector vector;
} Vp8Macro;

// The work of a frame. `from` has the planes of the raster, and `made` the planes that a decoder makes. `above` has
// for each column of macroblocks which columns of blocks end in a block with a level, and `left` the same for the rows.
//
// The members from `video` on are for a video. `video` is 1 there, and `inter` is 1 for a frame that takes pixels from
// the frame before. `before` has the planes of the raster before, and `last` those that a decoder made then. `clear` is
// 1 for each macroblock whose colors do not show. `vectors` has the chances of the two components of a vector, and
// `vector_ways` the count of their branches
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
    unsigned int blocks_price;
    unsigned int video;
    unsigned int inter;
    unsigned int width;
    unsigned int height;
    Vp8Plane before[3];
    Vp8Plane last[3];
    Vp8Edge *edges;
    unsigned char *clear;
    Color *means;
    unsigned char vectors[2][VP8_VECTOR_CHANCES];
    unsigned int vector_ways[2][VP8_VECTOR_CHANCES][2];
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

// What a macroblock takes from the frame before: its cost, its levels and its luma. `settled` is 1 where no other
// choice can do better
typedef struct
{
    unsigned long long cost;
    unsigned int settled;
    unsigned int how;
    Vp8Vector vector;
    short levels[VP8_BLOCKS][16];
    unsigned char kept[VP8_MACRO * VP8_MACRO];
} Vp8Moved;

// the first pixel of the plane `plane` of the macroblock `place`, in the planes of the raster and in those of the frame
const unsigned char *vp8_source(const Vp8Place *place, unsigned int plane);
unsigned char *vp8_target(const Vp8Place *place, unsigned int plane);
// the square error of the `side` by `side` pixels at `one` and at `other`
unsigned int vp8_error(const unsigned char *one, unsigned int one_stride, const unsigned char *other,
                       unsigned int other_stride, unsigned int side);
// The luma of the macroblock `place` over the prediction `guess` of the place. Its pixels go into `kept`, and its
// levels into `levels`. The answer is its cost with `price` bits for its mode, in 256ths
unsigned long long vp8_whole_coded(Vp8Place *place, short (*levels)[16], unsigned int price);
// the chroma `plane` of the macroblock over the prediction `guess` of the place, with its levels and its pixels
void vp8_chroma_coded(Vp8Place *place, unsigned int plane);
// the cost of `error` with `price` bits in 256ths
EMBED_INLINE unsigned long long vp8_cost(const Vp8Work *work, unsigned long long error, unsigned long long price)
{
    return (error * 256ULL) + (work->factor * price);
}

// The best way to take the macroblock `place` from the frame before, into `moved`
void vp8_moved_made(Vp8Place *place, Vp8Moved *moved);
// the chroma of the macroblock `place` through its vector, with its levels and its pixels in the frame
void vp8_moved_chroma(Vp8Place *place);
// The vector of the macroblock `macro` at `x`, `y` put into `bits`. Where `bits` is EMBED_NULL, the call counts the
// branches of the vector
void vp8_moved_put(Vp8Work *work, Vp8Bits *bits, unsigned int x, unsigned int y);
// the chances of the vectors from the count of their branches, put into `bits`
void vp8_vectors_put(Vp8Work *work, Vp8Bits *bits);
// the first chances of the vectors, which each key frame brings back
void vp8_vectors_begun(Vp8Work *work);

// the bytes of the work of a frame of `across` by `down` macroblocks, with those of a video where `video` is 1
unsigned long long vp8_work_bytes(unsigned int across, unsigned int down, unsigned int video);
// The work at `cell` begun for the size, the quality and the effort of `args`
Vp8Work *vp8_work_placed(const Vp8Cfg *args, unsigned char *cell, unsigned int video);
// the steps, the factors and the prices of `work`, and the first chances of a key frame
void vp8_work_begun(Vp8Work *work);
void vp8_chances_begun(Vp8Work *work);
// the planes of the raster of `args` read into `work`
void vp8_raster_read(const Vp8Cfg *args, Vp8Work *work);
// The frame of `work` made and put into the room of `args`. The answer is that of vp8_frame
unsigned int vp8_frame_put(const Vp8Cfg *args, Vp8Work *work);
// the strength of the filter of a frame of `work`
unsigned int vp8_filter_level(const Vp8Work *work);

#endif
