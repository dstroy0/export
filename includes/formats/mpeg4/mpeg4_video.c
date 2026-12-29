// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mpeg4_video.c: the frames of a video of MPEG-4 and their heads. The cell of a video has the frame before as a reader
// has it. The rows of macroblocks go through the processors of the system at the same time, as no row reads another
// one. Their codes go out in one order after that, and the bytes thus depend on no count of processors
#include "mpeg4_internal.h"

#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// the first bytes of a part of the cell stand at a multiple of this
#define MPEG4_ALIGNED 16ULL
// The most bytes of a macroblock: 384 levels of 30 bits each, with its head. Then come those of the heads of a frame
#define MPEG4_MACRO_BYTES 1456ULL
#define MPEG4_HEAD_BYTES 256ULL
// the start codes: a sequence, its video, the object, its layer and a frame
#define MPEG4_START_SEQUENCE 0x1b0u
#define MPEG4_START_VIDEO 0x1b5u
#define MPEG4_START_OBJECT 0x100u
#define MPEG4_START_LAYER 0x120u
#define MPEG4_START_FRAME 0x1b6u
// the colors, the curve and the matrix of BT.601, as the head of the video names them
#define MPEG4_COLORS 6u

EMBED_INLINE unsigned long long mpeg4_aligned(unsigned long long bytes)
{
    return (bytes + MPEG4_ALIGNED - 1ULL) & ~(MPEG4_ALIGNED - 1ULL);
}

unsigned long long mpeg4_bound(const Mpeg4Cfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > MPEG4_SIDE) || (args->height > MPEG4_SIDE))
    {
        return 0ULL;
    }
    const unsigned long long across = (args->width + MPEG4_MACRO - 1u) / MPEG4_MACRO;
    const unsigned long long down = (args->height + MPEG4_MACRO - 1u) / MPEG4_MACRO;
    return (across * down * MPEG4_MACRO_BYTES) + MPEG4_HEAD_BYTES;
}

// The parts of the cell of a video after its work. The answer is the bytes of the cell. Where `cell` is EMBED_NULL, the
// call counts the bytes alone
static unsigned long long mpeg4_parts_placed(Mpeg4Work *work, unsigned char *cell, unsigned int width,
                                             unsigned int height)
{
    const unsigned int across = (width + MPEG4_MACRO - 1u) / MPEG4_MACRO;
    const unsigned int down = (height + MPEG4_MACRO - 1u) / MPEG4_MACRO;
    const unsigned long long count = (unsigned long long)across * down;
    unsigned long long at = mpeg4_aligned(EMBED_SIZEOF(Mpeg4Work));
    if (cell != EMBED_NULL)
    {
        // each part stands at a multiple of 16
        work->units = (Mpeg4Unit *)(void *)&cell[at];
        work->before = work->units + count;
    }
    at += mpeg4_aligned(2ULL * count * EMBED_SIZEOF(Mpeg4Unit));
    if (cell != EMBED_NULL)
    {
        work->levels = (short (*)[MPEG4_BLOCKS][MPEG4_VALUES])(void *)&cell[at];
    }
    at += mpeg4_aligned(count * MPEG4_BLOCKS * MPEG4_VALUES * EMBED_SIZEOF(short));
    for (unsigned int plane = 0u; plane < MPEG4_PLANES; plane += 1u)
    {
        const unsigned long long each = (plane == 0u) ? 2ULL : 1ULL;
        if (cell != EMBED_NULL)
        {
            work->edges[plane] = (Mpeg4Edge *)(void *)&cell[at];
        }
        at += mpeg4_aligned(((across * each) + 1ULL) * ((down * each) + 1ULL) * EMBED_SIZEOF(Mpeg4Edge));
    }
    for (unsigned int frame = 0u; frame < 3u; frame += 1u)
    {
        for (unsigned int plane = 0u; plane < MPEG4_PLANES; plane += 1u)
        {
            const unsigned int side = (plane == 0u) ? MPEG4_MACRO : MPEG4_SIDE_BLOCK;
            if (cell != EMBED_NULL)
            {
                Mpeg4Plane *const planes = (frame == 0u) ? work->from : ((frame == 1u) ? work->made : work->last);
                planes[plane] = (Mpeg4Plane){&cell[at], across * side};
            }
            at += mpeg4_aligned(count * side * side);
        }
    }
    return at;
}

