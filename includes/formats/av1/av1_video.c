// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_video.c: the frames of a video of AV1. The cell of a video has the frame before as a reader has it. Its edges
// went through the filter, and its last pixels make a border. The next frame takes its blocks from there. It also
// starts from the chances that the frame before ended with
#include "av1_write.h"

#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// the first bytes of a part of the cell stand at a multiple of this
#define AV1_ALIGNED 16ULL
// the bytes of the size of a tile that is not the last one
#define AV1_TILE_SIZE 4u

EMBED_INLINE unsigned long long av1_aligned(unsigned long long bytes)
{
    return (bytes + AV1_ALIGNED - 1ULL) & ~(AV1_ALIGNED - 1ULL);
}

// `value` up to a multiple of a superblock
EMBED_INLINE unsigned int av1_whole(unsigned int value)
{
    return (value + AV1_SIDE_MOST - 1u) & ~(AV1_SIDE_MOST - 1u);
}

unsigned long long av1_bound(const Av1Cfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > AV1_SIDE) || (args->height > AV1_SIDE))
    {
        return 0ULL;
    }
    // one and a half values for each pixel, each two bytes at most
    return ((unsigned long long)av1_whole(args->width) * av1_whole(args->height) * 3ULL) + 8192ULL;
}

// The planes `planes` of a frame of `width` by `height` with a border of `wide` pixels, side by side from `at` on in
// the cell. The answer is the first byte after them. Where `cell` is EMBED_NULL, the call counts the bytes alone
static unsigned long long av1_planes_placed(Av1Plane *planes, unsigned char *cell, unsigned long long at,
                                            unsigned int width, unsigned int height, unsigned int wide)
{
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        const unsigned int half = (plane != 0u) ? 1u : 0u;
        const unsigned int round = wide >> half;
        const unsigned int stride = (width >> half) + (2u * round);
        if (cell != EMBED_NULL)
        {
            planes[plane] = (Av1Plane){&cell[at + ((unsigned long long)round * stride) + round], stride};
        }
        at += av1_aligned(((unsigned long long)(height >> half) + (2ULL * round)) * stride);
    }
    return at;
}

// The most workers of a video whose frames have `down` rows of superblocks, as more of them than rows have nothing to
// do. The cell has room for each one. The count of the processors can change after the caller takes the cell
static unsigned int av1_workers_most(unsigned int down)
{
    return (down < AV1_WORKERS) ? down : AV1_WORKERS;
}

// the workers of the same video on the processors of the system
static unsigned int av1_workers(unsigned int down)
{
    const unsigned int processors = platform_processors();
    const unsigned int most = av1_workers_most(down);
    const unsigned int count = (processors < most) ? processors : most;
    return (count == 0u) ? 1u : count;
}

