// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_strength.c: the strengths of the edge filter of a frame, and the filter over the frame. Each worker takes a strip
// of the frame with a row of units more on both sides. No edge reaches past the unit beside it, thus each strip gets
// the pixels that the filter over the whole frame gives
#include "av1_write.h"

#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// the units of a strip from top to bottom
#define AV1_STRIP 8u
// the strengths that a round of the search compares: the best one, one below it and one above it
#define AV1_TRIES 3u
// the error of a strength that the search did not try
#define AV1_ERROR_NONE 0xffffffffffffffffULL

// The search of one plane. `errors` has the square error of each strength that a round tried. `tries` has the strengths
// of the round in work, and `tried` their count. The search is at its end where `step` is 0
typedef struct
{
    unsigned long long errors[AV1_STRENGTH_MOST + 1u];
    embed_atomic_u64 sums[AV1_TRIES];
    unsigned int tries[AV1_TRIES];
    unsigned int tried;
    unsigned int best;
    unsigned int step;
} Av1Search;

// what the workers share: the next strip to take, and a search for each plane. `kept` is 1 where the strips go into the
// frame that the next one reads
typedef struct
{
    Av1Work *work;
    embed_atomic_u64 next;
    unsigned int kept;
    Av1Search searches[AV1_PLANES];
} Av1Strips;

// 1 where a unit of the rows `top` to `bottom` has edges with a strength
static int av1_strip_moves(const Av1Work *work, unsigned int top, unsigned int bottom)
{
    unsigned int stays = 1u;
    for (unsigned int at = top * work->across; at < (bottom * work->across); at += 1u)
    {
        stays &= work->edges[at].stays;
    }
    return stays == 0u;
}

// the square error of `count` pixels
static unsigned int av1_line_error(const unsigned char *one, const unsigned char *two, unsigned int count)
{
    // 16384 squares of a byte fit 32 bits
    unsigned int sum = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int apart = (int)one[at] - two[at];
        // a square is not negative
        sum += (unsigned int)(apart * apart);
    }
    return sum;
}

// The strip `index` of the plane `plane` through the filter with the strengths `strengths`, in the room `room`. The
// answer is its square error. Where `kept` is 1, its pixels go into the frame that the next one reads
static unsigned long long av1_strip_filtered(const Av1Work *work, unsigned int plane, unsigned int index,
                                             const unsigned int *strengths, unsigned int kept, unsigned char *room)
{
    const unsigned int half = (plane != 0u) ? 1u : 0u;
    const unsigned int unit = AV1_LITTLE >> half;
    const unsigned int first = index * AV1_STRIP;
    const unsigned int end = ((first + AV1_STRIP) < work->down) ? (first + AV1_STRIP) : work->down;
    const unsigned int wide = (work->across * AV1_LITTLE) >> half;
    const unsigned int width = (work->width + half) >> half;
    const unsigned int height = (work->height + half) >> half;
    const Av1Plane *const made = &work->made[plane];
    const Av1Plane *const from = &work->from[plane];
    const Av1Plane *const last = &work->last[plane];
    const Av1Filter filter = {
        .out = {room, wide},
        .plane = plane,
        .strengths = {strengths[(plane == 0u) ? 0u : (plane + 1u)], strengths[(plane == 0u) ? 1u : (plane + 1u)]},
        .edges = work->edges,
        .across = work->across,
        .top = (first != 0u) ? (first - 1u) : 0u,
        .bottom = (end < work->down) ? (end + 1u) : end};
    for (unsigned int y = filter.top * unit; y < (filter.bottom * unit); y += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &room[(unsigned long long)(y - (filter.top * unit)) * wide],
                   .src = &made->pixels[(unsigned long long)y * made->stride], .bytes = wide);
    }
    av1_filtered(&filter);
    unsigned long long sum = 0ULL;
    for (unsigned int y = first * unit; y < (end * unit); y += 1u)
    {
        const unsigned char *const line = &room[(unsigned long long)(y - (filter.top * unit)) * wide];
        if (kept != 0u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &last->pixels[(unsigned long long)y * last->stride], .src = line,
                       .bytes = wide);
        }
        else if (y < height)
        {
            sum += av1_line_error(&from->pixels[(unsigned long long)y * from->stride], line, width);
        }
    }
    return sum;
}

