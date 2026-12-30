// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_put.c: the symbols of the blocks of AV1, in the order of section 5.11 of the specification. The blocks round a
// block say which chances its symbols go through. A reader knows those blocks too, and thus finds the same chances
#include "av1_write.h"

#include "memoria_operor/memoria_operor.h"

// the values of a partition that the writer uses, and those that a cut at the edge of the frame adds up
#define AV1_SPLIT_NONE 0u
#define AV1_SPLIT_LEVEL 1u
#define AV1_SPLIT_UPRIGHT 2u
#define AV1_SPLIT_FOUR 3u
#define AV1_SPLIT_LEVEL_A 4u
#define AV1_SPLIT_LEVEL_B 5u
#define AV1_SPLIT_UPRIGHT_A 6u
#define AV1_SPLIT_UPRIGHT_B 7u
#define AV1_SPLIT_LEVEL_4 8u
#define AV1_SPLIT_UPRIGHT_4 9u
#define AV1_WHOLE_CHANCE 32768u

Av1Place av1_place(Av1Worker *worker, unsigned int x, unsigned int y, unsigned int size, unsigned int order)
{
    return (Av1Place){.worker = worker,
                      .work = worker->work,
                      .x = x,
                      .y = y,
                      .wide = size,
                      .high = size,
                      .order = order,
                      .above = (y > worker->tile.top) ? 1 : 0,
                      .left = (x > worker->tile.left) ? 1 : 0};
}

Av1Place av1_half(const Av1Place *square, unsigned int way, unsigned int part)
{
    const unsigned int half = (1u << square->wide) / 2u;
    const int level = way == AV1_CUT_LEVEL;
    // a half has the places of half of the units of the square
    Av1Place half_place = av1_place(square->worker, square->x + ((!level && (part != 0u)) ? half : 0u),
                                    square->y + ((level && (part != 0u)) ? half : 0u), square->wide,
                                    square->order + (part * ((half * half * 2u) / AV1_LITTLES)));
    half_place.wide -= level ? 0u : 1u;
    half_place.high -= level ? 1u : 0u;
    return half_place;
}

unsigned short *av1_split_row(const Av1Place *place, unsigned int *count)
{
    const Av1Work *const work = place->work;
    Av1ModeChances *const modes = &place->worker->chances->modes;
    const unsigned int above =
        (place->above && (av1_unit(work, place->x, place->y - 1u)->wide < place->wide)) ? 1u : 0u;
    const unsigned int left = (place->left && (av1_unit(work, place->x - 1u, place->y)->high < place->high)) ? 1u : 0u;
    const unsigned int row = (left * 2u) + above;
    *count = (place->wide == AV1_BLOCK_LEAST) ? 4u : 10u;
    return (place->wide == 3u)   ? modes->split_8[row]
           : (place->wide == 4u) ? modes->split_16[row]
           : (place->wide == 5u) ? modes->split_32[row]
                                 : modes->split_64[row];
}

void av1_around_found(const Av1Place *place, unsigned int plane, unsigned int mode, unsigned int kind,
                      Av1Around *around)
{
    const Av1Work *const work = place->work;
    const unsigned int half = (plane != 0u) ? 1u : 0u;
    // the units of 4 pixels of the plane: the first ones, their count, and those that the frame has
    const unsigned int x = (place->x >> half) / AV1_UNIT;
    const unsigned int y = (place->y >> half) / AV1_UNIT;
    const unsigned int count = ((1u << place->wide) >> half) / AV1_UNIT;
    const unsigned int rows = ((1u << place->high) >> half) / AV1_UNIT;
    const unsigned int across = (work->across * AV1_LITTLE >> half) / AV1_UNIT;
    const unsigned int down = (work->down * AV1_LITTLE >> half) / AV1_UNIT;
    const unsigned char *const above = &work->above[plane][x];
    const unsigned char *const left = &place->worker->left[plane][y % (AV1_SUPER >> half)];
    unsigned int any_above = 0u;
    unsigned int any_left = 0u;
    unsigned int counts[4] = {0u, 0u, 0u, 0u};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int over = ((x + at) < across) ? above[at] : 0u;
        any_above |= over;
        counts[over >> AV1_SUM_BITS] += 1u;
    }
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        const unsigned int beside = ((y + at) < down) ? left[at] : 0u;
        any_left |= beside;
        counts[beside >> AV1_SUM_BITS] += 1u;
    }
    around->wide = place->wide - half;
    around->high = place->high - half;
    const unsigned int size = av1_greater(around->wide, around->high);
    around->size = size;
    around->chroma = half;
    around->kind = kind;
    around->mode = mode;
    // a luma transform has the size of its block
    around->empty = (plane == 0u) ? 0u : (7u + ((any_above != 0u) ? 1u : 0u) + ((any_left != 0u) ? 1u : 0u));
    around->sign = (counts[1] > counts[2]) ? 1u : ((counts[2] > counts[1]) ? 2u : 0u);
    // the sets of transforms end at 16 for a block from this frame, and at 32 for another block
    around->named = ((plane == 0u) && (size <= ((mode < AV1_MODES) ? 4u : 5u))) ? 1u : 0u;
}