// The parts of the cell of a video after its work. The answer is the bytes of the cell. Where `cell` is EMBED_NULL, the
// call counts the bytes alone
static unsigned long long av1_parts_placed(Av1Work *work, unsigned char *cell, unsigned int width, unsigned int height)
{
    const unsigned long long across = (width + AV1_LITTLE - 1u) / AV1_LITTLE;
    const unsigned long long down = (height + AV1_LITTLE - 1u) / AV1_LITTLE;
    const unsigned int wide = av1_whole(width);
    const unsigned int high = av1_whole(height);
    unsigned long long at = av1_aligned(EMBED_SIZEOF(Av1Work));
    Av1Plane planes[3][AV1_PLANES];
    if (cell != EMBED_NULL)
    {
        // each part stands at a multiple of 16
        work->units = (Av1Unit *)(void *)&cell[at];
    }
    at += av1_aligned(across * down * EMBED_SIZEOF(Av1Unit));
    if (cell != EMBED_NULL)
    {
        work->edges = (Av1Edge *)(void *)&cell[at];
    }
    at += av1_aligned(across * down * EMBED_SIZEOF(Av1Edge));
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        if (cell != EMBED_NULL)
        {
            work->above[plane] = &cell[at];
        }
        at += av1_aligned(wide / AV1_UNIT);
    }
    const unsigned long long supers = ((unsigned long long)wide / AV1_SIDE_MOST) * (high / AV1_SIDE_MOST);
    if (cell != EMBED_NULL)
    {
        work->workers = (Av1Worker *)(void *)&cell[at];
        work->workers_count = av1_workers(high / AV1_SIDE_MOST);
    }
    at += av1_aligned((unsigned long long)av1_workers_most(high / AV1_SIDE_MOST) * EMBED_SIZEOF(Av1Worker));
    if (cell != EMBED_NULL)
    {
        work->rows = (Av1Row *)(void *)&cell[at];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = work->rows, .val = 0,
                   .bytes = (high / AV1_SIDE_MOST) * EMBED_SIZEOF(Av1Row));
    }
    at += av1_aligned((high / AV1_SIDE_MOST) * EMBED_SIZEOF(Av1Row));
    if (cell != EMBED_NULL)
    {
        work->blocks = (Av1Block *)(void *)&cell[at];
    }
    at += av1_aligned(supers * AV1_LITTLES * EMBED_SIZEOF(Av1Block));
    if (cell != EMBED_NULL)
    {
        work->levels = (short *)(void *)&cell[at];
    }
    at += av1_aligned(supers * AV1_LEVELS * EMBED_SIZEOF(short));
    at = av1_planes_placed(planes[0], cell, at, wide, high, 0u);
    // the frames of a reader have the border
    at = av1_planes_placed(planes[1], cell, at, wide, high, AV1_WIDE);
    at = av1_planes_placed(planes[2], cell, at, wide, high, AV1_WIDE);
    for (unsigned int plane = 0u; (cell != EMBED_NULL) && (plane < AV1_PLANES); plane += 1u)
    {
        work->from[plane] = planes[0][plane];
        work->made[plane] = planes[1][plane];
        work->last[plane] = planes[2][plane];
    }
    return at;
}

unsigned long long av1_video_bytes(const Av1Cfg *args)
{
    return (av1_bound(args) == 0ULL) ? 0ULL : av1_parts_placed(EMBED_NULL, EMBED_NULL, args->width, args->height);
}

// The step of the quantizer for a quality from 0 to 100. The steps of the table grow with their number, and equal
// numbers of quality change the size of the file by equal parts
static unsigned int av1_step_of(unsigned int quality)
{
    const unsigned int step = ((AV1_QUALITY_MOST - quality) * 255u) / AV1_QUALITY_MOST;
    // the step 0 stands for no loss, which has other transforms
    return (step < 1u) ? 1u : step;
}

static Av1Step av1_step(unsigned int step)
{
    return (Av1Step){.step = step, .reciprocal = ((1u << 24u) + (step / 2u)) / step};
}

unsigned int av1_video_begun(const Av1Cfg *args)
{
    if ((av1_bound(args) == 0ULL) || (args->quality > AV1_QUALITY_MOST) || (args->effort > AV1_EFFORT_MOST))
    {
        return AV1_RANGE;
    }
    // the cell starts at a multiple of the widest type
    Av1Work *const work = (Av1Work *)args->video;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work, .val = 0, .bytes = EMBED_SIZEOF(Av1Work));
    (void)av1_parts_placed(work, args->video, args->width, args->height);
    work->width = args->width;
    work->height = args->height;
    work->across = (args->width + AV1_LITTLE - 1u) / AV1_LITTLE;
    work->down = (args->height + AV1_LITTLE - 1u) / AV1_LITTLE;
    work->rate = (args->rate != 0u) ? args->rate : 60u;
    work->effort = args->effort;
    work->step = av1_step_of(args->quality);
    work->first = av1_step(av1_first_steps[work->step]);
    work->rest = av1_step(av1_rest_steps[work->step]);
    const unsigned int rest = work->rest.step;
    // the same for an error that is a sum of sizes
    work->near_factor = ((rest * 100u) >> 7u) + 1u;
    av1_tiles_found(work);
    av1_bases_made(&work->bases);
    return AV1_WRITTEN;
}