unsigned long long mpeg4_video_bytes(const Mpeg4Cfg *args)
{
    return (mpeg4_bound(args) == 0ULL) ? 0ULL : mpeg4_parts_placed(EMBED_NULL, EMBED_NULL, args->width, args->height);
}

unsigned int mpeg4_video_begun(const Mpeg4Cfg *args)
{
    if ((mpeg4_bound(args) == 0ULL) || (args->quality > MPEG4_QUALITY_MOST) || (args->rate == 0u) ||
        (args->rate > MPEG4_RATE))
    {
        return MPEG4_RANGE;
    }
    // the cell starts at a multiple of the widest type
    Mpeg4Work *const work = (Mpeg4Work *)args->video;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work, .val = 0, .bytes = EMBED_SIZEOF(Mpeg4Work));
    (void)mpeg4_parts_placed(work, args->video, args->width, args->height);
    work->width = MPEG4_EVEN(args->width);
    work->height = MPEG4_EVEN(args->height);
    work->raster_width = args->width;
    work->raster_height = args->height;
    work->across = (args->width + MPEG4_MACRO - 1u) / MPEG4_MACRO;
    work->down = (args->height + MPEG4_MACRO - 1u) / MPEG4_MACRO;
    work->rate = args->rate;
    // the quantizer goes from 1 for the best quality to 31
    work->step = 1u + (((MPEG4_QUALITY_MOST - args->quality) * 30u) / MPEG4_QUALITY_MOST);
    work->workers = platform_processors();
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work->units, .val = 0,
               .bytes = (embed_word)2u * work->across * work->down * EMBED_SIZEOF(Mpeg4Unit));
    return MPEG4_WRITTEN;
}

// the count of bits of a number below `limit`, 1 at least
static unsigned int mpeg4_width_of(unsigned int limit)
{
    unsigned int bits = 1u;
    while (((limit - 1u) >> bits) != 0u)
    {
        bits += 1u;
    }
    return bits;
}

// The heads of the video put. The sequence has its profile and its level, and the video the names of its colors. The
// layer has the units of a second and the sides of a frame. No tool past the Simple profile is on
static void mpeg4_heads_put(const Mpeg4Work *work, Mpeg4Bits *line)
{
    const unsigned int count = work->across * work->down;
    mpeg4_put(line, MPEG4_START_SEQUENCE, 32u);
    mpeg4_put(line, (count <= 99u) ? 1u : 3u, 8u);
    mpeg4_put(line, MPEG4_START_VIDEO, 32u);
    // no version, the type of a video, and the kind of its signal: none that it names, and luma from 16 to 235
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 1u, 4u);
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, 5u, 3u);
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 1u, 1u);
    for (unsigned int part = 0u; part < 3u; part += 1u)
    {
        mpeg4_put(line, MPEG4_COLORS, 8u);
    }
    mpeg4_ended(line);
    mpeg4_put(line, MPEG4_START_OBJECT, 32u);
    mpeg4_put(line, MPEG4_START_LAYER, 32u);
    // not each frame is a key frame, the type of a simple object, no version, square pixels, and no control of its rate
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 1u, 8u);
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 1u, 4u);
    mpeg4_put(line, 0u, 1u);
    // a rectangle, and the units of a second between two ones
    mpeg4_put(line, 0u, 2u);
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, work->rate, 16u);
    mpeg4_put(line, 1u, 1u);
    // a rate that the head does not fix, and then the sides
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, work->width, 13u);
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, work->height, 13u);
    mpeg4_put(line, 1u, 1u);
    // Whole frames, no overlap of vectors, no sprite, 8 bits and the second quantizer. Then no count of the work, no
    // marks to start again from, no parts and no layers above
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 0u, 1u);
    mpeg4_ended(line);
}

unsigned int mpeg4_setup(const Mpeg4Cfg *args)
{
    if (args->room < MPEG4_SETUP)
    {
        return MPEG4_LARGE;
    }
    Mpeg4Bits line = {.out = args->out};
    // the cell has the work at its start
    mpeg4_heads_put((const Mpeg4Work *)args->video, &line);
    *args->size_out = line.at;
    return MPEG4_WRITTEN;
}

