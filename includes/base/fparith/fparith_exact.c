// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fparith_exact.c: the long division, the exact roots and the unit of a way (fparith_exact.h). A root takes two bits of
// its square for each bit that it gives, from the top down. The rest of the square stays beside it, and thus the
// root knows its round with no second product. A length whose square fits one word takes the proven root of arith
#include "fparith_exact.h"
#include "base/arith/arith.h"
#include "fparith_wide.h"

// the bits of a root, half of those of the three words of its square
#define ROOT_BITS 96u
// one in 2.30, and the bits that the longer side of a way grows to
#define UNIT_ONE (1LL << 30u)

// A root, and the rest of its square in `left`. The rest has two times the root at most
typedef struct
{
    FparithWide root;
    FparithWide left;
} ExactRoot;

embed_i64 fparith_exact_long_divided(FparithExact from, embed_u64 under, int below, unsigned int style)
{
    embed_u64 left = from.high % under;
    embed_u64 size = 0ULL;
    for (unsigned int bit = 64u; bit != 0u; bit -= 1u)
    {
        // `left` is below `under`, which is 2 to the power 63 at most, and two times it and 1 fit a word
        left = (left << 1u) | ((from.low >> (bit - 1u)) & 1ULL);
        const int fits = left >= under;
        left -= fits ? under : 0ULL;
        size = (size << 1u) | (fits ? 1ULL : 0ULL);
    }
    return fparith_exact_rounded(from.high / under, size, left, under, below, style);
}

// the bit `at` of a magnitude
static embed_u64 exact_bit(FparithWide from, unsigned int at)
{
    return (from.word[at / 64u] >> (at % 64u)) & 1ULL;
}

// The root of `square`, each square of three words. Each turn takes the next two bits of the square
static ExactRoot exact_root(FparithWide square)
{
    ExactRoot now = {{{0ULL, 0ULL, 0ULL}}, {{0ULL, 0ULL, 0ULL}}};
    for (unsigned int turn = ROOT_BITS; turn != 0u; turn -= 1u)
    {
        const unsigned int at = (2u * turn) - 2u;
        const FparithWide left = wide_grown(wide_grown(now.left, exact_bit(square, at + 1u)), exact_bit(square, at));
        // four times the root and 1 is the square that one more bit of the root takes
        const FparithWide takes = wide_grown(wide_grown(now.root, 0ULL), 1ULL);
        const int fits = !wide_below(left, takes);
        now.left = fits ? wide_less(left, takes) : left;
        now.root = wide_grown(now.root, fits ? 1ULL : 0ULL);
    }
    return now;
}

FparithRoot fparith_root(Fparith value, FparithForm to, unsigned int style)
{
    // The root has one bit more below its point than `to`, or half of those of the value where they are more. The value
    // goes up to two times that count of bits, 128 bits at most
    const unsigned int half = (value.form.part + 1u) / 2u;
    const unsigned int part = (half > to.part) ? half : (to.part + 1u);
    const unsigned int down = part - to.part;
    const ExactRoot exact = exact_root(wide_raised(wide_of(value.number), (2u * part) - value.form.part));
    const embed_u64 some = ((exact.left.word[0] | exact.left.word[1]) != 0ULL) ? 1ULL : 0ULL;
    // one bit below the root tells whether the square has more than the square of the root
    const FparithWide whole = wide_grown(exact.root, some);
    const embed_i64 number =
        fparith_exact_shifted((FparithExact){whole.word[0], whole.word[1], 0}, down + 1u, style);
    return (FparithRoot){fparith_resized((Fparith){number, {64u - to.part, to.part}}, to, style),
                         (value.number < 0) ? 1u : 0u};
}

// The root of a sum of squares, rounded down. A sum of one word takes the proven root of arith
static embed_i64 exact_length(FparithExact sum)
{
    // Explicit casts read a root below 2 to the power 63, as the sum is below 2 to the power 126
    return (embed_i64)((sum.high == 0ULL) ? arith_root_whole(sum.low)
                                          : exact_root((FparithWide){{sum.low, sum.high, 0ULL}}).root.word[0]);
}

