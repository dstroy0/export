// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_blocks.c: the choice of the blocks of AV1. A superblock has 64 by 64 pixels. The writer makes it as one block,
// and then as four squares, and it keeps what costs less. Each square goes the same way, down to 8 by 8 pixels.
//
// A cost is the square error of the pixels and the price of the symbols. A block gives its pixels to the blocks after
// it. Thus each try goes into the frame as a reader has it, and a better one before it comes back from its keep
#include "av1_write.h"

#include "memoria_operor/memoria_operor.h"

#define AV1_COST_MOST 0xffffffffffffffffULL
// a coefficient is 8 times that of a transform that keeps the sum of the squares
#define AV1_SCALE 64ULL
// the sets of kinds of transforms, with a bit for each kind
#define AV1_KIND(kind) (1u << (kind))
// the modes of the luma that a block of this frame tries, and those of its chroma
#define AV1_TRIED 7u
#define AV1_TRIED_CHROMA 6u
// the partition values without a cut and with four squares
#define AV1_CUT_NONE 0u
#define AV1_CUT_FOUR 3u
// the place in the keep for the other kind of a block
#define AV1_KEPT_KIND 4u

// What the levels of a plane cost, their square error, their end and the kind of their transform. `levels` is one of
// the two places of the work for a try
typedef struct
{
    unsigned long long cost;
    unsigned long long error;
    unsigned int kind;
    unsigned int end;
    unsigned int which;
} Av1Coded;

// The levels of the coefficients `in` into `levels`, rounded a little down as `added` of 256 parts says. The answer is
// the place after the last level that is not 0. `error` gets the sum of the squares of what the levels leave
static unsigned int av1_levels_made(const Av1Work *work, const int *in, unsigned int size, unsigned int added,
                                    short *levels, unsigned long long *error)
{
    const unsigned int coded = (size < 5u) ? (1u << size) : AV1_CODED;
    const unsigned int count = coded * coded;
    unsigned long long left = 0ULL;
    int any = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Av1Step step = (at == 0u) ? work->first : work->rest;
        const int value = in[at];
        // a coefficient is below 2^18, and its size is not below 0
        const unsigned int size_of = (unsigned int)((value < 0) ? -value : value);
        const unsigned int more = (step.step * ((at == 0u) ? 128u : added)) >> 8u;
        // the product has 42 bits at most
        const unsigned int level = (unsigned int)(((unsigned long long)(size_of + more) * step.reciprocal) >> 24u);
        const long long rest = (long long)size_of - ((long long)level * step.step);
        left += (unsigned long long)(rest * rest);
        // a level is below 2^15, as a coefficient is below 2^17 and a step is at least 4
        levels[at] = (short)((value < 0) ? -(int)level : (int)level);
        any |= levels[at];
    }
    *error = left;
    if (any == 0)
    {
        return 0u;
    }
    const unsigned short *const scan = av1_scan(size);
    unsigned int end = count;
    while (levels[scan[end - 1u]] == 0)
    {
        end -= 1u;
    }
    return end;
}

// The last levels that cost more bits than they take error away, made 0. Such a level is 1, with zeros round it. The
// answer is the new end
static unsigned int av1_tail_cut(const Av1Work *work, const int *in, unsigned int size, short *levels, unsigned int end,
                                 unsigned long long *error)
{
    const unsigned short *const scan = av1_scan(size);
    unsigned int now = end;
    while (now > 0u)
    {
        const unsigned int place = scan[now - 1u];
        const int level = levels[place];
        if ((level > 1) || (level < -1))
        {
            break;
        }
        // the zeros before the level go with it
        unsigned int before = now - 1u;
        while ((before > 0u) && (levels[scan[before - 1u]] == 0))
        {
            before -= 1u;
        }
        const long long value = (in[place] < 0) ? -(long long)in[place] : in[place];
        const long long step = (place == 0u) ? work->first.step : work->rest.step;
        const long long rest = value - step;
        const unsigned long long more = (unsigned long long)((value * value) - (rest * rest));
        // a level of 1 at the end takes about three bits, and each zero before it about a quarter of one
        const unsigned long long price = (3ULL * AV1_PRICE) + ((now - 1ULL - before) * 60ULL);
        if (av1_cost(work, more / AV1_SCALE, 0ULL) >= av1_cost(work, 0ULL, price))
        {
            break;
        }
        levels[place] = 0;
        *error += more;
        now = before;
    }
    return now;
}