// The luma of the row `y` of the raster, and at each second row its chroma with the row after it. The pixels past the
// raster are its last ones again
static void av1_row_read(const Av1Work *work, const Raster *raster, unsigned int y)
{
    const unsigned int width = av1_whole(work->width);
    const unsigned int here = (y < work->height) ? y : (work->height - 1u);
    const unsigned int next = ((here + 1u) < work->height) ? (here + 1u) : here;
    const Color *const row = &raster->pixels[(unsigned long long)here * raster->width];
    const Color *const below = &raster->pixels[(unsigned long long)next * raster->width];
    unsigned char *const luma = &work->from[0].pixels[(unsigned long long)y * work->from[0].stride];
    for (unsigned int x = 0u; x < width; x += 1u)
    {
        const Color pixel = row[(x < work->width) ? x : (work->width - 1u)];
        // the parts of luma of BT.709 in 65536ths, from 16 to 235
        const unsigned int value =
            (11966u * RED_OF(pixel)) + (40254u * GREEN_OF(pixel)) + (4064u * BLUE_OF(pixel)) + (16u << 16u) + 32768u;
        luma[x] = (unsigned char)(value >> 16u);
    }
    if ((y & 1u) != 0u)
    {
        return;
    }
    unsigned char *const blue = &work->from[1].pixels[(unsigned long long)(y / 2u) * work->from[1].stride];
    unsigned char *const red = &work->from[2].pixels[(unsigned long long)(y / 2u) * work->from[2].stride];
    for (unsigned int x = 0u; x < width; x += 2u)
    {
        const unsigned int one = (x < work->width) ? x : (work->width - 1u);
        const unsigned int two = ((x + 1u) < work->width) ? (x + 1u) : (work->width - 1u);
        const Color pixels[4] = {row[one], row[two], below[one], below[two]};
        int sums[3] = {0, 0, 0};
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            // each channel is a byte
            sums[0] += (int)RED_OF(pixels[at]);
            sums[1] += (int)GREEN_OF(pixels[at]);
            sums[2] += (int)BLUE_OF(pixels[at]);
        }
        // the parts of chroma of BT.709 in 262144ths, from 16 to 240 round 128
        const int middle = (128 << 18) + (1 << 17);
        const int blues = (-6596 * sums[0]) - (22189 * sums[1]) + (28785 * sums[2]) + middle;
        const int reds = (28785 * sums[0]) - (26145 * sums[1]) - (2640 * sums[2]) + middle;
        blue[x / 2u] = (unsigned char)(blues >> 18);
        red[x / 2u] = (unsigned char)(reds >> 18);
    }
}

// The strength of the filter of a frame for the step of its quantizer. A line through the steps gives it, as a frame
// from the frame before needs less of it
static unsigned int av1_strength_of(const Av1Work *work)
{
    const long long rest = work->rest.step;
    const long long value = (work->inter != 0u) ? ((rest * 6017LL) + 650707LL) : ((rest * 17563LL) - 421574LL);
    const long long strength = (value + (1LL << 17u)) >> 18u;
    // the strength is 0 to 63
    return (unsigned int)((strength < 0LL) ? 0LL : ((strength > 63LL) ? 63LL : strength));
}

// the rows of the superblocks of a tile that the workers share, with the count of those that a worker took
typedef struct
{
    Av1Work *work;
    Av1Tile tile;
    embed_atomic_u64 next;
} Av1Share;

// the superblock at `x`, `y` made the one in work of `worker`
static void av1_super_begun(Av1Worker *worker, unsigned int x, unsigned int y)
{
    const Av1Work *const work = worker->work;
    const unsigned long long across = av1_whole(work->width) / AV1_SIDE_MOST;
    const unsigned long long index = ((y / AV1_SIDE_MOST) * across) + (x / AV1_SIDE_MOST);
    worker->blocks = &work->blocks[index * AV1_LITTLES];
    worker->levels = &work->levels[index * AV1_LEVELS];
}

