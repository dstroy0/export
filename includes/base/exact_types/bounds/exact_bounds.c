// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_bounds.c: the bounds of a fraction, a root and a logarithm, and the sum, product and order of bounded values
#include "exact_bounds.h"

// the bits of the size of an exact integer, 0 for 0
static unsigned int bounds_bits(const OriorExactInteger *value)
{
    unsigned int limb = ORIOR_EXACT_LIMBS;
    while ((limb != 0u) && (value->limb[limb - 1u] == 0u))
    {
        limb -= 1u;
    }
    unsigned int bits = 0u;
    for (embed_u32 top = (limb != 0u) ? value->limb[limb - 1u] : 0u; top != 0u; top >>= 1u)
    {
        bits += 1u;
    }
    return (limb != 0u) ? (((limb - 1u) * 32u) + bits) : 0u;
}

// `value` plus 1 into `next`
static int bounds_next(const OriorExactInteger *value, OriorExactInteger *next)
{
    OriorExactInteger one;
    orior_exact_from_i64(1, &one);
    return orior_exact_add(value, &one, next) == ORIOR_EXACT_OK;
}

// The floor of `part` * 2^shift / `whole` for a whole other than 0, and 1 in `exact` where the division has no rest.
// 1, or 0 where a number passes the width
static int bounds_floor(const OriorExactInteger *part, const OriorExactInteger *whole, unsigned int shift,
                        OriorExactInteger *floor, int *exact)
{
    OriorExactInteger scaled = *part;
    OriorExactInteger rest;
    if ((orior_exact_shift_left(&scaled, shift) != ORIOR_EXACT_OK) ||
        (orior_exact_divide(&scaled, whole, floor, &rest) != ORIOR_EXACT_OK))
    {
        return 0;
    }
    *exact = rest.sign == 0;
    // The division rounds toward 0. A quotient below 0 with a rest is 1 above its floor
    if ((*exact == 0) && ((part->sign * whole->sign) < 0))
    {
        OriorExactInteger one;
        orior_exact_from_i64(1, &one);
        return orior_exact_subtract(floor, &one, floor) == ORIOR_EXACT_OK;
    }
    return 1;
}

// The integer root of a value at or above 0: the largest integer whose square is not above it. Newton's step starts at
// a power of two above the root, and it goes down until it goes no lower. 1, or 0 where a number passes the width
static int bounds_integer_root(const OriorExactInteger *value, OriorExactInteger *root)
{
    if (value->sign == 0)
    {
        orior_exact_zero(root);
        return 1;
    }
    OriorExactInteger two;
    OriorExactInteger guess;
    orior_exact_from_i64(2, &two);
    orior_exact_from_i64(1, &guess);
    int ok = orior_exact_shift_left(&guess, (bounds_bits(value) + 1u) / 2u) == ORIOR_EXACT_OK;
    int lower = ok;
    while (lower)
    {
        OriorExactInteger step;
        OriorExactInteger rest;
        ok = (orior_exact_divide(value, &guess, &step, &rest) == ORIOR_EXACT_OK) &&
             (orior_exact_add(&guess, &step, &step) == ORIOR_EXACT_OK) &&
             (orior_exact_divide(&step, &two, &step, &rest) == ORIOR_EXACT_OK);
        lower = ok && (orior_exact_compare(&step, &guess) < 0);
        guess = lower ? step : guess;
    }
    *root = guess;
    return ok;
}

ExactBoundsAnswer exact_bounds_fraction(const OriorExactInteger *part, const OriorExactInteger *whole,
                                        unsigned int bits, ExactBounds *bounds)
{
    if (whole->sign == 0)
    {
        return EXACT_BOUNDS_OUTSIDE;
    }
    ExactBounds made = {.bits = bits};
    int exact = 0;
    if (!bounds_floor(part, whole, bits, &made.lower, &exact))
    {
        return EXACT_BOUNDS_WIDE;
    }
    made.upper = made.lower;
    if ((exact == 0) && !bounds_next(&made.lower, &made.upper))
    {
        return EXACT_BOUNDS_WIDE;
    }
    *bounds = made;
    return EXACT_BOUNDS_MADE;
}

