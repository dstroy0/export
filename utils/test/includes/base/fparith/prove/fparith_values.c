// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fparith_values.c: the number of each function of fparith.c on a fixed set of inputs, one line each, for harness.py
// fparith match. The Lean file theory/fparith/FparithMatch.lean writes the same lines from the model. A line is the
// name of the function, the round, and the number
#include "base/fparith/fparith.h"
#include "platform/platform.h"

// the rounds, each a set of inputs
#define MATCH_ROUNDS 4000u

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

static void match_line(const char *name, unsigned int round, embed_i64 number)
{
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, name);
    mmgr_line_ch(out, ' ');
    mmgr_line_decimal(out, round, 1u);
    mmgr_line_ch(out, ' ');
    if (number < 0)
    {
        mmgr_line_ch(out, '-');
    }
    // Explicit casts read the magnitude, and the least number has one too
    mmgr_line_decimal(out, (number < 0) ? (0ULL - (embed_u64)number) : (embed_u64)number, 1u);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

int program_main(int argument_count, char **argument_values)
{
    (void)argument_count;
    (void)argument_values;
    for (unsigned int round = 0u; round < MATCH_ROUNDS; round += 1u)
    {
        const embed_u64 a = match_next();
        const embed_u64 b = match_next();
        const embed_u64 c = match_next();
        const embed_u64 w = match_next();
        const embed_u64 v = match_next();
        const embed_u64 pick = match_next();
        const FparithForm to = match_form(c);
        const Fparith x = match_number(w, pick, match_form(a));
        const Fparith y = match_number(v, pick / 16ULL, match_form(b));
        const unsigned int style = ((((pick / 256ULL) % 2ULL) != 0ULL) ? FPARITH_TRUNCATES : 0u) |
                                   ((((pick / 512ULL) % 2ULL) != 0ULL) ? FPARITH_WRAPS : 0u);
        match_line("resized", round, fparith_resized(x, to, style));
        match_line("sum", round, fparith_sum(x, y, to, style));
        match_line("difference", round, fparith_difference(x, y, to, style));
        match_line("product", round, fparith_product(x, y, to, style));
        match_line("quotient", round, fparith_quotient(x, y, to, style));
        // the narrow product takes two numbers of 32 bits, in forms from 16.16 to 2.30
        const unsigned int parts[3] = {(unsigned int)(a % 15ULL), (unsigned int)(b % 15ULL), (unsigned int)(c % 15ULL)};
        const FparithForm one = {16u - parts[0], 16u + parts[0]};
        const FparithForm other = {16u - parts[1], 16u + parts[1]};
        const FparithForm result = {16u - parts[2], 16u + parts[2]};
        const embed_i64 left = match_number(w, pick, one).number;
        const embed_i64 right = match_number(v, pick / 16ULL, other).number;
        match_line("narrow", round, fparith_narrow_product(left, right, (one.part + other.part) - result.part, result));
    }
    return 0;
}