// The wait until `row` has `needed` whole superblocks. The thread sleeps on the wake of the row. It reads the wake
// before the count, and thus loses no superblock that ends between the two
static void av1_row_waited(Av1Row *row, unsigned long long needed)
{
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &row->wake);
        if (EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &row->done) >= needed)
        {
            return;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &row->wake, .seen = seen);
    }
}

// The blocks of one row of superblocks chosen. A block reads what the row above it made, up to the next superblock
static void av1_row_chosen(Av1Worker *worker, unsigned int y)
{
    Av1Row *const row = &worker->work->rows[y / AV1_SIDE_MOST];
    const unsigned long long columns = (av1_whole(worker->tile.right) - worker->tile.left) / AV1_SIDE_MOST;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = worker->left, .val = 0, .bytes = EMBED_SIZEOF(worker->left));
    for (unsigned long long column = 0ULL; column < columns; column += 1ULL)
    {
        if (y > worker->tile.top)
        {
            // a worker took the row above first, and that row waits for no row below it
            av1_row_waited(row - 1, ((column + 2ULL) < columns) ? (column + 2ULL) : columns);
        }
        // a column of a tile is far below 2^32
        const unsigned int x = worker->tile.left + ((unsigned int)column * AV1_SIDE_MOST);
        av1_super_begun(worker, x, y);
        av1_super_chosen(worker, x, y);
        EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &row->done, .value = column + 1ULL);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &row->wake);
    }
}

// a worker of a tile: the next row of superblocks, until each row has a worker
static int av1_worker_ran(void *context, unsigned long long item)
{
    // Explicit cast reads the context as the rows that the call shares
    Av1Share *const rows = (Av1Share *)context;
    Av1Worker *const worker = &rows->work->workers[item];
    worker->work = rows->work;
    worker->tile = rows->tile;
    worker->chances = &rows->work->chances;
    worker->coder = EMBED_NULL;
    const unsigned int height = rows->tile.bottom - rows->tile.top;
    for (;;)
    {
        const unsigned long long row =
            EMBED_CALL(embed_atomic_u64_table.fetch_add, EmbedAtomicU64FetchAddCfg, .word = &rows->next, .value = 1ULL);
        if ((row * AV1_SIDE_MOST) >= height)
        {
            return 1;
        }
        // a row of a tile is far below 2^32
        av1_row_chosen(worker, rows->tile.top + ((unsigned int)row * AV1_SIDE_MOST));
    }
}

// what the transforms above a tile say made nothing
static void av1_above_cleared(const Av1Work *work, const Av1Tile *tile)
{
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        const unsigned int unit = (plane != 0u) ? (2u * AV1_UNIT) : AV1_UNIT;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &work->above[plane][tile->left / unit], .val = 0,
                   .bytes = (av1_whole(tile->right) - tile->left) / unit);
    }
}

// One tile of the frame chosen and coded, with its bytes at `out`. `chances` gets those that the tile ends with. The
// answer is the count of the bytes, 0 where the room is short
static unsigned long long av1_tile_made(Av1Work *work, unsigned int index, unsigned char *out, unsigned long long room,
                                        Av1Chances *chances)
{
    const Av1Tiles *const tiles = &work->tiles;
    const unsigned int width = tiles->width * AV1_SIDE_MOST;
    const unsigned int height = tiles->height * AV1_SIDE_MOST;
    const unsigned int right = work->across * AV1_LITTLE;
    const unsigned int bottom = work->down * AV1_LITTLE;
    Av1Share rows = {.work = work, .next = EMBED_ATOMIC_INIT(0ULL)};
    rows.tile.left = (index % tiles->across) * width;
    rows.tile.top = (index / tiles->across) * height;
    rows.tile.right = ((rows.tile.left + width) < right) ? (rows.tile.left + width) : right;
    rows.tile.bottom = ((rows.tile.top + height) < bottom) ? (rows.tile.top + height) : bottom;
    av1_above_cleared(work, &rows.tile);
    for (unsigned int y = rows.tile.top; y < rows.tile.bottom; y += AV1_SIDE_MOST)
    {
        EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &work->rows[y / AV1_SIDE_MOST].done,
                   .value = 0ULL);
    }
    (void)platform_each(work->workers_count, work->workers_count, av1_worker_ran, &rows);
    // The symbols go out in one order, through chances that learn. The transforms say the same as in the choice
    Av1Coder coder;
    av1_coder_begun(&coder, out, room);
    *chances = work->chances;
    Av1Worker *const worker = &work->workers[0];
    worker->work = work;
    worker->tile = rows.tile;
    worker->chances = chances;
    worker->coder = &coder;
    av1_above_cleared(work, &rows.tile);
    for (unsigned int y = rows.tile.top; y < rows.tile.bottom; y += AV1_SIDE_MOST)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = worker->left, .val = 0, .bytes = EMBED_SIZEOF(worker->left));
        for (unsigned int x = rows.tile.left; x < rows.tile.right; x += AV1_SIDE_MOST)
        {
            av1_super_begun(worker, x, y);
            av1_super_put(worker, x, y);
        }
    }
    const unsigned long long bytes = av1_coder_ended(&coder);
    return (coder.over != 0) ? 0ULL : bytes;
}

