// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_heads.c: the head of a video of AV1, the head of each frame, and the setup for a file. Section 5 of the
// specification has the order of the bits. The heads say which tools of the format the writer does not use, and a
// reader then takes no symbol for them
#include "av1_write.h"

#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// the kinds of the parts of a stream that the writer puts, with the bit that says that the size of the part follows
#define AV1_PART_VIDEO 0x0au
#define AV1_PART_FRAME 0x32u
// the tiles of a reader: the most pixels of a side of one, and the most superblocks of its area
#define AV1_TILE_ACROSS 64u
#define AV1_TILE_AREA 2304u
// the colors: the primaries of BT.709, the curve of sRGB, and the matrix of BT.709
#define AV1_COLOR_PRIMARIES 1u
#define AV1_COLOR_CURVE 13u
#define AV1_COLOR_MATRIX 1u

// the bits of a head, the high ones first
typedef struct
{
    unsigned char *out;
    unsigned int at;
} Av1Bits;

static void av1_put(Av1Bits *bits, unsigned int value, unsigned int count)
{
    for (unsigned int bit = count; bit > 0u; bit -= 1u)
    {
        const unsigned int place = bits->at / 8u;
        const unsigned int one = (value >> (bit - 1u)) & 1u;
        // the first bit of a byte clears the others, and the value stays a byte
        bits->out[place] =
            (unsigned char)(((bits->at % 8u) == 0u) ? (one << 7u)
                                                    : (bits->out[place] | (one << (7u - (bits->at % 8u)))));
        bits->at += 1u;
    }
}

// a value with a sign in 7 bits
static void av1_signed_put(Av1Bits *bits, int value)
{
    // the mask leaves 7 bits
    av1_put(bits, (unsigned int)value & 127u, 7u);
}

// zeros up to the next byte. The answer is the count of the bytes
static unsigned int av1_bits_ended(Av1Bits *bits)
{
    while ((bits->at % 8u) != 0u)
    {
        av1_put(bits, 0u, 1u);
    }
    return bits->at / 8u;
}

// `size` in bytes of 7 bits each, the low ones first. The answer is the count of the bytes
static unsigned int av1_size_put(unsigned char *out, unsigned long long size)
{
    unsigned int at = 0u;
    unsigned long long left = size;
    do
    {
        const unsigned int more = (left > 127ULL) ? 128u : 0u;
        // the mask leaves 7 bits, and the other bit says that a byte follows
        out[at] = (unsigned char)(((unsigned int)left & 127u) | more);
        left >>= 7u;
        at += 1u;
    } while (left != 0ULL);
    return at;
}

// the least power of 2 of `unit` that is not below `target`
static unsigned int av1_power(unsigned int unit, unsigned int target)
{
    unsigned int power = 0u;
    while ((unit << power) < target)
    {
        power += 1u;
    }
    return power;
}

void av1_tiles_found(Av1Work *work)
{
    const unsigned int across = (work->across + AV1_LITTLE - 1u) / AV1_LITTLE;
    const unsigned int down = (work->down + AV1_LITTLE - 1u) / AV1_LITTLE;
    const unsigned int least_across = av1_power(AV1_TILE_ACROSS, across);
    const unsigned int most_across = av1_power(1u, (across < AV1_TILES) ? across : AV1_TILES);
    const unsigned int most_down = av1_power(1u, (down < AV1_TILES) ? down : AV1_TILES);
    const unsigned int area = av1_power(AV1_TILE_AREA, across * down);
    const unsigned int least = (least_across > area) ? least_across : area;
    Av1Tiles *const tiles = &work->tiles;
    tiles->across_power = least_across;
    tiles->width = (across + (1u << least_across) - 1u) >> least_across;
    tiles->across = (across + tiles->width - 1u) / tiles->width;
    tiles->down_power = (least > least_across) ? (least - least_across) : 0u;
    tiles->height = (down + (1u << tiles->down_power) - 1u) >> tiles->down_power;
    tiles->down = (down + tiles->height - 1u) / tiles->height;
    tiles->across_open = (least_across < most_across) ? 1u : 0u;
    tiles->down_open = (tiles->down_power < most_down) ? 1u : 0u;
}

