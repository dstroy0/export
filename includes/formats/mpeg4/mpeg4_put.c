// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mpeg4_put.c: the codes of the macroblocks of a frame of MPEG-4, in the order of section 6.2.7. An intra block takes
// its first coefficient from the block above it or from the one left of it. It takes its first row or its first column
// from there too, where that saves bits (section 7.3.3)
#include "mpeg4_internal.h"

// the code that a level with no code of its own starts with
#define MPEG4_ESCAPE 3u
#define MPEG4_ESCAPE_BITS 7u

// the guess for an intra block: its first level, and the 7 levels of its first row where `above` is 1, else those of
// its first column
typedef struct
{
    int first;
    int above;
    const short *side;
} Mpeg4Guess;

static void mpeg4_code_put(Mpeg4Bits *line, const Mpeg4Code *code)
{
    mpeg4_put(line, code->code, code->bits);
}

// A level with `run` zeros before it put. `last` is 1 where no level follows it. Of the ways to put one with no code of
// its own, two go through the code of another level or of another run (section 7.3.1.3)
static void mpeg4_level_put(Mpeg4Bits *line, const Mpeg4Codes *codes, unsigned int last, unsigned int run, int level)
{
    // the size of a level is 1 to 2047
    const unsigned int size = (unsigned int)((level < 0) ? -level : level);
    const unsigned int sign = (level < 0) ? 1u : 0u;
    const Mpeg4Run *const row = &codes->runs[(last * MPEG4_VALUES) + run];
    if (size <= row->most)
    {
        mpeg4_code_put(line, &codes->codes[row->start + size - 1u]);
        mpeg4_put(line, sign, 1u);
        return;
    }
    mpeg4_put(line, MPEG4_ESCAPE, MPEG4_ESCAPE_BITS);
    if ((size - row->most) <= row->most)
    {
        mpeg4_put(line, 0u, 1u);
        mpeg4_code_put(line, &codes->codes[row->start + size - row->most - 1u]);
        mpeg4_put(line, sign, 1u);
        return;
    }
    // the most run of a level with no code is -1, and then the level has none through a shorter run either
    const int reach = (size < 28u) ? codes->reach[last][size] : -1;
    const int less = (int)run - reach - 1;
    if ((reach >= 0) && (less >= 0) && (size <= codes->runs[(last * MPEG4_VALUES) + (unsigned int)less].most))
    {
        mpeg4_put(line, 2u, 2u);
        mpeg4_code_put(line, &codes->codes[codes->runs[(last * MPEG4_VALUES) + (unsigned int)less].start + size - 1u]);
        mpeg4_put(line, sign, 1u);
        return;
    }
    mpeg4_put(line, 3u, 2u);
    mpeg4_put(line, last, 1u);
    mpeg4_put(line, run, 6u);
    // a one stands on both sides of the level, as no start code can then begin in it. The put keeps its low 12 bits
    mpeg4_put(line, 1u, 1u);
    mpeg4_put(line, (unsigned long long)level, 12u);
    mpeg4_put(line, 1u, 1u);
}

// the levels of a block from the place `from` of the order `order` on
static void mpeg4_levels_put(Mpeg4Bits *line, const Mpeg4Codes *codes, const short *levels, const unsigned char *order,
                             unsigned int from)
{
    unsigned int end = MPEG4_VALUES;
    while ((end > from) && (levels[order[end - 1u]] == 0))
    {
        end -= 1u;
    }
    unsigned int run = 0u;
    for (unsigned int at = from; at < end; at += 1u)
    {
        const int level = levels[order[at]];
        if (level == 0)
        {
            run += 1u;
            continue;
        }
        mpeg4_level_put(line, codes, ((at + 1u) == end) ? 1u : 0u, run, level);
        run = 0u;
    }
}

// a first level less its guess: the count of its bits, and then those bits, turned round for a number below 0
static void mpeg4_first_put(Mpeg4Bits *line, int apart, unsigned int chroma)
{
    // the size of the number is at most 2047
    const unsigned int size = (unsigned int)((apart < 0) ? -apart : apart);
    unsigned int bits = 0u;
    while ((size >> bits) != 0u)
    {
        bits += 1u;
    }
    mpeg4_code_put(line, &mpeg4_first_codes[chroma][bits]);
    mpeg4_put(line, (apart < 0) ? ~(unsigned long long)size : size, bits);
    mpeg4_put(line, 1u, (bits > 8u) ? 1u : 0u);
}

