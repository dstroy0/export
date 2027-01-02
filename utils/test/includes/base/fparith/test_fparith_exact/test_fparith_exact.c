// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_fparith_exact.c: the cases of the exact products, the roots and the ways (includes/base/fparith/fparith_exact.c).
// Each case has numbers whose result is plain. theory/fparith proves the rule for all of them
#include "base/fparith/fparith_exact.h"
#include "utils/test/support/suite.h"

#define GREATEST_64 9223372036854775807LL
#define LEAST_64 (-9223372036854775807LL - 1LL)
#define ONE_16 65536LL
#define ONE_30 (1LL << 30u)
#define SIDE_MOST (1LL << 62u)

void setUp(void)
{
}

void tearDown(void)
{
}

void test_each_round_takes_a_half_its_own_way(void)
{
    // the halves of a whole number on both sides of 0: nearest, down, toward 0, up, and a half up
    static const unsigned int s_styles[] = {FPARITH_NEAREST, FPARITH_DOWN, FPARITH_TOWARD_ZERO, FPARITH_UP,
                                            FPARITH_HALF_UP};
    static const embed_i64 s_rows[][6] = {{1, 0, 0, 0, 1, 1},      {3, 2, 1, 1, 2, 2},    {5, 2, 2, 2, 3, 3},
                                          {-1, 0, -1, 0, 0, 0},    {-3, -2, -2, -1, -1, -1}, {-5, -2, -3, -2, -2, -2},
                                          {4, 2, 2, 2, 2, 2},      {-4, -2, -2, -2, -2, -2}};
    for (unsigned int row = 0u; row < (sizeof(s_rows) / sizeof(s_rows[0])); row += 1u)
    {
        for (unsigned int at = 0u; at < (sizeof(s_styles) / sizeof(s_styles[0])); at += 1u)
        {
            const embed_i64 wanted = s_rows[row][at + 1u];
            TEST_ASSERT_EQUAL_INT64(wanted, fparith_scaled(s_rows[row][0], 1, 1u, s_styles[at]));
            TEST_ASSERT_EQUAL_INT64(wanted, fparith_ratio(s_rows[row][0], 1, 2, s_styles[at]));
            TEST_ASSERT_EQUAL_INT64(wanted, fparith_ratio(-s_rows[row][0], 1, -2, s_styles[at]));
            TEST_ASSERT_EQUAL_INT64(wanted,
                                    fparith_resized((Fparith){s_rows[row][0], {31u, 1u}}, (FparithForm){32u, 0u},
                                                    s_styles[at]));
        }
    }
}

