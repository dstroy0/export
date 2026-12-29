// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_motion.c: what a block of AV1 takes from the frame before. The vectors of the blocks round it make a list, the
// best one first, as section 7.10 of the specification gives it. A block takes one of them, or a step from one of them.
//
// A vector counts quarters of a pixel, and thus its numbers in eighths are even. The pixels between two others come
// from a filter of 8 pixels (section 7.11.3.4)
#include "av1_write.h"

#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"

// a vector of a block right beside this one gets this much weight more
#define AV1_NEAR_WEIGHT 640u
#define AV1_NEAR_MOST 8u
// how far past the frame a vector can go, in eighths, over the size of its block
#define AV1_VECTOR_BORDER 128
// a number of a vector or of a step is below this
#define AV1_VECTOR_MOST 16384
// the bits of the filter, and the shifts after its two passes
#define AV1_FILTER_ACROSS 3
#define AV1_FILTER_DOWN 11
// more than each cost of a vector
#define AV1_FAR 0xffffffffu
// the rows that the second pass reads round a block
#define AV1_FILTER_ROUND 7u

// the filter for each 16th of a pixel
static const signed char s_filter[16][8] = {
    {0, 0, 0, 64, 0, 0, 0, 0},    {0, 1, -3, 63, 4, -1, 0, 0},  {0, 1, -5, 61, 9, -2, 0, 0},
    {0, 1, -6, 58, 14, -4, 1, 0}, {0, 1, -7, 55, 19, -5, 1, 0}, {0, 1, -7, 51, 24, -6, 1, 0},
    {0, 1, -8, 47, 29, -6, 1, 0}, {0, 1, -7, 42, 33, -6, 1, 0}, {0, 1, -7, 38, 38, -7, 1, 0},
    {0, 1, -6, 33, 42, -7, 1, 0}, {0, 1, -6, 29, 47, -8, 1, 0}, {0, 1, -6, 24, 51, -7, 1, 0},
    {0, 1, -5, 19, 55, -7, 1, 0}, {0, 1, -4, 14, 58, -6, 1, 0}, {0, 0, -2, 9, 61, -5, 1, 0},
    {0, 0, -1, 4, 63, -3, 1, 0}};
// the same for a block of 4 pixels, which reads 4 of them
static const signed char s_filter_short[16][8] = {
    {0, 0, 0, 64, 0, 0, 0, 0},    {0, 0, -2, 63, 4, -1, 0, 0},  {0, 0, -4, 61, 9, -2, 0, 0},
    {0, 0, -5, 58, 14, -3, 0, 0}, {0, 0, -6, 55, 19, -4, 0, 0}, {0, 0, -6, 51, 24, -5, 0, 0},
    {0, 0, -7, 47, 29, -5, 0, 0}, {0, 0, -6, 42, 33, -5, 0, 0}, {0, 0, -6, 38, 38, -6, 0, 0},
    {0, 0, -5, 33, 42, -6, 0, 0}, {0, 0, -5, 29, 47, -7, 0, 0}, {0, 0, -5, 24, 51, -6, 0, 0},
    {0, 0, -4, 19, 55, -6, 0, 0}, {0, 0, -3, 14, 58, -5, 0, 0}, {0, 0, -2, 9, 61, -4, 0, 0},
    {0, 0, -1, 4, 63, -2, 0, 0}};

EMBED_INLINE int av1_same(Av1Vector one, Av1Vector other)
{
    return (one.x == other.x) && (one.y == other.y);
}

unsigned short *av1_moved_row(const Av1Place *place)
{
    const Av1Work *const work = place->work;
    const unsigned int above = (place->above && (av1_unit(work, place->x, place->y - 1u)->moved == 0u)) ? 1u : 0u;
    const unsigned int left = (place->left && (av1_unit(work, place->x - 1u, place->y)->moved == 0u)) ? 1u : 0u;
    const unsigned int both = ((above + left) == 2u) ? 3u : (above + left);
    return place->worker->chances->modes.moved[(place->above && place->left) ? both : (2u * (above + left))];
}

unsigned int av1_frames_row(const Av1Place *place)
{
    const Av1Work *const work = place->work;
    const int above = place->above && (av1_unit(work, place->x, place->y - 1u)->moved != 0u);
    const int left = place->left && (av1_unit(work, place->x - 1u, place->y)->moved != 0u);
    return (above || left) ? 2u : 1u;
}