// The head of the next frame put. Its time is a one for each second since the frame before, and its unit in the second.
// `reach` says how wide the vectors of the frame are
static void mpeg4_frame_head(Mpeg4Work *work, Mpeg4Bits *line, unsigned int reach)
{
    mpeg4_put(line, MPEG4_START_FRAME, 32u);
    mpeg4_put(line, work->inter, 2u);
    const unsigned int second = work->frame / work->rate;
    for (; work->second < second; work->second += 1u)
    {
        mpeg4_put(line, 1u, 1u);
    }
    mpeg4_put(line, 0u, 1u);
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, work->frame % work->rate, mpeg4_width_of(work->rate));
    // the frame has codes, and a frame that takes from the one before has the bit for its half pixels
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, work->rounding, work->inter);
    // each first coefficient has its own codes
    mpeg4_put(line, 0u, 3u);
    mpeg4_put(line, work->step, 5u);
    mpeg4_put(line, reach, (work->inter != 0u) ? 3u : 0u);
}

// The least reach that holds each vector of the frame
static unsigned int mpeg4_reach(const Mpeg4Work *work)
{
    int low = 0;
    int high = 0;
    for (unsigned int at = 0u; at < (work->across * work->down); at += 1u)
    {
        const Mpeg4Unit *const unit = &work->units[at];
        low = (unit->y < low) ? unit->y : low;
        low = (unit->x < low) ? unit->x : low;
        high = (unit->y > high) ? unit->y : high;
        high = (unit->x > high) ? unit->x : high;
    }
    unsigned int reach = 1u;
    while ((low < -(16 << reach)) || (high >= (16 << reach)))
    {
        reach += 1u;
    }
    return reach;
}

// `value` with 16 bits after the point as a byte
EMBED_INLINE unsigned int mpeg4_byte(int value)
{
    const int whole = (value + (1 << 15)) >> 16;
    // the value is 0 to 255 after the two tests
    return (unsigned int)((whole < 0) ? 0 : ((whole > 255) ? 255 : whole));
}

// The raster as the planes of the frame. Each four pixels have the mean of their chroma, and the last pixels go on to
// the end of the last macroblocks
static void mpeg4_read(const Mpeg4Work *work, const Raster *raster)
{
    const Mpeg4Plane *const planes = work->from;
    const unsigned int whole_x = work->across * MPEG4_MACRO;
    const unsigned int whole_y = work->down * MPEG4_MACRO;
    for (unsigned int y = 0u; y < whole_y; y += 2u)
    {
        for (unsigned int x = 0u; x < whole_x; x += 2u)
        {
            int red = 0;
            int green = 0;
            int blue = 0;
            for (unsigned int part = 0u; part < 4u; part += 1u)
            {
                const unsigned int at_x = x + (part & 1u);
                const unsigned int at_y = y + (part >> 1u);
                const unsigned int from_x = (at_x < work->raster_width) ? at_x : (work->raster_width - 1u);
                const unsigned int from_y = (at_y < work->raster_height) ? at_y : (work->raster_height - 1u);
                const Color color = raster->pixels[((unsigned long long)from_y * raster->width) + from_x];
                // each part of a color is a byte
                const int one[3] = {(int)RED_OF(color), (int)GREEN_OF(color), (int)BLUE_OF(color)};
                planes[0].pixels[((unsigned long long)at_y * planes[0].stride) + at_x] =
                    (unsigned char)mpeg4_byte((16829 * one[0]) + (33039 * one[1]) + (6416 * one[2]) + (16 * 65536));
                red += one[0];
                green += one[1];
                blue += one[2];
            }
            const unsigned long long at = ((unsigned long long)(y / 2u) * planes[1].stride) + (x / 2u);
            // the sums have two bits more than a color, and the last shift takes them off
            const int blues = ((-9714 * red) - (19070 * green) + (28784 * blue)) / 4;
            const int reds = ((28784 * red) - (24103 * green) - (4681 * blue)) / 4;
            planes[1].pixels[at] = (unsigned char)mpeg4_byte(blues + (128 * 65536));
            planes[2].pixels[at] = (unsigned char)mpeg4_byte(reds + (128 * 65536));
        }
    }
}

// the colors of the frame that the next one reads, put into `shown`
static void mpeg4_colored(const Mpeg4Work *work, const Raster *shown)
{
    const Mpeg4Plane *const planes = work->last;
    for (unsigned int y = 0u; y < work->raster_height; y += 1u)
    {
        for (unsigned int x = 0u; x < work->raster_width; x += 1u)
        {
            const unsigned long long half = ((unsigned long long)(y / 2u) * planes[1].stride) + (x / 2u);
            const int gray = 76309 * ((int)planes[0].pixels[((unsigned long long)y * planes[0].stride) + x] - 16);
            const int blues = (int)planes[1].pixels[half] - 128;
            const int reds = (int)planes[2].pixels[half] - 128;
            shown->pixels[((unsigned long long)y * shown->width) + x] =
                RGBA(mpeg4_byte(gray + (104597 * reds)), mpeg4_byte(gray - (25675 * blues) - (53279 * reds)),
                     mpeg4_byte(gray + (132201 * blues)), 255u);
        }
    }
}

