// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fparith.c: signed fixed point by the rules of IEEE Std 1076 (fparith.h). An exact result is a magnitude of three
// words of 64 bits, and a sign beside it. A tie goes to the even number on both sides of 0, and thus the magnitude
// rounds as the number does.
//
// Each step on a magnitude takes one bit: a bit in at the foot, or a bit out of it. The greatest exact result is a
// product of 126 bits, 63 bits up. Three words have room for it
#include "fparith.h"

// fparith_narrow_product shifts a number below 0, and the shift must round down
_Static_assert((-3LL >> 1u) == -2LL, "the shift of a number below 0 rounds down");

// the bits that the standard takes below the form of a quotient, fixed_guard_bits
#define FPARITH_GUARD_BITS 3u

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
static FparithWide wide_raised(FparithWide from, unsigned int up)
{
    FparithWide raised = from;
    for (unsigned int bit = 0u; bit < up; bit += 1u)
    {
        raised = wide_grown(raised, 0ULL);
    }
    return raised;
}

// The magnitude `down` bits down. `half` is the last bit that went, and `sticky` tells whether one before it was not 0.
// With FPARITH_TRUNCATES, a number below 0 goes to the next magnitude where a bit went that was not 0. Else the
// magnitude goes up past a half, and at a half where it is odd
static FparithWide wide_rounded(FparithWide from, unsigned int down, int below, unsigned int style)
{
    FparithWide rounded = from;
    embed_u64 half = 0ULL;
    embed_u64 sticky = 0ULL;
    for (unsigned int bit = 0u; bit < down; bit += 1u)
    {
        sticky |= half;
        half = rounded.word[0] & 1ULL;
        rounded = wide_halved(rounded);
    }
    const embed_u64 nearest = half & (sticky | (rounded.word[0] & 1ULL));
    const embed_u64 cut = (below ? 1ULL : 0ULL) & (half | sticky);
    return wide_next(rounded, ((style & FPARITH_TRUNCATES) != 0u) ? cut : nearest);
}

// The number of the magnitude `from` and the sign `below` in the form `to`. A result past the form is its greatest or
// its least number, or the low bits of the result with FPARITH_WRAPS
static embed_i64 wide_held(FparithWide from, int below, FparithForm to, unsigned int style)
{
    const unsigned int top = (to.whole + to.part) - 1u;
    // the magnitude of the least number, and the greatest number is one below it
    const embed_u64 least = 1ULL << top;
    const embed_u64 most = below ? least : (least - 1ULL);
    const int past = ((from.word[1] | from.word[2]) != 0ULL) || (from.word[0] > most);
    const embed_u64 mask = least | (least - 1ULL);
    // the low bits of the number, with its sign taken into them
    const embed_u64 low = (below ? (0ULL - from.word[0]) : from.word[0]) & mask;
    const embed_u64 wrapped = ((low & least) != 0ULL) ? (low | ~mask) : low;
    const embed_u64 saturated = below ? (0ULL - most) : most;
    const embed_u64 bits = (past && ((style & FPARITH_WRAPS) == 0u)) ? saturated : wrapped;
    // Explicit casts take the bits of a number with a sign, and the sum with the least number stays in its range
    return (bits <= 0x7fffffffffffffffULL) ? (embed_i64)bits : (-(embed_i64)(~bits) - 1LL);
}

// the exact result `from` with `part` bits below its point, in the form `to`: the `resize` of the standard
static embed_i64 wide_resized(FparithWide from, int below, unsigned int part, FparithForm to, unsigned int style)
{
    const unsigned int up = (to.part > part) ? (to.part - part) : 0u;
    const unsigned int down = (part > to.part) ? (part - to.part) : 0u;
    return wide_held(wide_rounded(wide_raised(from, up), down, below, style), below, to, style);
}

int fparith_form_whole(FparithForm form)
{
    return (form.whole >= 1u) && (form.whole <= 64u) && (form.part <= 63u) && ((form.whole + form.part) >= 2u) &&
           ((form.whole + form.part) <= 64u);
}

embed_i64 fparith_resized(Fparith value, FparithForm to, unsigned int style)
{
    return wide_resized(wide_of(value.number), value.number < 0, value.form.part, to, style);
}

// the sum of two numbers whose signs are `one_below` and `other_below`, each raised to the finer of the two forms
static embed_i64 fparith_signed_sum(Fparith one, int one_below, Fparith other, int other_below, FparithForm to,
                                    unsigned int style)
{
    const unsigned int part = (one.form.part > other.form.part) ? one.form.part : other.form.part;
    const FparithWide first = wide_raised(wide_of(one.number), part - one.form.part);
    const FparithWide second = wide_raised(wide_of(other.number), part - other.form.part);
    if (one_below == other_below)
    {
        return wide_resized(wide_sum(first, second), one_below, part, to, style);
    }
    const int turned = wide_below(first, second);
    const FparithWide apart = turned ? wide_less(second, first) : wide_less(first, second);
    return wide_resized(apart, turned ? other_below : one_below, part, to, style);
}

embed_i64 fparith_sum(Fparith one, Fparith other, FparithForm to, unsigned int style)
{
    return fparith_signed_sum(one, one.number < 0, other, other.number < 0, to, style);
}

embed_i64 fparith_difference(Fparith one, Fparith other, FparithForm to, unsigned int style)
{
    return fparith_signed_sum(one, one.number < 0, other, other.number >= 0, to, style);
}

embed_i64 fparith_product(Fparith one, Fparith other, FparithForm to, unsigned int style)
{
    const FparithWide exact = wide_product(wide_of(one.number).word[0], wide_of(other.number).word[0]);
    return wide_resized(exact, (one.number < 0) != (other.number < 0), one.form.part + other.form.part, to, style);
}

embed_i64 fparith_quotient(Fparith over, Fparith under, FparithForm to, unsigned int style)
{
    // The quotient's own form has the bits of both numbers. Its point is as many bits up as `over` has below it and
    // `under` above it, the sign aside
    const unsigned int part = (over.form.part + under.form.whole) - 1u;
    const unsigned int own = over.form.whole + over.form.part + under.form.whole + under.form.part;
    const unsigned int bits = (under.form.whole + under.form.part + FPARITH_GUARD_BITS) - 1u;
    FparithWide quotient = {{0ULL, 0ULL, 0ULL}};
    if (under.number == 0)
    {
        for (unsigned int bit = 1u; bit < own; bit += 1u)
        {
            quotient = wide_grown(quotient, 1ULL);
        }
        return wide_resized(quotient, 0, part, to, style);
    }
    const embed_u64 from = wide_of(over.number).word[0];
    const embed_u64 by = wide_of(under.number).word[0];
    const int below = (over.number < 0) != (under.number < 0);
    quotient.word[0] = from / by;
    embed_u64 left = from % by;
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        // `left` is below `by`, which is 2 to the power 63 at most, and two times it fits a word
        left <<= 1u;
        const embed_u64 fits = (left >= by) ? 1ULL : 0ULL;
        left -= (fits != 0ULL) ? by : 0ULL;
        quotient = wide_grown(quotient, fits);
    }
    return wide_resized(wide_rounded(quotient, FPARITH_GUARD_BITS, below, style), below, part, to, style);
}