// the list of the vectors while the walk round the block fills it
typedef struct
{
    const Av1Place *place;
    Av1Near *near;
    unsigned int found;
    unsigned int made;
} Av1Walk;

// The vector of the unit at `x`, `y` put into the list with `weight`, or `weight` added to it where the list has it
static void av1_near_added(Av1Walk *walk, unsigned int x, unsigned int y, unsigned int weight)
{
    const Av1Unit *const unit = av1_unit(walk->place->work, x, y);
    Av1Near *const near = walk->near;
    if (unit->moved == 0u)
    {
        return;
    }
    walk->found = 1u;
    walk->made += (unit->how == AV1_MOVED_NEW) ? 1u : 0u;
    unsigned int at = 0u;
    while ((at < near->count) && !av1_same(near->vectors[at], unit->vector))
    {
        at += 1u;
    }
    if (at < near->count)
    {
        near->weights[at] += weight;
    }
    else if (at < AV1_NEAR_MOST)
    {
        near->vectors[at] = unit->vector;
        near->weights[at] = weight;
        near->count += 1u;
    }
}

// The units beside the block `apart` units of 4 pixels before it: a row above where `down` is 1, else a column to its
// left. The answer is 1 where one of them moves
static unsigned int av1_line_walked(Av1Walk *walk, unsigned int apart, int down)
{
    const Av1Place *const place = walk->place;
    const Av1Work *const work = place->work;
    const unsigned int side = (1u << (down ? place->wide : place->high)) / AV1_UNIT;
    const unsigned int start = down ? (place->x / AV1_UNIT) : (place->y / AV1_UNIT);
    const unsigned int limit = (down ? work->across : work->down) * 2u;
    const unsigned int end = ((limit - start) < side) ? (limit - start) : side;
    const unsigned int line = down ? (place->y / AV1_UNIT) : (place->x / AV1_UNIT);
    const unsigned int first = (down ? place->worker->tile.top : place->worker->tile.left) / AV1_UNIT;
    // a line that is not right beside the block starts one unit later
    const unsigned int later = (apart > 1u) ? 1u : 0u;
    const unsigned int last = (down ? place->worker->tile.right : place->worker->tile.bottom) / AV1_UNIT;
    walk->found = 0u;
    if (line < (first + apart))
    {
        return 0u;
    }
    unsigned int at = 0u;
    while ((at < end) && ((start + later + at) < last))
    {
        const unsigned int along = (start + later + at) * AV1_UNIT;
        const unsigned int across = (line - apart) * AV1_UNIT;
        const unsigned int x = down ? along : across;
        const unsigned int y = down ? across : along;
        const Av1Unit *const unit = av1_unit(work, x, y);
        const unsigned int other = (1u << (down ? unit->wide : unit->high)) / AV1_UNIT;
        unsigned int length = (other < side) ? other : side;
        length = ((side >= AV1_SUPER) && (length < 4u)) ? 4u : length;
        av1_near_added(walk, x, y, length * 2u);
        at += length;
    }
    return walk->found;
}

// The place of the unit at the pixel `x`, `y` of a superblock in the order of its squares. It has the bits of its
// column and of its row by turns
static unsigned int av1_order_of(unsigned int x, unsigned int y)
{
    unsigned int order = 0u;
    for (unsigned int bit = 0u; bit < 3u; bit += 1u)
    {
        order |= (((x / AV1_LITTLE) >> bit) & 1u) << (2u * bit);
        order |= (((y / AV1_LITTLE) >> bit) & 1u) << ((2u * bit) + 1u);
    }
    return order;
}

int av1_corner_ready(const Av1Place *place)
{
    const unsigned int x = place->x + (1u << place->wide);
    if (!place->above || (x >= place->worker->tile.right))
    {
        return 0;
    }
    if ((place->y % AV1_SIDE_MOST) == 0u)
    {
        return 1;
    }
    if ((x % AV1_SIDE_MOST) == 0u)
    {
        return 0;
    }
    return av1_order_of(x % AV1_SIDE_MOST, (place->y % AV1_SIDE_MOST) - 1u) <
           av1_order_of(place->x % AV1_SIDE_MOST, place->y % AV1_SIDE_MOST);
}

