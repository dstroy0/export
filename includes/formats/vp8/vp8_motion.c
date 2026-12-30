// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8_motion.c: a macroblock of VP8 from the frame before it, as sections 16 to 18 of RFC 6386 give it. A vector says
// how far the pixels moved, in quarters of a pixel of luma.
//
// The macroblocks round it give two vectors that cost few bits, and a search gives one more. The search starts at the
// best vector that the frame has near. It takes steps of whole pixels that get smaller, then halves and quarters. The
// macroblock takes the vector that costs the least with the levels of its difference
#include "vp8_write.h"

#include "memoria_operor/memoria_operor.h"

// the parts of a pixel of luma that a vector counts
#define VP8_QUARTERS 4
// the most of a component of a vector less the best one round it, and the pixels that a block can lie past the frame
#define VP8_VECTOR_MOST 1023
#define VP8_PAST 20
// The first branch of a component says whether it is short, and the second is its sign. The tree of a short one and the
// bits of a long one follow
#define VP8_VECTOR_LONG 0u
#define VP8_VECTOR_SIGN 1u
#define VP8_VECTOR_TREE 2u
#define VP8_VECTOR_BITS 9u
#define VP8_VECTOR_WIDTH 10u
// the most branches of a component
#define VP8_VECTOR_BRANCHES 12u
// the first step of a search in pixels, by whether the effort is low, and the effort from which it is wide
#define VP8_STEP_WIDE 16
#define VP8_STEP_NARROW 4
#define VP8_EFFORT_WIDE 3u
// the most turns of a search at one step
#define VP8_TURNS 16u
// a macroblock whose source did not change stays as it is where its error costs less than these bits
#define VP8_STILL_BITS 40ULL

// the filters between two pixels by the eighth of the way (section 18.3)
static const short s_filters[8][6] = {{0, 0, 128, 0, 0, 0},     {0, -6, 123, 12, -1, 0},  {2, -11, 108, 36, -8, 1},
                                      {0, -9, 93, 50, -6, 0},   {3, -16, 77, 77, -16, 3}, {0, -6, 50, 93, -9, 0},
                                      {1, -8, 36, 108, -11, 2}, {0, -1, 12, 123, -6, 0}};
// the chances of the ways to a vector, by the count of the macroblocks round it that agree (section 16.3)
static const unsigned char s_ways[6][4] = {{7u, 1u, 1u, 143u},    {14u, 18u, 14u, 107u},   {135u, 64u, 57u, 68u},
                                           {60u, 56u, 128u, 65u}, {159u, 134u, 128u, 34u}, {234u, 188u, 128u, 28u}};
// the first chances of a vector, and the chances that a frame changes each of them (section 17.2)
static const unsigned char s_vectors[2][VP8_VECTOR_CHANCES] = {
    {162u, 128u, 225u, 146u, 172u, 147u, 214u, 39u, 156u, 128u, 129u, 132u, 75u, 145u, 178u, 206u, 239u, 254u, 254u},
    {164u, 128u, 204u, 170u, 119u, 235u, 140u, 230u, 228u, 128u, 130u, 130u, 74u, 148u, 180u, 203u, 236u, 254u, 254u}};
static const unsigned char s_vector_updates[2][VP8_VECTOR_CHANCES] = {
    {237u, 246u, 253u, 253u, 254u, 254u, 254u, 254u, 254u, 254u, 254u, 254u, 254u, 254u, 250u, 250u, 252u, 254u, 254u},
    {231u, 243u, 245u, 253u, 254u, 254u, 254u, 254u, 254u, 254u, 254u, 254u, 254u, 254u, 251u, 251u, 254u, 254u, 254u}};
// the eight steps round a vector
static const signed char s_round[8][2] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};

// one branch of a component of a vector: its place in the chances, and its bit
typedef struct
{
    unsigned char place;
    unsigned char bit;
} Vp8Branch;

// What the macroblocks round a macroblock give it. A new vector starts from the first one, and the next two are
// those of the macroblocks. `chances` has the chances of the four ways
typedef struct
{
    Vp8Vector near[4];
    unsigned int chances[4];
} Vp8Near;

