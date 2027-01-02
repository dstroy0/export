// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_exact_bounds.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/base/exact_types/bounds/exact_bounds.c
//
// A root has no value to compare with, and its cases compare squares. The square of the lower bound is at or below the
// floor of the fraction times 4^bits. The square of the lower bound plus 1 is above it.
#include "base/exact_types/bounds/exact_bounds.h"
#include "unity.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static OriorExactInteger bounds_of(long long value)
{
    OriorExactInteger made;
    orior_exact_from_i64((embed_i64)value, &made);
    return made;
}

static ExactBounds bounds_root_of(long long part, long long whole, unsigned int bits)
{
    const OriorExactInteger top = bounds_of(part);
    const OriorExactInteger bottom = bounds_of(whole);
    ExactBounds made;
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_root(&top, &bottom, bits, &made));
    return made;
}

static ExactBounds bounds_fraction_of(long long part, long long whole, unsigned int bits)
{
    const OriorExactInteger top = bounds_of(part);
    const OriorExactInteger bottom = bounds_of(whole);
    ExactBounds made;
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_fraction(&top, &bottom, bits, &made));
    return made;
}

static void bounds_expect(const ExactBounds *made, long long lower, long long upper)
{
    const OriorExactInteger low = bounds_of(lower);
    const OriorExactInteger high = bounds_of(upper);
    TEST_ASSERT_EQUAL_INT(1, orior_exact_equal(&made->lower, &low));
    TEST_ASSERT_EQUAL_INT(1, orior_exact_equal(&made->upper, &high));
}

static ExactBoundsOrder bounds_order_of(const ExactBounds *left, const ExactBounds *right)
{
    ExactBoundsOrder order = EXACT_BOUNDS_UNSETTLED;
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_order(left, right, &order));
    return order;
}

void test_exact_bounds_fraction_holds_a_fraction_between_two_integers(void)
{
    // 1/3 at 4 bits is 5.33 of 16
    ExactBounds made = bounds_fraction_of(1, 3, 4u);
    bounds_expect(&made, 5, 6);
    // 3/4 at 4 bits is 12 of 16
    made = bounds_fraction_of(3, 4, 4u);
    bounds_expect(&made, 12, 12);
    made = bounds_fraction_of(0, 7, 4u);
    bounds_expect(&made, 0, 0);
}

void test_exact_bounds_fraction_takes_the_floor_below_zero(void)
{
    ExactBounds made = bounds_fraction_of(-1, 3, 4u);
    bounds_expect(&made, -6, -5);
    made = bounds_fraction_of(1, -3, 4u);
    bounds_expect(&made, -6, -5);
    made = bounds_fraction_of(-1, -3, 4u);
    bounds_expect(&made, 5, 6);
    // -1/32 at 4 bits is between -1 and 0
    made = bounds_fraction_of(-1, 32, 4u);
    bounds_expect(&made, -1, 0);
}

void test_exact_bounds_root_of_a_square_is_exact(void)
{
    ExactBounds made = bounds_root_of(9, 16, 2u);
    bounds_expect(&made, 3, 3);
    made = bounds_root_of(144, 1, 0u);
    bounds_expect(&made, 12, 12);
    made = bounds_root_of(0, 5, 8u);
    bounds_expect(&made, 0, 0);
    // both parts below 0 make a fraction above 0
    made = bounds_root_of(-9, -16, 2u);
    bounds_expect(&made, 3, 3);
}

void test_exact_bounds_root_of_a_square_with_no_place_at_its_bits_is_not_exact(void)
{
    // 3/4 is not an integer at 1 bit: 1.5 of 2
    const ExactBounds made = bounds_root_of(9, 16, 1u);
    bounds_expect(&made, 1, 2);
}