// the place of the block `block` of a macroblock among the edges of its plane, and the count of the edges in a row
static Mpeg4Edge *mpeg4_edge(const Mpeg4Work *work, unsigned int column, unsigned int row, unsigned int block,
                             unsigned int *across)
{
    const unsigned int plane = (block < 4u) ? 0u : (block - 3u);
    const unsigned int each = (plane == 0u) ? 2u : 1u;
    const unsigned int x = (column * each) + ((plane == 0u) ? (block & 1u) : 0u) + 1u;
    const unsigned int y = (row * each) + ((plane == 0u) ? (block >> 1u) : 0u) + 1u;
    *across = (work->across * each) + 1u;
    return &work->edges[plane][((unsigned long long)y * *across) + x];
}

// the guess for a block from the blocks left of it, above it and between them
static Mpeg4Guess mpeg4_guessed(const Mpeg4Edge *edge, unsigned int across, int scaler)
{
    const Mpeg4Edge *const left = edge - 1;
    const Mpeg4Edge *const above = edge - across;
    const Mpeg4Edge *const corner = above - 1;
    const int down = left->first - corner->first;
    const int over = corner->first - above->first;
    const int takes = ((down < 0) ? -down : down) < ((over < 0) ? -over : over);
    const Mpeg4Edge *const best = takes ? above : left;
    // a first coefficient is not negative, and the half rounds it to the nearest level
    return (Mpeg4Guess){
        .first = (best->first + (scaler / 2)) / scaler, .above = takes, .side = takes ? best->row : best->column};
}

// what the sizes of the levels along the side of a block save where they take those of the guess
static int mpeg4_guess_saves(const short *levels, const Mpeg4Guess *guess)
{
    int saved = 0;
    for (unsigned int at = 1u; at < MPEG4_SIDE_BLOCK; at += 1u)
    {
        const int level = levels[guess->above ? at : (at * MPEG4_SIDE_BLOCK)];
        const int rest = level - guess->side[at];
        saved += ((level < 0) ? -level : level) - ((rest < 0) ? -rest : rest);
    }
    return saved;
}

// an intra macroblock put, and what it tells those after it. `kinds` is the row of its kind
static void mpeg4_intra_put(const Mpeg4Work *work, Mpeg4Bits *line, unsigned int column, unsigned int row,
                            unsigned int kinds)
{
    const unsigned int at = (row * work->across) + column;
    short rest[MPEG4_BLOCKS][MPEG4_VALUES];
    Mpeg4Guess guesses[MPEG4_BLOCKS];
    int saved = 0;
    for (unsigned int block = 0u; block < MPEG4_BLOCKS; block += 1u)
    {
        const short *const levels = work->levels[at][block];
        const int scaler = mpeg4_scaler(block, work->step);
        unsigned int across = 0u;
        Mpeg4Edge *const edge = mpeg4_edge(work, column, row, block, &across);
        guesses[block] = mpeg4_guessed(edge, across, scaler);
        saved += mpeg4_guess_saves(levels, &guesses[block]);
        edge->first = levels[0] * scaler;
        for (unsigned int side = 1u; side < MPEG4_SIDE_BLOCK; side += 1u)
        {
            edge->row[side] = levels[side];
            edge->column[side] = levels[side * MPEG4_SIDE_BLOCK];
        }
    }
    const int takes = saved > 0;
    unsigned int pattern = 0u;
    for (unsigned int block = 0u; block < MPEG4_BLOCKS; block += 1u)
    {
        const short *const levels = work->levels[at][block];
        int any = 0;
        for (unsigned int value = 0u; value < MPEG4_VALUES; value += 1u)
        {
            const unsigned int along = guesses[block].above ? value : (value / MPEG4_SIDE_BLOCK);
            const unsigned int off = guesses[block].above ? 0u : (value % MPEG4_SIDE_BLOCK);
            const int less = (takes && (along < MPEG4_SIDE_BLOCK) && (off == 0u)) ? guesses[block].side[along] : 0;
            // both levels are at most 2047, and thus the rest fits. The first level goes apart from the others
            rest[block][value] = (short)((value == 0u) ? 0 : (levels[value] - less));
            any |= rest[block][value];
        }
        pattern = (pattern << 1u) | ((any != 0) ? 1u : 0u);
    }
    mpeg4_code_put(line, &mpeg4_kind_codes[kinds][pattern & 3u]);
    mpeg4_put(line, takes ? 1u : 0u, 1u);
    mpeg4_code_put(line, &mpeg4_pattern_codes[pattern >> 2u]);
    for (unsigned int block = 0u; block < MPEG4_BLOCKS; block += 1u)
    {
        mpeg4_first_put(line, work->levels[at][block][0] - guesses[block].first, (block < 4u) ? 0u : 1u);
        if (((pattern >> (5u - block)) & 1u) != 0u)
        {
            // a block that takes the row above goes across first, and one that takes the column goes down first
            const unsigned int order = !takes ? 0u : (guesses[block].above ? 1u : 2u);
            mpeg4_levels_put(line, &mpeg4_intra_codes, rest[block], mpeg4_orders[order], 1u);
        }
    }
}