EMBED_INLINE int vp8_same(Vp8Vector one, Vp8Vector other)
{
    // each comparison gives 0 or 1
    return (int)(one.x == other.x) & (int)(one.y == other.y);
}

// `value` between `least` and `most`
EMBED_INLINE int vp8_inside(int value, int least, int most)
{
    return (value < least) ? least : ((value > most) ? most : value);
}

// `vector` with its block one macroblock past the frame at most
static Vp8Vector vp8_kept_near(const Vp8Work *work, unsigned int x, unsigned int y, Vp8Vector vector)
{
    // a frame has at most 1024 macroblocks across, and 64 quarters for each fit a short with their sign
    const int side = (int)VP8_MACRO * VP8_QUARTERS;
    return (Vp8Vector){(short)vp8_inside(vector.x, -((int)x + 1) * side, (int)(work->across - x) * side),
                       (short)vp8_inside(vector.y, -((int)y + 1) * side, (int)(work->down - y) * side)};
}

// the vectors and the chances that the macroblocks round the one at `x`, `y` give it
static void vp8_near_found(const Vp8Work *work, unsigned int x, unsigned int y, Vp8Near *near)
{
    const Vp8Macro *const macro = &work->macros[((unsigned long long)y * work->across) + x];
    // above it, to its left, and above that one. A macroblock past the frame has no vector
    const Vp8Macro *const round[3] = {(y != 0u) ? (macro - work->across) : EMBED_NULL,
                                      (x != 0u) ? (macro - 1) : EMBED_NULL,
                                      ((x != 0u) && (y != 0u)) ? (macro - work->across - 1) : EMBED_NULL};
    unsigned int counts[4] = {0u, 0u, 0u, 0u};
    unsigned int last = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = near->near, .val = 0, .bytes = EMBED_SIZEOF(near->near));
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const unsigned int weight = (at < 2u) ? 2u : 1u;
        if ((round[at] == EMBED_NULL) || (round[at]->moved == 0u))
        {
            continue;
        }
        const Vp8Vector vector = round[at]->vector;
        if (vp8_same(vector, (Vp8Vector){0, 0}))
        {
            counts[0] += weight;
            continue;
        }
        if ((last == 0u) || !vp8_same(vector, near->near[last]))
        {
            last += 1u;
            near->near[last] = vector;
        }
        counts[last] += weight;
    }
    // with three vectors, the last one can be the first one again
    counts[1] += ((counts[3] != 0u) && vp8_same(near->near[3], near->near[1])) ? 1u : 0u;
    // no macroblock of this writer has a vector for each part, and thus the last count is 0
    counts[3] = 0u;
    if (counts[2] > counts[1])
    {
        const unsigned int count = counts[1];
        const Vp8Vector vector = near->near[1];
        counts[1] = counts[2];
        near->near[1] = near->near[2];
        counts[2] = count;
        near->near[2] = vector;
    }
    near->near[0] = (counts[1] >= counts[0]) ? near->near[1] : near->near[0];
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        near->near[at] = vp8_kept_near(work, x, y, near->near[at]);
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        near->chances[at] = s_ways[counts[at]][at];
    }
}