ExactBoundsAnswer exact_bounds_root(const OriorExactInteger *part, const OriorExactInteger *whole, unsigned int bits,
                                    ExactBounds *bounds)
{
    if ((whole->sign == 0) || ((part->sign * whole->sign) < 0))
    {
        return EXACT_BOUNDS_OUTSIDE;
    }
    // the fraction takes 4^bits, and a count of bits past the width does not double
    ExactBounds made = {.bits = bits};
    OriorExactInteger scaled;
    OriorExactInteger square;
    int exact = 0;
    if ((bits > ORIOR_EXACT_BITS) || !bounds_floor(part, whole, 2u * bits, &scaled, &exact) ||
        !bounds_integer_root(&scaled, &made.lower) ||
        (orior_exact_multiply(&made.lower, &made.lower, &square) != ORIOR_EXACT_OK))
    {
        return EXACT_BOUNDS_WIDE;
    }
    made.upper = made.lower;
    exact = exact && orior_exact_equal(&square, &scaled);
    if ((exact == 0) && !bounds_next(&made.lower, &made.upper))
    {
        return EXACT_BOUNDS_WIDE;
    }
    *bounds = made;
    return EXACT_BOUNDS_MADE;
}

ExactBoundsAnswer exact_bounds_at(const ExactBounds *bounds, unsigned int bits, ExactBounds *made)
{
    ExactBounds taken = *bounds;
    taken.bits = bits;
    if (bits >= bounds->bits)
    {
        const unsigned int shift = bits - bounds->bits;
        if ((orior_exact_shift_left(&taken.lower, shift) != ORIOR_EXACT_OK) ||
            (orior_exact_shift_left(&taken.upper, shift) != ORIOR_EXACT_OK))
        {
            return EXACT_BOUNDS_WIDE;
        }
    }
    else
    {
        OriorExactInteger power;
        orior_exact_from_i64(1, &power);
        int exact = 0;
        if ((orior_exact_shift_left(&power, bounds->bits - bits) != ORIOR_EXACT_OK) ||
            !bounds_floor(&bounds->lower, &power, 0u, &taken.lower, &exact) ||
            !bounds_floor(&bounds->upper, &power, 0u, &taken.upper, &exact) ||
            ((exact == 0) && !bounds_next(&taken.upper, &taken.upper)))
        {
            return EXACT_BOUNDS_WIDE;
        }
    }
    *made = taken;
    return EXACT_BOUNDS_MADE;
}

// `left` and `right` at the bits of the side with more, into `one` and `other`. 1, or 0 where the side with fewer
// passes the width there
static int bounds_one_scale(const ExactBounds *left, const ExactBounds *right, ExactBounds *one, ExactBounds *other)
{
    const unsigned int bits = (left->bits < right->bits) ? right->bits : left->bits;
    return (exact_bounds_at(left, bits, one) == EXACT_BOUNDS_MADE) &&
           (exact_bounds_at(right, bits, other) == EXACT_BOUNDS_MADE);
}

ExactBoundsAnswer exact_bounds_sum(const ExactBounds *left, const ExactBounds *right, ExactBounds *made)
{
    ExactBounds one;
    ExactBounds other;
    if (!bounds_one_scale(left, right, &one, &other))
    {
        return EXACT_BOUNDS_WIDE;
    }
    ExactBounds sum = {.bits = one.bits};
    if ((orior_exact_add(&one.lower, &other.lower, &sum.lower) != ORIOR_EXACT_OK) ||
        (orior_exact_add(&one.upper, &other.upper, &sum.upper) != ORIOR_EXACT_OK))
    {
        return EXACT_BOUNDS_WIDE;
    }
    *made = sum;
    return EXACT_BOUNDS_MADE;
}

