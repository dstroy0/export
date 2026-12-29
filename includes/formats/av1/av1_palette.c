// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_palette.c: a block of AV1 with a palette. The luma of such a block has 2 to 8 values, and each pixel says which
// one it is. The section numbers are 5.11.46 for the values, 5.11.49 for the pixels, and 5.11.50 for the chances of a
// pixel.
//
// A pixel has the value of the palette that is nearest to it in the raster. Thus the palette alone says the place of
// each pixel in it, and no block keeps those places
#include "av1_write.h"

#include "memoria_operor/memoria_operor.h"

// the values of a byte, the steps of the search for a palette, and the most values of a block that it takes
#define PALETTE_BYTES 256u
#define PALETTE_STEPS 50u
#define PALETTE_SPREAD 64u

// the row of chances for the palettes of a block, by its size
EMBED_INLINE unsigned int palette_size_row(const Av1Place *place)
{
    return (place->wide + place->high) - (2u * AV1_BLOCK_LEAST);
}

// the row of chances that says whether the block has a palette, by the blocks above it and to its left
static unsigned short *palette_flag_row(const Av1Place *place)
{
    const Av1Work *const work = place->work;
    const unsigned int above = (place->above && (av1_unit(work, place->x, place->y - 1u)->colors != 0u)) ? 1u : 0u;
    const unsigned int left = (place->left && (av1_unit(work, place->x - 1u, place->y)->colors != 0u)) ? 1u : 0u;
    return place->worker->chances->modes.palette[palette_size_row(place)][above + left];
}

unsigned int av1_palette_none(const Av1Place *place)
{
    return av1_price(palette_flag_row(place), 0u);
}

// The values of the palettes above the block and to its left, in their order and each one once. The answer is their
// count. The row above a superblock gives none
static unsigned int palette_cached(const Av1Place *place, unsigned char *cache)
{
    const Av1Work *const work = place->work;
    const Av1Unit *const above =
        (place->above && ((place->y % AV1_SIDE_MOST) != 0u)) ? av1_unit(work, place->x, place->y - 1u) : EMBED_NULL;
    const Av1Unit *const left = place->left ? av1_unit(work, place->x - 1u, place->y) : EMBED_NULL;
    const unsigned int aboves = (above != EMBED_NULL) ? above->colors : 0u;
    const unsigned int lefts = (left != EMBED_NULL) ? left->colors : 0u;
    unsigned int count = 0u;
    unsigned int up = 0u;
    unsigned int across = 0u;
    while ((up < aboves) || (across < lefts))
    {
        const int is_left = (across < lefts) && ((up >= aboves) || (left->palette[across] < above->palette[up]));
        const unsigned char value = is_left ? left->palette[across] : above->palette[up];
        across += is_left ? 1u : 0u;
        up += is_left ? 0u : 1u;
        if ((count == 0u) || (cache[count - 1u] != value))
        {
            cache[count] = value;
            count += 1u;
        }
    }
    return count;
}

// the least count of bits that hold each number below `count`
static unsigned int palette_width(unsigned int count)
{
    unsigned int width = 0u;
    while ((1u << width) < count)
    {
        width += 1u;
    }
    return width;
}

// the values of `unit` that the cache does not have, `count` of them at `fresh`, one after another
static unsigned int palette_fresh_said(Av1Coder *coder, const unsigned char *fresh, unsigned int count)
{
    if (count == 0u)
    {
        return 0u;
    }
    unsigned int price = av1_bits_said(coder, fresh[0], 8u);
    if (count == 1u)
    {
        return price;
    }
    // each next value is a step of 1 at least, and the widest step says the bits of all of them
    unsigned int widest = 5u;
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        const unsigned int width = palette_width((unsigned int)fresh[at] - fresh[at - 1u]);
        widest = av1_greater(widest, width);
    }
    price += av1_bits_said(coder, widest - 5u, 2u);
    unsigned int bits = widest;
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        price += av1_bits_said(coder, (unsigned int)fresh[at] - fresh[at - 1u] - 1u, bits);
        // the values over the last one can need fewer bits
        bits = av1_lesser(bits, palette_width(PALETTE_BYTES - 1u - fresh[at]));
    }
    return price;
}