// The branches of the component `value` of a vector into `list`. The answer is their count
static unsigned int vp8_branches(int value, Vp8Branch *list)
{
    // a component is at most VP8_VECTOR_MOST either way
    const unsigned int size = (unsigned int)((value < 0) ? -value : value);
    unsigned int count = 0u;
    list[count++] = (Vp8Branch){VP8_VECTOR_LONG, (size > 7u) ? 1u : 0u};
    if (size > 7u)
    {
        // The bits 0 to 2, then those from 9 down to 4. The bit 3 is there only where one above it is 1
        for (unsigned int at = 0u; at < (VP8_VECTOR_WIDTH - 1u); at += 1u)
        {
            const unsigned int bit = (at < 3u) ? at : (VP8_VECTOR_WIDTH + 2u - at);
            // the place is at most 18, and the bit 0 or 1
            list[count++] = (Vp8Branch){(unsigned char)(VP8_VECTOR_BITS + bit), (unsigned char)((size >> bit) & 1u)};
        }
        if (size > 15u)
        {
            list[count++] = (Vp8Branch){VP8_VECTOR_BITS + 3u, (unsigned char)((size >> 3u) & 1u)};
        }
    }
    else
    {
        // a tree of three bits, whose branches lie in the order of a walk down its left side
        const unsigned int high = size >> 2u;
        const unsigned int middle = (size >> 1u) & 1u;
        list[count++] = (Vp8Branch){VP8_VECTOR_TREE, (unsigned char)high};
        list[count++] = (Vp8Branch){(unsigned char)(VP8_VECTOR_TREE + 1u + (3u * high)), (unsigned char)middle};
        list[count++] =
            (Vp8Branch){(unsigned char)(VP8_VECTOR_TREE + 2u + (3u * high) + middle), (unsigned char)(size & 1u)};
    }
    if (size != 0u)
    {
        list[count++] = (Vp8Branch){VP8_VECTOR_SIGN, (value < 0) ? 1u : 0u};
    }
    return count;
}

// the bits of `vector` in 256ths, as a step from `best`
static unsigned int vp8_vector_price(const Vp8Work *work, Vp8Vector vector, Vp8Vector best)
{
    // the row goes first
    const int parts[2] = {vector.y - best.y, vector.x - best.x};
    unsigned int price = 0u;
    for (unsigned int part = 0u; part < 2u; part += 1u)
    {
        Vp8Branch list[VP8_VECTOR_BRANCHES];
        const unsigned int count = vp8_branches(parts[part], list);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const unsigned int chance = work->vectors[part][list[at].place];
            price += work->prices[(list[at].bit != 0u) ? (256u - chance) : chance];
        }
    }
    return price;
}

// the bits of the way `how` to a vector in 256ths
static unsigned int vp8_way_price(const Vp8Work *work, const Vp8Near *near, unsigned int how)
{
    unsigned int price = VP8_MOVED_PRICE;
    for (unsigned int at = 0u; at < how; at += 1u)
    {
        price += work->prices[256u - near->chances[at]];
    }
    return price + work->prices[near->chances[how]];
}

// The `side` by `side` pixels at `from` moved into `out`, whose rows are VP8_MACRO apart. `across` and `down` are the
// eighths of a pixel past `from`
static void vp8_pixels_moved(unsigned char *out, const unsigned char *from, unsigned int stride, unsigned int side,
                             unsigned int across, unsigned int down)
{
    // the rows across first, two above the block and three below it
    unsigned char rows[(VP8_MACRO + 5u) * VP8_MACRO];
    // the rows have room for a block of the largest side
    if (side > VP8_MACRO)
    {
        return;
    }
    const short *const level = s_filters[across];
    const unsigned char *line = from - (2ULL * stride);
    for (unsigned int y = 0u; y < (side + 5u); y += 1u)
    {
        for (unsigned int x = 0u; x < side; x += 1u)
        {
            const unsigned char *const at = line + x;
            const int sum = (at[-2] * level[0]) + (at[-1] * level[1]) + (at[0] * level[2]) + (at[1] * level[3]) +
                            (at[2] * level[4]) + (at[3] * level[5]) + 64;
            // the value is 0 to 255 after the two tests
            rows[(y * VP8_MACRO) + x] = (unsigned char)vp8_inside(sum >> 7, 0, 255);
        }
        line += stride;
    }
    const short *const upright = s_filters[down];
    for (unsigned int y = 0u; y < side; y += 1u)
    {
        for (unsigned int x = 0u; x < side; x += 1u)
        {
            const unsigned char *const at = &rows[(y * VP8_MACRO) + x];
            const int sum = (at[0] * upright[0]) + (at[VP8_MACRO] * upright[1]) + (at[2u * VP8_MACRO] * upright[2]) +
                            (at[3u * VP8_MACRO] * upright[3]) + (at[4u * VP8_MACRO] * upright[4]) +
                            (at[5u * VP8_MACRO] * upright[5]) + 64;
            // the same as above
            out[(y * VP8_MACRO) + x] = (unsigned char)vp8_inside(sum >> 7, 0, 255);
        }
    }
}

