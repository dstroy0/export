// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mpeg4_internal.h: the work of a video of MPEG-4 and its macroblocks. The choice and the levels of each macroblock are
// in mpeg4_blocks.c. Their codes are in mpeg4_put.c with the tables of mpeg4_tables.c, and the frames in a row in
// mpeg4_video.c
#ifndef MPEG4_INTERNAL_H
#define MPEG4_INTERNAL_H
#include "mpeg4.h"

#include "embed_dispatch_layout.h"

#define MPEG4_PLANES 3u
// The pixels of a side of a macroblock and of a block, and the values of a block. A macroblock has four blocks of luma,
// and one of each chroma
#define MPEG4_MACRO 16u
#define MPEG4_SIDE_BLOCK 8u
#define MPEG4_VALUES 64u
#define MPEG4_BLOCKS 6u
// what a neighbor with no coefficients counts for the first coefficient of a block
#define MPEG4_MIDDLE 1024

typedef struct
{
    unsigned char *pixels;
    unsigned int stride;
} Mpeg4Plane;

// A macroblock of the frame. `y` and `x` are its step from the frame before, in halves of a pixel of luma. `intra` is 1
// where it takes nothing from there. `pattern` has a bit for each block that has levels, the first block in the high
// one of six. `age` counts the frames since the macroblock was intra
typedef struct
{
    short y;
    short x;
    unsigned char intra;
    unsigned char pattern;
    unsigned char age;
    unsigned char spare;
} Mpeg4Unit;

// What an intra block tells the blocks right of it and below it. That is its first coefficient as a reader has it, and
// the levels of its first row and of its first column
typedef struct
{
    int first;
    short row[MPEG4_SIDE_BLOCK];
    short column[MPEG4_SIDE_BLOCK];
} Mpeg4Edge;

// the writer of the bits of a frame, the high bit of a byte first. `bits` holds the last `count` bits, 7 at most
// between two puts
typedef struct
{
    unsigned char *out;
    unsigned long long at;
    unsigned long long bits;
    unsigned int count;
} Mpeg4Bits;

// a code of a table: its bits and their count
typedef struct
{
    unsigned short code;
    unsigned char bits;
} Mpeg4Code;

// where the codes of a run start in a table of coefficients, and the most level that it has
typedef struct
{
    unsigned char start;
    unsigned char most;
} Mpeg4Run;

// the codes of the coefficients of a kind of blocks. `runs` has 64 rows for the levels with others after them, and 64
// for the last one of a block. `reach` has the most run of each level, both ways too
typedef struct
{
    const Mpeg4Code *codes;
    const Mpeg4Run *runs;
    const signed char (*reach)[28];
} Mpeg4Codes;

extern const Mpeg4Codes mpeg4_intra_codes;
extern const Mpeg4Codes mpeg4_inter_codes;
// the codes of the halves of a pixel of a vector from 0 to 32, with a last bit for the sign
extern const Mpeg4Code mpeg4_vector_codes[33];
// the codes of the size of a first coefficient, for the luma and for the chroma
extern const Mpeg4Code mpeg4_first_codes[2][13];
// The codes of the kind of a macroblock with the pattern of its chroma. The rows are intra in a key frame, inter, and
// intra in another frame
extern const Mpeg4Code mpeg4_kind_codes[3][4];
// the codes of the pattern of the luma of an intra macroblock. An inter one has them for the other bits
extern const Mpeg4Code mpeg4_pattern_codes[16];
// the three orders of the coefficients: zigzag, across first, and down first
extern const unsigned char mpeg4_orders[3][MPEG4_VALUES];

// The work of a video. `width` and `height` are the even sides of its frames, and `raster_width` and `raster_height`
// those of its rasters. `across` and `down` count the macroblocks. `from` has the planes of the raster. `made` has the
// planes that a reader makes, and `last` those of the frame before.
//
// `units` has a row of `across` macroblocks, and `before` those of the frame before. `levels` has the six blocks of
// each one. `edges` has a row of blocks for each plane, with one more block before each row and one more row before the
// first. `step` is the quantizer. `frame` counts the frames, and `rounding` is the bit of the frame for its half pixels
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int raster_width;
    unsigned int raster_height;
    unsigned int across;
    unsigned int down;
    unsigned int rate;
    unsigned int step;
    unsigned int started;
    unsigned int inter;
    unsigned int rounding;
    unsigned int frame;
    unsigned int second;
    unsigned int workers;
    Mpeg4Plane from[MPEG4_PLANES];
    Mpeg4Plane made[MPEG4_PLANES];
    Mpeg4Plane last[MPEG4_PLANES];
    Mpeg4Unit *units;
    Mpeg4Unit *before;
    short (*levels)[MPEG4_BLOCKS][MPEG4_VALUES];
    Mpeg4Edge *edges[MPEG4_PLANES];
} Mpeg4Work;

// the share of a first coefficient that one level of it stands for, at the quantizer `step`
EMBED_INLINE int mpeg4_scaler(unsigned int block, unsigned int step)
{
    // a quantizer is 1 to 31
    const int now = (int)step;
    if (block >= 4u)
    {
        return (now < 5) ? 8 : ((now < 25) ? ((now + 13) / 2) : (now - 6));
    }
    return (now < 5) ? 8 : ((now < 9) ? (2 * now) : ((now < 25) ? (now + 8) : ((2 * now) - 16)));
}

// The low `count` bits of `value` put, 32 at most. The bits of `value` above them do not count
EMBED_INLINE void mpeg4_put(Mpeg4Bits *line, unsigned long long value, unsigned int count)
{
    line->bits = (line->bits << count) | (value & ((1ULL << count) - 1ULL));
    line->count += count;
    while (line->count >= 8u)
    {
        line->count -= 8u;
        // the cast keeps the whole byte above the bits that wait
        line->out[line->at] = (unsigned char)((line->bits >> line->count) & 255ULL);
        line->at += 1ULL;
    }
}

// a zero and then ones up to a whole byte, as each part of a video ends
EMBED_INLINE void mpeg4_ended(Mpeg4Bits *line)
{
    const unsigned int count = 8u - line->count;
    mpeg4_put(line, (1ULL << (count - 1u)) - 1ULL, count);
}

// The macroblocks of the row `row` chosen, with their levels and with the pixels that a reader makes. No row reads
// another one
void mpeg4_row_chosen(const Mpeg4Work *work, unsigned int row);
// The macroblocks of the frame put with their codes. `reach` says how wide its vectors are, from 1 to 7
void mpeg4_blocks_put(const Mpeg4Work *work, Mpeg4Bits *line, unsigned int reach);

#endif