// a worker of the strips: the next strip of a plane, until each one has a worker
static int av1_strips_ran(void *context, unsigned long long item)
{
    // Explicit cast reads the context as the strips that the call shares
    Av1Strips *const strips = (Av1Strips *)context;
    const Av1Work *const work = strips->work;
    unsigned char *const room = &work->strips[item * AV1_STRIP_ROOM(work->across)];
    const unsigned int count = (work->down + AV1_STRIP - 1u) / AV1_STRIP;
    for (;;)
    {
        const unsigned long long next = EMBED_CALL(embed_atomic_u64_table.fetch_add, EmbedAtomicU64FetchAddCfg,
                                                   .word = &strips->next, .value = 1ULL);
        if (next >= ((unsigned long long)count * AV1_PLANES))
        {
            return 1;
        }
        // a frame has far fewer than 2^32 strips
        const unsigned int index = (unsigned int)(next / AV1_PLANES);
        const unsigned int plane = (unsigned int)(next % AV1_PLANES);
        if (strips->kept != 0u)
        {
            (void)av1_strip_filtered(work, plane, index, work->strengths, 1u, room);
            continue;
        }
        Av1Search *const search = &strips->searches[plane];
        const unsigned int first = index * AV1_STRIP;
        const unsigned int top = (first != 0u) ? (first - 1u) : 0u;
        const unsigned int end = first + AV1_STRIP + 1u;
        // a strip with no strength has the same error in each try, and the search compares the errors alone
        const int moves = (search->tried != 0u) && av1_strip_moves(work, top, (end < work->down) ? end : work->down);
        for (unsigned int at = 0u; moves && (at < search->tried); at += 1u)
        {
            const unsigned int strength = search->tries[at];
            const unsigned int strengths[AV1_STRENGTHS] = {strength, strength, strength, strength};
            const unsigned long long error = av1_strip_filtered(work, plane, index, strengths, 0u, room);
            (void)EMBED_CALL(embed_atomic_u64_table.fetch_add, EmbedAtomicU64FetchAddCfg, .word = &search->sums[at],
                             .value = error);
        }
    }
}

// the workers over each strip of the three planes
static void av1_strips_shared(Av1Strips *strips)
{
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &strips->next, .value = 0ULL);
    (void)platform_each(strips->work->workers_count, strips->work->workers_count, av1_strips_ran, strips);
}

// The strengths that the next round tries: the best one, and the two a step from it. The answer is their count
static unsigned int av1_search_tries(Av1Search *search)
{
    const unsigned int best = search->best;
    const unsigned int above = best + search->step;
    const unsigned int places[AV1_TRIES] = {best, (best > search->step) ? (best - search->step) : 0u,
                                            (above < AV1_STRENGTH_MOST) ? above : AV1_STRENGTH_MOST};
    search->tried = 0u;
    for (unsigned int at = 0u; (search->step != 0u) && (at < AV1_TRIES); at += 1u)
    {
        const unsigned int place = places[at];
        const int twice = (at != 0u) && (place == best);
        if ((search->errors[place] == AV1_ERROR_NONE) && !twice)
        {
            EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &search->sums[search->tried],
                       .value = 0ULL);
            search->tries[search->tried] = place;
            search->tried += 1u;
        }
    }
    return search->tried;
}

// the best strength after a round. Where neither side is better, the step halves
static void av1_search_moved(Av1Search *search)
{
    for (unsigned int at = 0u; at < search->tried; at += 1u)
    {
        search->errors[search->tries[at]] =
            EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &search->sums[at]);
    }
    const unsigned int best = search->best;
    const unsigned int above = best + search->step;
    const unsigned int low = (best > search->step) ? (best - search->step) : 0u;
    const unsigned int high = (above < AV1_STRENGTH_MOST) ? above : AV1_STRENGTH_MOST;
    unsigned int next = (search->errors[low] < search->errors[best]) ? low : best;
    next = (search->errors[high] < search->errors[next]) ? high : next;
    search->step = (next == best) ? (search->step / 2u) : search->step;
    search->best = next;
}

void av1_strengths_found(Av1Work *work)
{
    for (unsigned int at = 0u; at < (work->across * work->down); at += 1u)
    {
        const Av1Unit *const unit = &work->units[at];
        // A block that stays has the pixels of the frame before, which went through the filter
        work->edges[at] = (Av1Edge){.wide = unit->wide,
                                    .high = unit->high,
                                    .stays = ((unit->moved != 0u) && (unit->how == AV1_MOVED_ZERO)) ? 1u : 0u};
    }
    Av1Strips strips = {.work = work};
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        Av1Search *const search = &strips.searches[plane];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = search->errors, .val = 255, .bytes = EMBED_SIZEOF(search->errors));
        search->best = work->strengths[(plane == 0u) ? 0u : (plane + 1u)];
        search->step = (search->best < 16u) ? 4u : (search->best / 4u);
    }
    for (;;)
    {
        unsigned int open = 0u;
        unsigned int tried = 0u;
        for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
        {
            tried += av1_search_tries(&strips.searches[plane]);
            open |= strips.searches[plane].step;
        }
        if (open == 0u)
        {
            break;
        }
        if (tried != 0u)
        {
            av1_strips_shared(&strips);
        }
        for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
        {
            av1_search_moved(&strips.searches[plane]);
        }
    }
    // a frame whose luma has no strength has none for the chroma
    const unsigned int luma = strips.searches[0].best;
    work->strengths[0] = luma;
    work->strengths[1] = luma;
    work->strengths[2] = (luma != 0u) ? strips.searches[1].best : 0u;
    work->strengths[3] = (luma != 0u) ? strips.searches[2].best : 0u;
}

void av1_frame_filtered(Av1Work *work)
{
    Av1Strips strips = {.work = work, .kept = 1u};
    av1_strips_shared(&strips);
}