// the prediction of the plane `plane` of the macroblock `place` through `vector`, into `out`
static void vp8_moved_predicted(const Vp8Place *place, unsigned int plane, Vp8Vector vector, unsigned char *out)
{
    const unsigned int side = (plane == 0u) ? VP8_MACRO : VP8_HALF;
    const Vp8Plane *const last = &place->work->last[plane];
    // a vector counts quarters of a pixel of luma, which are eighths of a pixel of chroma
    const int whole = (plane == 0u) ? 2 : 3;
    const unsigned int part = (plane == 0u) ? 2u : 1u;
    // the shifts go down, and the block lies inside the border of the plane
    const long long row = ((long long)place->y * side) + (vector.y >> whole);
    const long long column = ((long long)place->x * side) + (vector.x >> whole);
    const unsigned char *const from = last->pixels + (row * (long long)last->stride) + column;
    // the mask leaves the eighths of a pixel, which are not below 0
    const unsigned int across = ((unsigned int)vector.x * part) & 7u;
    const unsigned int down = ((unsigned int)vector.y * part) & 7u;
    if ((across | down) != 0u)
    {
        vp8_pixels_moved(out, from, last->stride, side, across, down);
        return;
    }
    for (unsigned int y = 0u; y < side; y += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + ((unsigned long long)y * VP8_MACRO),
                   .src = from + ((unsigned long long)y * last->stride), .bytes = side);
    }
}

// the sum of the differences of the 256 pixels of luma at `one` and at `other`
static unsigned int vp8_apart(const unsigned char *one, unsigned int one_stride, const unsigned char *other,
                              unsigned int other_stride)
{
    unsigned int sum = 0u;
    for (unsigned int y = 0u; y < VP8_MACRO; y += 1u)
    {
        for (unsigned int x = 0u; x < VP8_MACRO; x += 1u)
        {
            // both are bytes, and a size is not below 0
            const int apart = (int)one[x] - (int)other[x];
            sum += (unsigned int)((apart < 0) ? -apart : apart);
        }
        one += one_stride;
        other += other_stride;
    }
    return sum;
}

// whether `vector` can go into the frame: its block stays near the frame, and its step from `best` has a code
static int vp8_vector_fits(const Vp8Place *place, Vp8Vector vector, Vp8Vector best)
{
    const Vp8Work *const work = place->work;
    // the pixels of a frame are at most 16384 either way
    const int left = ((int)(place->x * VP8_MACRO) * VP8_QUARTERS) + vector.x;
    const int top = ((int)(place->y * VP8_MACRO) * VP8_QUARTERS) + vector.y;
    const int right = (int)((work->across - 1u) * VP8_MACRO) * VP8_QUARTERS;
    const int bottom = (int)((work->down - 1u) * VP8_MACRO) * VP8_QUARTERS;
    const int past = VP8_PAST * VP8_QUARTERS;
    const int across = vector.x - best.x;
    const int down = vector.y - best.y;
    return (left >= -past) && (top >= -past) && (left <= (right + past)) && (top <= (bottom + past)) &&
           (across >= -VP8_VECTOR_MOST) && (across <= VP8_VECTOR_MOST) && (down >= -VP8_VECTOR_MOST) &&
           (down <= VP8_VECTOR_MOST);
}

// a vector in a search with its cost, and the vector that its price starts from
typedef struct
{
    Vp8Vector vector;
    unsigned long long cost;
    Vp8Vector best;
} Vp8Search;