// the last pixels of each side of the planes `planes` put into the border round them
static void av1_border_filled(const Av1Work *work, const Av1Plane *planes)
{
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        const unsigned int half = (plane != 0u) ? 1u : 0u;
        const unsigned int wide = AV1_WIDE >> half;
        // the pixels that show, and those up to the end of the plane
        const unsigned int width = (work->width + half) >> half;
        const unsigned int height = (work->height + half) >> half;
        const unsigned int high = av1_whole(work->height) >> half;
        const unsigned int stride = planes[plane].stride;
        unsigned char *const pixels = planes[plane].pixels;
        for (unsigned int y = 0u; y < height; y += 1u)
        {
            unsigned char *const row = &pixels[(unsigned long long)y * stride];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = row - wide, .val = row[0], .bytes = wide);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &row[width], .val = row[width - 1u],
                       .bytes = stride - wide - width);
        }
        unsigned char *const first = pixels - wide;
        unsigned char *const last = &first[(unsigned long long)(height - 1u) * stride];
        for (unsigned int y = 1u; y <= wide; y += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = first - ((unsigned long long)y * stride), .src = first,
                       .bytes = stride);
        }
        for (unsigned int y = 1u; y <= ((high + wide) - height); y += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &last[(unsigned long long)y * stride], .src = last,
                       .bytes = stride);
        }
    }
}

// the edges of the frame filtered as a reader does it, and the frame made the one that the next frame reads
static void av1_frame_kept(Av1Work *work)
{
    for (unsigned int at = 0u; at < (work->across * work->down); at += 1u)
    {
        const Av1Unit *const unit = &work->units[at];
        const int stays = (unit->moved != 0u) && (unit->how == AV1_MOVED_ZERO);
        // the strength is at most 63
        const unsigned char strength = (unsigned char)(stays ? 0u : work->strength);
        work->edges[at] = (Av1Edge){.size = unit->size, .strengths = {strength, strength, strength, strength}};
    }
    if (work->strength != 0u)
    {
        av1_filtered(work->made, work->edges, work->across, work->width, work->height);
    }
    av1_border_filled(work, work->made);
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        const Av1Plane made = work->made[plane];
        work->made[plane] = work->last[plane];
        work->last[plane] = made;
    }
}

// `value` with 14 bits after the point as the byte of a color
EMBED_INLINE unsigned int av1_color_byte(int value)
{
    const int whole = (value + (1 << 13)) >> 14;
    // the value is 0 to 255 after the two tests
    return (unsigned int)((whole < 0) ? 0 : ((whole > 255) ? 255 : whole));
}

