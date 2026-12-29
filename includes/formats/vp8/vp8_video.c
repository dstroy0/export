// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8_video.c: the frames of a video of VP8. The cell of a video has the frame before as a decoder has it. Its
// edges went through the filter, and its last pixels make a border. The next frame takes its macroblocks from there.
//
// A raster with an alpha has clear pixels, whose colors do not show. A macroblock of only such pixels takes the one of
// the frame before and costs next to nothing. The clear pixels near the others get the mean of the colors there. Thus
// the edge of a shape has no other color beside it, and few levels
#include "vp8_write.h"

#include "memoria_operor/memoria_operor.h"

// the values of `clear`: a macroblock that shows, one next to such a one, and one whose colors do not matter
#define VP8_SHOWS 0u
#define VP8_CLEAR 1u

unsigned long long vp8_video_bytes(const Vp8Cfg *args)
{
    if (vp8_bound(args) == 0ULL)
    {
        return 0ULL;
    }
    return vp8_work_bytes((args->width + VP8_MACRO - 1u) / VP8_MACRO, (args->height + VP8_MACRO - 1u) / VP8_MACRO, 1u);
}

unsigned int vp8_video_begun(const Vp8Cfg *args)
{
    if ((vp8_bound(args) == 0ULL) || (args->quality > VP8_QUALITY_MOST) || (args->effort > VP8_EFFORT_MOST))
    {
        return VP8_RANGE;
    }
    Vp8Work *const work = vp8_work_placed(args, args->video, 1u);
    vp8_work_begun(work);
    vp8_vectors_begun(work);
    const unsigned long long macros = (unsigned long long)work->across * work->down;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work->macros, .val = 0,
               .bytes = (embed_word)macros * EMBED_SIZEOF(Vp8Macro));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work->clear, .val = VP8_SHOWS, .bytes = (embed_word)macros);
    return VP8_WRITTEN;
}

// The pixels of the raster under a macroblock: the first ones, and how many there are across and down
typedef struct
{
    Color *pixels;
    unsigned int width;
    unsigned int height;
} Vp8Under;

static Vp8Under vp8_under(const Vp8Work *work, const Raster *raster, unsigned int x, unsigned int y)
{
    const unsigned int left = x * VP8_MACRO;
    const unsigned int top = y * VP8_MACRO;
    const unsigned int width = work->width - left;
    const unsigned int height = work->height - top;
    return (Vp8Under){raster->pixels + ((unsigned long long)top * raster->width) + left,
                      (width < VP8_MACRO) ? width : VP8_MACRO, (height < VP8_MACRO) ? height : VP8_MACRO};
}

// The mean color of the pixels of each macroblock that show, into `means`. A macroblock with no such pixel has 0 there
static void vp8_means_found(const Vp8Work *work, const Raster *raster)
{
    for (unsigned int index = 0u; index < (work->across * work->down); index += 1u)
    {
        const Vp8Under under = vp8_under(work, raster, index % work->across, index / work->across);
        unsigned int sums[4] = {0u, 0u, 0u, 0u};
        for (unsigned int y = 0u; y < under.height; y += 1u)
        {
            const Color *const row = under.pixels + ((unsigned long long)y * raster->width);
            for (unsigned int x = 0u; x < under.width; x += 1u)
            {
                const unsigned int shows = (ALPHA_OF(row[x]) != 0u) ? 1u : 0u;
                sums[0] += shows;
                sums[1] += shows * RED_OF(row[x]);
                sums[2] += shows * GREEN_OF(row[x]);
                sums[3] += shows * BLUE_OF(row[x]);
            }
        }
        const unsigned int count = (sums[0] != 0u) ? sums[0] : 1u;
        work->means[index] =
            (sums[0] != 0u) ? (0xff000000u | ((sums[1] / count) << 16u) | ((sums[2] / count) << 8u) | (sums[3] / count))
                            : 0u;
    }
}

// The mean of the means round the macroblock at `x`, `y`, or 0 where each of them is 0
static Color vp8_mean_round(const Vp8Work *work, unsigned int x, unsigned int y)
{
    unsigned int sums[4] = {0u, 0u, 0u, 0u};
    const unsigned int right = ((x + 1u) < work->across) ? (x + 1u) : x;
    const unsigned int bottom = ((y + 1u) < work->down) ? (y + 1u) : y;
    for (unsigned int row = (y != 0u) ? (y - 1u) : 0u; row <= bottom; row += 1u)
    {
        for (unsigned int column = (x != 0u) ? (x - 1u) : 0u; column <= right; column += 1u)
        {
            const Color mean = work->means[((unsigned long long)row * work->across) + column];
            const unsigned int shows = (mean != 0u) ? 1u : 0u;
            sums[0] += shows;
            sums[1] += shows * RED_OF(mean);
            sums[2] += shows * GREEN_OF(mean);
            sums[3] += shows * BLUE_OF(mean);
        }
    }
    const unsigned int count = (sums[0] != 0u) ? sums[0] : 1u;
    return (sums[0] != 0u) ? (((sums[1] / count) << 16u) | ((sums[2] / count) << 8u) | (sums[3] / count) | 0xff000000u)
                           : 0u;
}