// the square below and the square above, for each fraction of small parts and at bits that pass one limb and ten
void test_exact_bounds_root_lies_between_two_squares(void)
{
    static const unsigned int BITS[4] = {0u, 7u, 33u, 320u};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        for (long long part = 0; part < 40; part += 1)
        {
            for (long long whole = 1; whole < 12; whole += 1)
            {
                const ExactBounds made = bounds_root_of(part, whole, BITS[at]);
                const ExactBounds floor = bounds_fraction_of(part, whole, 2u * BITS[at]);
                const OriorExactInteger one = bounds_of(1);
                OriorExactInteger next;
                OriorExactInteger square;
                TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_multiply(&made.lower, &made.lower, &square));
                TEST_ASSERT_TRUE(orior_exact_compare(&square, &floor.lower) <= 0);
                TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_add(&made.lower, &one, &next));
                TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_multiply(&next, &next, &square));
                TEST_ASSERT_TRUE(orior_exact_compare(&square, &floor.lower) > 0);
                const int exact = orior_exact_equal(&made.lower, &made.upper);
                TEST_ASSERT_TRUE(exact || orior_exact_equal(&next, &made.upper));
            }
        }
    }
}

void test_exact_bounds_refuse_what_has_no_value_and_leave_the_result(void)
{
    const OriorExactInteger zero = bounds_of(0);
    const OriorExactInteger two = bounds_of(2);
    const OriorExactInteger below = bounds_of(-2);
    ExactBounds made = bounds_fraction_of(7, 1, 0u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_OUTSIDE, exact_bounds_fraction(&two, &zero, 4u, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_OUTSIDE, exact_bounds_root(&two, &zero, 4u, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_OUTSIDE, exact_bounds_root(&below, &two, 4u, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_OUTSIDE, exact_bounds_root(&two, &below, 4u, &made));
    bounds_expect(&made, 7, 7);
}

void test_exact_bounds_past_the_width_are_wide_and_leave_the_result(void)
{
    const OriorExactInteger one = bounds_of(1);
    const OriorExactInteger two = bounds_of(2);
    ExactBounds made = bounds_fraction_of(7, 1, 0u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_fraction(&two, &one, ORIOR_EXACT_BITS, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_root(&two, &one, ORIOR_EXACT_BITS / 2u, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_root(&two, &one, 0xFFFFFFFFu, &made));
    bounds_expect(&made, 7, 7);
    // the most bits that the root of 2 has room for
    const ExactBounds widest = bounds_root_of(2, 1, (ORIOR_EXACT_BITS / 2u) - 1u);
    TEST_ASSERT_TRUE(orior_exact_compare(&widest.lower, &widest.upper) < 0);
}

void test_exact_bounds_order_settles_values_that_are_apart(void)
{
    const ExactBounds root = bounds_root_of(2, 1, 20u);
    const ExactBounds low = bounds_fraction_of(7, 5, 6u);
    const ExactBounds high = bounds_fraction_of(3, 2, 40u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_ABOVE, bounds_order_of(&root, &low));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_BELOW, bounds_order_of(&low, &root));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_BELOW, bounds_order_of(&root, &high));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_ABOVE, bounds_order_of(&high, &root));
}

void test_exact_bounds_order_is_equal_for_one_exact_value_at_two_scales(void)
{
    const ExactBounds root = bounds_root_of(9, 16, 2u);
    const ExactBounds fraction = bounds_fraction_of(3, 4, 30u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_EQUAL, bounds_order_of(&root, &fraction));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_EQUAL, bounds_order_of(&fraction, &root));
}

void test_exact_bounds_order_is_unsettled_until_the_bits_suffice(void)
{
    // 1.4142 is below the root of 2 by 1.4e-5. At 8 bits the two meet, and at 24 bits they are apart
    const ExactBounds coarse = bounds_root_of(2, 1, 8u);
    const ExactBounds coarse_near = bounds_fraction_of(14142, 10000, 8u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_UNSETTLED, bounds_order_of(&coarse_near, &coarse));
    const ExactBounds fine = bounds_root_of(2, 1, 24u);
    const ExactBounds fine_near = bounds_fraction_of(14142, 10000, 24u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_BELOW, bounds_order_of(&fine_near, &fine));
    // one root against itself has no last digit, and it never settles
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_UNSETTLED, bounds_order_of(&fine, &fine));
}