int av1_foot_ready(const Av1Place *place)
{
    const unsigned int y = place->y + (1u << place->high);
    // a superblock has none of the blocks below it
    if (!place->left || (y >= place->worker->tile.bottom) || ((y % AV1_SIDE_MOST) == 0u))
    {
        return 0;
    }
    if ((place->x % AV1_SIDE_MOST) == 0u)
    {
        return 1;
    }
    return av1_order_of((place->x % AV1_SIDE_MOST) - 1u, y % AV1_SIDE_MOST) <
           av1_order_of(place->x % AV1_SIDE_MOST, place->y % AV1_SIDE_MOST);
}

// The vectors right beside the block that the walks passed over, for a list of less than two. A walk of a block of 64
// pixels takes one unit of 16 pixels at a time, and this one takes each block
static void av1_near_filled(Av1Walk *walk)
{
    const Av1Place *const place = walk->place;
    const Av1Work *const work = place->work;
    const unsigned int right = av1_lesser((work->across * AV1_LITTLE) - place->x, 1u << place->wide);
    const unsigned int below = av1_lesser((work->down * AV1_LITTLE) - place->y, 1u << place->high);
    const unsigned int end = av1_lesser(right, below);
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        const int beside = (pass == 0u) ? place->above : place->left;
        unsigned int at = 0u;
        while (beside && (at < end) && (walk->near->count < 2u))
        {
            const unsigned int x = (pass == 0u) ? (place->x + at) : (place->x - 1u);
            const unsigned int y = (pass == 0u) ? (place->y - 1u) : (place->y + at);
            const unsigned int count = walk->near->count;
            av1_near_added(walk, x, y, (count == 0u) ? 2u : 0u);
            if ((count != 0u) && (walk->near->count > count))
            {
                walk->near->weights[count] = 2u;
            }
            at += 1u << ((pass == 0u) ? av1_unit(work, x, y)->wide : av1_unit(work, x, y)->high);
        }
    }
}

// the entries of the list from `start` to `end` put in the order of their weights, where equal ones keep theirs
static void av1_near_ordered(Av1Near *near, unsigned int start, unsigned int end)
{
    while (end > start)
    {
        unsigned int next = start;
        for (unsigned int at = start + 1u; at < end; at += 1u)
        {
            if (near->weights[at - 1u] < near->weights[at])
            {
                const unsigned int weight = near->weights[at];
                const Av1Vector vector = near->vectors[at];
                near->weights[at] = near->weights[at - 1u];
                near->vectors[at] = near->vectors[at - 1u];
                near->weights[at - 1u] = weight;
                near->vectors[at - 1u] = vector;
                next = at;
            }
        }
        end = next;
    }
}

// `value` kept inside the frame of `most` pixels for a block of `side` pixels at `start`
static short av1_vector_kept(int value, unsigned int start, unsigned int side, unsigned int most)
{
    // a place of a frame is below 16384 pixels, and eight times that and the border fit an int
    const int border = AV1_VECTOR_BORDER + ((int)side * 8);
    const int low = -((int)start * 8) - border;
    const int high = (((int)most - (int)side - (int)start) * 8) + border;
    const int kept = (value < low) ? low : ((value > high) ? high : value);
    // a vector is a short, and a limit past it does not change it
    return (short)kept;
}

void av1_near_found(const Av1Place *place, Av1Near *near)
{
    const Av1Work *const work = place->work;
    const unsigned int width = 1u << place->wide;
    const unsigned int height = 1u << place->high;
    *near = (Av1Near){.count = 0u};
    Av1Walk walk = {.place = place, .near = near};
    unsigned int above = av1_line_walked(&walk, 1u, 1);
    unsigned int left = av1_line_walked(&walk, 1u, 0);
    walk.found = 0u;
    if (av1_corner_ready(place))
    {
        av1_near_added(&walk, place->x + width, place->y - 1u, 4u);
    }
    above |= walk.found;
    const unsigned int close = above + left;
    const unsigned int nearest = near->count;
    const unsigned int made = (walk.made != 0u) ? 1u : 0u;
    for (unsigned int at = 0u; at < nearest; at += 1u)
    {
        near->weights[at] += AV1_NEAR_WEIGHT;
    }
    walk.found = 0u;
    if (place->above && place->left)
    {
        av1_near_added(&walk, place->x - 1u, place->y - 1u, 4u);
    }
    above |= walk.found;
    above |= av1_line_walked(&walk, 3u, 1);
    left |= av1_line_walked(&walk, 3u, 0);
    above |= av1_line_walked(&walk, 5u, 1);
    left |= av1_line_walked(&walk, 5u, 0);
    const unsigned int total = above + left;
    av1_near_ordered(near, 0u, nearest);
    av1_near_ordered(near, nearest, near->count);
    av1_near_filled(&walk);
    near->new_row = (close == 0u) ? ((total != 0u) ? 1u : 0u) : (((close * 2u) + 1u) - made);
    near->near_row = (close == 0u) ? total : ((close == 1u) ? (2u + total) : 5u);
    for (unsigned int at = 0u; (at + 1u) < near->count; at += 1u)
    {
        const int strong = near->weights[at] >= AV1_NEAR_WEIGHT;
        near->rows[at] = strong ? ((near->weights[at + 1u] < AV1_NEAR_WEIGHT) ? 1u : 0u) : 2u;
    }
    for (unsigned int at = 0u; at < near->count; at += 1u)
    {
        Av1Vector *const vector = &near->vectors[at];
        vector->y = av1_vector_kept(vector->y, place->y, height, work->down * AV1_LITTLE);
        vector->x = av1_vector_kept(vector->x, place->x, width, work->across * AV1_LITTLE);
    }
}