ExactBoundsAnswer exact_bounds_difference(const ExactBounds *left, const ExactBounds *right, ExactBounds *made)
{
    ExactBounds one;
    ExactBounds other;
    if (!bounds_one_scale(left, right, &one, &other))
    {
        return EXACT_BOUNDS_WIDE;
    }
    // the difference is lowest at the upper bound of what it takes off
    ExactBounds difference = {.bits = one.bits};
    if ((orior_exact_subtract(&one.lower, &other.upper, &difference.lower) != ORIOR_EXACT_OK) ||
        (orior_exact_subtract(&one.upper, &other.lower, &difference.upper) != ORIOR_EXACT_OK))
    {
        return EXACT_BOUNDS_WIDE;
    }
    *made = difference;
    return EXACT_BOUNDS_MADE;
}

ExactBoundsAnswer exact_bounds_product(const ExactBounds *left, const ExactBounds *right, ExactBounds *made)
{
    // the count of the bits does not wrap
    if (right->bits > (0xFFFFFFFFu - left->bits))
    {
        return EXACT_BOUNDS_WIDE;
    }
    // The product of two values lies between the least and the greatest of the four products of their bounds
    const OriorExactInteger *const ones[2] = {&left->lower, &left->upper};
    const OriorExactInteger *const others[2] = {&right->lower, &right->upper};
    ExactBounds product = {.bits = left->bits + right->bits};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        OriorExactInteger corner;
        if (orior_exact_multiply(ones[at / 2u], others[at % 2u], &corner) != ORIOR_EXACT_OK)
        {
            return EXACT_BOUNDS_WIDE;
        }
        if ((at == 0u) || (orior_exact_compare(&corner, &product.lower) < 0))
        {
            product.lower = corner;
        }
        if ((at == 0u) || (orior_exact_compare(&corner, &product.upper) > 0))
        {
            product.upper = corner;
        }
    }
    *made = product;
    return EXACT_BOUNDS_MADE;
}

// The whole power of two in the fraction `top` / `bottom` above 0, into `power`: the largest integer whose power of two
// is not above the fraction. The two integers then take the fraction over that power, which is at least 1 and below 2.
// 1, or 0 where a number passes the width
static int bounds_whole_power(OriorExactInteger *top, OriorExactInteger *bottom, int *power)
{
    const unsigned int top_bits = bounds_bits(top);
    const unsigned int bottom_bits = bounds_bits(bottom);
    // The two then have one count of bits, and the fraction is above 1/2 and below 2
    const int fits = (top_bits < bottom_bits)
                         ? (orior_exact_shift_left(top, bottom_bits - top_bits) == ORIOR_EXACT_OK)
                         : (orior_exact_shift_left(bottom, top_bits - bottom_bits) == ORIOR_EXACT_OK);
    // a count of bits is at most the width, and it fits in an int
    *power = (int)top_bits - (int)bottom_bits;
    if (fits && (orior_exact_compare(top, bottom) < 0))
    {
        *power -= 1;
        return orior_exact_shift_left(top, 1u) == ORIOR_EXACT_OK;
    }
    return fits;
}