// a third has no last digit in base 2, and so the root of 1/9 is exact at no count of bits
void test_exact_bounds_root_is_exact_only_for_an_integer_square(void)
{
    for (unsigned int bits = 0u; bits < 64u; bits += 1u)
    {
        const ExactBounds ninth = bounds_root_of(1, 9, bits);
        const ExactBounds two = bounds_root_of(2, 1, bits);
        TEST_ASSERT_TRUE(orior_exact_compare(&ninth.lower, &ninth.upper) < 0);
        TEST_ASSERT_TRUE(orior_exact_compare(&two.lower, &two.upper) < 0);
    }
    // 1/3 at 4 bits is 5.33 of 16
    ExactBounds made = bounds_root_of(1, 9, 4u);
    bounds_expect(&made, 5, 6);
    made = bounds_root_of(1, 4, 4u);
    bounds_expect(&made, 8, 8);
}

// bounds that touch at one integer: equal where both are exact, and unsettled where one of them is not
void test_exact_bounds_order_of_bounds_that_touch(void)
{
    // the root of 2 at 4 bits is from 22 to 23 of 16
    const ExactBounds root = bounds_root_of(2, 1, 4u);
    bounds_expect(&root, 22, 23);
    const ExactBounds at_upper = bounds_fraction_of(23, 16, 4u);
    const ExactBounds at_lower = bounds_fraction_of(22, 16, 4u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_UNSETTLED, bounds_order_of(&root, &at_upper));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_UNSETTLED, bounds_order_of(&at_upper, &root));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_UNSETTLED, bounds_order_of(&root, &at_lower));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_EQUAL, bounds_order_of(&at_upper, &at_upper));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_BELOW, bounds_order_of(&at_lower, &at_upper));
}

void test_exact_bounds_order_past_the_width_is_wide_and_leaves_the_order(void)
{
    const ExactBounds one = bounds_fraction_of(3, 1, 0u);
    ExactBounds other = bounds_fraction_of(0, 1, 0u);
    other.bits = ORIOR_EXACT_BITS;
    ExactBoundsOrder order = EXACT_BOUNDS_EQUAL;
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_order(&one, &other, &order));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_order(&other, &one, &order));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_EQUAL, order);
}

// bounds at more bits keep their integers exact, and bounds at fewer bits go outward
void test_exact_bounds_at_more_and_at_fewer_bits(void)
{
    // 1/3 at 4 bits is from 5 to 6 of 16
    ExactBounds made = bounds_fraction_of(1, 3, 4u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_at(&made, 6u, &made));
    bounds_expect(&made, 20, 24);
    TEST_ASSERT_EQUAL_UINT(6u, made.bits);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_at(&made, 2u, &made));
    bounds_expect(&made, 1, 2);
    TEST_ASSERT_EQUAL_UINT(2u, made.bits);
    made = bounds_fraction_of(-1, 3, 4u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_at(&made, 2u, &made));
    bounds_expect(&made, -2, -1);
    // 3/4 has its last digit at 2 bits, and at 1 bit it lies between 1 and 2 of 2
    made = bounds_fraction_of(3, 4, 40u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_at(&made, 2u, &made));
    bounds_expect(&made, 3, 3);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_at(&made, 1u, &made));
    bounds_expect(&made, 1, 2);
}

void test_exact_bounds_sum_and_difference_take_the_bits_of_the_side_with_more(void)
{
    const ExactBounds third = bounds_fraction_of(1, 3, 4u);
    const ExactBounds half = bounds_fraction_of(1, 2, 2u);
    ExactBounds made;
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_sum(&half, &third, &made));
    bounds_expect(&made, 13, 14);
    TEST_ASSERT_EQUAL_UINT(4u, made.bits);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_difference(&half, &third, &made));
    bounds_expect(&made, 2, 3);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_difference(&third, &half, &made));
    bounds_expect(&made, -3, -2);
    // the call does not know that its two sides are one value
    made = third;
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_difference(&made, &made, &made));
    bounds_expect(&made, -1, 1);
}