// The differences between the plane `plane` of the raster and `guess`, into `out`. The answer is the sum of their
// squares
static unsigned long long av1_rest_made(const Av1Place *place, unsigned int plane, const unsigned char *guess,
                                        short *out)
{
    const Av1Plane *const from = &place->work->from[plane];
    const unsigned char *const pixels = av1_at(place->work->from, place, plane);
    const unsigned int side = (1u << place->size) >> ((plane != 0u) ? 1u : 0u);
    // 4096 squares of a byte fit 32 bits
    unsigned int sum = 0u;
    for (unsigned int y = 0u; y < side; y += 1u)
    {
        const unsigned char *const one = &pixels[(unsigned long long)y * from->stride];
        const unsigned char *const two = &guess[y * AV1_SIDE_MOST];
        short *const line = &out[y * AV1_SIDE_MOST];
        unsigned int row = 0u;
        for (unsigned int x = 0u; x < side; x += 1u)
        {
            const int apart = (int)one[x] - two[x];
            // a difference of two bytes, and its square is not below 0
            line[x] = (short)apart;
            row += (unsigned int)(apart * apart);
        }
        sum += row;
    }
    return sum;
}

// The plane `plane` of `place` over the prediction `guess`, with each kind of transform of the set `kinds`. The best
// one goes into `best`, which the caller begins with AV1_COST_MOST. `mode` is the mode of the luma, or AV1_MODES
static void av1_plane_tried(const Av1Place *place, unsigned int plane, const unsigned char *guess, unsigned int kinds,
                            unsigned int mode, unsigned int price, Av1Coded *best)
{
    Av1Work *const work = place->work;
    short rest[AV1_SIDE_MOST * AV1_SIDE_MOST];
    int in[AV1_CODED * AV1_CODED];
    const unsigned long long whole = av1_rest_made(place, plane, guess, rest);
    Av1Around around;
    av1_around_found(place, plane, mode, AV1_COSINES, &around);
    // no level at all is one more try
    const unsigned long long none =
        av1_cost(work, whole,
                 (unsigned long long)price +
                     av1_price(place->worker->chances->tokens.empty[around.size - AV1_LEAST][around.empty], 1u));
    if (none < best->cost)
    {
        *best = (Av1Coded){.cost = none, .error = whole, .which = best->which};
    }
    for (unsigned int kind = 0u; (whole != 0ULL) && (kind <= AV1_NONE); kind += 1u)
    {
        if ((kinds & AV1_KIND(kind)) == 0u)
        {
            continue;
        }
        around.kind = kind;
        short *const levels = place->worker->tried[1u - best->which];
        unsigned long long left = 0ULL;
        av1_forward(&work->bases, rest, around.size, kind, in);
        unsigned int end = av1_levels_made(work, in, around.size, (mode < AV1_MODES) ? 104u : 88u, levels, &left);
        end = av1_tail_cut(work, in, around.size, levels, end, &left);
        if (end == 0u)
        {
            continue;
        }
        unsigned long long error = left / AV1_SCALE;
        if (around.size == AV1_BLOCK_MOST)
        {
            // the waves that a transform of 64 leaves out stay as error
            unsigned long long kept = 0ULL;
            for (unsigned int at = 0u; at < (AV1_CODED * AV1_CODED); at += 1u)
            {
                kept += (unsigned long long)((long long)in[at] * in[at]);
            }
            kept /= AV1_SCALE;
            error += (whole > kept) ? (whole - kept) : 0ULL;
        }
        if (av1_cost(work, error, price) >= best->cost)
        {
            continue;
        }
        const unsigned long long bits = av1_tokens_price(place->worker->chances, &around, levels, end);
        const unsigned long long cost = av1_cost(work, error, price + bits);
        if (cost < best->cost)
        {
            *best = (Av1Coded){.cost = cost, .error = error, .kind = kind, .end = end, .which = 1u - best->which};
        }
    }
}