// `vector` taken into `search` where it costs less. Whole pixels compare by the sum of their differences, and the parts
// of a pixel by the size of the transform of it
static int vp8_tried(Vp8Place *place, Vp8Search *search, Vp8Vector vector, int whole)
{
    const Vp8Work *const work = place->work;
    if (!vp8_vector_fits(place, vector, search->best))
    {
        return 0;
    }
    const unsigned char *const from = vp8_source(place, 0u);
    const unsigned int stride = work->from[0].stride;
    unsigned long long cost = (unsigned long long)work->near_factor * vp8_vector_price(work, vector, search->best);
    if (whole)
    {
        const Vp8Plane *const last = &work->last[0];
        // the block lies inside the border of the plane
        const long long row = ((long long)place->y * VP8_MACRO) + (vector.y / VP8_QUARTERS);
        const long long column = ((long long)place->x * VP8_MACRO) + (vector.x / VP8_QUARTERS);
        cost += 256ULL * vp8_apart(from, stride, last->pixels + (row * (long long)last->stride) + column, last->stride);
    }
    else
    {
        vp8_moved_predicted(place, 0u, vector, place->guess);
        for (unsigned int at = 0u; at < 16u; at += 1u)
        {
            const unsigned int x = 4u * (at % 4u);
            const unsigned int y = 4u * (at / 4u);
            cost += 256ULL * vp8_difference(from + ((unsigned long long)y * stride) + x, stride,
                                            &place->guess[(y * VP8_MACRO) + x]);
        }
    }
    const int better = cost < search->cost;
    search->vector = better ? vector : search->vector;
    search->cost = better ? cost : search->cost;
    return better;
}

// The steps of `step` quarters round the vector of `search`, again and again while one of them costs less
static void vp8_stepped(Vp8Place *place, Vp8Search *search, int step, unsigned int turns, int whole)
{
    int better = 1;
    for (unsigned int turn = 0u; better && (turn < turns); turn += 1u)
    {
        const Vp8Vector middle = search->vector;
        better = 0;
        for (unsigned int at = 0u; at < 8u; at += 1u)
        {
            // a vector is at most 16384 pixels less the frame, and a step 64 quarters
            const Vp8Vector vector = {(short)(middle.x + (s_round[at][0] * step)),
                                      (short)(middle.y + (s_round[at][1] * step))};
            better |= vp8_tried(place, search, vector, whole);
        }
    }
}

// The best vector of its own for the macroblock `place`, near those of `near` and that of the same place before
static Vp8Vector vp8_vector_searched(Vp8Place *place, const Vp8Near *near, Vp8Vector before)
{
    Vp8Search search = {.cost = ~0ULL, .best = near->near[0]};
    const Vp8Vector starts[4] = {{0, 0}, near->near[1], near->near[2], before};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        // the nearest whole pixel, whose quarters are 0
        const Vp8Vector whole = {(short)((starts[at].x / VP8_QUARTERS) * VP8_QUARTERS),
                                 (short)((starts[at].y / VP8_QUARTERS) * VP8_QUARTERS)};
        (void)vp8_tried(place, &search, whole, 1);
    }
    const int first = (place->work->effort >= VP8_EFFORT_WIDE) ? VP8_STEP_WIDE : VP8_STEP_NARROW;
    for (int step = first; step >= 1; step /= 2)
    {
        vp8_stepped(place, &search, step * VP8_QUARTERS, VP8_TURNS, 1);
    }
    // the cost of the parts of a pixel is another one, and the vector so far starts it
    const Vp8Vector whole = search.vector;
    search.cost = ~0ULL;
    (void)vp8_tried(place, &search, whole, 0);
    vp8_stepped(place, &search, 2, 1u, 0);
    vp8_stepped(place, &search, 1, 1u, 0);
    return search.vector;
}

// The cost of the macroblock `place` through `vector` by the way `how`, into `moved` where it is less than the cost
// there. The macroblock can have no level at all, which is best where the difference is only noise
static void vp8_way_made(Vp8Place *place, const Vp8Near *near, unsigned int how, Vp8Vector vector, Vp8Moved *moved)
{
    const Vp8Work *const work = place->work;
    const unsigned int price =
        vp8_way_price(work, near, how) + ((how == VP8_MOVED_NEW) ? vp8_vector_price(work, vector, near->near[0]) : 0u);
    vp8_moved_predicted(place, 0u, vector, place->guess);
    const unsigned long long empty = vp8_cost(
        work, vp8_error(vp8_source(place, 0u), work->from[0].stride, place->guess, VP8_MACRO, VP8_MACRO), price);
    short levels[VP8_BLOCKS][16];
    const unsigned long long full = vp8_whole_coded(place, levels, price);
    const unsigned long long cost = (empty <= full) ? empty : full;
    if (cost >= moved->cost)
    {
        return;
    }
    moved->cost = cost;
    moved->how = how;
    moved->vector = vector;
    if (empty <= full)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = moved->levels, .val = 0, .bytes = EMBED_SIZEOF(moved->levels));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = moved->kept, .src = place->guess, .bytes = EMBED_SIZEOF(moved->kept));
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = moved->levels, .src = levels, .bytes = EMBED_SIZEOF(moved->levels));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = moved->kept, .src = place->kept, .bytes = EMBED_SIZEOF(moved->kept));
}