unsigned int av1_level(const Av1Work *work)
{
    // each level: its number, its most pixels in a frame, across and down, and its most pixels in a second over 1024
    static const unsigned int s_levels[12][5] = {
        {0u, 147456u, 2048u, 1152u, 4320u},        {1u, 278784u, 2816u, 1584u, 8167u},
        {4u, 665856u, 4352u, 2448u, 19507u},       {5u, 1065024u, 5504u, 3096u, 31202u},
        {8u, 2359296u, 6144u, 3456u, 69120u},      {9u, 2359296u, 6144u, 3456u, 138240u},
        {12u, 8912896u, 8192u, 4352u, 261120u},    {13u, 8912896u, 8192u, 4352u, 522240u},
        {14u, 8912896u, 8192u, 4352u, 1044480u},   {16u, 35651584u, 16384u, 8704u, 1044480u},
        {17u, 35651584u, 16384u, 8704u, 2088960u}, {18u, 35651584u, 16384u, 8704u, 4177920u}};
    const unsigned long long pixels = (unsigned long long)work->width * work->height;
    const unsigned long long second = (pixels * work->rate) / 1024ULL;
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        const unsigned int *const level = s_levels[at];
        if ((pixels <= level[1]) && (work->width <= level[2]) && (work->height <= level[3]) && (second <= level[4]))
        {
            return level[0];
        }
    }
    // a video past each level says so with 31
    return 31u;
}

unsigned int av1_video_head(const Av1Work *work, unsigned char *out)
{
    const unsigned int level = av1_level(work);
    const unsigned int width_bits = av1_power(1u, work->width);
    const unsigned int height_bits = av1_power(1u, work->height);
    Av1Bits bits = {.out = &out[2]};
    // The profile 0, and not a still picture. There is no time in the head, no model of a decoder and no delay. One
    // point of operation has each frame
    av1_put(&bits, 0u, 3u + 1u + 1u + 1u + 1u + 5u);
    av1_put(&bits, 0u, 12u);
    av1_put(&bits, level, 5u);
    av1_put(&bits, 0u, (level > 7u) ? 1u : 0u);
    av1_put(&bits, (width_bits > 0u) ? (width_bits - 1u) : 0u, 4u);
    av1_put(&bits, (height_bits > 0u) ? (height_bits - 1u) : 0u, 4u);
    av1_put(&bits, work->width - 1u, (width_bits > 0u) ? width_bits : 1u);
    av1_put(&bits, work->height - 1u, (height_bits > 0u) ? height_bits : 1u);
    // No numbers of frames, superblocks of 64, and no filter in a prediction from this frame. The frames have no mixed
    // blocks, no masks, no warp, one filter, and no numbers for their order
    av1_put(&bits, 0u, 4u);
    av1_put(&bits, 0u, 5u);
    // each frame can have palettes, and the vectors keep their parts of a pixel
    av1_put(&bits, 1u, 2u);
    av1_put(&bits, 0u, 2u);
    // no other size in the frames, no filter of directions, and no restoration
    av1_put(&bits, 0u, 3u);
    // 8 bits, three planes, and the colors, with the short range
    av1_put(&bits, 1u, 3u);
    av1_put(&bits, AV1_COLOR_PRIMARIES, 8u);
    av1_put(&bits, AV1_COLOR_CURVE, 8u);
    av1_put(&bits, AV1_COLOR_MATRIX, 8u);
    av1_put(&bits, 0u, 1u + 2u + 1u);
    // no grain, and then the last bit that is 1
    av1_put(&bits, 0u, 1u);
    av1_put(&bits, 1u, 1u);
    const unsigned int size = av1_bits_ended(&bits);
    out[0] = AV1_PART_VIDEO;
    // the size is below 32
    out[1] = (unsigned char)size;
    return size + 2u;
}

// what a frame that takes pixels from the frame before says in its head about that
static void av1_inter_put(Av1Bits *bits)
{
    // the chances are those after the frame in the first slot, and the new frame goes into that slot
    av1_put(bits, 0u, 3u);
    av1_put(bits, 1u, 8u);
    // each of the seven references is the first slot
    av1_put(bits, 0u, 7u * 3u);
    // The size of the video, vectors of quarters of a pixel, the filter of 8 for each block, and no other kinds of
    // motion
    av1_put(bits, 0u, 1u + 1u + 1u + 2u + 1u);
}