unsigned int av1_palette_head_said(const Av1Place *place, Av1Coder *coder, const Av1Unit *unit)
{
    const unsigned int count = unit->colors;
    unsigned int price = av1_said(coder, palette_flag_row(place), 2u, (count != 0u) ? 1u : 0u);
    if (count == 0u)
    {
        return price;
    }
    price += av1_said(coder, place->worker->chances->modes.palette_size[palette_size_row(place)], 7u, count - 2u);
    unsigned char cache[2u * AV1_COLORS];
    unsigned char fresh[AV1_COLORS];
    const unsigned int cached = palette_cached(place, cache);
    // The palette and the cache are in their order. A value of the palette that the cache passed is a fresh one
    unsigned int at = 0u;
    unsigned int taken = 0u;
    unsigned int fresh_count = 0u;
    for (unsigned int place_in = 0u; (place_in < cached) && (taken < count); place_in += 1u)
    {
        while ((at < count) && (unit->palette[at] < cache[place_in]))
        {
            fresh[fresh_count] = unit->palette[at];
            fresh_count += 1u;
            at += 1u;
        }
        const unsigned int has = ((at < count) && (unit->palette[at] == cache[place_in])) ? 1u : 0u;
        price += av1_bits_said(coder, has, 1u);
        at += has;
        taken += has;
    }
    for (; at < count; at += 1u)
    {
        fresh[fresh_count] = unit->palette[at];
        fresh_count += 1u;
    }
    return price + palette_fresh_said(coder, fresh, fresh_count);
}

// the pixels of the block that the frame has, across and down
static void palette_inside(const Av1Place *place, unsigned int *width, unsigned int *height)
{
    *width = av1_lesser((place->work->across * AV1_LITTLE) - place->x, 1u << place->wide);
    *height = av1_lesser((place->work->down * AV1_LITTLE) - place->y, 1u << place->high);
}

// the place in the palette of `unit` of each pixel of the block that the frame has, into `map`
static void palette_mapped(const Av1Place *place, const Av1Unit *unit, unsigned char *map)
{
    // the nearest place for each value of a byte
    unsigned char nearest[PALETTE_BYTES];
    unsigned int own = 0u;
    for (unsigned int value = 0u; value < PALETTE_BYTES; value += 1u)
    {
        while (((own + 1u) < unit->colors) &&
               ((2u * value) > ((unsigned int)unit->palette[own] + unit->palette[own + 1u])))
        {
            own += 1u;
        }
        // a place is below 8
        nearest[value] = (unsigned char)own;
    }
    unsigned int width = 0u;
    unsigned int height = 0u;
    palette_inside(place, &width, &height);
    const Av1Plane *const from = &place->work->from[0];
    const unsigned char *const pixels = av1_at(place->work->from, place, 0u);
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        const unsigned char *const row = &pixels[(unsigned long long)y * from->stride];
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            map[(y * AV1_SIDE_MOST) + x] = nearest[row[x]];
        }
    }
}

void av1_palette_guessed(const Av1Place *place, const Av1Unit *unit, unsigned char *out)
{
    unsigned char map[AV1_SIDE_MOST * AV1_SIDE_MOST];
    palette_mapped(place, unit, map);
    unsigned int width = 0u;
    unsigned int height = 0u;
    palette_inside(place, &width, &height);
    for (unsigned int y = 0u; y < (1u << place->high); y += 1u)
    {
        unsigned char *const line = &out[y * AV1_SIDE_MOST];
        if (y >= height)
        {
            // the last row stands for those past the frame, and the last pixel of a row does so too
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line, .src = line - AV1_SIDE_MOST,
                       .bytes = (embed_word)1u << place->wide);
            continue;
        }
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            line[x] = unit->palette[map[(y * AV1_SIDE_MOST) + x]];
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &line[width], .val = line[width - 1u],
                   .bytes = (1u << place->wide) - width);
    }
}

// the row of chances of a pixel, for a palette of `count` values
static unsigned short *palette_pixel_row(Av1ModeChances *modes, unsigned int count, unsigned int row)
{
    switch (count)
    {
    case 2u:
        return modes->pixels_2[row];
    case 3u:
        return modes->pixels_3[row];
    case 4u:
        return modes->pixels_4[row];
    case 5u:
        return modes->pixels_5[row];
    case 6u:
        return modes->pixels_6[row];
    case 7u:
        return modes->pixels_7[row];
    default:
        return modes->pixels_8[row];
    }
}

