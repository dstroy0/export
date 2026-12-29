// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_write.h: the work of a frame of AV1 and its blocks. The choice of the blocks is in av1_blocks.c, and what a block
// takes from the frame before is in av1_motion.c. Their symbols come from av1_put.c, and the heads from av1_heads.c.
// The frames in a row come from av1_video.c, and their edge filter from av1_strength.c
#ifndef AV1_WRITE_H
#define AV1_WRITE_H
#include "av1_internal.h"

#include "base/system_calls/system_calls.h"

// The ways to the vector of a block: no step, the nearest one of the blocks round it, another one of them, and its own
#define AV1_MOVED_ZERO 0u
#define AV1_MOVED_NEAREST 1u
#define AV1_MOVED_NEAR 2u
#define AV1_MOVED_NEW 3u
// The pixels round each plane of the luma. A vector stays inside them with the pixels that its filter reads
#define AV1_WIDE 96u
// the pixels of the least block, and the count of such blocks in a superblock
#define AV1_LITTLE 8u
#define AV1_LITTLES 64u
// the most values of a palette, and the most palettes that a block tries
#define AV1_COLORS 8u
#define AV1_PALETTES 14u
// the levels of a superblock in its three planes, and the first one of each plane
#define AV1_LEVELS 6144u
#define AV1_LEVELS_LUMA 4096u
#define AV1_LEVELS_CHROMA 1024u
// the places to keep a block while the write tries another one: one for each size, and one for the two kinds
#define AV1_KEPT 5u
// the most tiles of a frame, and the most workers on one
#define AV1_TILES 64u
#define AV1_WORKERS 32u

// the bytes that a worker needs for a strip of the edge filter, in a frame of `across_` units
#define AV1_STRIP_ROOM(across_) ((unsigned long long)(across_) * AV1_LITTLE * 80ULL)

// a step of a block from its place in the frame before, in eighths of a pixel of luma
typedef struct
{
    short y;
    short x;
} Av1Vector;

// What a unit of 8 by 8 pixels tells the blocks after it. `wide` and `high` are those of its block, and `mode` its
// luma mode. `colors` counts the values of the palette of its luma, 0 for none.
// `moved` is 1 where the block comes from the frame before through `vector`, and `how` is then one of AV1_MOVED_*.
// `skip` is 1 where the block has no level
typedef struct
{
    Av1Vector vector;
    unsigned char wide;
    unsigned char high;
    unsigned char mode;
    unsigned char moved;
    unsigned char how;
    unsigned char skip;
    unsigned char colors;
    unsigned char palette[AV1_COLORS];
} Av1Unit;

// A block of the frame. `turned` is its luma mode with its turn, and `chroma_turned` the same for the chroma.
// `chroma` is its chroma mode, and `alphas` the parts of the luma where that is AV1_FROM_LUMA.
// `kind` is the transform of its luma. `near` says which vector of the blocks round it goes with `how`. `ends` has the
// end of the levels of each plane, and `sums` what av1_tokens_sum says about them
typedef struct
{
    Av1Unit unit;
    unsigned char chroma;
    unsigned char turned;
    unsigned char chroma_turned;
    signed char alphas[2];
    unsigned char kind;
    unsigned char near;
    unsigned char sums[AV1_PLANES];
    unsigned short ends[AV1_PLANES];
} Av1Block;

// a block that stays while the write tries another one in its place
typedef struct
{
    Av1Block blocks[2];
    unsigned char pixels[AV1_LEVELS];
    short levels[AV1_LEVELS];
} Av1Kept;
// what the blocks above a square and to its left said about their levels, for each 4 pixels of a plane
typedef struct
{
    unsigned char above[AV1_PLANES][AV1_SUPER];
    unsigned char left[AV1_PLANES][AV1_SUPER];
} Av1Sums;

// one step of the quantizer. `reciprocal` is 2 to the power 24 over the step
typedef struct
{
    unsigned int step;
    unsigned int reciprocal;
} Av1Step;

// a tile: its first pixel and the one after its last one, both ways
typedef struct
{
    unsigned int left;
    unsigned int top;
    unsigned int right;
    unsigned int bottom;
} Av1Tile;

// The tiles of a frame: the count of them across and down, and their size in superblocks. The head has the powers of 2
// for the two counts
typedef struct
{
    unsigned int across;
    unsigned int down;
    unsigned int width;
    unsigned int height;
    unsigned int across_power;
    unsigned int down_power;
    // 1 where the head has a bit that says that there are no more of them
    unsigned int across_open;
    unsigned int down_open;
} Av1Tiles;

