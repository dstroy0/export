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
// the turn of a mode with a direction that is none
#define AV1_NO_TURN 3u

Av1Place av1_place(Av1Worker *worker, unsigned int x, unsigned int y, unsigned int size, unsigned int order)
{
    return (Av1Place){.worker = worker,
                      .work = worker->work,
                      .x = x,
                      .y = y,
                      .size = size,
                      .order = order,
                      .above = (y > worker->tile.top) ? 1 : 0,
                      .left = (x > worker->tile.left) ? 1 : 0};
}

unsigned short *av1_split_row(const Av1Place *place, unsigned int *count)
{
    const Av1Work *const work = place->work;
    Av1ModeChances *const modes = &place->worker->chances->modes;
    const unsigned int above =
        (place->above && (av1_unit(work, place->x, place->y - 1u)->size < place->size)) ? 1u : 0u;
    const unsigned int left = (place->left && (av1_unit(work, place->x - 1u, place->y)->size < place->size)) ? 1u : 0u;
    const unsigned int row = (left * 2u) + above;
    *count = (place->size == AV1_BLOCK_LEAST) ? 4u : 10u;
    return (place->size == 3u)   ? modes->split_8[row]
           : (place->size == 4u) ? modes->split_16[row]
           : (place->size == 5u) ? modes->split_32[row]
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
    const unsigned int count = ((1u << place->size) >> half) / AV1_UNIT;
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
        const unsigned int beside = ((y + at) < down) ? left[at] : 0u;
        any_above |= over;
        any_left |= beside;
        counts[over >> AV1_SUM_BITS] += 1u;
        counts[beside >> AV1_SUM_BITS] += 1u;
    }
    const unsigned int size = place->size - half;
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
    Av1Work *const work = place->work;
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        const unsigned int half = (plane != 0u) ? 1u : 0u;
        const unsigned int x = (place->x >> half) / AV1_UNIT;
        const unsigned int y = ((place->y >> half) / AV1_UNIT) % (AV1_SUPER >> half);
        const embed_word count = ((1u << place->size) >> half) / AV1_UNIT;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &work->above[plane][x], .val = block->sums[plane], .bytes = count);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &place->worker->left[plane][y], .val = block->sums[plane],
                   .bytes = count);
    }
}

// the modes of a block from this frame
static void av1_modes_put(const Av1Place *place, const Av1Block *block)
{
    // the rows of the modes above and to the left, by the kind of the mode
    static const unsigned char s_kinds[AV1_MODES] = {0u, 1u, 2u, 3u, 4u, 4u, 4u, 4u, 3u, 0u, 1u, 2u, 0u};
    Av1Work *const work = place->work;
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
        const unsigned int row = place->size - 2u;
        av1_symbol(coder, modes->modes[(row > 3u) ? 3u : row], AV1_MODES, mode);
    }
    if ((mode >= AV1_UP) && (mode < AV1_SMOOTH))
    {
        av1_symbol(coder, modes->angles[mode - AV1_UP], 7u, AV1_NO_TURN);
    }
    if (place->size == AV1_BLOCK_MOST)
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
        av1_symbol(coder, modes->angles[block->chroma - AV1_UP], 7u, AV1_NO_TURN);
    }
}

// the symbols of one block
static void av1_block_put(const Av1Place *place, const Av1Block *block)
{
    // the transforms that a mode of the chroma has
    Av1Work *const work = place->work;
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

// the square `place` of the superblock: its partition, and then its block or its four squares
static void av1_square_put(const Av1Place *place)
{
    Av1Work *const work = place->work;
    const unsigned int side = 1u << place->size;
    const unsigned int right = work->across * AV1_LITTLE;
    const unsigned int bottom = work->down * AV1_LITTLE;
    if ((place->x >= right) || (place->y >= bottom))
    {
        return;
    }
    const int has_right = (place->x + (side / 2u)) < right;
    const int has_below = (place->y + (side / 2u)) < bottom;
    const Av1Block *const block = &place->worker->blocks[place->order];
    const int whole = block->unit.size == place->size;
    unsigned int count = 0u;
    unsigned short *const row = av1_split_row(place, &count);
    if (has_right && has_below)
    {
        av1_symbol(place->worker->coder, row, count, whole ? AV1_SPLIT_NONE : AV1_SPLIT_FOUR);
    }
    else if (has_right || has_below)
    {
        av1_chance(place->worker->coder, av1_cut_chance(row, has_below), 1u);
    }
    if (whole)
    {
        av1_block_put(place, block);
        return;
    }
    for (unsigned int part = 0u; part < 4u; part += 1u)
    {
        const Av1Place next =
            av1_place(place->worker, place->x + ((part & 1u) * (side / 2u)), place->y + ((part >> 1u) * (side / 2u)),
                      place->size - 1u, place->order + (part * ((side * side) / 256u)));
        av1_square_put(&next);
    }
}

void av1_super_put(Av1Worker *worker, unsigned int x, unsigned int y)
{
    const Av1Place place = av1_place(worker, x, y, AV1_BLOCK_MOST, 0u);
    av1_square_put(&place);
}