// The pixels of the plane `plane` of `place` made as a reader makes them, from `guess` and the levels of `coded`. The
// levels go into the superblock
static void av1_plane_settled(const Av1Place *place, unsigned int plane, const unsigned char *guess,
                              const Av1Coded *coded, Av1Block *block)
{
    Av1Work *const work = place->work;
    const unsigned int size = place->size - ((plane != 0u) ? 1u : 0u);
    const unsigned int side = 1u << size;
    const unsigned int stride = work->made[plane].stride;
    unsigned char *const to = av1_at(work->made, place, plane);
    for (unsigned int y = 0u; y < side; y += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &to[(unsigned long long)y * stride], .src = &guess[y * AV1_SIDE_MOST],
                   .bytes = side);
    }
    // the end is at most 1024
    block->ends[plane] = (unsigned short)coded->end;
    block->sums[plane] = 0u;
    if (coded->end == 0u)
    {
        return;
    }
    const unsigned int part = (side < AV1_CODED) ? side : AV1_CODED;
    const short *const levels = place->worker->tried[coded->which];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = av1_levels_at(place->worker, place->order, plane), .src = levels,
               .bytes = (embed_word)part * part * EMBED_SIZEOF(short));
    // the sum has 6 bits, and the sign 2
    block->sums[plane] = (unsigned char)av1_tokens_sum(levels, size, coded->end);
    int back[AV1_CODED * AV1_CODED];
    const int shift = (size == 5u) ? 2 : ((size == 6u) ? 4 : 1);
    for (unsigned int at = 0u; at < (part * part); at += 1u)
    {
        // a step is below 2048, and a level times its step fits an int
        const int value = levels[at] * (int)((at == 0u) ? work->first.step : work->rest.step);
        const int less = value / shift;
        back[at] = (less > 32767) ? 32767 : ((less < -32768) ? -32768 : less);
    }
    av1_backward(back, size, coded->kind, to, stride);
}

// the square error of the block `place` in the frame, in its three planes
static unsigned long long av1_error(const Av1Place *place)
{
    const Av1Work *const work = place->work;
    unsigned long long sum = 0ULL;
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        const unsigned int side = (1u << place->size) >> ((plane != 0u) ? 1u : 0u);
        const unsigned char *const one = av1_at(work->from, place, plane);
        const unsigned char *const two = av1_at(work->made, place, plane);
        for (unsigned int y = 0u; y < side; y += 1u)
        {
            const unsigned char *const row = &one[(unsigned long long)y * work->from[plane].stride];
            const unsigned char *const other = &two[(unsigned long long)y * work->made[plane].stride];
            // 64 squares of a byte fit 32 bits
            unsigned int line = 0u;
            for (unsigned int x = 0u; x < side; x += 1u)
            {
                const int apart = (int)row[x] - other[x];
                line += (unsigned int)(apart * apart);
            }
            sum += line;
        }
    }
    return sum;
}

// the prediction of the plane `plane` of `place` by the mode `mode`
static void av1_guessed(const Av1Place *place, unsigned int plane, unsigned int mode, unsigned char *out)
{
    const Av1Work *const work = place->work;
    const unsigned int half = (plane != 0u) ? 1u : 0u;
    const Av1Beside beside = {.to = av1_at(work->made, place, plane),
                              .stride = work->made[plane].stride,
                              .size = place->size - half,
                              .above = place->above,
                              .left = place->left,
                              .across = ((work->across * AV1_LITTLE) - place->x) >> half,
                              .down = ((work->down * AV1_LITTLE) - place->y) >> half};
    av1_predicted(&beside, mode, out);
}

// the sum of the sizes of the differences between the plane `plane` of the raster and `guess`
static unsigned int av1_far(const Av1Place *place, unsigned int plane, const unsigned char *guess)
{
    const Av1Work *const work = place->work;
    const unsigned int side = (1u << place->size) >> ((plane != 0u) ? 1u : 0u);
    const unsigned char *const pixels = av1_at(work->from, place, plane);
    unsigned int sum = 0u;
    for (unsigned int y = 0u; y < side; y += 1u)
    {
        const unsigned char *const one = &pixels[(unsigned long long)y * work->from[plane].stride];
        const unsigned char *const two = &guess[y * AV1_SIDE_MOST];
        unsigned int line = 0u;
        for (unsigned int x = 0u; x < side; x += 1u)
        {
            line += (one[x] > two[x]) ? ((unsigned int)one[x] - two[x]) : ((unsigned int)two[x] - one[x]);
        }
        sum += line;
    }
    return sum;
}

// the modes and their estimates in work, the best one first
typedef struct
{
    unsigned int modes[AV1_TRIED];
    unsigned int costs[AV1_TRIED];
    unsigned int count;
} Av1List;

// the mode `mode` with the estimate `cost` put into the list, whose best `most` ones stay
static void av1_listed(Av1List *list, unsigned int mode, unsigned int cost, unsigned int most)
{
    unsigned int at = (list->count < most) ? list->count : most;
    while ((at > 0u) && (list->costs[at - 1u] > cost))
    {
        if (at < most)
        {
            list->modes[at] = list->modes[at - 1u];
            list->costs[at] = list->costs[at - 1u];
        }
        at -= 1u;
    }
    if (at < most)
    {
        list->modes[at] = mode;
        list->costs[at] = cost;
        list->count += (list->count < most) ? 1u : 0u;
    }
}