// how far a row of superblocks is: the count of those that are whole, and the wake that the row below sleeps on
typedef struct
{
    embed_atomic_u64 done;
    Wake wake;
} Av1Row;

// The work of a video. `width` and `height` are the pixels that show, and `across` and `down` the units of 8 by 8
// pixels. `from` has the planes of the raster. `made` has the planes that a decoder makes, and `last` those of the
// frame before.
//
// `units` has a row of `across` units. `above` has what the last transform of each column says, for each 4 pixels of a
// plane. `blocks` and `levels` have those of each superblock, at the place of their first unit in its order.
//
// `rows` says how far each row of superblocks is. `strips` has the room of each worker for the edge filter. `chances`
// are those that the frame starts with. `inter` is 1 for a frame that takes pixels from the frame before
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int across;
    unsigned int down;
    unsigned int rate;
    unsigned int effort;
    unsigned int step;
    unsigned int started;
    unsigned int inter;
    unsigned int factor;
    unsigned int near_factor;
    Av1Step first;
    Av1Step rest;
    unsigned int strengths[AV1_STRENGTHS];
    unsigned int workers_count;
    Av1Tiles tiles;
    Av1Plane from[AV1_PLANES];
    Av1Plane made[AV1_PLANES];
    Av1Plane last[AV1_PLANES];
    Av1Unit *units;
    Av1Edge *edges;
    unsigned char *above[AV1_PLANES];
    Av1Block *blocks;
    short *levels;
    Av1Row *rows;
    struct Av1Worker *workers;
    unsigned char *strips;
    Av1Chances chances;
    Av1Bases bases;
} Av1Work;

// A worker on the superblocks of a tile. The choice of the blocks reads the chances of the frame, and the symbols go
// through `coder` with chances that learn. `blocks` and `levels` are those of the superblock in work. `left` has what
// the last transform of each row says. `tried` and `kept` have the tries that the choice compares
typedef struct Av1Worker
{
    Av1Work *work;
    Av1Tile tile;
    Av1Chances *chances;
    Av1Coder *coder;
    Av1Block *blocks;
    short *levels;
    unsigned char left[AV1_PLANES][AV1_SUPER];
    short tried[2][AV1_CODED * AV1_CODED];
    Av1Kept kept[AV1_KEPT];
} Av1Worker;

// A block in work: its first pixel, its width and its height. `order` is its place in the superblock, where a block has
// one for each of its units.
// `above` and `left` are 1 where the tile has pixels there
typedef struct
{
    Av1Worker *worker;
    Av1Work *work;
    unsigned int x;
    unsigned int y;
    unsigned int wide;
    unsigned int high;
    unsigned int order;
    // 1 where the block comes from the frame before with no other try
    unsigned int moves;
    int above;
    int left;
} Av1Place;

// 1 where a reader has the block above and to the right of `place`, and 1 where it has the one below and to the left
int av1_corner_ready(const Av1Place *place);
int av1_foot_ready(const Av1Place *place);

// The palettes for the luma of `place` into `units`, which has room for AV1_PALETTES of them. The answer is their count
unsigned int av1_palettes_found(const Av1Place *place, Av1Unit *units);
// the luma of `place` with the palette of `unit`, into `out` as a prediction
void av1_palette_guessed(const Av1Place *place, const Av1Unit *unit, unsigned char *out);
// The palette of `unit` or that it has none, and then the places of the pixels in it. They go to `coder`, or the
// answer is their price where that is EMBED_NULL
unsigned int av1_palette_head_said(const Av1Place *place, Av1Coder *coder, const Av1Unit *unit);
unsigned int av1_palette_pixels_said(const Av1Place *place, Av1Coder *coder, const Av1Unit *unit);
// the price of a block with the mode AV1_DC that has no palette
unsigned int av1_palette_none(const Av1Place *place);

// The vectors of the blocks round a block, the best one first. `rows` has the rows of the chances for the choice among
// them, and the last two members those for the ways to a vector
typedef struct
{
    Av1Vector vectors[8];
    unsigned int weights[8];
    unsigned int rows[8];
    unsigned int count;
    unsigned int new_row;
    unsigned int near_row;
} Av1Near;

// the unit of the block `place`
EMBED_INLINE Av1Unit *av1_unit(const Av1Work *work, unsigned int x, unsigned int y)
{
    return &work->units[((unsigned long long)(y / AV1_LITTLE) * work->across) + (x / AV1_LITTLE)];
}