// each product of two integers between the bounds lies between the bounds of the product, and both ends are such
// products
void test_exact_bounds_product_holds_each_product_of_its_sides(void)
{
    for (long long at = 0; at < 7 * 7 * 7 * 7; at += 1)
    {
        const long long low = (at % 7) - 3;
        const long long high = low + ((at / 7) % 7);
        const long long other_low = ((at / 49) % 7) - 3;
        const long long other_high = other_low + (at / 343);
        const ExactBounds left = {.lower = bounds_of(low), .upper = bounds_of(high), .bits = 3u};
        const ExactBounds right = {.lower = bounds_of(other_low), .upper = bounds_of(other_high), .bits = 5u};
        long long least = low * other_low;
        long long most = least;
        for (long long one = low; one <= high; one += 1)
        {
            for (long long other = other_low; other <= other_high; other += 1)
            {
                least = ((one * other) < least) ? (one * other) : least;
                most = ((one * other) > most) ? (one * other) : most;
            }
        }
        ExactBounds made;
        TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_product(&left, &right, &made));
        bounds_expect(&made, least, most);
        TEST_ASSERT_EQUAL_UINT(8u, made.bits);
    }
}

// the root of 2 times itself has 2 between its bounds at each count of bits, and at fewer bits too
void test_exact_bounds_product_of_a_root_holds_its_square(void)
{
    const ExactBounds two = bounds_fraction_of(2, 1, 0u);
    for (unsigned int bits = 0u; bits < 200u; bits += 13u)
    {
        const ExactBounds root = bounds_root_of(2, 1, bits);
        ExactBounds made;
        TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_product(&root, &root, &made));
        TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_UNSETTLED, bounds_order_of(&made, &two));
        TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_at(&made, bits, &made));
        TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_UNSETTLED, bounds_order_of(&made, &two));
    }
}

void test_exact_bounds_sums_and_products_past_the_width_are_wide_and_leave_the_result(void)
{
    ExactBounds made = bounds_fraction_of(7, 1, 0u);
    const ExactBounds one = bounds_fraction_of(1, 1, 0u);
    // the top bit of the width, and so its double and its square pass it
    ExactBounds high = one;
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_at(&one, ORIOR_EXACT_BITS - 1u, &high));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_at(&one, ORIOR_EXACT_BITS, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_sum(&high, &high, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_product(&high, &high, &made));
    ExactBounds below = high;
    below.lower.sign = -1;
    below.upper.sign = -1;
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_difference(&high, &below, &made));
    // two counts of bits whose sum wraps
    ExactBounds most = one;
    most.bits = 0xFFFFFFFFu;
    ExactBounds next = one;
    next.bits = 1u;
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_product(&most, &next, &made));
    bounds_expect(&made, 7, 7);
    TEST_ASSERT_EQUAL_UINT(0u, made.bits);
}

// `base` to the power `exponent`, an exact integer
static OriorExactInteger bounds_power_of(long long base, unsigned int exponent)
{
    const OriorExactInteger factor = bounds_of(base);
    OriorExactInteger made = bounds_of(1);
    for (unsigned int at = 0u; at < exponent; at += 1u)
    {
        OriorExactInteger next;
        TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_multiply(&made, &factor, &next));
        made = next;
    }
    return made;
}

static ExactBounds bounds_log2_of(long long part, long long whole, unsigned int bits)
{
    const OriorExactInteger top = bounds_of(part);
    const OriorExactInteger bottom = bounds_of(whole);
    ExactBounds made;
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_log2(&top, &bottom, bits, &made));
    return made;
}

void test_exact_bounds_log2_of_a_power_of_two_is_exact(void)
{
    ExactBounds made = bounds_log2_of(8, 1, 5u);
    bounds_expect(&made, 96, 96);
    made = bounds_log2_of(3, 12, 5u);
    bounds_expect(&made, -64, -64);
    made = bounds_log2_of(-7, -7, 60u);
    bounds_expect(&made, 0, 0);
    made = bounds_log2_of(6, 3, 0u);
    bounds_expect(&made, 1, 1);
}