// the price of the luma mode `mode` of `place`
static unsigned int av1_mode_price(const Av1Place *place, unsigned int mode)
{
    static const unsigned char s_kinds[AV1_MODES] = {0u, 1u, 2u, 3u, 4u, 4u, 4u, 4u, 3u, 0u, 1u, 2u, 0u};
    const Av1Work *const work = place->work;
    const Av1ModeChances *const modes = &place->worker->chances->modes;
    const unsigned int turn =
        ((mode >= AV1_UP) && (mode < AV1_SMOOTH)) ? av1_price(modes->angles[mode - AV1_UP], 3u) : 0u;
    if (work->inter != 0u)
    {
        const unsigned int row = place->size - 2u;
        return turn + av1_price(modes->modes[(row > 3u) ? 3u : row], mode);
    }
    const unsigned int above = place->above ? av1_unit(work, place->x, place->y - 1u)->mode : AV1_DC;
    const unsigned int left = place->left ? av1_unit(work, place->x - 1u, place->y)->mode : AV1_DC;
    return turn + av1_price(modes->key_modes[s_kinds[above]][s_kinds[left]], mode);
}

// the kind of transform that goes with a mode, as the format gives it for the chroma
static unsigned int av1_mode_kind(unsigned int mode)
{
    static const unsigned char s_modes[AV1_MODES + 1u] = {
        AV1_COSINES,    AV1_SINES_DOWN,   AV1_SINES_ACROSS, AV1_COSINES,    AV1_SINES,
        AV1_SINES_DOWN, AV1_SINES_ACROSS, AV1_SINES_ACROSS, AV1_SINES_DOWN, AV1_SINES,
        AV1_SINES_DOWN, AV1_SINES_ACROSS, AV1_SINES,        AV1_COSINES};
    return s_modes[mode];
}

// The luma of `place` from this frame. The best mode goes into `block`, and its pixels into the frame. The answer is
// its cost, or AV1_COST_MOST where the cost is not below `most`, and then the frame stays
static unsigned long long av1_luma_made(const Av1Place *place, Av1Block *block, unsigned long long most)
{
    static const unsigned char s_modes[AV1_TRIED] = {
        AV1_DC, AV1_UP, AV1_ACROSS, AV1_SMOOTH, AV1_SMOOTH_UP, AV1_SMOOTH_ACROSS, AV1_PAETH};
    Av1Work *const work = place->work;
    unsigned char guess[AV1_SIDE_MOST * AV1_SIDE_MOST];
    Av1List list = {.count = 0u};
    const unsigned int most_tried = (work->effort > 4u) ? 4u : ((work->effort > 1u) ? 2u : 1u);
    for (unsigned int at = 0u; at < AV1_TRIED; at += 1u)
    {
        av1_guessed(place, 0u, s_modes[at], guess);
        const unsigned int price = (av1_mode_price(place, s_modes[at]) * work->near_factor) / 4096u;
        av1_listed(&list, s_modes[at], av1_far(place, 0u, guess) + price, most_tried);
    }
    Av1Coded best = {.cost = most};
    unsigned int chosen = AV1_MODES;
    for (unsigned int at = 0u; at < list.count; at += 1u)
    {
        const unsigned int mode = list.modes[at];
        const unsigned long long before = best.cost;
        unsigned int kinds = AV1_KIND(AV1_COSINES);
        if (place->size <= 4u)
        {
            const unsigned int each = AV1_KIND(AV1_SINES_DOWN) | AV1_KIND(AV1_SINES_ACROSS) | AV1_KIND(AV1_SINES);
            kinds |= AV1_KIND(av1_mode_kind(mode)) | AV1_KIND(AV1_NONE) | ((work->effort > 3u) ? each : 0u);
        }
        av1_guessed(place, 0u, mode, guess);
        av1_plane_tried(place, 0u, guess, kinds, mode, av1_mode_price(place, mode), &best);
        chosen = (best.cost < before) ? mode : chosen;
    }
    if (chosen == AV1_MODES)
    {
        return AV1_COST_MOST;
    }
    // a mode is below 13, and a kind below 10
    block->unit.mode = (unsigned char)chosen;
    block->kind = (unsigned char)best.kind;
    av1_guessed(place, 0u, chosen, guess);
    av1_plane_settled(place, 0u, guess, &best, block);
    return best.cost;
}