// a row of macroblocks for a worker
static int mpeg4_row_ran(void *context, unsigned long long item)
{
    // Explicit cast reads the context as the work that the rows share, and a frame has at most 512 rows
    mpeg4_row_chosen((const Mpeg4Work *)context, (unsigned int)item);
    return 1;
}

// the frame of `line` ended and counted, and what a reader has of it made the frame before
static void mpeg4_frame_ended(Mpeg4Work *work, Mpeg4Bits *line, unsigned long long *size_out)
{
    mpeg4_ended(line);
    *size_out = line->at;
    work->frame += 1u;
    work->rounding ^= work->inter;
    work->started = 1u;
}

unsigned int mpeg4_video_frame(const Mpeg4Cfg *args)
{
    // the cell has the work at its start
    Mpeg4Work *const work = (Mpeg4Work *)args->video;
    const Raster *const raster = args->raster;
    if ((raster->width != work->raster_width) || (raster->height != work->raster_height) ||
        ((args->shown != EMBED_NULL) &&
         ((args->shown->width != work->raster_width) || (args->shown->height != work->raster_height))))
    {
        return MPEG4_RANGE;
    }
    const Mpeg4Cfg sides = {.width = work->width, .height = work->height};
    if (args->room < mpeg4_bound(&sides))
    {
        return MPEG4_LARGE;
    }
    work->inter = ((args->key != 0u) || (work->started == 0u)) ? 0u : 1u;
    work->rounding = (work->inter != 0u) ? work->rounding : 0u;
    mpeg4_read(work, raster);
    (void)platform_each(work->down, work->workers, mpeg4_row_ran, work);
    // the blocks before the first ones, and those above them, have no coefficients to give
    for (unsigned int plane = 0u; plane < MPEG4_PLANES; plane += 1u)
    {
        const unsigned int each = (plane == 0u) ? 2u : 1u;
        const unsigned int across = (work->across * each) + 1u;
        for (unsigned int at = 0u; at < across; at += 1u)
        {
            work->edges[plane][at] = (Mpeg4Edge){.first = MPEG4_MIDDLE};
        }
        for (unsigned int row = 1u; row <= (work->down * each); row += 1u)
        {
            work->edges[plane][(unsigned long long)row * across] = (Mpeg4Edge){.first = MPEG4_MIDDLE};
        }
    }
    Mpeg4Bits line = {.out = args->out};
    if (work->inter == 0u)
    {
        mpeg4_heads_put(work, &line);
    }
    const unsigned int reach = mpeg4_reach(work);
    mpeg4_frame_head(work, &line, reach);
    mpeg4_blocks_put(work, &line, reach);
    mpeg4_frame_ended(work, &line, args->size_out);
    for (unsigned int plane = 0u; plane < MPEG4_PLANES; plane += 1u)
    {
        const Mpeg4Plane made = work->made[plane];
        work->made[plane] = work->last[plane];
        work->last[plane] = made;
    }
    Mpeg4Unit *const units = work->units;
    work->units = work->before;
    work->before = units;
    if (args->shown != EMBED_NULL)
    {
        mpeg4_colored(work, args->shown);
    }
    return MPEG4_WRITTEN;
}

unsigned int mpeg4_video_held(const Mpeg4Cfg *args)
{
    // the cell has the work at its start
    Mpeg4Work *const work = (Mpeg4Work *)args->video;
    const unsigned int count = work->across * work->down;
    if (work->started == 0u)
    {
        return MPEG4_RANGE;
    }
    if (args->room < ((count / 8u) + MPEG4_HEAD_BYTES))
    {
        return MPEG4_LARGE;
    }
    work->inter = 1u;
    Mpeg4Bits line = {.out = args->out};
    mpeg4_frame_head(work, &line, 1u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // a one says that the macroblock stays
        mpeg4_put(&line, 1u, 1u);
    }
    mpeg4_frame_ended(work, &line, args->size_out);
    return MPEG4_WRITTEN;
}
