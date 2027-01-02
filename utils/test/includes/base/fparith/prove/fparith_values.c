// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fparith_values.c: the number of each function of fparith on a fixed set of inputs, one line each, for harness.py
// fparith match. The Lean file theory/fparith/FparithMatch.lean writes the same lines from the model. A line is the
// name of the function, the round, and the number. Each toolchain builds this file with its own C library, as the
// platform of export has no form for some of their targets
#include "base/fparith/fparith.h"
#include "base/fparith/fparith_exact.h"
#include "base/fparith/fparith_types.h"
#include <stdio.h>

// the rounds, each a set of inputs
#define MATCH_ROUNDS 4000u
#define MATCH_WORDS 12u

// the state of splitmix64
static embed_u64 s_state = 0x0123456789ABCDEFULL;

// the next word of splitmix64
static embed_u64 match_next(void)
{
    s_state += 0x9E3779B97F4A7C15ULL;
    embed_u64 word = s_state;
    word = (word ^ (word >> 30u)) * 0xBF58476D1CE4E5B9ULL;
    word = (word ^ (word >> 27u)) * 0x94D049BB133111EBULL;
    return word ^ (word >> 31u);
}

// a form from a word: 2 to 64 bits, with one whole bit at least
static FparithForm match_form(embed_u64 word)
{
    const unsigned int bits = 2u + (unsigned int)(word % 63ULL);
    const unsigned int whole = 1u + (unsigned int)((word / 64ULL) % bits);
    return (FparithForm){whole, bits - whole};
}

// a number of the form from a word. One round of four takes an end of the form or a number beside 0
static Fparith match_number(embed_u64 word, embed_u64 pick, FparithForm form)
{
    const embed_u64 least = 1ULL << ((form.whole + form.part) - 1u);
    const embed_u64 mask = least | (least - 1ULL);
    const embed_u64 low = word & mask;
    embed_u64 bits = ((low & least) != 0ULL) ? (low | ~mask) : low;
    bits = ((pick % 16ULL) == 0ULL) ? (0ULL - least) : bits;
    bits = ((pick % 16ULL) == 1ULL) ? (least - 1ULL) : bits;
    bits = ((pick % 16ULL) == 2ULL) ? 0ULL : bits;
    bits = ((pick % 16ULL) == 3ULL) ? ~0ULL : bits;
    // Explicit casts take the bits of a number with a sign
    const embed_i64 number = (bits <= 0x7fffffffffffffffULL) ? (embed_i64)bits : (-(embed_i64)(~bits) - 1LL);
    return (Fparith){number, form};
}

static embed_i64 match_size(embed_i64 number)
{
    return (number < 0) ? -number : number;
}

static void match_line(const char *name, unsigned int round, embed_i64 number)
{
    // Explicit cast gives printf the type of its format
    (void)printf("%s %u %lld\n", name, round, (long long)number);
}

// the lines of fparith.h
static void match_forms(const embed_u64 *word, unsigned int round, unsigned int style)
{
    const FparithForm to = match_form(word[2]);
    const Fparith x = match_number(word[3], word[5], match_form(word[0]));
    const Fparith y = match_number(word[4], word[5] / 16ULL, match_form(word[1]));
    match_line("resized", round, fparith_resized(x, to, style));
    match_line("sum", round, fparith_sum(x, y, to, style));
    match_line("difference", round, fparith_difference(x, y, to, style));
    match_line("product", round, fparith_product(x, y, to, style));
    match_line("quotient", round, fparith_quotient(x, y, to, style));
    const FparithRoot root = fparith_root(x, to, style);
    match_line("root", round, root.number);
    match_line("root_quarters", round, (embed_i64)root.quarters);
    // the narrow product takes two numbers of 32 bits, in forms from 16.16 to 2.30
    const unsigned int parts[3] = {(unsigned int)(word[0] % 15ULL), (unsigned int)(word[1] % 15ULL),
                                   (unsigned int)(word[2] % 15ULL)};
    const FparithForm one = {16u - parts[0], 16u + parts[0]};
    const FparithForm other = {16u - parts[1], 16u + parts[1]};
    const FparithForm result = {16u - parts[2], 16u + parts[2]};
    const embed_i64 left = match_number(word[3], word[5], one).number;
    const embed_i64 right = match_number(word[4], word[5] / 16ULL, other).number;
    match_line("narrow", round, fparith_narrow_product(left, right, (one.part + other.part) - result.part, result));
}

