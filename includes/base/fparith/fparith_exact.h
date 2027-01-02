// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fparith_exact.h: the operations of fixed point that a step of physics takes many times, each with one round. A product
// of two numbers of 64 bits has a magnitude of two words, with a sign beside it. The sum of two products has the same.
// The round comes last, and a result past 64 bits is the greatest or the least number (fparith_exact.c).
//
// A caller knows the form of each number, and gives the bits that the result goes down. The styles are those of
// fparith.h. FPARITH_TOWARD_ZERO is the round of a division of C, `roundTowardZero` of IEEE Std 754.
//
// theory/fparith/Fparith/Exact.lean has each step as a definition in Lean, and the proof of each result
#ifndef FPARITH_EXACT_H
#define FPARITH_EXACT_H
#include "fparith.h"

// A magnitude of two words, and 1 in `below` for a number below 0
typedef struct
{
    embed_u64 low;
    embed_u64 high;
    int below;
} FparithExact;

// the magnitude of a number. The least number of 64 bits has one too
EMBED_INLINE embed_u64 fparith_magnitude(embed_i64 number)
{
    // Explicit casts read the number with no sign, and the difference from 0 wraps to the magnitude
    return (number < 0) ? (0ULL - (embed_u64)number) : (embed_u64)number;
}

// the product of two numbers, whole, by the products of their halves
EMBED_INLINE FparithExact fparith_exact_product(embed_i64 one, embed_i64 other)
{
    const embed_u64 first = fparith_magnitude(one);
    const embed_u64 second = fparith_magnitude(other);
    const embed_u64 low = (first & 0xffffffffULL) * (second & 0xffffffffULL);
    const embed_u64 left = (first >> 32u) * (second & 0xffffffffULL);
    const embed_u64 right = (first & 0xffffffffULL) * (second >> 32u);
    const embed_u64 high = (first >> 32u) * (second >> 32u);
    const embed_u64 middle = (low >> 32u) + (left & 0xffffffffULL) + (right & 0xffffffffULL);
    return (FparithExact){(middle << 32u) | (low & 0xffffffffULL),
                          high + (left >> 32u) + (right >> 32u) + (middle >> 32u), (one < 0) != (other < 0)};
}

// the same magnitude with the other sign
EMBED_INLINE FparithExact fparith_exact_minus(FparithExact from)
{
    return (FparithExact){from.low, from.high, !from.below};
}

// 1 where the magnitude of `one` is below that of `other`
EMBED_INLINE int fparith_exact_less(FparithExact one, FparithExact other)
{
    return (one.high < other.high) || ((one.high == other.high) && (one.low < other.low));
}

// the sum of two products, whole. Each magnitude is 2 to the power 126 at most
EMBED_INLINE FparithExact fparith_exact_sum(FparithExact one, FparithExact other)
{
    if (one.below == other.below)
    {
        const embed_u64 low = one.low + other.low;
        return (FparithExact){low, one.high + other.high + ((low < one.low) ? 1ULL : 0ULL), one.below};
    }
    const int turned = fparith_exact_less(one, other);
    const FparithExact most = turned ? other : one;
    const FparithExact least = turned ? one : other;
    return (FparithExact){most.low - least.low, most.high - least.high - ((most.low < least.low) ? 1ULL : 0ULL),
                          most.below};
}

// The number of the quotient `over`, `size` and the sign `below`, with the rest `left` of `step`. `left` is below
// `step`, and `step` is 2 to the power 63 at most. `over` is the word above `size`
EMBED_INLINE embed_i64 fparith_exact_rounded(embed_u64 over, embed_u64 size, embed_u64 left, embed_u64 step, int below,
                                             unsigned int style)
{
    const embed_u64 twice = left << 1u;
    const embed_u64 up =
        fparith_round_up(below, (size & 1ULL) != 0ULL, left != 0ULL, twice == step, twice > step, style);
    const embed_u64 most = below ? 0x8000000000000000ULL : 0x7fffffffffffffffULL;
    const int past = (over != 0ULL) || (size > (most - up));
    const embed_u64 kept = (past && ((style & FPARITH_WRAPS) == 0u)) ? most : (size + up);
    const embed_u64 bits = below ? (0ULL - kept) : kept;
    // Explicit casts take the bits of a number with a sign
    return (bits <= 0x7fffffffffffffffULL) ? (embed_i64)bits : (-(embed_i64)(~bits) - 1LL);
}