// 1 where the macroblock `place` has the same source as in the frame before
static int vp8_still(const Vp8Place *place)
{
    const Vp8Work *const work = place->work;
    int same = 1;
    for (unsigned int plane = 0u; same && (plane < 3u); plane += 1u)
    {
        const unsigned int side = (plane == 0u) ? VP8_MACRO : VP8_HALF;
        const unsigned int stride = work->from[plane].stride;
        const unsigned long long at = (((unsigned long long)place->y * stride) + place->x) * side;
        for (unsigned int row = 0u; same && (row < side); row += 1u)
        {
            const unsigned long long line = at + ((unsigned long long)row * stride);
            same = EMBED_CALL(memor.cmp, MemoriaCfg, .src = work->from[plane].pixels + line,
                              .other = work->before[plane].pixels + line, .bytes = side) == 0;
        }
    }
    return same;
}

void vp8_moved_made(Vp8Place *place, Vp8Moved *moved)
{
    const Vp8Work *const work = place->work;
    const Vp8Vector zero = {0, 0};
    // the macroblock still has the vector of the frame before
    const Vp8Vector before = place->macro->vector;
    vp8_moved_predicted(place, 0u, zero, place->guess);
    const unsigned long long error =
        vp8_error(vp8_source(place, 0u), work->from[0].stride, place->guess, VP8_MACRO, VP8_MACRO);
    const int clear = work->clear[(place->macro - work->macros)] != 0u;
    if (clear || (vp8_still(place) && ((error * 256ULL) <= (work->factor * VP8_STILL_BITS * 256ULL))))
    {
        *moved = (Vp8Moved){.cost = 0ULL, .settled = 1u, .how = VP8_MOVED_ZERO};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = moved->kept, .src = place->guess, .bytes = EMBED_SIZEOF(moved->kept));
        return;
    }
    Vp8Near near;
    vp8_near_found(work, place->x, place->y, &near);
    vp8_way_made(place, &near, VP8_MOVED_ZERO, zero, moved);
    for (unsigned int how = VP8_MOVED_NEAREST; how <= VP8_MOVED_NEAR; how += 1u)
    {
        if (!vp8_same(near.near[how], zero))
        {
            vp8_way_made(place, &near, how, near.near[how], moved);
        }
    }
    const Vp8Vector searched = vp8_vector_searched(place, &near, before);
    if (!vp8_same(searched, zero) && !vp8_same(searched, near.near[1]) && !vp8_same(searched, near.near[2]))
    {
        vp8_way_made(place, &near, VP8_MOVED_NEW, searched, moved);
    }
}

// the blocks of the chroma `plane` with no level, and the prediction `guess` as the pixels of the frame
static void vp8_chroma_plain(Vp8Place *place, unsigned int plane)
{
    const unsigned int stride = place->work->made[plane].stride;
    unsigned char *const to = vp8_target(place, plane);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = place->macro->levels[12u + (4u * plane)], .val = 0,
               .bytes = 4u * EMBED_SIZEOF(place->macro->levels[0]));
    for (unsigned int row = 0u; row < VP8_HALF; row += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to + ((unsigned long long)row * stride),
                   .src = &place->guess[row * VP8_MACRO], .bytes = VP8_HALF);
    }
}