// The part of the luma that goes into the chroma `plane` of `place`, in eighths from -16 to 16. Over the flat
// prediction `guess`, it has the least square error
static int av1_alpha_found(const Av1Place *place, unsigned int plane, const unsigned char *guess)
{
    const Av1Work *const work = place->work;
    const unsigned int side = (1u << place->size) / 2u;
    const unsigned char *const luma = av1_at(work->made, place, 0u);
    const unsigned char *const pixels = av1_at(work->from, place, plane);
    const unsigned int stride = work->made[0].stride;
    // the sums over 1024 values: each luma is below 2048, and each product fits 20 bits
    long long sum = 0LL;
    long long squares = 0LL;
    long long both = 0LL;
    long long apart_sum = 0LL;
    for (unsigned int y = 0u; y < side; y += 1u)
    {
        const unsigned char *const row = &luma[2ULL * y * stride];
        for (unsigned int x = 0u; x < side; x += 1u)
        {
            const int value =
                2 * (row[2u * x] + row[(2u * x) + 1u] + row[stride + (2u * x)] + row[stride + (2u * x) + 1u]);
            const int apart =
                (int)pixels[((unsigned long long)y * work->from[plane].stride) + x] - guess[(y * AV1_SIDE_MOST) + x];
            sum += value;
            squares += (long long)value * value;
            both += (long long)value * apart;
            apart_sum += apart;
        }
    }
    const long long count = (long long)side * side;
    const long long wide = (squares * count) - (sum * sum);
    const long long shared = (both * count) - (sum * apart_sum);
    if (wide <= 0LL)
    {
        return 0;
    }
    const long long scaled = shared * 64LL;
    const long long alpha = (scaled + ((scaled < 0LL) ? -(wide / 2LL) : (wide / 2LL))) / wide;
    // the value is -16 to 16 after the two tests
    return (int)((alpha > 16LL) ? 16LL : ((alpha < -16LL) ? -16LL : alpha));
}

// the price of the chroma mode `mode` of `block`
static unsigned int av1_chroma_price(const Av1Place *place, const Av1Block *block, unsigned int mode,
                                     const signed char *alphas)
{
    const Av1ModeChances *const modes = &place->worker->chances->modes;
    const unsigned int luma = block->unit.mode;
    if (place->size == AV1_BLOCK_MOST)
    {
        return av1_price(modes->chroma_wide[luma], mode);
    }
    unsigned int price = av1_price(modes->chroma[luma], mode);
    // that mode has a part that is not 0
    if ((mode == AV1_FROM_LUMA) && ((alphas[0] | alphas[1]) != 0))
    {
        unsigned int signs[2];
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            signs[at] = (alphas[at] == 0) ? 0u : ((alphas[at] < 0) ? 1u : 2u);
        }
        price += av1_price(modes->luma_signs, (signs[0] * 3u) + signs[1] - 1u);
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            const int alpha = alphas[at];
            // the size of a part is 1 to 16
            price += (alpha == 0) ? 0u
                                  : av1_price(modes->luma_sizes[((signs[at] - 1u) * 3u) + signs[1u - at]],
                                              (unsigned int)((alpha < 0) ? -alpha : alpha) - 1u);
        }
    }
    return price;
}

// the prediction of the chroma `plane` by the mode `mode`, or from the luma with `alpha`
static void av1_chroma_guessed(const Av1Place *place, unsigned int plane, unsigned int mode, int alpha,
                               unsigned char *out)
{
    const Av1Work *const work = place->work;
    av1_guessed(place, plane, (mode == AV1_FROM_LUMA) ? AV1_DC : mode, out);
    if (mode == AV1_FROM_LUMA)
    {
        av1_luma_added(av1_at(work->made, place, 0u), work->made[0].stride, place->size - 1u, alpha, out);
    }
}