// the number of `from` over 2 to the power `shift`, from 0 to 63
EMBED_INLINE embed_i64 fparith_exact_shifted(FparithExact from, unsigned int shift, unsigned int style)
{
    const embed_u64 step = 1ULL << shift;
    // the word above goes up in two shifts, as a shift by 64 has no value in C
    const embed_u64 size = ((from.high << 1u) << (63u - shift)) | (from.low >> shift);
    return fparith_exact_rounded(from.high >> shift, size, from.low & (step - 1ULL), step, from.below, style);
}

// the number of `from` over `under`, for a magnitude past one word (fparith_exact.c)
embed_i64 fparith_exact_long_divided(FparithExact from, embed_u64 under, int below, unsigned int style);

// The number of `from` over `under`. A division by 0 gives the greatest number, as the standard does
EMBED_INLINE embed_i64 fparith_exact_divided(FparithExact from, embed_i64 under, unsigned int style)
{
    const embed_u64 by = fparith_magnitude(under);
    const int below = from.below != (under < 0);
    if (by == 0ULL)
    {
        return 0x7fffffffffffffffLL;
    }
    return (from.high == 0ULL) ? fparith_exact_rounded(0ULL, from.low / by, from.low % by, by, below, style)
                               : fparith_exact_long_divided(from, by, below, style);
}

// `one` times `other` over 2 to the power `shift`, from 0 to 63
EMBED_INLINE embed_i64 fparith_scaled(embed_i64 one, embed_i64 other, unsigned int shift, unsigned int style)
{
    return fparith_exact_shifted(fparith_exact_product(one, other), shift, style);
}

// The dot product of the ways `x`, `y` and `other_x`, `other_y` over 2 to the power `shift`, from 0 to 63. The two
// products add whole, and thus the result has one round
EMBED_INLINE embed_i64 fparith_dot(embed_i64 x, embed_i64 y, embed_i64 other_x, embed_i64 other_y, unsigned int shift,
                                   unsigned int style)
{
    return fparith_exact_shifted(
        fparith_exact_sum(fparith_exact_product(x, other_x), fparith_exact_product(y, other_y)), shift, style);
}

// the cross product `x` times `other_y` less `y` times `other_x`, over 2 to the power `shift`, from 0 to 63
EMBED_INLINE embed_i64 fparith_cross(embed_i64 x, embed_i64 y, embed_i64 other_x, embed_i64 other_y, unsigned int shift,
                                     unsigned int style)
{
    return fparith_exact_shifted(fparith_exact_sum(fparith_exact_product(x, other_y),
                                                   fparith_exact_minus(fparith_exact_product(y, other_x))),
                                 shift, style);
}

// The dot product and the cross product of two ways over `under`. Two calls with one determinant solve two equations
EMBED_INLINE embed_i64 fparith_dot_over(embed_i64 x, embed_i64 y, embed_i64 other_x, embed_i64 other_y, embed_i64 under,
                                        unsigned int style)
{
    return fparith_exact_divided(
        fparith_exact_sum(fparith_exact_product(x, other_x), fparith_exact_product(y, other_y)), under, style);
}

EMBED_INLINE embed_i64 fparith_cross_over(embed_i64 x, embed_i64 y, embed_i64 other_x, embed_i64 other_y,
                                          embed_i64 under, unsigned int style)
{
    return fparith_exact_divided(fparith_exact_sum(fparith_exact_product(x, other_y),
                                                   fparith_exact_minus(fparith_exact_product(y, other_x))),
                                 under, style);
}