// the symbol put where there is a coder, else its price
EMBED_INLINE unsigned int av1_said(Av1Coder *coder, unsigned short *row, unsigned int count, unsigned int symbol)
{
    if (coder == EMBED_NULL)
    {
        return av1_price(row, symbol);
    }
    av1_symbol(coder, row, count, symbol);
    return 0u;
}

// one number of a step, which is not 0, for the direction `down`
static unsigned int av1_number_said(Av1Coder *coder, Av1ModeChances *modes, unsigned int down, int value)
{
    unsigned int price = av1_said(coder, modes->sign[down], 2u, (value < 0) ? 1u : 0u);
    // the size of an even number less 1 is odd, and its low bit does not go out
    const unsigned int size = (unsigned int)((value < 0) ? -value : value) - 1u;
    const unsigned int whole = size >> 3u;
    const unsigned int part = (size >> 1u) & 3u;
    // the rank is the place of the top bit of the whole pixels
    const unsigned int rank = (whole < 2u) ? 0u : (63u - (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = whole));
    price += av1_said(coder, modes->class_of[down], 11u, rank);
    if (rank == 0u)
    {
        price += av1_said(coder, modes->low_bit[down], 2u, whole);
        return price + av1_said(coder, modes->low_part[down][whole], 4u, part);
    }
    for (unsigned int bit = 0u; bit < rank; bit += 1u)
    {
        price += av1_said(coder, modes->bits[down][bit], 2u, (whole >> bit) & 1u);
    }
    return price + av1_said(coder, modes->part[down], 4u, part);
}

// the way of a block to its vector, put or priced
static unsigned int av1_moved_said(Av1Coder *coder, const Av1Place *place, const Av1Near *near, const Av1Block *block)
{
    Av1ModeChances *const modes = &place->worker->chances->modes;
    const unsigned int frames = av1_frames_row(place);
    const unsigned int how = block->unit.how;
    // the first of the frames before
    unsigned int price = av1_said(coder, modes->frames[frames][0], 2u, 0u);
    price += av1_said(coder, modes->frames[frames][2], 2u, 0u);
    price += av1_said(coder, modes->frames[frames][3], 2u, 0u);
    price += av1_said(coder, modes->new_vector[near->new_row], 2u, (how == AV1_MOVED_NEW) ? 0u : 1u);
    if (how != AV1_MOVED_NEW)
    {
        price += av1_said(coder, modes->zero_vector[0], 2u, (how == AV1_MOVED_ZERO) ? 0u : 1u);
        if (how != AV1_MOVED_ZERO)
        {
            price += av1_said(coder, modes->near_vector[near->near_row], 2u, (how == AV1_MOVED_NEAREST) ? 0u : 1u);
        }
    }
    const unsigned int first = (how == AV1_MOVED_NEAR) ? 1u : 0u;
    const int listed = (how == AV1_MOVED_NEW) || (how == AV1_MOVED_NEAR);
    for (unsigned int at = first; listed && (at < (first + 2u)) && (near->count > (at + 1u)); at += 1u)
    {
        const unsigned int further = (block->near > at) ? 1u : 0u;
        price += av1_said(coder, modes->near_place[near->rows[at]], 2u, further);
        if (further == 0u)
        {
            break;
        }
    }
    if (how == AV1_MOVED_NEW)
    {
        const Av1Vector from = near->vectors[block->near];
        const int down = block->unit.vector.y - from.y;
        const int across = block->unit.vector.x - from.x;
        price += av1_said(coder, modes->joint, 4u, ((down != 0) ? 2u : 0u) | ((across != 0) ? 1u : 0u));
        price += (down != 0) ? av1_number_said(coder, modes, 0u, down) : 0u;
        price += (across != 0) ? av1_number_said(coder, modes, 1u, across) : 0u;
    }
    return price;
}