// The two planes of chroma of `place` from this frame, whose luma is in the frame. The answer is their cost
static unsigned long long av1_chroma_made(const Av1Place *place, Av1Block *block)
{
    Av1Work *const work = place->work;
    const unsigned char modes[AV1_TRIED_CHROMA] = {AV1_DC, block->unit.mode, AV1_UP, AV1_ACROSS, AV1_SMOOTH, AV1_PAETH};
    unsigned char guess[AV1_SIDE_MOST * AV1_SIDE_MOST];
    signed char alphas[2] = {0, 0};
    Av1List list = {.count = 0u};
    const unsigned int most_tried = (work->effort > 4u) ? 3u : ((work->effort > 1u) ? 2u : 1u);
    for (unsigned int plane = 1u; (plane < AV1_PLANES) && (place->size < AV1_BLOCK_MOST); plane += 1u)
    {
        av1_guessed(place, plane, AV1_DC, guess);
        // the part is -16 to 16
        alphas[plane - 1u] = (signed char)av1_alpha_found(place, plane, guess);
    }
    const unsigned int first = ((alphas[0] | alphas[1]) != 0) ? 0u : 1u;
    for (unsigned int at = first; at <= AV1_TRIED_CHROMA; at += 1u)
    {
        const unsigned int mode = (at == 0u) ? AV1_FROM_LUMA : modes[at - 1u];
        if ((at > 1u) && ((mode == AV1_DC) || ((at > 2u) && (mode == block->unit.mode))))
        {
            // the list has the mode
            continue;
        }
        unsigned int far = (av1_chroma_price(place, block, mode, alphas) * work->near_factor) / 4096u;
        for (unsigned int plane = 1u; plane < AV1_PLANES; plane += 1u)
        {
            av1_chroma_guessed(place, plane, mode, alphas[plane - 1u], guess);
            far += av1_far(place, plane, guess);
        }
        av1_listed(&list, mode, far, most_tried);
    }
    unsigned long long best = AV1_COST_MOST;
    unsigned int chosen = AV1_DC;
    for (unsigned int at = 0u; (list.count > 1u) && (at < list.count); at += 1u)
    {
        const unsigned int mode = list.modes[at];
        const unsigned int kind = (place->size > 5u) ? AV1_COSINES : av1_mode_kind(mode);
        unsigned long long cost = av1_cost(work, 0ULL, av1_chroma_price(place, block, mode, alphas));
        for (unsigned int plane = 1u; plane < AV1_PLANES; plane += 1u)
        {
            Av1Coded coded = {.cost = AV1_COST_MOST};
            av1_chroma_guessed(place, plane, mode, alphas[plane - 1u], guess);
            av1_plane_tried(place, plane, guess, AV1_KIND(kind), AV1_MODES, 0u, &coded);
            cost += coded.cost;
        }
        chosen = (cost < best) ? mode : chosen;
        best = (cost < best) ? cost : best;
    }
    chosen = (list.count == 1u) ? list.modes[0] : chosen;
    // a mode is below 14
    block->chroma = (unsigned char)chosen;
    block->alphas[0] = alphas[0];
    block->alphas[1] = alphas[1];
    const unsigned int kind = (place->size > 5u) ? AV1_COSINES : av1_mode_kind(chosen);
    unsigned long long cost = av1_cost(work, 0ULL, av1_chroma_price(place, block, chosen, alphas));
    for (unsigned int plane = 1u; plane < AV1_PLANES; plane += 1u)
    {
        Av1Coded coded = {.cost = AV1_COST_MOST};
        av1_chroma_guessed(place, plane, chosen, alphas[plane - 1u], guess);
        av1_plane_tried(place, plane, guess, AV1_KIND(kind), AV1_MODES, 0u, &coded);
        av1_plane_settled(place, plane, guess, &coded, block);
        cost += coded.cost;
    }
    return cost;
}

// the block `place` with its pixels and its levels put into the keep `which`, or back from there
static void av1_kept_moved(const Av1Place *place, Av1Block *block, unsigned int which, int back)
{
    Av1Work *const work = place->work;
    Av1Kept *const kept = &place->worker->kept[which];
    unsigned char *pixels = kept->pixels;
    short *levels = kept->levels;
    if (back)
    {
        *block = kept->block;
    }
    else
    {
        kept->block = *block;
    }
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        const unsigned int side = (1u << place->size) >> ((plane != 0u) ? 1u : 0u);
        const unsigned int part = (side < AV1_CODED) ? side : AV1_CODED;
        unsigned char *const frame = av1_at(work->made, place, plane);
        for (unsigned int y = 0u; y < side; y += 1u)
        {
            unsigned char *const row = &frame[(unsigned long long)y * work->made[plane].stride];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = back ? row : pixels, .src = back ? pixels : row, .bytes = side);
            pixels += side;
        }
        if (block->ends[plane] != 0u)
        {
            short *const own = av1_levels_at(place->worker, place->order, plane);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = back ? own : levels, .src = back ? levels : own,
                       .bytes = (embed_word)part * part * EMBED_SIZEOF(short));
        }
        levels += part * part;
    }
}