// The symbol of the pixel at `at`, and the row of its chances into `row`. The order of the values starts with those of
// the pixels to the left, above, and between the two. Of those, the one with the most weight comes first. The other
// values keep their order
static unsigned int palette_ranked(const unsigned char *at, int has_left, int has_above, unsigned int *row)
{
    // the row for each sum of the weights, where no sum gives the places at 0 but the third one
    static const unsigned char s_rows[9] = {0u, 0u, 0u, 0u, 0u, 4u, 3u, 2u, 1u};
    unsigned int values[3] = {0u};
    unsigned int weights[3] = {0u};
    unsigned int count = 0u;
    const unsigned int near[3] = {has_left ? at[-1] : 0u, has_above ? at[-(int)AV1_SIDE_MOST] : 0u,
                                  (has_left && has_above) ? at[-(int)AV1_SIDE_MOST - 1] : 0u};
    const unsigned int near_weights[3] = {has_left ? 2u : 0u, has_above ? 2u : 0u, (has_left && has_above) ? 1u : 0u};
    for (unsigned int side = 0u; side < 3u; side += 1u)
    {
        unsigned int own = 0u;
        while ((own < count) && (values[own] != near[side]))
        {
            own += 1u;
        }
        if (near_weights[side] != 0u)
        {
            values[own] = near[side];
            weights[own] += near_weights[side];
            count += (own == count) ? 1u : 0u;
        }
    }
    // three numbers in their order: the greater weight first, and the lower value first where two are equal
    for (unsigned int pass = 0u; pass < 3u; pass += 1u)
    {
        const unsigned int one = pass % 2u;
        const unsigned int other = one + 1u;
        if ((other < count) &&
            ((weights[other] > weights[one]) || ((weights[other] == weights[one]) && (values[other] < values[one]))))
        {
            const unsigned int value = values[one];
            const unsigned int weight = weights[one];
            values[one] = values[other];
            weights[one] = weights[other];
            values[other] = value;
            weights[other] = weight;
        }
    }
    *row = s_rows[weights[0] + (2u * weights[1]) + (2u * weights[2])];
    unsigned int before = 0u;
    for (unsigned int own = 0u; own < count; own += 1u)
    {
        if (values[own] == *at)
        {
            return own;
        }
        before += (values[own] < *at) ? 1u : 0u;
    }
    return count + *at - before;
}

unsigned int av1_palette_pixels_said(const Av1Place *place, Av1Coder *coder, const Av1Unit *unit)
{
    const unsigned int count = unit->colors;
    if (count == 0u)
    {
        return 0u;
    }
    unsigned char map[AV1_SIDE_MOST * AV1_SIDE_MOST];
    palette_mapped(place, unit, map);
    unsigned int width = 0u;
    unsigned int height = 0u;
    palette_inside(place, &width, &height);
    // the first pixel has a bit less for the low values, where the count is no power of 2
    const unsigned int bits = palette_width(count + 1u);
    const unsigned int low = (1u << bits) - count;
    const int is_low = map[0] < low;
    unsigned int price = av1_bits_said(coder, is_low ? map[0] : (map[0] + low), is_low ? (bits - 1u) : bits);
    Av1ModeChances *const modes = &place->worker->chances->modes;
    // the other pixels go along the lines from the right above to the left below
    for (unsigned int line = 1u; line < (width + height - 1u); line += 1u)
    {
        const unsigned int first = av1_lesser(line, width - 1u);
        const unsigned int last = (line >= height) ? (line - height + 1u) : 0u;
        for (unsigned int left = (first - last) + 1u; left != 0u; left -= 1u)
        {
            const unsigned int x = last + left - 1u;
            const unsigned int y = line - x;
            unsigned int row = 0u;
            const unsigned int symbol = palette_ranked(&map[(y * AV1_SIDE_MOST) + x], x != 0u, y != 0u, &row);
            price += av1_said(coder, palette_pixel_row(modes, count, row), count, symbol);
        }
    }
    return price;
}