static void av1_tiles_put(const Av1Work *work, Av1Bits *bits)
{
    const Av1Tiles *const tiles = &work->tiles;
    av1_put(bits, 1u, 1u);
    av1_put(bits, 0u, tiles->across_open);
    av1_put(bits, 0u, tiles->down_open);
    if ((tiles->across_power + tiles->down_power) > 0u)
    {
        // the next frame takes the chances of the first tile, and a size of a tile has 4 bytes
        av1_put(bits, 0u, tiles->across_power + tiles->down_power);
        av1_put(bits, 3u, 2u);
    }
}

static void av1_strengths_put(const Av1Work *work, Av1Bits *bits)
{
    const unsigned int luma = work->strengths[0] | work->strengths[1];
    for (unsigned int at = 0u; at < AV1_STRENGTHS; at += 1u)
    {
        // with no strength for the luma, the head has none for the chroma
        av1_put(bits, work->strengths[at], ((at < 2u) || (luma != 0u)) ? 6u : 0u);
    }
    // no sharpness, and the strengths change with the kind of a block
    av1_put(bits, 0u, 3u);
    av1_put(bits, 1u, 1u);
    av1_put(bits, (work->inter == 0u) ? 1u : 0u, 1u);
    if (work->inter == 0u)
    {
        // A block from this frame has the strength of the frame, and the references change nothing
        av1_put(bits, 1u, 1u);
        av1_signed_put(bits, 0);
        av1_put(bits, 0u, 7u);
        // a block that stays has no filter, as its pixels went through it before
        av1_put(bits, 1u, 1u);
        av1_signed_put(bits, -63);
        av1_put(bits, 0u, 1u);
    }
}

unsigned int av1_frame_head(const Av1Work *work, unsigned long long tile_bytes, unsigned char *out)
{
    unsigned char head[AV1_FRAME_HEAD];
    Av1Bits bits = {.out = head};
    // a new frame, its kind, and that it shows
    av1_put(&bits, 0u, 1u);
    av1_put(&bits, work->inter, 2u);
    av1_put(&bits, 1u, 1u);
    // a frame from the frame before does not promise that a reader can start without the others
    av1_put(&bits, 0u, work->inter);
    // the chances learn, and the frame has the size of the video
    av1_put(&bits, 0u, 1u);
    av1_put(&bits, 0u, 1u);
    if (work->inter != 0u)
    {
        av1_inter_put(&bits);
    }
    else
    {
        // the size that shows is that of the frame, and no block copies another one of this frame
        av1_put(&bits, 0u, 1u);
        av1_put(&bits, 0u, 1u);
    }
    // the next frame can take the chances of this one
    av1_put(&bits, 0u, 1u);
    av1_tiles_put(work, &bits);
    // the step of the quantizer, no other step for a plane, and no matrix. Then no segments and no steps that change
    av1_put(&bits, work->step, 8u);
    av1_put(&bits, 0u, 3u + 1u);
    av1_put(&bits, 0u, 1u);
    av1_put(&bits, 0u, 1u);
    av1_strengths_put(work, &bits);
    // each transform has the size of its block
    av1_put(&bits, 0u, 1u);
    // one reference for a block
    av1_put(&bits, 0u, work->inter);
    // the short sets of transforms, and no motion of the whole frame
    av1_put(&bits, 1u, 1u);
    av1_put(&bits, 0u, (work->inter != 0u) ? 7u : 0u);
    (void)av1_bits_ended(&bits);
    if ((work->tiles.across * work->tiles.down) > 1u)
    {
        // each tile is in this part of the stream
        av1_put(&bits, 0u, 1u);
    }
    const unsigned int size = av1_bits_ended(&bits);
    out[0] = AV1_PART_FRAME;
    const unsigned int before = 1u + av1_size_put(&out[1], size + tile_bytes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[before], .src = head, .bytes = size);
    return before + size;
}

unsigned int av1_setup(const Av1Cfg *args)
{
    // the cell has the work at its start
    const Av1Work *const work = (const Av1Work *)args->video;
    if (args->room < AV1_SETUP)
    {
        return AV1_LARGE;
    }
    const unsigned int level = av1_level(work);
    // the marker with the version, then the profile with the level
    args->out[0] = 0x81u;
    // the level is at most 31
    args->out[1] = (unsigned char)level;
    // 8 bits, three planes, and one value of chroma for four pixels at no known place
    args->out[2] = 0x0cu;
    args->out[3] = 0u;
    *args->size_out = 4ULL + av1_video_head(work, &args->out[4]);
    return AV1_WRITTEN;
}