// what `block` tells the blocks after it, put at each of its units, and the block put into the superblock
static void av1_block_told(const Av1Place *place, const Av1Block *block)
{
    Av1Work *const work = place->work;
    const unsigned int side = (1u << place->size) / AV1_LITTLE;
    const unsigned int across = work->across - (place->x / AV1_LITTLE);
    const unsigned int down = work->down - (place->y / AV1_LITTLE);
    const unsigned int width = (across < side) ? across : side;
    const unsigned int height = (down < side) ? down : side;
    Av1Unit *const units = av1_unit(work, place->x, place->y);
    for (unsigned int at = 0u; at < (width * height); at += 1u)
    {
        units[((unsigned long long)(at / width) * work->across) + (at % width)] = block->unit;
    }
    place->worker->blocks[place->order] = *block;
    av1_sums_told(place, block);
}

// the price of the flags of a block: whether it has levels, and whether it moves
static unsigned int av1_flags_price(const Av1Place *place, const Av1Block *block)
{
    const Av1Work *const work = place->work;
    const unsigned int skips = (place->above ? av1_unit(work, place->x, place->y - 1u)->skip : 0u) +
                               (place->left ? av1_unit(work, place->x - 1u, place->y)->skip : 0u);
    const unsigned int skip = av1_price(place->worker->chances->modes.skip[skips], block->unit.skip);
    return skip + ((work->inter != 0u) ? av1_price(av1_moved_row(place), block->unit.moved) : 0u);
}

// `block` marked as one with no level where that holds, and the price of its symbols for levels that then do not go out
static unsigned int av1_skip_found(const Av1Place *place, Av1Block *block)
{
    const unsigned int none = (block->ends[0] | block->ends[1] | block->ends[2]) == 0u;
    // the flag is 0 or 1
    block->unit.skip = (unsigned char)none;
    unsigned int price = 0u;
    for (unsigned int plane = 0u; (none != 0u) && (plane < AV1_PLANES); plane += 1u)
    {
        Av1Around around;
        av1_around_found(place, plane, AV1_MODES, AV1_COSINES, &around);
        price += av1_price(place->worker->chances->tokens.empty[around.size - AV1_LEAST][around.empty], 1u);
    }
    return price;
}

// the cost of the block in the frame, whose symbols cost `price` with the levels
static unsigned long long av1_block_cost(const Av1Place *place, Av1Block *block, unsigned long long price)
{
    const unsigned int less = av1_skip_found(place, block);
    const unsigned long long whole = price + av1_flags_price(place, block);
    return av1_cost(place->work, av1_error(place), (whole > less) ? (whole - less) : 0ULL);
}

// the price in the cost `cost`, where `error` is the error in it
static unsigned long long av1_price_of(const Av1Work *work, unsigned long long cost, unsigned long long error)
{
    const unsigned long long only = cost - (error * 65536ULL);
    return only / ((work->factor != 0u) ? work->factor : 1u);
}

// The block `place` from the frame before, with the best of the vectors that a search finds. The answer is its cost
static unsigned long long av1_moved_made(const Av1Place *place, Av1Block *block)
{
    Av1Work *const work = place->work;
    unsigned char guess[AV1_SIDE_MOST * AV1_SIDE_MOST];
    Av1Near near;
    av1_near_found(place, &near);
    Av1Block blocks[2] = {*block, *block};
    const unsigned int count = av1_moved_searched(place, &near, blocks);
    const unsigned int kinds = AV1_KIND(AV1_COSINES) | ((place->size <= 5u) ? AV1_KIND(AV1_NONE) : 0u);
    Av1Coded best = {.cost = AV1_COST_MOST};
    unsigned int chosen = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long before = best.cost;
        av1_moved_guess(place, 0u, blocks[at].unit.vector, guess);
        av1_plane_tried(place, 0u, guess, kinds, AV1_MODES, av1_moved_price(place, &near, &blocks[at]), &best);
        chosen = (best.cost < before) ? at : chosen;
    }
    *block = blocks[chosen];
    block->unit.mode = AV1_DC;
    // a kind is below 10
    block->kind = (unsigned char)best.kind;
    av1_moved_guess(place, 0u, block->unit.vector, guess);
    av1_plane_settled(place, 0u, guess, &best, block);
    unsigned long long price = av1_price_of(work, best.cost, best.error);
    for (unsigned int plane = 1u; plane < AV1_PLANES; plane += 1u)
    {
        Av1Coded coded = {.cost = AV1_COST_MOST};
        av1_moved_guess(place, plane, block->unit.vector, guess);
        // the chroma has the kind of the luma, or the cosines where the luma has no level
        av1_plane_tried(place, plane, guess, AV1_KIND(best.kind), AV1_MODES, 0u, &coded);
        av1_plane_settled(place, plane, guess, &coded, block);
        price += av1_price_of(work, coded.cost, coded.error);
    }
    return av1_block_cost(place, block, price);
}