void vp8_moved_chroma(Vp8Place *place)
{
    const Vp8Work *const work = place->work;
    const int clear = work->clear[(place->macro - work->macros)] != 0u;
    place->macro->chroma = VP8_MODE_DC;
    for (unsigned int plane = 1u; plane < 3u; plane += 1u)
    {
        const unsigned char *const from = vp8_source(place, plane);
        const unsigned int stride = work->from[plane].stride;
        vp8_moved_predicted(place, plane, place->macro->vector, place->guess);
        const unsigned long long empty =
            clear ? 0ULL : (256ULL * vp8_error(from, stride, place->guess, VP8_MACRO, VP8_HALF));
        if (empty == 0ULL)
        {
            vp8_chroma_plain(place, plane);
            continue;
        }
        vp8_chroma_coded(place, plane);
        unsigned int bits = 0u;
        for (unsigned int block = 0u; block < 4u; block += 1u)
        {
            bits += vp8_block_price(work->prices, &work->chances, place->macro->levels[12u + (4u * plane) + block],
                                    VP8_CHROMA, 0u);
        }
        const unsigned int full = vp8_error(from, stride, vp8_target(place, plane), work->made[plane].stride, VP8_HALF);
        if (empty <= vp8_cost(work, full, bits))
        {
            vp8_chroma_plain(place, plane);
        }
    }
}

void vp8_moved_put(Vp8Work *work, Vp8Bits *bits, unsigned int x, unsigned int y)
{
    const Vp8Macro *const macro = &work->macros[((unsigned long long)y * work->across) + x];
    Vp8Near near;
    if ((bits == EMBED_NULL) && (macro->how != VP8_MOVED_NEW))
    {
        return;
    }
    vp8_near_found(work, x, y, &near);
    if (bits != EMBED_NULL)
    {
        // the frame is the last one, and then the way to the vector
        vp8_bit_put(bits, 0u, 255u);
        for (unsigned int at = 0u; at < macro->how; at += 1u)
        {
            vp8_bit_put(bits, 1u, near.chances[at]);
        }
        vp8_bit_put(bits, 0u, near.chances[macro->how]);
    }
    if (macro->how != VP8_MOVED_NEW)
    {
        return;
    }
    // the row goes first
    const int parts[2] = {macro->vector.y - near.near[0].y, macro->vector.x - near.near[0].x};
    for (unsigned int part = 0u; part < 2u; part += 1u)
    {
        Vp8Branch list[VP8_VECTOR_BRANCHES];
        const unsigned int count = vp8_branches(parts[part], list);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (bits != EMBED_NULL)
            {
                vp8_bit_put(bits, list[at].bit, work->vectors[part][list[at].place]);
            }
            else
            {
                work->vector_ways[part][list[at].place][list[at].bit] += 1u;
            }
        }
    }
}

void vp8_vectors_put(Vp8Work *work, Vp8Bits *bits)
{
    const unsigned short *const prices = work->prices;
    for (unsigned int part = 0u; part < 2u; part += 1u)
    {
        for (unsigned int at = 0u; at < VP8_VECTOR_CHANCES; at += 1u)
        {
            const unsigned long long zeros = work->vector_ways[part][at][0];
            const unsigned long long ones = work->vector_ways[part][at][1];
            const unsigned long long sum = zeros + ones;
            // The format gives a chance 7 bits. The share is at most 128, and a chance of 0 stands for 1
            const unsigned int share = (sum != 0ULL) ? (unsigned int)(((zeros * 128ULL) + (sum / 2ULL)) / sum) : 64u;
            const unsigned int kept = (share > 127u) ? 127u : share;
            const unsigned int next = (kept != 0u) ? (kept * 2u) : 1u;
            const unsigned int now = work->vectors[part][at];
            const unsigned int update = s_vector_updates[part][at];
            const unsigned long long before = (zeros * prices[now]) + (ones * prices[256u - now]) + prices[update];
            const unsigned long long after =
                (zeros * prices[next]) + (ones * prices[256u - next]) + prices[256u - update] + (7ULL * 256ULL);
            const int changes = after < before;
            vp8_bit_put(bits, changes ? 1u : 0u, update);
            if (changes)
            {
                vp8_number_put(bits, kept, 7u);
                // the value is 1 to 254
                work->vectors[part][at] = (unsigned char)next;
            }
        }
    }
}

void vp8_vectors_begun(Vp8Work *work)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = work->vectors, .src = s_vectors, .bytes = EMBED_SIZEOF(work->vectors));
}