void av1_moved_put(const Av1Place *place, const Av1Near *near, const Av1Block *block)
{
    (void)av1_moved_said(place->worker->coder, place, near, block);
}

unsigned int av1_moved_price(const Av1Place *place, const Av1Near *near, const Av1Block *block)
{
    return av1_moved_said(EMBED_NULL, place, near, block);
}

// The pixels at `from` between others by the 16ths `across`, with four bits after the point. `rows` rows go into `out`
static void av1_filtered_across(const unsigned char *from, long long stride, unsigned int side, unsigned int rows,
                                const signed char *filter, short *out)
{
    const short taps[8] = {filter[0], filter[1], filter[2], filter[3], filter[4], filter[5], filter[6], filter[7]};
    for (unsigned int y = 0u; y < rows; y += 1u)
    {
        const unsigned char *const row = &from[(long long)y * stride];
        short *const line = &out[y * AV1_SIDE_MOST];
        for (unsigned int x = 0u; x < side; x += 1u)
        {
            const unsigned char *const pixel = &row[x];
            // The sizes of the taps have the sum 88 at most, and thus each part and each sum of parts fits a short
            short sum = (short)(taps[1] * pixel[-2]);
            sum = (short)(sum + (short)(taps[2] * pixel[-1]));
            sum = (short)(sum + (short)(taps[3] * pixel[0]));
            sum = (short)(sum + (short)(taps[4] * pixel[1]));
            sum = (short)(sum + (short)(taps[5] * pixel[2]));
            sum = (short)(sum + (short)(taps[6] * pixel[3]));
            // The first tap and the last one are 0. The filter has half of the numbers of the format, and thus the
            // shift is one less
            line[x] = (short)((sum + (1 << (AV1_FILTER_ACROSS - 2))) >> (AV1_FILTER_ACROSS - 1));
        }
    }
}

// `value` as a pixel
EMBED_INLINE unsigned char av1_pixel(int value)
{
    // the value is 0 to 255 after the two tests
    return (unsigned char)((value < 0) ? 0 : ((value > 255) ? 255 : value));
}

// the `width` by `height` pixels at `from` between the pixels by the 16ths `across` and `down`
static void av1_filtered_between(const unsigned char *from, long long stride, unsigned int width, unsigned int height,
                                 unsigned int across, unsigned int down, unsigned char *out)
{
    const signed char *const level = (width <= 4u) ? s_filter_short[across] : s_filter[across];
    const signed char *const upright = (height <= 4u) ? s_filter_short[down] : s_filter[down];
    short middle[(AV1_SIDE_MOST + AV1_FILTER_ROUND) * AV1_SIDE_MOST];
    if (down == 0u)
    {
        av1_filtered_across(from, stride, width, height, level, middle);
        for (unsigned int y = 0u; y < height; y += 1u)
        {
            const short *const line = &middle[y * AV1_SIDE_MOST];
            unsigned char *const row = &out[y * AV1_SIDE_MOST];
            for (unsigned int x = 0u; x < width; x += 1u)
            {
                row[x] = av1_pixel((line[x] + 8) >> 4);
            }
        }
        return;
    }
    av1_filtered_across(from - (3 * stride), stride, width, height + AV1_FILTER_ROUND, level, middle);
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        const short *const line = &middle[(y + 1u) * AV1_SIDE_MOST];
        unsigned char *const row = &out[y * AV1_SIDE_MOST];
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            // the first tap and the last one are 0
            const int sum =
                (upright[1] * line[x]) + (upright[2] * line[x + AV1_SIDE_MOST]) +
                (upright[3] * line[x + (2u * AV1_SIDE_MOST)]) + (upright[4] * line[x + (3u * AV1_SIDE_MOST)]) +
                (upright[5] * line[x + (4u * AV1_SIDE_MOST)]) + (upright[6] * line[x + (5u * AV1_SIDE_MOST)]);
            row[x] = av1_pixel((sum + (1 << (AV1_FILTER_DOWN - 2))) >> (AV1_FILTER_DOWN - 1));
        }
    }
}