// the middle one of three numbers
static int mpeg4_middle(int one, int two, int three)
{
    const int low = (one < two) ? one : two;
    const int high = (one < two) ? two : one;
    return (three < low) ? low : ((three > high) ? high : three);
}

// one side of a vector less its guess put, at the reach of the frame
static void mpeg4_vector_put(Mpeg4Bits *line, int apart, unsigned int reach)
{
    const unsigned int more = reach - 1u;
    const int half = 32 << more;
    // a step past the reach goes round to the other side
    const int turned = (apart < -half) ? (apart + (2 * half)) : ((apart >= half) ? (apart - (2 * half)) : apart);
    // the size of the step is at most 32 times the unit of the reach
    const unsigned int size = (unsigned int)((turned < 0) ? -turned : turned);
    const unsigned int place = (size == 0u) ? 0u : (((size - 1u) >> more) + 1u);
    const Mpeg4Code *const code = &mpeg4_vector_codes[place];
    mpeg4_put(line, code->code | ((turned < 0) ? 1u : 0u), code->bits);
    mpeg4_put(line, size - 1u, (size == 0u) ? 0u : more);
}

// the vector of the macroblock `column`, `row` put, less the middle one of those left of it, above it and right of
// that. One of them outside the frame counts as 0, and two of them count as the third
static void mpeg4_vectors_put(const Mpeg4Work *work, Mpeg4Bits *line, unsigned int column, unsigned int row,
                              unsigned int reach)
{
    static const Mpeg4Unit s_none = {0, 0, 0u, 0u, 0u, 0u};
    const Mpeg4Unit *const unit = &work->units[(row * work->across) + column];
    const int there[3] = {column != 0u, row != 0u, (row != 0u) && ((column + 1u) < work->across)};
    const Mpeg4Unit *const near[3] = {there[0] ? (unit - 1) : &s_none, there[1] ? (unit - work->across) : &s_none,
                                      there[2] ? (unit - work->across + 1) : &s_none};
    const int alone = (there[0] + there[1] + there[2]) == 1;
    const Mpeg4Unit *const only = there[0] ? near[0] : near[1];
    const Mpeg4Unit *const one = alone ? only : near[0];
    const Mpeg4Unit *const two = alone ? only : near[1];
    const Mpeg4Unit *const three = alone ? only : near[2];
    mpeg4_vector_put(line, unit->x - mpeg4_middle(one->x, two->x, three->x), reach);
    mpeg4_vector_put(line, unit->y - mpeg4_middle(one->y, two->y, three->y), reach);
}

void mpeg4_blocks_put(const Mpeg4Work *work, Mpeg4Bits *line, unsigned int reach)
{
    for (unsigned int at = 0u; at < (work->across * work->down); at += 1u)
    {
        const unsigned int column = at % work->across;
        const unsigned int row = at / work->across;
        const Mpeg4Unit *const unit = &work->units[at];
        if (unit->intra != 0u)
        {
            // in a frame that takes from the one before, a zero says that the macroblock has codes
            mpeg4_put(line, 0u, work->inter);
            mpeg4_intra_put(work, line, column, row, (work->inter != 0u) ? 2u : 0u);
            continue;
        }
        for (unsigned int block = 0u; block < MPEG4_BLOCKS; block += 1u)
        {
            unsigned int across = 0u;
            *mpeg4_edge(work, column, row, block, &across) = (Mpeg4Edge){.first = MPEG4_MIDDLE};
        }
        const int stays = (unit->pattern == 0u) && (unit->y == 0) && (unit->x == 0);
        mpeg4_put(line, stays ? 1u : 0u, 1u);
        if (stays)
        {
            continue;
        }
        mpeg4_code_put(line, &mpeg4_kind_codes[1][unit->pattern & 3u]);
        mpeg4_code_put(line, &mpeg4_pattern_codes[15u - (unit->pattern >> 2u)]);
        mpeg4_vectors_put(work, line, column, row, reach);
        for (unsigned int block = 0u; block < MPEG4_BLOCKS; block += 1u)
        {
            if (((unit->pattern >> (5u - block)) & 1u) != 0u)
            {
                mpeg4_levels_put(line, &mpeg4_inter_codes, work->levels[at][block], mpeg4_orders[0], 0u);
            }
        }
    }
}