void av1_sums_told(const Av1Place *place, const Av1Block *block)
{
    const Av1Work *const work = place->work;
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        const unsigned int half = (plane != 0u) ? 1u : 0u;
        const unsigned int x = (place->x >> half) / AV1_UNIT;
        const unsigned int y = ((place->y >> half) / AV1_UNIT) % (AV1_SUPER >> half);
        const embed_word count = ((1u << place->wide) >> half) / AV1_UNIT;
        const embed_word rows = ((1u << place->high) >> half) / AV1_UNIT;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &work->above[plane][x], .val = block->sums[plane], .bytes = count);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &place->worker->left[plane][y], .val = block->sums[plane],
                   .bytes = rows);
    }
}

// the modes of a block from this frame
static void av1_modes_put(const Av1Place *place, const Av1Block *block)
{
    // the rows of the modes above and to the left, by the kind of the mode
    static const unsigned char s_kinds[AV1_MODES] = {0u, 1u, 2u, 3u, 4u, 4u, 4u, 4u, 3u, 0u, 1u, 2u, 0u};
    const Av1Work *const work = place->work;
    Av1Coder *const coder = place->worker->coder;
    Av1ModeChances *const modes = &place->worker->chances->modes;
    const unsigned int mode = block->unit.mode;
    if (work->inter == 0u)
    {
        const unsigned int above = place->above ? av1_unit(work, place->x, place->y - 1u)->mode : AV1_DC;
        const unsigned int left = place->left ? av1_unit(work, place->x - 1u, place->y)->mode : AV1_DC;
        av1_symbol(coder, modes->key_modes[s_kinds[above]][s_kinds[left]], AV1_MODES, mode);
    }
    else
    {
        const unsigned int row = av1_lesser(place->wide, place->high) - 2u;
        av1_symbol(coder, modes->modes[(row > 3u) ? 3u : row], AV1_MODES, mode);
    }
    if ((mode >= AV1_UP) && (mode < AV1_SMOOTH))
    {
        av1_symbol(coder, modes->angles[mode - AV1_UP], 7u, av1_turn_symbol(block->turned));
    }
    if (av1_greater(place->wide, place->high) == AV1_BLOCK_MOST)
    {
        av1_symbol(coder, modes->chroma_wide[mode], AV1_MODES, block->chroma);
    }
    else
    {
        av1_symbol(coder, modes->chroma[mode], AV1_MODES + 1u, block->chroma);
    }
    if (block->chroma == AV1_FROM_LUMA)
    {
        // a part has the sign 0 for none, 1 for below 0 and 2 for above it
        unsigned int signs[2];
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            signs[at] = (block->alphas[at] == 0) ? 0u : ((block->alphas[at] < 0) ? 1u : 2u);
        }
        av1_symbol(coder, modes->luma_signs, 8u, (signs[0] * 3u) + signs[1] - 1u);
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            const int alpha = block->alphas[at];
            if (alpha != 0)
            {
                // the size of a part is 1 to 16
                av1_symbol(coder, modes->luma_sizes[((signs[at] - 1u) * 3u) + signs[1u - at]], 16u,
                           (unsigned int)((alpha < 0) ? -alpha : alpha) - 1u);
            }
        }
    }
    else if ((block->chroma >= AV1_UP) && (block->chroma < AV1_SMOOTH))
    {
        av1_symbol(coder, modes->angles[block->chroma - AV1_UP], 7u, av1_turn_symbol(block->chroma_turned));
    }
    if (mode == AV1_DC)
    {
        (void)av1_palette_head_said(place, coder, &block->unit);
    }
    if (block->chroma == AV1_DC)
    {
        // the chroma has no palette
        av1_symbol(coder, modes->palette_chroma[(block->unit.colors != 0u) ? 1u : 0u], 2u, 0u);
    }
    (void)av1_palette_pixels_said(place, coder, &block->unit);
}

// the symbols of one block
static void av1_block_put(const Av1Place *place, const Av1Block *block)
{
    // the transforms that a mode of the chroma has
    const Av1Work *const work = place->work;
    Av1Coder *const coder = place->worker->coder;
    Av1Chances *const chances = place->worker->chances;
    const unsigned int skips = (place->above ? av1_unit(work, place->x, place->y - 1u)->skip : 0u) +
                               (place->left ? av1_unit(work, place->x - 1u, place->y)->skip : 0u);
    av1_symbol(coder, chances->modes.skip[skips], 2u, block->unit.skip);
    if (work->inter != 0u)
    {
        av1_symbol(coder, av1_moved_row(place), 2u, block->unit.moved);
    }
    if (block->unit.moved != 0u)
    {
        Av1Near near;
        av1_near_found(place, &near);
        av1_moved_put(place, &near, block);
    }
    else
    {
        av1_modes_put(place, block);
    }
    for (unsigned int plane = 0u; (plane < AV1_PLANES) && (block->unit.skip == 0u); plane += 1u)
    {
        Av1Around around;
        av1_around_found(place, plane, (block->unit.moved != 0u) ? AV1_MODES : block->unit.mode, block->kind, &around);
        av1_tokens_put(coder, chances, &around, av1_levels_at(place->worker, place->order, plane), block->ends[plane]);
    }
    av1_sums_told(place, block);
}