void av1_moved_guess(const Av1Place *place, unsigned int plane, Av1Vector vector, unsigned char *out)
{
    const unsigned int half = (plane != 0u) ? 1u : 0u;
    const unsigned int width = (1u << place->wide) >> half;
    const unsigned int height = (1u << place->high) >> half;
    const long long stride = place->work->last[plane].stride;
    // a vector in 16ths of a pixel of the plane
    const int across = (half != 0u) ? vector.x : (2 * vector.x);
    const int down = (half != 0u) ? vector.y : (2 * vector.y);
    const unsigned char *const from = &av1_at(place->work->last, place, plane)[((down >> 4) * stride) + (across >> 4)];
    // the masks leave the 16ths
    const unsigned int part_across = (unsigned int)across & 15u;
    const unsigned int part_down = (unsigned int)down & 15u;
    if ((part_across | part_down) != 0u)
    {
        av1_filtered_between(from, stride, width, height, part_across, part_down, out);
        return;
    }
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[y * AV1_SIDE_MOST], .src = &from[y * stride], .bytes = width);
    }
}

// the sum of the sizes of the differences between the luma of `place` and the pixels at `other`
static unsigned int av1_apart(const Av1Place *place, const unsigned char *other, unsigned int stride, unsigned int most)
{
    const Av1Plane *const from = &place->work->from[0];
    const unsigned char *const pixels = av1_at(place->work->from, place, 0u);
    const unsigned int width = 1u << place->wide;
    unsigned int sum = 0u;
    for (unsigned int y = 0u; y < (1u << place->high); y += 1u)
    {
        const unsigned char *const one = &pixels[(unsigned long long)y * from->stride];
        const unsigned char *const two = &other[(unsigned long long)y * stride];
        unsigned int line = 0u;
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            line += (one[x] > two[x]) ? ((unsigned int)one[x] - two[x]) : ((unsigned int)two[x] - one[x]);
        }
        sum += line;
        if (sum >= most)
        {
            return sum;
        }
    }
    return sum;
}

// a search in work: the block, its list, and the best block so far with what it costs
typedef struct
{
    const Av1Place *place;
    const Av1Near *near;
    Av1Block best;
    unsigned int cost;
    unsigned char guess[AV1_SIDE_MOST * AV1_SIDE_MOST];
} Av1Search;

// 1 where a step goes from `from` to `to`, and each number of it fits the symbols
static int av1_step_fits(Av1Vector from, Av1Vector to)
{
    const int across = to.x - from.x;
    const int down = to.y - from.y;
    return ((across | down) != 0) && (across < AV1_VECTOR_MOST) && (across > -AV1_VECTOR_MOST) &&
           (down < AV1_VECTOR_MOST) && (down > -AV1_VECTOR_MOST);
}

// The way with the least price from the list to the vector of `block`, with the price into the answer
static unsigned int av1_way_found(const Av1Search *search, Av1Block *block)
{
    const Av1Near *const near = search->near;
    const Av1Vector vector = block->unit.vector;
    const unsigned int count = near->count;
    Av1Block tried = *block;
    unsigned int best = AV1_FAR;
    for (unsigned int way = 0u; way < 8u; way += 1u)
    {
        // no step, the nearest, the three near ones, and a step from the first three
        tried.unit.how = (way == 0u)   ? AV1_MOVED_ZERO
                         : (way == 1u) ? AV1_MOVED_NEAREST
                         : (way < 5u)  ? AV1_MOVED_NEAR
                                       : AV1_MOVED_NEW;
        // the place is 0 to 3
        tried.near = (unsigned char)((way < 2u) ? 0u : ((way < 5u) ? (way - 1u) : (way - 5u)));
        const Av1Vector from = (way == 0u) ? (Av1Vector){0, 0} : near->vectors[tried.near];
        const int listed = tried.near < ((tried.unit.how == AV1_MOVED_NEAR) ? ((count > 2u) ? count : 2u)
                                                                            : ((count > 1u) ? count : 1u));
        const int fits = (tried.unit.how == AV1_MOVED_NEW) ? av1_step_fits(from, vector) : av1_same(from, vector);
        if (listed && fits)
        {
            const unsigned int price = av1_moved_price(search->place, near, &tried);
            if (price < best)
            {
                best = price;
                *block = tried;
            }
        }
    }
    return best;
}