// `count` values at `values`, in their order, put into `unit` as its palette. A value that is 1 away from one of the
// cache becomes that one, as it then takes one bit
static void palette_kept(const unsigned int *values, unsigned int count, const unsigned char *cache,
                         unsigned int cached, Av1Unit *unit)
{
    unit->colors = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int value = values[at];
        unsigned int least = 2u;
        for (unsigned int own = 0u; own < cached; own += 1u)
        {
            const unsigned int apart =
                (cache[own] > values[at]) ? (cache[own] - values[at]) : (values[at] - cache[own]);
            value = (apart < least) ? cache[own] : value;
            least = av1_lesser(least, apart);
        }
        if ((unit->colors == 0u) || (value > unit->palette[unit->colors - 1u]))
        {
            // the value is a byte
            unit->palette[unit->colors] = (unsigned char)value;
            unit->colors += 1u;
        }
    }
}

// the `count` most frequent values of `counts` into `values`, in the order of the values
static void palette_frequent(const unsigned int *counts, unsigned int count, unsigned int *values)
{
    unsigned int found = 0u;
    for (unsigned int value = 0u; value < PALETTE_BYTES; value += 1u)
    {
        // a value goes in where fewer than `count` others are before it: more frequent ones, or lower ones as frequent
        unsigned int before = (counts[value] != 0u) ? 0u : count;
        for (unsigned int other = 0u; (other < PALETTE_BYTES) && (before < count); other += 1u)
        {
            before +=
                ((counts[other] > counts[value]) || ((counts[other] == counts[value]) && (other < value))) ? 1u : 0u;
        }
        if (before < count)
        {
            values[found] = value;
            found += 1u;
        }
    }
}

// `count` means of the values of `counts`, from the value `least` up to `greatest`. Each step moves a mean to the
// middle of the values that are nearest to it, until each one stays
static void palette_means(const unsigned int *counts, unsigned int least, unsigned int greatest, unsigned int count,
                          unsigned int *means)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        means[at] = least + ((((2u * at) + 1u) * (greatest - least)) / (2u * count));
    }
    unsigned int moved = 1u;
    for (unsigned int step = 0u; (moved != 0u) && (step < PALETTE_STEPS); step += 1u)
    {
        unsigned int sums[AV1_COLORS] = {0u};
        unsigned int shares[AV1_COLORS] = {0u};
        unsigned int own = 0u;
        for (unsigned int value = least; value <= greatest; value += 1u)
        {
            while (((own + 1u) < count) && ((2u * value) > (means[own] + means[own + 1u])))
            {
                own += 1u;
            }
            // 4096 pixels times 255 fit an unsigned int
            sums[own] += counts[value] * value;
            shares[own] += counts[value];
        }
        moved = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const unsigned int mean = (shares[at] != 0u) ? ((sums[at] + (shares[at] / 2u)) / shares[at]) : means[at];
            moved |= (mean != means[at]) ? 1u : 0u;
            means[at] = mean;
        }
    }
}

unsigned int av1_palettes_found(const Av1Place *place, Av1Unit *units)
{
    unsigned int counts[PALETTE_BYTES] = {0u};
    unsigned int width = 0u;
    unsigned int height = 0u;
    palette_inside(place, &width, &height);
    const Av1Plane *const from = &place->work->from[0];
    const unsigned char *const pixels = av1_at(place->work->from, place, 0u);
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        const unsigned char *const row = &pixels[(unsigned long long)y * from->stride];
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            counts[row[x]] += 1u;
        }
    }
    unsigned int least = PALETTE_BYTES;
    unsigned int greatest = 0u;
    unsigned int values = 0u;
    for (unsigned int value = 0u; value < PALETTE_BYTES; value += 1u)
    {
        const int has = counts[value] != 0u;
        least = has ? av1_lesser(least, value) : least;
        greatest = has ? value : greatest;
        values += has ? 1u : 0u;
    }
    if ((values < 2u) || (values > PALETTE_SPREAD))
    {
        return 0u;
    }
    unsigned char cache[2u * AV1_COLORS];
    const unsigned int cached = palette_cached(place, cache);
    // each count of values from the most down to 2, first with the most frequent values and then with the means
    unsigned int found = 0u;
    for (unsigned int count = av1_lesser(values, AV1_COLORS); count >= 2u; count -= 1u)
    {
        unsigned int tried[AV1_COLORS];
        palette_frequent(counts, count, tried);
        palette_kept(tried, count, cache, cached, &units[found]);
        found += (units[found].colors >= 2u) ? 1u : 0u;
        if (count < values)
        {
            palette_means(counts, least, greatest, count, tried);
            palette_kept(tried, count, cache, cached, &units[found]);
            found += (units[found].colors >= 2u) ? 1u : 0u;
        }
    }
    return found;
}
