// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_fparith.c: the cases of signed fixed point (includes/base/fparith/fparith.c). Each case has numbers whose result
// by IEEE Std 1076 is plain. theory/fparith proves the rule for all of them
#include "base/fparith/fparith.h"
#include "base/fparith/fparith_types.h"
#include "utils/test/support/suite.h"

#define ONE_16 65536LL
#define ONE_30 (1LL << 30u)
#define GREATEST_32 2147483647LL
#define LEAST_32 (-2147483647LL - 1LL)
#define GREATEST_64 9223372036854775807LL
#define LEAST_64 (-9223372036854775807LL - 1LL)

static Fparith in_16_16(embed_i64 number)
{
    return (Fparith){number, FPARITH_16_16};
}

static Fparith in_2_30(embed_i64 number)
{
    return (Fparith){number, FPARITH_2_30};
}

void setUp(void)
{
}

void tearDown(void)
{
}

void test_a_form_has_a_sign_and_2_to_64_bits(void)
{
    static const struct
    {
        FparithForm form;
        int whole;
    } s_rows[] = {{{16u, 16u}, 1}, {{2u, 30u}, 1}, {{1u, 63u}, 1},  {{64u, 0u}, 1}, {{1u, 1u}, 1},
                  {{1u, 0u}, 0},   {{0u, 32u}, 0}, {{33u, 32u}, 0}, {{2u, 64u}, 0}, {{0xffffffffu, 2u}, 0}};
    for (unsigned int row = 0u; row < (sizeof(s_rows) / sizeof(s_rows[0])); row += 1u)
    {
        TEST_ASSERT_EQUAL_INT(s_rows[row].whole, fparith_form_whole(s_rows[row].form));
    }
}