// The chance that a block at the edge of the frame does not go in four parts. The frame has no pixels below the middle
// of the block there, or none to the right of it where `right` is 1
static unsigned int av1_cut_chance(const unsigned short *row, int right)
{
    static const unsigned char s_below[6] = {AV1_SPLIT_UPRIGHT,   AV1_SPLIT_FOUR,      AV1_SPLIT_LEVEL_A,
                                             AV1_SPLIT_UPRIGHT_A, AV1_SPLIT_UPRIGHT_B, AV1_SPLIT_UPRIGHT_4};
    static const unsigned char s_right[6] = {AV1_SPLIT_LEVEL,   AV1_SPLIT_FOUR,      AV1_SPLIT_LEVEL_A,
                                             AV1_SPLIT_LEVEL_B, AV1_SPLIT_UPRIGHT_A, AV1_SPLIT_LEVEL_4};
    unsigned int sum = 0u;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        const unsigned int value = right ? s_right[at] : s_below[at];
        sum += (unsigned int)row[value] - row[value - 1u];
    }
    return AV1_WHOLE_CHANCE - sum;
}

unsigned int av1_cut_price(const Av1Place *place, unsigned int way)
{
    const Av1Work *const work = place->work;
    const unsigned int half = (1u << place->wide) / 2u;
    const int has_right = (place->x + half) < (work->across * AV1_LITTLE);
    const int has_below = (place->y + half) < (work->down * AV1_LITTLE);
    unsigned int count = 0u;
    const unsigned short *const row = av1_split_row(place, &count);
    if (has_right && has_below)
    {
        return av1_price(row, way);
    }
    const unsigned int only = has_right ? AV1_CUT_LEVEL : AV1_CUT_UPRIGHT;
    if (!has_right && !has_below)
    {
        return (way == AV1_CUT_FOUR) ? 0u : AV1_NO_WAY;
    }
    if ((way != AV1_CUT_FOUR) && (way != only))
    {
        return AV1_NO_WAY;
    }
    // the row of the symbol has two values, and the first one is the half
    const unsigned short pair[3] = {(unsigned short)av1_cut_chance(row, has_below), AV1_WHOLE_CHANCE, 0u};
    return av1_price(pair, (way == AV1_CUT_FOUR) ? 1u : 0u);
}

// the square `place` of the superblock: the way of its cut, and then its block, its halves or its four squares
static void av1_square_put(const Av1Place *place)
{
    const Av1Work *const work = place->work;
    const unsigned int side = 1u << place->wide;
    const unsigned int right = work->across * AV1_LITTLE;
    const unsigned int bottom = work->down * AV1_LITTLE;
    if ((place->x >= right) || (place->y >= bottom))
    {
        return;
    }
    const int has_right = (place->x + (side / 2u)) < right;
    const int has_below = (place->y + (side / 2u)) < bottom;
    const Av1Block *const block = &place->worker->blocks[place->order];
    const unsigned int way = (block->unit.wide == place->wide)
                                 ? ((block->unit.high == place->high) ? AV1_CUT_NONE : AV1_CUT_LEVEL)
                                 : ((block->unit.high == place->high) ? AV1_CUT_UPRIGHT : AV1_CUT_FOUR);
    unsigned int count = 0u;
    unsigned short *const row = av1_split_row(place, &count);
    if (has_right && has_below)
    {
        av1_symbol(place->worker->coder, row, count, way);
    }
    else if (has_right || has_below)
    {
        av1_chance(place->worker->coder, av1_cut_chance(row, has_below), (way == AV1_CUT_FOUR) ? 1u : 0u);
    }
    if (way == AV1_CUT_NONE)
    {
        av1_block_put(place, block);
        return;
    }
    for (unsigned int part = 0u; (way != AV1_CUT_FOUR) && (part < 2u); part += 1u)
    {
        const Av1Place next = av1_half(place, way, part);
        if ((next.x < right) && (next.y < bottom))
        {
            av1_block_put(&next, &place->worker->blocks[next.order]);
        }
    }
    for (unsigned int part = 0u; (way == AV1_CUT_FOUR) && (part < 4u); part += 1u)
    {
        const Av1Place next =
            av1_place(place->worker, place->x + ((part & 1u) * (side / 2u)), place->y + ((part >> 1u) * (side / 2u)),
                      place->wide - 1u, place->order + (part * ((side * side) / 256u)));
        av1_square_put(&next);
    }
}

void av1_super_put(Av1Worker *worker, unsigned int x, unsigned int y)
{
    const Av1Place place = av1_place(worker, x, y, AV1_BLOCK_MOST, 0u);
    av1_square_put(&place);
}