void test_a_product_past_64_bits_keeps_each_bit(void)
{
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_ratio(GREATEST_64, GREATEST_64, GREATEST_64, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(LEAST_64, fparith_ratio(LEAST_64, LEAST_64, LEAST_64, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_scaled(LEAST_64, LEAST_64, 63u, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_scaled(LEAST_64, LEAST_64, 62u, FPARITH_TOWARD_ZERO));
    TEST_ASSERT_EQUAL_INT64(LEAST_64, fparith_scaled(GREATEST_64, LEAST_64, 3u, FPARITH_TOWARD_ZERO));
    TEST_ASSERT_EQUAL_INT64(0, fparith_scaled(LEAST_64, LEAST_64, 0u, FPARITH_WRAPS));
    // 10 to the power 18 by itself over 10 to the power 18 and 1
    TEST_ASSERT_EQUAL_INT64(999999999999999999LL,
                            fparith_ratio(1000000000000000000LL, 1000000000000000000LL, 1000000000000000001LL, FPARITH_DOWN));
    TEST_ASSERT_EQUAL_INT64(1000000000000000000LL,
                            fparith_ratio(1000000000000000000LL, 1000000000000000000LL, 1000000000000000001LL, FPARITH_UP));
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_ratio(-5, 7, 0, FPARITH_NEAREST));
}

void test_two_products_have_one_round(void)
{
    // each product alone rounds to 0, and their sum is 1
    TEST_ASSERT_EQUAL_INT64(1, fparith_dot(1, 1, 1, 1, 1u, FPARITH_DOWN));
    TEST_ASSERT_EQUAL_INT64(0, fparith_cross(1, 1, 1, 1, 1u, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(-2, fparith_cross(1, 2, 3, 4, 0u, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(11, fparith_dot(1, 2, 3, 4, 0u, FPARITH_NEAREST));
    // two products past 126 bits that take each other away
    TEST_ASSERT_EQUAL_INT64(0, fparith_cross(LEAST_64, LEAST_64, LEAST_64, LEAST_64, 0u, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_dot(LEAST_64, LEAST_64, LEAST_64, LEAST_64, 63u, FPARITH_NEAREST));
    // the two equations 3 x + 5 y = 21 and 2 x - y = 1, whose determinant is -13
    TEST_ASSERT_EQUAL_INT64(2, fparith_cross_over(21, 1, 5, -1, -13, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(3, fparith_cross_over(3, 2, 21, 1, -13, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(4, fparith_dot_over(3, 4, 4, 2, 5, FPARITH_NEAREST));
    const embed_i64 one[3] = {1, 2, 3};
    const embed_i64 other[3] = {4, 5, 6};
    TEST_ASSERT_EQUAL_INT64(32, fparith_dot_three(one, other, 0u, FPARITH_NEAREST));
}

void test_an_inverse_has_its_form(void)
{
    // the inverse of 3 in 16.16 as 8.24, and that of the least mass
    TEST_ASSERT_EQUAL_INT64(5592405, fparith_inverse(3 * ONE_16, 40u, FPARITH_DOWN));
    TEST_ASSERT_EQUAL_INT64(-5592405, fparith_inverse(-3 * ONE_16, 40u, FPARITH_TOWARD_ZERO));
    TEST_ASSERT_EQUAL_INT64(SIDE_MOST, fparith_inverse(SIDE_MOST, 124u, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_inverse(1, 126u, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_inverse(0, 40u, FPARITH_NEAREST));
}

void test_an_order_is_that_of_the_exact_products(void)
{
    TEST_ASSERT_EQUAL_INT(0, fparith_products_order(LEAST_64, 1, 1, LEAST_64));
    TEST_ASSERT_EQUAL_INT(1, fparith_products_order(GREATEST_64, GREATEST_64, GREATEST_64, GREATEST_64 - 1));
    TEST_ASSERT_EQUAL_INT(-1, fparith_products_order(GREATEST_64, LEAST_64, GREATEST_64, -GREATEST_64));
    TEST_ASSERT_EQUAL_INT(-1, fparith_products_order(-1, 1, 0, 5));
}

void test_a_way_lies_inside_a_clockwise_turn(void)
{
    // y goes down on the screen: from the right to the bottom is a quarter turn
    TEST_ASSERT_EQUAL_INT(1, fparith_between(1, 0, 0, 1, 1, 1));
    TEST_ASSERT_EQUAL_INT(0, fparith_between(1, 0, 0, 1, 1, -1));
    TEST_ASSERT_EQUAL_INT(0, fparith_between(1, 0, 0, 1, 1, 0));
    TEST_ASSERT_EQUAL_INT(1, fparith_between(0, 1, 1, 0, 1, -1));
    TEST_ASSERT_EQUAL_INT(0, fparith_between(0, 1, 1, 0, 1, 1));
    // a half turn, and a whole one
    TEST_ASSERT_EQUAL_INT(1, fparith_between(1, 0, -1, 0, 0, 1));
    TEST_ASSERT_EQUAL_INT(0, fparith_between(1, 0, -1, 0, 0, -1));
    TEST_ASSERT_EQUAL_INT(1, fparith_between(1, 0, 2, 0, -1, 0));
    TEST_ASSERT_EQUAL_INT(1, fparith_between(1, 0, 2, 0, 0, -1));
    TEST_ASSERT_EQUAL_INT(0, fparith_between(1, 0, 2, 0, 3, 0));
}

void test_a_root_is_exact_and_rounds_one_time(void)
{
    // the root of 2 in 16.16, 2.30 and 1.63, and roots that are whole
    TEST_ASSERT_EQUAL_INT64(92682, fparith_root((Fparith){2 * ONE_16, FPARITH_16_16}, FPARITH_16_16, FPARITH_NEAREST).number);
    TEST_ASSERT_EQUAL_INT64(92681, fparith_root((Fparith){2 * ONE_16, FPARITH_16_16}, FPARITH_16_16, FPARITH_DOWN).number);
    TEST_ASSERT_EQUAL_INT64(1518500250, fparith_root((Fparith){2 * ONE_16, FPARITH_16_16}, FPARITH_2_30, FPARITH_NEAREST).number);
    TEST_ASSERT_EQUAL_INT64(3 * ONE_16, fparith_root((Fparith){9 * ONE_16, FPARITH_16_16}, FPARITH_16_16, FPARITH_UP).number);
    TEST_ASSERT_EQUAL_INT64(3037000500LL, fparith_root((Fparith){GREATEST_64, {64u, 0u}}, (FparithForm){64u, 0u}, FPARITH_NEAREST).number);
    TEST_ASSERT_EQUAL_INT64(3037000499LL, fparith_root((Fparith){GREATEST_64, {64u, 0u}}, (FparithForm){64u, 0u}, FPARITH_DOWN).number);
    TEST_ASSERT_EQUAL_INT64(0, fparith_root((Fparith){1, {1u, 63u}}, (FparithForm){33u, 31u}, FPARITH_DOWN).number);
    TEST_ASSERT_EQUAL_INT64(1, fparith_root((Fparith){1, {1u, 63u}}, (FparithForm){33u, 31u}, FPARITH_NEAREST).number);
    // the root of -4 is 2 with a quarter turn, and that of 4 is 2 with none
    const FparithRoot turned = fparith_root((Fparith){-4 * ONE_16, FPARITH_16_16}, FPARITH_16_16, FPARITH_NEAREST);
    TEST_ASSERT_EQUAL_INT64(2 * ONE_16, turned.number);
    TEST_ASSERT_EQUAL_UINT(1u, turned.quarters);
    const FparithRoot plain = fparith_root((Fparith){4 * ONE_16, FPARITH_16_16}, FPARITH_16_16, FPARITH_NEAREST);
    TEST_ASSERT_EQUAL_INT64(2 * ONE_16, plain.number);
    TEST_ASSERT_EQUAL_UINT(0u, plain.quarters);
    TEST_ASSERT_EQUAL_INT64(3037000500LL,
                            fparith_root((Fparith){LEAST_64, {64u, 0u}}, (FparithForm){64u, 0u}, FPARITH_NEAREST).number);
    TEST_ASSERT_EQUAL_INT64(0, fparith_root((Fparith){0, FPARITH_16_16}, FPARITH_16_16, FPARITH_NEAREST).number);
}

void test_a_length_is_the_whole_root(void)
{
    TEST_ASSERT_EQUAL_INT64(5, fparith_length(3, -4));
    TEST_ASSERT_EQUAL_INT64(7, fparith_length(5, 5));
    TEST_ASSERT_EQUAL_INT64(0, fparith_length(0, 0));
    TEST_ASSERT_EQUAL_INT64(5LL << 40u, fparith_length(3LL << 40u, 4LL << 40u));
    TEST_ASSERT_EQUAL_INT64((5LL << 40u) - 1, fparith_length((3LL << 40u) - 1, 4LL << 40u));
    TEST_ASSERT_EQUAL_INT64(6521908912666391106LL, fparith_length(SIDE_MOST, -SIDE_MOST));
    TEST_ASSERT_EQUAL_INT64(7, fparith_length_three(2, 3, 6));
    TEST_ASSERT_EQUAL_INT64(7LL << 50u, fparith_length_three(2LL << 50u, -(3LL << 50u), 6LL << 50u));
}

void test_a_unit_keeps_the_bits_of_a_short_way(void)
{
    embed_i64 unit[2] = {7, 7};
    TEST_ASSERT_EQUAL_INT64(5, fparith_unit(3, -4, unit, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(644245094, unit[0]);
    TEST_ASSERT_EQUAL_INT64(-858993459, unit[1]);
    TEST_ASSERT_EQUAL_INT64(5LL << 45u, fparith_unit(-(3LL << 45u), 4LL << 45u, unit, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(-644245094, unit[0]);
    TEST_ASSERT_EQUAL_INT64(858993459, unit[1]);
    TEST_ASSERT_EQUAL_INT64(1, fparith_unit(1, 0, unit, FPARITH_TOWARD_ZERO));
    TEST_ASSERT_EQUAL_INT64(ONE_30, unit[0]);
    TEST_ASSERT_EQUAL_INT64(0, unit[1]);
    TEST_ASSERT_EQUAL_INT64(0, fparith_unit(0, 0, unit, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(0, unit[0]);
    TEST_ASSERT_EQUAL_INT64(0, unit[1]);
}

void test_a_triangle_has_the_foot_and_the_height_of_its_corner(void)
{
    embed_i64 foot[2] = {7, 7};
    // the sides 13 and 15 over 14 have their corner 12 over the place 5
    fparith_triangle(13, 15, 14, foot, FPARITH_NEAREST);
    TEST_ASSERT_EQUAL_INT64(5, foot[0]);
    TEST_ASSERT_EQUAL_INT64(12, foot[1]);
    // an arm that is straight, one that does not reach, and one with no way to go
    fparith_triangle(2 * ONE_16, 3 * ONE_16, 5 * ONE_16, foot, FPARITH_NEAREST);
    TEST_ASSERT_EQUAL_INT64(2 * ONE_16, foot[0]);
    TEST_ASSERT_EQUAL_INT64(0, foot[1]);
    fparith_triangle(2 * ONE_16, 3 * ONE_16, 9 * ONE_16, foot, FPARITH_NEAREST);
    TEST_ASSERT_EQUAL_INT64(0, foot[1]);
    fparith_triangle(5, 5, 0, foot, FPARITH_NEAREST);
    TEST_ASSERT_EQUAL_INT64(0, foot[0]);
    TEST_ASSERT_EQUAL_INT64(5, foot[1]);
}

void test_a_turn_unwinds_to_the_nearest_round(void)
{
    const embed_i64 round = 360 * ONE_16;
    TEST_ASSERT_EQUAL_INT64(370 * ONE_16, fparith_unwound(10 * ONE_16, 350 * ONE_16, round));
    TEST_ASSERT_EQUAL_INT64(-10 * ONE_16, fparith_unwound(350 * ONE_16, 0, round));
    TEST_ASSERT_EQUAL_INT64(180 * ONE_16, fparith_unwound(-180 * ONE_16, 0, round));
    TEST_ASSERT_EQUAL_INT64(180 * ONE_16, fparith_unwound(180 * ONE_16, 0, round));
    TEST_ASSERT_EQUAL_INT64(-710 * ONE_16, fparith_unwound(10 * ONE_16, -720 * ONE_16, round));
}