void test_a_resize_goes_to_the_nearest_and_a_tie_to_the_even_one(void)
{
    // halves of a whole number on both sides of 0, each to a form with no bit below the point
    static const embed_i64 s_halves[][2] = {{1, 0},   {3, 2},   {5, 2},   {7, 4}, {-1, 0},
                                            {-3, -2}, {-5, -2}, {-7, -4}, {4, 2}};
    const FparithForm whole = {32u, 0u};
    for (unsigned int row = 0u; row < (sizeof(s_halves) / sizeof(s_halves[0])); row += 1u)
    {
        const Fparith half = {s_halves[row][0], {31u, 1u}};
        TEST_ASSERT_EQUAL_INT64(s_halves[row][1], fparith_resized(half, whole, FPARITH_IEEE));
    }
    // a bit past the tie decides
    TEST_ASSERT_EQUAL_INT64(1, fparith_resized(in_16_16(32769), whole, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(0, fparith_resized(in_16_16(32767), whole, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(-1, fparith_resized(in_16_16(-32769), whole, FPARITH_IEEE));
    // the cut rounds down on both sides of 0
    TEST_ASSERT_EQUAL_INT64(0, fparith_resized(in_16_16(65535), whole, FPARITH_TRUNCATES));
    TEST_ASSERT_EQUAL_INT64(-1, fparith_resized(in_16_16(-1), whole, FPARITH_TRUNCATES));
    // a finer form has each number whole
    TEST_ASSERT_EQUAL_INT64(ONE_30 / 2, fparith_resized(in_16_16(ONE_16 / 2), FPARITH_2_30, FPARITH_IEEE));
}

void test_a_result_past_its_form_saturates_or_wraps(void)
{
    TEST_ASSERT_EQUAL_INT64(GREATEST_32, fparith_resized(in_16_16(2 * ONE_16), FPARITH_2_30, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(LEAST_32, fparith_resized(in_16_16(-3 * ONE_16), FPARITH_2_30, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(LEAST_32, fparith_resized(in_16_16(-2 * ONE_16), FPARITH_2_30, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(LEAST_32, fparith_resized(in_16_16(2 * ONE_16), FPARITH_2_30, FPARITH_WRAPS));
    TEST_ASSERT_EQUAL_INT64(-ONE_30, fparith_resized(in_16_16(3 * ONE_16), FPARITH_2_30, FPARITH_WRAPS));
    // the round of the greatest number goes past the form
    const Fparith near = {GREATEST_64, {32u, 32u}};
    TEST_ASSERT_EQUAL_INT64(GREATEST_32, fparith_resized(near, (FparithForm){32u, 0u}, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(LEAST_32, fparith_resized(near, (FparithForm){32u, 0u}, FPARITH_WRAPS));
    const Fparith least = {LEAST_64, {64u, 0u}};
    TEST_ASSERT_EQUAL_INT64(LEAST_64, fparith_resized(least, least.form, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_product(least, least, least.form, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_difference(in_16_16(0), least, least.form, FPARITH_IEEE));
}

void test_a_sum_and_a_difference_take_two_forms(void)
{
    // 1.5 and 0.25, and each with the other sign
    TEST_ASSERT_EQUAL_INT64(114688, fparith_sum(in_16_16(98304), in_2_30(ONE_30 / 4), FPARITH_16_16, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(81920,
                            fparith_difference(in_16_16(98304), in_2_30(ONE_30 / 4), FPARITH_16_16, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(-81920, fparith_sum(in_16_16(-98304), in_2_30(ONE_30 / 4), FPARITH_16_16, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(-81920,
                            fparith_difference(in_2_30(ONE_30 / 4), in_16_16(98304), FPARITH_16_16, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(0, fparith_difference(in_16_16(98304), in_16_16(98304), FPARITH_2_30, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(GREATEST_32, fparith_sum(in_16_16(GREATEST_32), in_16_16(1), FPARITH_16_16, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(LEAST_32, fparith_sum(in_16_16(GREATEST_32), in_16_16(1), FPARITH_16_16, FPARITH_WRAPS));
}

void test_a_product_takes_a_place_by_a_share(void)
{
    // 100.5 by 0.75, and the same with a sign
    const embed_i64 place = 100 * ONE_16 + (ONE_16 / 2);
    const embed_i64 share = 3 * (ONE_30 / 4);
    TEST_ASSERT_EQUAL_INT64(4939776, fparith_product(in_16_16(place), in_2_30(share), FPARITH_16_16, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(-4939776, fparith_product(in_16_16(-place), in_2_30(share), FPARITH_16_16, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(4939776, fparith_product(in_16_16(-place), in_2_30(-share), FPARITH_16_16, FPARITH_IEEE));
    // the product of two least numbers of 1.63 is 1, which the form does not have
    const Fparith least = {LEAST_64, {1u, 63u}};
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_product(least, least, least.form, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(1LL << 62u, fparith_product(least, least, (FparithForm){2u, 62u}, FPARITH_IEEE));
}

void test_a_quotient_rounds_from_three_bits_below_its_form(void)
{
    TEST_ASSERT_EQUAL_INT64(21845,
                            fparith_quotient(in_16_16(ONE_16), in_16_16(3 * ONE_16), FPARITH_16_16, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(-21845,
                            fparith_quotient(in_16_16(-ONE_16), in_16_16(3 * ONE_16), FPARITH_16_16, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(
        -21846, fparith_quotient(in_16_16(-ONE_16), in_16_16(3 * ONE_16), FPARITH_16_16, FPARITH_TRUNCATES));
    // The quotient of 2 by 3 rounds to its own form, 31 bits below the point. It is then a tie of 2.30, and goes to the
    // even number. One round alone would give the next one
    TEST_ASSERT_EQUAL_INT64(715827882,
                            fparith_quotient(in_16_16(2 * ONE_16), in_16_16(3 * ONE_16), FPARITH_2_30, FPARITH_IEEE));
    // a quotient by 0 is the greatest number of its own form, and the resize holds it to the one that the call asks for
    TEST_ASSERT_EQUAL_INT64(GREATEST_32, fparith_quotient(in_16_16(-5), in_16_16(0), FPARITH_16_16, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(
        -1, fparith_quotient(in_16_16(5), in_16_16(0), FPARITH_16_16, FPARITH_WRAPS | FPARITH_TRUNCATES));
    // the least number of 64 bits by a number of each size
    const Fparith least = {LEAST_64, {64u, 0u}};
    TEST_ASSERT_EQUAL_INT64(LEAST_64, fparith_quotient(least, (Fparith){1, {64u, 0u}}, least.form, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(GREATEST_64, fparith_quotient(least, (Fparith){-1, {64u, 0u}}, least.form, FPARITH_IEEE));
    TEST_ASSERT_EQUAL_INT64(1, fparith_quotient(least, least, least.form, FPARITH_IEEE));
}

void test_the_narrow_product_is_the_product(void)
{
    embed_u64 state = 88172645463325252ULL;
    for (unsigned int round = 0u; round < 100000u; round += 1u)
    {
        state ^= state << 13u;
        state ^= state >> 7u;
        state ^= state << 17u;
        // the two halves of the word as numbers of 32 bits, and each of the two products that a raster takes
        const embed_i64 one = (embed_i64)(state >> 32u) - 2147483648LL;
        const embed_i64 other = (embed_i64)(state & 0xffffffffULL) - 2147483648LL;
        TEST_ASSERT_EQUAL_INT64(fparith_product(in_16_16(one), in_2_30(other), FPARITH_16_16, FPARITH_IEEE),
                                fparith_narrow_product(one, other, 30u, FPARITH_16_16));
        TEST_ASSERT_EQUAL_INT64(fparith_product(in_16_16(one), in_16_16(other), FPARITH_16_16, FPARITH_IEEE),
                                fparith_narrow_product(one, other, 16u, FPARITH_16_16));
        TEST_ASSERT_EQUAL_INT64(fparith_product(in_2_30(one), in_2_30(other), FPARITH_2_30, FPARITH_IEEE),
                                fparith_narrow_product(one, other, 30u, FPARITH_2_30));
    }
    TEST_ASSERT_EQUAL_INT64(ONE_30, fparith_narrow_product(LEAST_32, LEAST_32, 32u, (FparithForm){32u, 0u}));
}

// A row of the table of products: its function against fparith_product in the form of the row. The factors are the ends
// of their forms and numbers between them
#define PRODUCT_ROW(one_, other_, product_)                                                                            \
    for (unsigned int at = 0u; at < 64u; at += 1u)                                                                     \
    {                                                                                                                  \
        const unsigned int bits = (unsigned int)EMBED_SIZEOF(fparith_##one_) * 8u;                                     \
        const embed_i64 least = -(1LL << (bits - 1u));                                                                 \
        const embed_i64 spread = (1LL << bits) - 1LL;                                                                  \
        const embed_i64 one = least + ((spread * (embed_i64)(at % 8u)) / 7LL);                                         \
        const embed_i64 other = least + ((spread * (embed_i64)(at / 8u)) / 7LL);                                       \
        const embed_i64 product = fparith_##one_##_by_##other_((fparith_##one_)one, (fparith_##other_)other);          \
        TEST_ASSERT_EQUAL_INT64(one * other, product);                                                                 \
        TEST_ASSERT_EQUAL_INT64(fparith_product((Fparith){one, FPARITH_FORM(one_)},                                    \
                                                (Fparith){other, FPARITH_FORM(other_)}, FPARITH_FORM(product_),        \
                                                FPARITH_NEAREST),                                                      \
                                product);                                                                              \
    }

void test_each_product_of_the_table_has_each_bit(void){FPARITH_PRODUCTS(PRODUCT_ROW)}

#define FORM_ROW(name_, whole_, part_, bits_, usual_)                                                                  \
    TEST_ASSERT_EQUAL_INT(1, fparith_form_whole(FPARITH_FORM(name_)));                                                 \
    TEST_ASSERT_EQUAL_INT64(bits_, EMBED_SIZEOF(fparith_##name_) * 8u);

void test_each_form_of_the_table_fills_its_word(void)
{
    FPARITH_FORMS(FORM_ROW)
}

void test_a_product_comes_to_its_form_with_one_round(void)
{
    // 100.5 by 0.75 in 18.46, and the sum of two such products before the round
    const fparith_18_46 product = fparith_16_16_by_2_30((100 * 65536) + 32768, 3 << 28u);
    TEST_ASSERT_EQUAL_INT64(4939776, fparith_brought(product, FPARITH_PART_18_46, FPARITH_16_16, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(9879552,
                            fparith_brought(product + product, FPARITH_PART_18_46, FPARITH_16_16, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(75, fparith_brought(product, 46u, (FparithForm){32u, 0u}, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(76, fparith_brought(product, 46u, (FparithForm){32u, 0u}, FPARITH_UP));
    TEST_ASSERT_EQUAL_INT64(-76, fparith_brought(-product, 46u, (FparithForm){32u, 0u}, FPARITH_DOWN));
    TEST_ASSERT_EQUAL_INT64(-75, fparith_brought(-product, 46u, (FparithForm){32u, 0u}, FPARITH_TOWARD_ZERO));
    TEST_ASSERT_EQUAL_INT64(GREATEST_32, fparith_brought(product, 46u, FPARITH_2_30, FPARITH_NEAREST));
    TEST_ASSERT_EQUAL_INT64(3, fparith_brought(5, 1u, (FparithForm){32u, 0u}, FPARITH_HALF_UP));
    TEST_ASSERT_EQUAL_INT64(-2, fparith_brought(-5, 1u, (FparithForm){32u, 0u}, FPARITH_HALF_UP));
    TEST_ASSERT_EQUAL_INT64(-128, fparith_brought(128, 0u, (FparithForm){8u, 0u}, FPARITH_WRAPS));
}