embed_i64 fparith_length(embed_i64 across, embed_i64 down)
{
    return exact_length(fparith_exact_sum(fparith_exact_product(across, across), fparith_exact_product(down, down)));
}

embed_i64 fparith_length_three(embed_i64 across, embed_i64 down, embed_i64 deep)
{
    return exact_length(fparith_exact_sum(
        fparith_exact_sum(fparith_exact_product(across, across), fparith_exact_product(down, down)),
        fparith_exact_product(deep, deep)));
}

void fparith_triangle(embed_i64 one, embed_i64 other, embed_i64 far, embed_i64 *foot, unsigned int style)
{
    const FparithExact square = fparith_exact_product(one, one);
    const FparithExact sum = fparith_exact_sum(fparith_exact_sum(square, fparith_exact_product(far, far)),
                                               fparith_exact_minus(fparith_exact_product(other, other)));
    foot[0] = (far != 0) ? fparith_exact_divided(sum, 2LL * far, style) : 0;
    const FparithExact rise = fparith_exact_sum(square, fparith_exact_minus(fparith_exact_product(foot[0], foot[0])));
    foot[1] = (fparith_exact_sign(rise) > 0) ? exact_length(rise) : 0;
}

embed_i64 fparith_unwound(embed_i64 angle, embed_i64 before, embed_i64 round)
{
    const embed_i64 past = (before - angle) + (round / 2);
    // a floor of the quotient: a value below 0 takes the divisor less 1 off first
    const embed_i64 rounds = (past - ((past < 0) ? (round - 1LL) : 0LL)) / round;
    return angle + (rounds * round);
}

embed_i64 fparith_unit(embed_i64 across, embed_i64 down, embed_i64 *unit, unsigned int style)
{
    const embed_u64 side_x = fparith_magnitude(across);
    const embed_u64 side_y = fparith_magnitude(down);
    const embed_u64 most = (side_x > side_y) ? side_x : side_y;
    unsigned int up = 0u;
    for (unsigned int part = 16u; (most < (1ULL << 30u)) && (part != 0u); part /= 2u)
    {
        // a side that grows is below 2 to the power 30, and 31 bits more fit a word
        up += ((most << (up + part)) < (1ULL << 30u)) ? part : 0u;
    }
    const embed_i64 wide_x = across * (1LL << up);
    const embed_i64 wide_y = down * (1LL << up);
    const embed_i64 length = fparith_length(wide_x, wide_y);
    unit[0] = (length != 0) ? fparith_ratio(wide_x, UNIT_ONE, length, style) : 0;
    unit[1] = (length != 0) ? fparith_ratio(wide_y, UNIT_ONE, length, style) : 0;
    return length / (1LL << up);
}

int fparith_between(embed_i64 from_x, embed_i64 from_y, embed_i64 to_x, embed_i64 to_y, embed_i64 x, embed_i64 y)
{
    const int turn = fparith_products_order(from_x, to_y, from_y, to_x);
    const int past = fparith_products_order(from_x, y, from_y, x);
    const int left = fparith_products_order(x, to_y, y, to_x);
    const FparithExact along =
        fparith_exact_sum(fparith_exact_product(from_x, to_x), fparith_exact_product(from_y, to_y));
    if ((turn == 0) && (fparith_exact_sign(along) > 0))
    {
        const FparithExact toward = fparith_exact_sum(fparith_exact_product(from_x, x), fparith_exact_product(from_y, y));
        return (past != 0) || (fparith_exact_sign(toward) < 0);
    }
    // a turn past a half one leaves out the turn from the end back to the start
    return (turn >= 0) ? ((past > 0) && (left > 0)) : ((past > 0) || (left > 0));
}