// The colors of the clear pixels of `raster`, as the head of this file gives them, and `clear` of each macroblock
static void vp8_clear_filled(Vp8Work *work, const Raster *raster)
{
    vp8_means_found(work, raster);
    for (unsigned int index = 0u; index < (work->across * work->down); index += 1u)
    {
        const unsigned int column = index % work->across;
        const unsigned int row = index / work->across;
        const Color own = work->means[index];
        const Color mean = ((own != 0u) ? own : vp8_mean_round(work, column, row)) & 0xffffffu;
        work->clear[index] = ((own != 0u) || (vp8_mean_round(work, column, row) != 0u)) ? VP8_SHOWS : VP8_CLEAR;
        const Vp8Under under = vp8_under(work, raster, column, row);
        for (unsigned int y = 0u; y < under.height; y += 1u)
        {
            Color *const line = under.pixels + ((unsigned long long)y * raster->width);
            for (unsigned int x = 0u; x < under.width; x += 1u)
            {
                line[x] = (ALPHA_OF(line[x]) == 0u) ? mean : line[x];
            }
        }
    }
}

// The pixels round the planes of a frame, which the predictions in it read. As for an image, the row over it is 127 and
// the column to its left 129
static void vp8_edges_begun(const Vp8Work *work)
{
    for (unsigned int plane = 0u; plane < 3u; plane += 1u)
    {
        const unsigned int side = (plane == 0u) ? VP8_MACRO : VP8_HALF;
        const Vp8Plane *const made = &work->made[plane];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = made->pixels - made->stride - 1, .val = 127,
                   .bytes = ((embed_word)work->across * side) + 1u + VP8_MACRO);
        for (unsigned int y = 0u; y < (work->down * side); y += 1u)
        {
            made->pixels[((unsigned long long)y * made->stride) - 1ULL] = 129u;
        }
    }
}

// the last pixels of each side of the planes `planes` put into the border round them
static void vp8_border_filled(const Vp8Work *work, const Vp8Plane *planes)
{
    for (unsigned int plane = 0u; plane < 3u; plane += 1u)
    {
        const unsigned int side = (plane == 0u) ? VP8_MACRO : VP8_HALF;
        const unsigned int width = work->across * side;
        const unsigned int height = work->down * side;
        const unsigned int stride = planes[plane].stride;
        unsigned char *const pixels = planes[plane].pixels;
        for (unsigned int y = 0u; y < height; y += 1u)
        {
            unsigned char *const row = pixels + ((unsigned long long)y * stride);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = row - VP8_WIDE, .val = row[0], .bytes = VP8_WIDE);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = row + width, .val = row[width - 1u], .bytes = VP8_WIDE);
        }
        unsigned char *const first = pixels - VP8_WIDE;
        unsigned char *const last = first + ((unsigned long long)(height - 1u) * stride);
        for (unsigned int y = 1u; y <= VP8_WIDE; y += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = first - ((unsigned long long)y * stride), .src = first,
                       .bytes = stride);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = last + ((unsigned long long)y * stride), .src = last,
                       .bytes = stride);
        }
    }
}

// the edges of the frame filtered as a decoder does it, and the frame made the one that the next frame reads
static void vp8_frame_kept(Vp8Work *work)
{
    const unsigned int level = vp8_filter_level(work);
    for (unsigned int at = 0u; at < (work->across * work->down); at += 1u)
    {
        const Vp8Macro *const macro = &work->macros[at];
        const int stays = (macro->moved != 0u) && (macro->how == VP8_MOVED_ZERO);
        // the level is at most 63, and the other is 0 or 1
        work->edges[at] = (Vp8Edge){(unsigned char)(stays ? 0u : level),
                                    ((macro->empty == 0u) || (macro->mode == VP8_MODE_BLOCKS)) ? 1u : 0u};
    }
    vp8_filtered(work->made, work->edges, work->across, work->down, 0u, 0u, work->inter);
    vp8_border_filled(work, work->made);
    for (unsigned int plane = 0u; plane < 3u; plane += 1u)
    {
        const Vp8Plane made = work->made[plane];
        work->made[plane] = work->last[plane];
        work->last[plane] = made;
        const Vp8Plane from = work->from[plane];
        work->from[plane] = work->before[plane];
        work->before[plane] = from;
    }
}

unsigned int vp8_video_frame(const Vp8Cfg *args)
{
    // the cell has the work at its start
    Vp8Work *const work = (Vp8Work *)args->video;
    const Raster *const raster = args->raster;
    if ((raster->width != work->width) || (raster->height != work->height))
    {
        return VP8_RANGE;
    }
    work->inter = (args->key != 0u) ? 0u : 1u;
    if (work->inter == 0u)
    {
        vp8_chances_begun(work);
        vp8_vectors_begun(work);
    }
    if (args->mask == 0u)
    {
        vp8_clear_filled(work, raster);
    }
    Vp8Cfg frame = *args;
    frame.width = work->width;
    frame.height = work->height;
    vp8_raster_read(&frame, work);
    vp8_edges_begun(work);
    const unsigned int answer = vp8_frame_put(&frame, work);
    vp8_frame_kept(work);
    return answer;
}