// the first pixel of the plane `plane` of the block `place` in `planes`
EMBED_INLINE unsigned char *av1_at(const Av1Plane *planes, const Av1Place *place, unsigned int plane)
{
    const unsigned int half = (plane != 0u) ? 1u : 0u;
    return &planes[plane].pixels[((unsigned long long)(place->y >> half) * planes[plane].stride) + (place->x >> half)];
}

// the first level of the plane `plane` of the block at `order` in the superblock
EMBED_INLINE short *av1_levels_at(const Av1Worker *worker, unsigned int order, unsigned int plane)
{
    return (plane == 0u) ? &worker->levels[(unsigned long long)order * AV1_LITTLES]
                         : &worker->levels[AV1_LEVELS_LUMA + ((plane - 1ULL) * AV1_LEVELS_CHROMA) + (order * 16ULL)];
}

// the cost of the square error `error` with `price` 256ths of a bit
EMBED_INLINE unsigned long long av1_cost(const Av1Work *work, unsigned long long error, unsigned long long price)
{
    return (error * 65536ULL) + (work->factor * price);
}

// the block at `x`, `y` of the size `size` both ways, whose first unit has the place `order` in its superblock
Av1Place av1_place(Av1Worker *worker, unsigned int x, unsigned int y, unsigned int size, unsigned int order);
// the ways to cut a square: not at all, into two blocks one over the other, into two side by side, and into four
#define AV1_CUT_NONE 0u
#define AV1_CUT_LEVEL 1u
#define AV1_CUT_UPRIGHT 2u
#define AV1_CUT_FOUR 3u
// the block `part` of the square `square` cut the way `way`, one of the two halves
Av1Place av1_half(const Av1Place *square, unsigned int way, unsigned int part);
// The price of the way `way` to cut `place`. At the edge of the frame, the reader knows a part of it. A way that the
// edge does not leave has the price AV1_NO_WAY
#define AV1_NO_WAY 0xffffffffu
unsigned int av1_cut_price(const Av1Place *place, unsigned int way);
// the row of the chances of a partition of `place`, and the count of its values
unsigned short *av1_split_row(const Av1Place *place, unsigned int *count);
// what stands round the transform of the plane `plane` of `place`, for a block of the luma mode `mode`
void av1_around_found(const Av1Place *place, unsigned int plane, unsigned int mode, unsigned int kind,
                      Av1Around *around);
// the sums of the levels of `block` told to the blocks after it
void av1_sums_told(const Av1Place *place, const Av1Block *block);
// The superblock at `x`, `y` chosen and made in the frame, with its blocks and its levels in the worker
void av1_super_chosen(Av1Worker *worker, unsigned int x, unsigned int y);
// the symbols of the superblock at `x`, `y`
void av1_super_put(Av1Worker *worker, unsigned int x, unsigned int y);

// the row of the chances that a block comes from another frame, and the price of its reference
unsigned short *av1_moved_row(const Av1Place *place);
unsigned int av1_frames_row(const Av1Place *place);
// the vectors of the blocks round `place`
void av1_near_found(const Av1Place *place, Av1Near *near);
// The way of `block` to its vector and the vector. The first call puts them, and the second gives their price
void av1_moved_put(const Av1Place *place, const Av1Near *near, const Av1Block *block);
unsigned int av1_moved_price(const Av1Place *place, const Av1Near *near, const Av1Block *block);
// the pixels of the plane `plane` of `place` in the frame before through `vector`, into rows AV1_SIDE_MOST apart
void av1_moved_guess(const Av1Place *place, unsigned int plane, Av1Vector vector, unsigned char *out);
// the best vectors for `place` into `blocks`, the best one first. The answer is their count, 2 at most
unsigned int av1_moved_searched(const Av1Place *place, const Av1Near *near, Av1Block *blocks);

// The head of the video put into `out`. The answer is the count of its bytes, AV1_SETUP at most
unsigned int av1_video_head(const Av1Work *work, unsigned char *out);
// The head of the frame of `work` put into `out`, up to the first byte of its first tile. `tile_bytes` counts the bytes
// after it. The answer is the count of the bytes of the head, AV1_FRAME_HEAD at most
#define AV1_FRAME_HEAD 128u
unsigned int av1_frame_head(const Av1Work *work, unsigned long long tile_bytes, unsigned char *out);
// the level of the video for the players, and the tiles of a frame
unsigned int av1_level(const Av1Work *work);
void av1_tiles_found(Av1Work *work);

// the strengths of the edge filter that bring the frame nearest to its raster
void av1_strengths_found(Av1Work *work);
// the edges of the frame filtered with its strengths, into the frame that the next one reads
void av1_frame_filtered(Av1Work *work);

#endif