// the vector `x`, `y` tried, and kept where it costs less than the best one
static int av1_vector_tried(Av1Search *search, int y, int x)
{
    const Av1Place *const place = search->place;
    const Av1Work *const work = place->work;
    const Av1Vector vector = {av1_vector_kept(y, place->y, 1u << place->high, work->down * AV1_LITTLE),
                              av1_vector_kept(x, place->x, 1u << place->wide, work->across * AV1_LITTLE)};
    if (!av1_step_fits((Av1Vector){0, 0}, vector) && ((vector.x | vector.y) != 0))
    {
        return 0;
    }
    Av1Block block = search->best;
    block.unit.vector = vector;
    const unsigned int way = (av1_way_found(search, &block) * work->near_factor) / 4096u;
    if (way >= search->cost)
    {
        return 0;
    }
    const unsigned char *other = search->guess;
    unsigned int stride = AV1_SIDE_MOST;
    if (((vector.x | vector.y) & 7) == 0)
    {
        stride = work->last[0].stride;
        other = &av1_at(work->last, place, 0u)[((vector.y / 8) * (long long)stride) + (vector.x / 8)];
    }
    else
    {
        av1_moved_guess(place, 0u, vector, search->guess);
    }
    const unsigned int cost = way + av1_apart(place, other, stride, search->cost - way);
    if (cost >= search->cost)
    {
        return 0;
    }
    search->cost = cost;
    search->best = block;
    return 1;
}

// The vectors round the best one at the distance `step` tried, until none of them is better. The four beside it go
// first, and then the corners at the better sides
static void av1_vectors_round(Av1Search *search, int step, unsigned int turns)
{
    int better = 1;
    for (unsigned int turn = 0u; better && (turn < turns); turn += 1u)
    {
        const Av1Vector middle = search->best.unit.vector;
        better = av1_vector_tried(search, middle.y, middle.x - step);
        better |= av1_vector_tried(search, middle.y, middle.x + step);
        const int across = search->best.unit.vector.x - middle.x;
        const int side = middle.x + across;
        better |= av1_vector_tried(search, middle.y - step, side);
        better |= av1_vector_tried(search, middle.y + step, side);
    }
}

unsigned int av1_moved_searched(const Av1Place *place, const Av1Near *near, Av1Block *blocks)
{
    Av1Search search = {.place = place, .near = near, .best = blocks[0], .cost = AV1_FAR};
    const Av1Vector given = blocks[0].unit.vector;
    search.best.unit.moved = 1u;
    (void)av1_vector_tried(&search, 0, 0);
    // a block with less than an eighth of a step of the quantizer for a pixel does not move
    const unsigned int calm = ((1u << (place->wide + place->high)) * place->work->rest.step) / 128u;
    for (unsigned int at = 0u; (at < near->count) && (at < 4u) && (search.cost > calm); at += 1u)
    {
        (void)av1_vector_tried(&search, near->vectors[at].y, near->vectors[at].x);
    }
    blocks[0] = search.best;
    if (search.cost <= calm)
    {
        return 1u;
    }
    const unsigned int listed = search.cost;
    (void)av1_vector_tried(&search, given.y & ~7, given.x & ~7);
    // whole pixels first, from the near vectors out to far ones
    const Av1Vector start = search.best.unit.vector;
    (void)av1_vector_tried(&search, start.y & ~7, start.x & ~7);
    // a square of a larger one starts from the vector of that one, and does not go far from it
    const int wide = (place->work->effort > 3u) ? 256 : 128;
    // a half starts from the vector of its square, which went far already
    const int near_by = (place->wide != place->high) ? 8 : 32;
    const int far = ((place->wide == AV1_BLOCK_MOST) && (place->high == AV1_BLOCK_MOST)) ? wide : near_by;
    for (int step = far; step >= 8; step /= 2)
    {
        av1_vectors_round(&search, step, (step == 8) ? 6u : 2u);
    }
    av1_vectors_round(&search, 4, 2u);
    av1_vectors_round(&search, 2, 2u);
    if (search.cost >= listed)
    {
        return 1u;
    }
    blocks[1] = blocks[0];
    blocks[0] = search.best;
    return 2u;
}