// the lines of fparith_exact.h
static void match_exact(const embed_u64 *word, unsigned int round, unsigned int style)
{
    const embed_i64 x = match_number(word[3], word[5], match_form(word[0])).number;
    const embed_i64 y = match_number(word[4], word[5] / 16ULL, match_form(word[1])).number;
    const embed_i64 z = match_number(word[6], word[9], match_form(word[10])).number;
    const embed_i64 w = match_number(word[7], word[9] / 16ULL, match_form(word[11])).number;
    const embed_i64 under = match_number(word[8], word[9] / 256ULL, match_form(word[2])).number;
    const unsigned int shift = (unsigned int)((word[9] / 4096ULL) % 64ULL);
    match_line("scaled", round, fparith_scaled(x, y, shift, style));
    match_line("dot", round, fparith_dot(x, y, z, w, shift, style));
    match_line("cross", round, fparith_cross(x, y, z, w, shift, style));
    match_line("dot_over", round, fparith_dot_over(x, y, z, w, under, style));
    match_line("cross_over", round, fparith_cross_over(x, y, z, w, under, style));
    match_line("ratio", round, fparith_ratio(x, y, under, style));
    match_line("inverse", round, fparith_inverse(under, (unsigned int)((word[9] / 262144ULL) % 127ULL), style));
    match_line("order", round, fparith_products_order(x, y, z, w));
    match_line("order_swapped", round, fparith_products_order(x, y, y, x));
    match_line("between", round, fparith_between(x, y, z, w, under, x));
    // the sides inside 2 to the power 61
    const embed_i64 sides[3] = {x / 4LL, y / 4LL, z / 4LL};
    const embed_i64 others[3] = {w / 4LL, under / 4LL, x / 4LL};
    match_line("dot_three", round, fparith_dot_three(sides, others, shift, style));
    match_line("length", round, fparith_length(sides[0], sides[1]));
    match_line("length_three", round, fparith_length_three(sides[0], sides[1], sides[2]));
    embed_i64 unit[2] = {0LL, 0LL};
    match_line("unit", round, fparith_unit(sides[0], sides[1], unit, style));
    match_line("unit_x", round, unit[0]);
    match_line("unit_y", round, unit[1]);
    embed_i64 foot[2] = {0LL, 0LL};
    fparith_triangle(match_size(sides[0]), match_size(sides[1]), match_size(sides[2]), foot, style);
    match_line("foot", round, foot[0]);
    match_line("height", round, foot[1]);
    const FparithForm from = match_form(word[0]);
    const FparithForm to = match_form(word[2]);
    match_line("brought", round, fparith_brought(x, (from.part > to.part) ? from.part : to.part, to, style));
    match_line("unwound", round, fparith_unwound(sides[0], sides[1], (match_size(sides[2]) / 8LL) + 1LL));
}

int main(void)
{
    static const unsigned int s_styles[] = {FPARITH_NEAREST, FPARITH_DOWN, FPARITH_TOWARD_ZERO, FPARITH_UP,
                                            FPARITH_HALF_UP};
    for (unsigned int round = 0u; round < MATCH_ROUNDS; round += 1u)
    {
        embed_u64 word[MATCH_WORDS];
        for (unsigned int at = 0u; at < MATCH_WORDS; at += 1u)
        {
            word[at] = match_next();
        }
        const unsigned int style =
            s_styles[(word[5] / 256ULL) % 5ULL] | ((((word[5] / 2048ULL) % 2ULL) != 0ULL) ? FPARITH_WRAPS : 0u);
        match_forms(word, round, style);
        match_exact(word, round, style);
    }
    return (fflush(stdout) == 0) ? 0 : 1;
}