// The best block for `place`, made in the frame and told to the blocks after it. `given` is a vector to start from. The
// answer is its cost
static unsigned long long av1_block_made(const Av1Place *place, Av1Vector *given)
{
    Av1Work *const work = place->work;
    Av1Block block = {.unit = {.vector = *given}};
    // a size is 3 to 6
    block.unit.size = (unsigned char)place->size;
    unsigned long long best = AV1_COST_MOST;
    if (work->inter != 0u)
    {
        best = av1_moved_made(place, &block);
        *given = block.unit.vector;
        // a block that costs less than a few bits for each 8 by 8 pixels stays
        const unsigned long long units = 1ULL << (2u * (place->size - AV1_BLOCK_LEAST));
        if (best < av1_cost(work, 0ULL, 12ULL * AV1_PRICE * (units + 2ULL)))
        {
            av1_block_told(place, &block);
            return best;
        }
        av1_kept_moved(place, &block, AV1_KEPT_KIND, 0);
    }
    Av1Block here = {.unit = {.size = block.unit.size}};
    const unsigned long long luma = av1_luma_made(place, &here, best);
    if (luma != AV1_COST_MOST)
    {
        const unsigned long long error = 0ULL;
        const unsigned long long chroma = av1_chroma_made(place, &here);
        // the costs of the planes have their errors, and the real ones come from the frame
        const unsigned int less = av1_skip_found(place, &here);
        const unsigned long long flags = av1_cost(work, error, av1_flags_price(place, &here));
        const unsigned long long whole = luma + chroma + flags - av1_cost(work, 0ULL, less);
        if (whole < best)
        {
            av1_block_told(place, &here);
            return whole;
        }
    }
    av1_kept_moved(place, &block, AV1_KEPT_KIND, 1);
    av1_block_told(place, &block);
    return best;
}

// The square `place` chosen: one block, or four squares. `given` is a vector to start from, and it gets that of the
// block. The answer is the cost
static unsigned long long av1_square_chosen(const Av1Place *place, Av1Vector given)
{
    Av1Work *const work = place->work;
    const unsigned int side = 1u << place->size;
    const unsigned int right = work->across * AV1_LITTLE;
    const unsigned int bottom = work->down * AV1_LITTLE;
    if ((place->x >= right) || (place->y >= bottom))
    {
        return 0ULL;
    }
    const int whole = ((place->x + (side / 2u)) < right) && ((place->y + (side / 2u)) < bottom);
    unsigned int count = 0u;
    const unsigned short *const row = av1_split_row(place, &count);
    const unsigned int which = place->size - AV1_BLOCK_LEAST;
    Av1Block block = {.unit = {.size = 0u}};
    unsigned long long best = AV1_COST_MOST;
    if (whole)
    {
        best = av1_block_made(place, &given) + av1_cost(work, 0ULL, av1_price(row, AV1_CUT_NONE));
        // four squares cost some bits each, and a block that costs less has no use for them
        const unsigned long long least = av1_cost(work, 0ULL, av1_price(row, AV1_CUT_FOUR) + (8ULL * AV1_PRICE));
        if ((place->size == AV1_BLOCK_LEAST) || (best <= least))
        {
            return best;
        }
        block = place->worker->blocks[place->order];
        av1_kept_moved(place, &block, which, 0);
    }
    unsigned long long cost = whole ? av1_cost(work, 0ULL, av1_price(row, AV1_CUT_FOUR)) : 0ULL;
    for (unsigned int part = 0u; (part < 4u) && (cost < best); part += 1u)
    {
        const Av1Place next =
            av1_place(place->worker, place->x + ((part & 1u) * (side / 2u)), place->y + ((part >> 1u) * (side / 2u)),
                      place->size - 1u, place->order + (part * ((side * side) / 256u)));
        cost += av1_square_chosen(&next, given);
    }
    if (cost < best)
    {
        return cost;
    }
    av1_kept_moved(place, &block, which, 1);
    av1_block_told(place, &block);
    return best;
}

void av1_super_chosen(Av1Worker *worker, unsigned int x, unsigned int y)
{
    const Av1Place place = av1_place(worker, x, y, AV1_BLOCK_MOST, 0u);
    (void)av1_square_chosen(&place, (Av1Vector){0, 0});
}