// the dot product of two ways of three sides, over 2 to the power `shift`. Each side is inside 2 to the power 62
EMBED_INLINE embed_i64 fparith_dot_three(const embed_i64 *one, const embed_i64 *other, unsigned int shift,
                                         unsigned int style)
{
    return fparith_exact_shifted(
        fparith_exact_sum(fparith_exact_sum(fparith_exact_product(one[0], other[0]), fparith_exact_product(one[1], other[1])),
                          fparith_exact_product(one[2], other[2])),
        shift, style);
}

// `one` times `other` over `under`. Nothing of the product goes before the division
EMBED_INLINE embed_i64 fparith_ratio(embed_i64 one, embed_i64 other, embed_i64 under, unsigned int style)
{
    return fparith_exact_divided(fparith_exact_product(one, other), under, style);
}

// 2 to the power `parts` over `value`, with `parts` from 0 to 126. It is the inverse of a number, where `parts` is the
// bits below the point of the number and of its inverse together
EMBED_INLINE embed_i64 fparith_inverse(embed_i64 value, unsigned int parts, unsigned int style)
{
    const FparithExact power = {(parts < 64u) ? (1ULL << parts) : 0ULL, (parts < 64u) ? 0ULL : (1ULL << (parts - 64u)),
                                0};
    return fparith_exact_divided(power, value, style);
}

// -1 where the number is below 0, 0 where it is 0, and 1 where it is above 0
EMBED_INLINE int fparith_exact_sign(FparithExact from)
{
    const int some = (from.low | from.high) != 0ULL;
    return some ? (from.below ? -1 : 1) : 0;
}

// The order of `one` times `by` and `other` times `other_by`: -1, 0 or 1. It is exact for each number of 64 bits, and
// thus it orders two quotients whose divisors are above 0
EMBED_INLINE int fparith_products_order(embed_i64 one, embed_i64 by, embed_i64 other, embed_i64 other_by)
{
    return fparith_exact_sign(fparith_exact_sum(fparith_exact_product(one, by),
                                                fparith_exact_minus(fparith_exact_product(other, other_by))));
}

// 1 where the way `x`, `y` lies inside the clockwise turn on the screen from the way `from_x`, `from_y` to the way
// `to_x`, `to_y`. A way along one of the two is not inside, and two that go the same way have a whole turn between them
int fparith_between(embed_i64 from_x, embed_i64 from_y, embed_i64 to_x, embed_i64 to_y, embed_i64 x, embed_i64 y);

// A root, with its phase beside it in quarter turns. The root of a value below 0 is the root of its magnitude with a
// quarter turn, and `quarters` is then 1. Each other root has 0
typedef struct
{
    embed_i64 number;
    unsigned int quarters;
} FparithRoot;

// The root of `value` in the form `to`, from the exact root with one round
FparithRoot fparith_root(Fparith value, FparithForm to, unsigned int style);
// The length of the way `across`, `down`, rounded down: the greatest whole number whose square is not above the sum of
// the squares. Each side is inside 2 to the power 62
embed_i64 fparith_length(embed_i64 across, embed_i64 down);
embed_i64 fparith_length_three(embed_i64 across, embed_i64 down, embed_i64 deep);
// The corner of a triangle over its side `far`, whose other sides are `one` from the start and `other` from the end.
// `foot` gets the way along `far` up to the foot of the corner, and then the height over it, rounded down. It is the
// place of a knee or an elbow. Three lengths that make no triangle give a height of 0. Each is from 0 up to 2 to the
// power 61
void fparith_triangle(embed_i64 one, embed_i64 other, embed_i64 far, embed_i64 *foot, unsigned int style);
// `angle` by whole rounds to the one nearest to `before`. The answer is past `before` less half a round, and up to
// `before` and half a round. `round` is the number of one whole turn. Each one is inside 2 to the power 61
embed_i64 fparith_unwound(embed_i64 angle, embed_i64 before, embed_i64 round);
// The length of the way `across`, `down`, and its unit in 2.30 into `unit`. The way grows first until its longer side
// has 31 bits, and thus a short way keeps the bits of its unit. A way of no length gives 0 and a unit of 0. Each side is
// inside 2 to the power 62
embed_i64 fparith_unit(embed_i64 across, embed_i64 down, embed_i64 *unit, unsigned int style);

#endif