// The fraction to the power 2^bits lies between two powers of two, and the bounds are their exponents. All numbers here
// are exact integers, and thus the check asks no other logarithm. Each logarithm here is above -6, and a power of two
// takes each exponent above 0
void test_exact_bounds_log2_lies_between_two_powers_of_two(void)
{
    static const unsigned int POWERS[5] = {1u, 2u, 4u, 8u, 16u};
    const OriorExactInteger one = bounds_of(1);
    for (unsigned int bits = 0u; bits < 5u; bits += 1u)
    {
        const unsigned int power = POWERS[bits];
        for (long long part = 1; part < 25; part += 1)
        {
            for (long long whole = 1; whole < 25; whole += 1)
            {
                const ExactBounds made = bounds_log2_of(part, whole, bits);
                OriorExactInteger top = bounds_power_of(part, power);
                OriorExactInteger low = bounds_power_of(whole, power);
                OriorExactInteger count = bounds_of(-6 * (long long)power);
                TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_shift_left(&top, 6u * power));
                while (orior_exact_compare(&count, &made.lower) < 0)
                {
                    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_add(&count, &one, &count));
                    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_shift_left(&low, 1u));
                }
                TEST_ASSERT_EQUAL_INT(1, orior_exact_equal(&count, &made.lower));
                TEST_ASSERT_TRUE(orior_exact_compare(&low, &top) <= 0);
                const int exact = orior_exact_equal(&low, &top);
                TEST_ASSERT_EQUAL_INT(exact, orior_exact_equal(&made.lower, &made.upper));
                TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_shift_left(&low, 1u));
                TEST_ASSERT_TRUE(orior_exact_compare(&low, &top) > 0);
                TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_add(&count, &one, &count));
                TEST_ASSERT_TRUE(exact || orior_exact_equal(&count, &made.upper));
            }
        }
    }
}

// the logarithm of a product is the sum of two, and the bounds of both sides meet at each count of bits
void test_exact_bounds_log2_of_a_product_meets_the_sum(void)
{
    static const unsigned int BITS[3] = {1u, 90u, 500u};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const ExactBounds three = bounds_log2_of(3, 1, BITS[at]);
        const ExactBounds fifth = bounds_log2_of(1, 5, BITS[at]);
        const ExactBounds both = bounds_log2_of(3, 5, BITS[at]);
        ExactBounds sum;
        TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_MADE, exact_bounds_sum(&three, &fifth, &sum));
        TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_UNSETTLED, bounds_order_of(&sum, &both));
    }
}

// 2^19 is below 3^12, and 2^27 is above 3^17. Thus the logarithm of 3 is between 19/12 and 27/17
void test_exact_bounds_log2_has_an_order_to_fractions(void)
{
    const ExactBounds three = bounds_log2_of(3, 1, 40u);
    const ExactBounds low = bounds_fraction_of(19, 12, 40u);
    const ExactBounds high = bounds_fraction_of(27, 17, 40u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_BELOW, bounds_order_of(&low, &three));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_ABOVE, bounds_order_of(&high, &three));
}

void test_exact_bounds_log2_refuses_and_leaves_the_result(void)
{
    const OriorExactInteger zero = bounds_of(0);
    const OriorExactInteger one = bounds_of(1);
    const OriorExactInteger three = bounds_of(3);
    const OriorExactInteger below = bounds_of(-3);
    ExactBounds made = bounds_fraction_of(7, 1, 0u);
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_OUTSIDE, exact_bounds_log2(&zero, &three, 4u, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_OUTSIDE, exact_bounds_log2(&three, &zero, 4u, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_OUTSIDE, exact_bounds_log2(&below, &three, 4u, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_log2(&three, &one, ORIOR_EXACT_BITS / 2u, &made));
    TEST_ASSERT_EQUAL_INT(EXACT_BOUNDS_WIDE, exact_bounds_log2(&three, &one, 0xFFFFFFFFu, &made));
    bounds_expect(&made, 7, 7);
}