// `bits` digits of the logarithm to base 2 of `top` / `bottom`, a fraction at least 1 and below 2, put after those of
// `digits`. Each step squares the rest. A square at 2 or above gives the digit 1, and the rest is then its half. The
// rest has bounds at `work` bits. Where they do not tell the order of a square to 2, `order` gets
// EXACT_BOUNDS_UNSETTLED
static ExactBoundsAnswer bounds_log2_digits(const OriorExactInteger *top, const OriorExactInteger *bottom,
                                            unsigned int bits, unsigned int work, OriorExactInteger *digits,
                                            ExactBoundsOrder *order)
{
    ExactBounds two = {.bits = 0u};
    orior_exact_from_i64(2, &two.lower);
    two.upper = two.lower;
    ExactBounds rest;
    ExactBoundsAnswer answer = exact_bounds_fraction(top, bottom, work, &rest);
    *order = EXACT_BOUNDS_BELOW;
    for (unsigned int at = 0u; (at < bits) && (answer == EXACT_BOUNDS_MADE); at += 1u)
    {
        answer = exact_bounds_product(&rest, &rest, &rest);
        answer = (answer == EXACT_BOUNDS_MADE) ? exact_bounds_order(&rest, &two, order) : answer;
        if ((answer != EXACT_BOUNDS_MADE) || (*order == EXACT_BOUNDS_UNSETTLED))
        {
            return answer;
        }
        const int digit = *order != EXACT_BOUNDS_BELOW;
        // the same integers with one bit more are the half
        rest.bits += digit ? 1u : 0u;
        answer = exact_bounds_at(&rest, work, &rest);
        if ((orior_exact_shift_left(digits, 1u) != ORIOR_EXACT_OK) || (digit && !bounds_next(digits, digits)))
        {
            return EXACT_BOUNDS_WIDE;
        }
    }
    return answer;
}

ExactBoundsAnswer exact_bounds_log2(const OriorExactInteger *part, const OriorExactInteger *whole, unsigned int bits,
                                    ExactBounds *bounds)
{
    if ((part->sign * whole->sign) <= 0)
    {
        return EXACT_BOUNDS_OUTSIDE;
    }
    OriorExactInteger top = *part;
    OriorExactInteger bottom = *whole;
    top.sign = 1;
    bottom.sign = 1;
    int power = 0;
    if ((bits > ORIOR_EXACT_BITS) || !bounds_whole_power(&top, &bottom, &power))
    {
        return EXACT_BOUNDS_WIDE;
    }
    ExactBounds made = {.bits = bits};
    // a power of two, whose logarithm is an integer
    if (orior_exact_equal(&top, &bottom))
    {
        orior_exact_from_i64(power, &made.lower);
        if (orior_exact_shift_left(&made.lower, bits) != ORIOR_EXACT_OK)
        {
            return EXACT_BOUNDS_WIDE;
        }
        made.upper = made.lower;
        *bounds = made;
        return EXACT_BOUNDS_MADE;
    }
    // Each square doubles the error of the rest, and thus the rest starts with 32 bits more than the digits. No square
    // of a fraction is 2, and more bits settle each digit. The width ends the loop, since the work doubles
    ExactBoundsOrder order = EXACT_BOUNDS_UNSETTLED;
    for (unsigned int work = bits + 32u; order == EXACT_BOUNDS_UNSETTLED; work *= 2u)
    {
        orior_exact_from_i64(power, &made.lower);
        const ExactBoundsAnswer answer = bounds_log2_digits(&top, &bottom, bits, work, &made.lower, &order);
        if (answer != EXACT_BOUNDS_MADE)
        {
            return answer;
        }
    }
    if (!bounds_next(&made.lower, &made.upper))
    {
        return EXACT_BOUNDS_WIDE;
    }
    *bounds = made;
    return EXACT_BOUNDS_MADE;
}

ExactBoundsAnswer exact_bounds_order(const ExactBounds *left, const ExactBounds *right, ExactBoundsOrder *order)
{
    ExactBounds one;
    ExactBounds other;
    if (!bounds_one_scale(left, right, &one, &other))
    {
        return EXACT_BOUNDS_WIDE;
    }
    const int exact = orior_exact_equal(&one.lower, &one.upper) && orior_exact_equal(&other.lower, &other.upper);
    if (orior_exact_compare(&one.upper, &other.lower) < 0)
    {
        *order = EXACT_BOUNDS_BELOW;
    }
    else if (orior_exact_compare(&one.lower, &other.upper) > 0)
    {
        *order = EXACT_BOUNDS_ABOVE;
    }
    else
    {
        // two exact values that are not apart are one value
        *order = exact ? EXACT_BOUNDS_EQUAL : EXACT_BOUNDS_UNSETTLED;
    }
    return EXACT_BOUNDS_MADE;
}
