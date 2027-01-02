// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fparith_wide.h: the magnitudes of three words of 64 bits that fparith.c and fparith_exact.c make an exact result in.
// Each step takes one bit or one carry. theory/fparith/Fparith/Wide.lean has the proof of each one
#ifndef FPARITH_WIDE_H
#define FPARITH_WIDE_H
#include "fparith.h"

// a magnitude, its low word first
typedef struct
{
    embed_u64 word[3];
} FparithWide;

// The magnitude of a number. The least number of 64 bits has one too
EMBED_INLINE FparithWide wide_of(embed_i64 number)
{
    // Explicit casts read the number with no sign, and the difference from 0 wraps to the magnitude
    return (FparithWide){{(number < 0) ? (0ULL - (embed_u64)number) : (embed_u64)number, 0ULL, 0ULL}};
}

// two times the magnitude, and `bit`
EMBED_INLINE FparithWide wide_grown(FparithWide from, embed_u64 bit)
{
    return (FparithWide){{(from.word[0] << 1u) | bit, (from.word[1] << 1u) | (from.word[0] >> 63u),
                          (from.word[2] << 1u) | (from.word[1] >> 63u)}};
}

// the half of the magnitude, rounded down
EMBED_INLINE FparithWide wide_halved(FparithWide from)
{
    return (FparithWide){{(from.word[0] >> 1u) | (from.word[1] << 63u), (from.word[1] >> 1u) | (from.word[2] << 63u),
                          from.word[2] >> 1u}};
}

// the magnitude and `more`, which is 0 or 1
EMBED_INLINE FparithWide wide_next(FparithWide from, embed_u64 more)
{
    const embed_u64 low = from.word[0] + more;
    const embed_u64 first = (low < more) ? 1ULL : 0ULL;
    const embed_u64 middle = from.word[1] + first;
    const embed_u64 second = (middle < first) ? 1ULL : 0ULL;
    return (FparithWide){{low, middle, from.word[2] + second}};
}

// the sum of two magnitudes
EMBED_INLINE FparithWide wide_sum(FparithWide one, FparithWide other)
{
    const embed_u64 low = one.word[0] + other.word[0];
    const embed_u64 first = (low < one.word[0]) ? 1ULL : 0ULL;
    const embed_u64 middle = one.word[1] + other.word[1];
    const embed_u64 second = (middle < one.word[1]) ? 1ULL : 0ULL;
    const embed_u64 carried = middle + first;
    const embed_u64 third = (carried < first) ? 1ULL : 0ULL;
    return (FparithWide){{low, carried, one.word[2] + other.word[2] + second + third}};
}

// 1 where `one` is below `other`
EMBED_INLINE int wide_below(FparithWide one, FparithWide other)
{
    const int low = one.word[0] < other.word[0];
    const int middle = (one.word[1] < other.word[1]) || ((one.word[1] == other.word[1]) && low);
    return (one.word[2] < other.word[2]) || ((one.word[2] == other.word[2]) && middle);
}

// `one` less `other`, which is not above it
EMBED_INLINE FparithWide wide_less(FparithWide one, FparithWide other)
{
    const embed_u64 first = (one.word[0] < other.word[0]) ? 1ULL : 0ULL;
    const int even = one.word[1] == other.word[1];
    const embed_u64 second = ((one.word[1] < other.word[1]) || (even && (first != 0ULL))) ? 1ULL : 0ULL;
    return (FparithWide){
        {one.word[0] - other.word[0], one.word[1] - other.word[1] - first, one.word[2] - other.word[2] - second}};
}

// the product of two words, by the products of their halves
EMBED_INLINE FparithWide wide_product(embed_u64 one, embed_u64 other)
{
    const embed_u64 low = (one & 0xffffffffULL) * (other & 0xffffffffULL);
    const embed_u64 left = (one >> 32u) * (other & 0xffffffffULL);
    const embed_u64 right = (one & 0xffffffffULL) * (other >> 32u);
    const embed_u64 high = (one >> 32u) * (other >> 32u);
    const embed_u64 middle = (low >> 32u) + (left & 0xffffffffULL) + (right & 0xffffffffULL);
    return (FparithWide){
        {(middle << 32u) | (low & 0xffffffffULL), high + (left >> 32u) + (right >> 32u) + (middle >> 32u), 0ULL}};
}

// The magnitude `up` bits up
EMBED_INLINE FparithWide wide_raised(FparithWide from, unsigned int up)
{
    FparithWide raised = from;
    for (unsigned int bit = 0u; bit < up; bit += 1u)
    {
        raised = wide_grown(raised, 0ULL);
    }
    return raised;
}

#endif