// The colors of the frame that the next one reads, put into `shown`. Each four pixels take their one value of chroma
static void av1_colored(const Av1Work *work, const Raster *shown)
{
    const Av1Plane *const planes = work->last;
    for (unsigned int y = 0u; y < work->height; y += 1u)
    {
        const unsigned char *const luma = &planes[0].pixels[(unsigned long long)y * planes[0].stride];
        const unsigned char *const blue = &planes[1].pixels[(unsigned long long)(y / 2u) * planes[1].stride];
        const unsigned char *const red = &planes[2].pixels[(unsigned long long)(y / 2u) * planes[2].stride];
        Color *const row = &shown->pixels[(unsigned long long)y * shown->width];
        for (unsigned int x = 0u; x < work->width; x += 1u)
        {
            // the parts of BT.709 in 16384ths, with luma from 16 to 235
            const int gray = 19077 * ((int)luma[x] - 16);
            const int blues = (int)blue[x / 2u] - 128;
            const int reds = (int)red[x / 2u] - 128;
            row[x] = RGBA(av1_color_byte(gray + (29372 * reds)), av1_color_byte(gray - (3494 * blues) - (8731 * reds)),
                          av1_color_byte(gray + (34610 * blues)), 255u);
        }
    }
}

unsigned int av1_video_frame(const Av1Cfg *args)
{
    // the cell has the work at its start
    Av1Work *const work = (Av1Work *)args->video;
    const Raster *const raster = args->raster;
    if ((raster->width != work->width) || (raster->height != work->height) ||
        ((args->shown != EMBED_NULL) && ((args->shown->width != work->width) || (args->shown->height != work->height))))
    {
        return AV1_RANGE;
    }
    if (args->room < ((2ULL * AV1_FRAME_HEAD) + AV1_SETUP))
    {
        return AV1_LARGE;
    }
    work->inter = ((args->key != 0u) || (work->started == 0u)) ? 0u : 1u;
    work->started = 0u;
    for (unsigned int y = 0u; y < av1_whole(work->height); y += 1u)
    {
        av1_row_read(work, raster, y);
    }
    if (work->inter == 0u)
    {
        const unsigned int step = work->step;
        work->chances.modes = av1_mode_chances;
        work->chances.tokens =
            av1_token_chances[(step <= 20u) ? 0u : ((step <= 60u) ? 1u : ((step <= 120u) ? 2u : 3u))];
    }
    // A step of the quantizer has `rest` eighths of a pixel. A bit costs a share of its square, about a
    // ninth in a key frame and a fifth in another one. The error of a key frame goes into each frame after it
    const unsigned int rest = work->rest.step;
    work->factor = (((rest * rest) * ((work->inter != 0u) ? 230u : 130u)) >> 8u) + 1u;
    work->strength = av1_strength_of(work);
    // the tiles go behind the room of the heads first, and then down to them
    const unsigned int tiles = work->tiles.across * work->tiles.down;
    const unsigned long long before = AV1_FRAME_HEAD + AV1_SETUP;
    unsigned long long at = before;
    Av1Chances ended;
    Av1Chances next;
    for (unsigned int index = 0u; index < tiles; index += 1u)
    {
        const unsigned long long size = ((index + 1u) < tiles) ? AV1_TILE_SIZE : 0u;
        const unsigned long long bytes = ((at + size) < args->room) ? av1_tile_made(work, index, &args->out[at + size],
                                                                                    args->room - at - size, &ended)
                                                                    : 0ULL;
        if (bytes == 0ULL)
        {
            return AV1_LARGE;
        }
        for (unsigned int byte = 0u; byte < size; byte += 1u)
        {
            // the size less 1, the low byte first
            args->out[at + byte] = (unsigned char)(((bytes - 1ULL) >> (8u * byte)) & 255ULL);
        }
        if (index == 0u)
        {
            next = ended;
        }
        at += size + bytes;
    }
    const unsigned int video = (work->inter == 0u) ? av1_video_head(work, args->out) : 0u;
    const unsigned int head = av1_frame_head(work, at - before, &args->out[video]);
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &args->out[video + head], .src = &args->out[before],
               .bytes = (embed_word)(at - before));
    *args->size_out = (unsigned long long)video + head + (at - before);
    av1_chances_rested(&next);
    work->chances = next;
    av1_frame_kept(work);
    work->started = 1u;
    if (args->shown != EMBED_NULL)
    {
        av1_colored(work, args->shown);
    }
    return AV1_WRITTEN;
}
