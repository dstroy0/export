// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_exact_record.c: the steps that exact_record.c writes. A lane on the host runs them (record_lane.h), and the
// same arithmetic in C gives the values that they must have.
//
// Each operation runs four times over a list of pairs. Its operands are fields of the lane, or constants that the
// program knows, or one of each. A program that knows both gives a constant in the place of the operation.
#include "../record_lane.h"
#include "platform/owners.h"
#include "platform/platform.h"
#include "utils/test/support/suite.h"

#define PAIR_VALUES 14u

static const long long s_values[PAIR_VALUES] = {0LL,        1LL,          -1LL,         2LL,          -7LL,
                                                9LL,        100LL,        -128LL,       0x7FFFFFFFLL, -0x80000000LL,
                                                1LL << 40u, -(1LL << 40), (1LL << 61u), -(1LL << 61u)};

static ExactRecordProgram s_program;

void setUp(void)
{
    cli_unity_begun();
    exact_record_open(&s_program);
}

void tearDown(void)
{
    exact_record_close(&s_program);
}

// the operand `value` of s_program: a constant where `known` is 1, else the field at `field`
static unsigned int operand(long long value, int known, unsigned int field)
{
    return known ? exact_record_signed(&s_program, value) : exact_record_read(&s_program, field, 0u);
}

typedef struct
{
    const char *name;
    unsigned int (*built)(unsigned int left, unsigned int right);
    LaneValue (*expected)(LaneValue left, LaneValue right);
    int divides;
} RecordCase;

static LaneValue toward_zero(LaneValue left, LaneValue right)
{
    LaneValue rest = 0;
    return lane_quotient(left, right, &rest);
}

static unsigned int sum_built(unsigned int left, unsigned int right)
{
    return exact_record_sum(&s_program, left, right);
}
static LaneValue sum_expected(LaneValue left, LaneValue right)
{
    return left + right;
}
static unsigned int difference_built(unsigned int left, unsigned int right)
{
    return exact_record_difference(&s_program, left, right);
}
static LaneValue difference_expected(LaneValue left, LaneValue right)
{
    return left - right;
}
static unsigned int product_built(unsigned int left, unsigned int right)
{
    return exact_record_product(&s_program, left, right);
}
static LaneValue product_expected(LaneValue left, LaneValue right)
{
    return left * right;
}
static unsigned int quotient_built(unsigned int left, unsigned int right)
{
    return exact_record_quotient(&s_program, left, right);
}
static unsigned int remainder_built(unsigned int left, unsigned int right)
{
    return exact_record_remainder(&s_program, left, right);
}
static LaneValue remainder_expected(LaneValue left, LaneValue right)
{
    return left - (toward_zero(left, right) * right);
}
static unsigned int down_built(unsigned int left, unsigned int right)
{
    return exact_record_down(&s_program, left, right);
}
static LaneValue down_expected(LaneValue left, LaneValue right)
{
    return toward_zero(left, right) - 1;
}
static unsigned int up_built(unsigned int left, unsigned int right)
{
    return exact_record_up(&s_program, left, right);
}
static LaneValue up_expected(LaneValue left, LaneValue right)
{
    return toward_zero(left, right) + 1;
}
static unsigned int negate_built(unsigned int left, unsigned int right)
{
    (void)right;
    return exact_record_negate(&s_program, left);
}
static LaneValue negate_expected(LaneValue left, LaneValue right)
{
    (void)right;
    return -left;
}
static unsigned int absolute_built(unsigned int left, unsigned int right)
{
    (void)right;
    return exact_record_absolute(&s_program, left);
}
static LaneValue absolute_expected(LaneValue left, LaneValue right)
{
    (void)right;
    return (left < 0) ? -left : left;
}
static unsigned int xor_built(unsigned int left, unsigned int right)
{
    return exact_record_step(&s_program, ENGINE_RECORD_XOR, left, right, 0u);
}
static LaneValue xor_expected(LaneValue left, LaneValue right)
{
    return left ^ right;
}
static unsigned int above_built(unsigned int left, unsigned int right)
{
    return exact_record_above(&s_program, left, right);
}
static LaneValue above_expected(LaneValue left, LaneValue right)
{
    return (left > right) ? 1 : 0;
}
static unsigned int equal_built(unsigned int left, unsigned int right)
{
    return exact_record_equal(&s_program, left, right);
}
static LaneValue equal_expected(LaneValue left, LaneValue right)
{
    return (left == right) ? 1 : 0;
}
static unsigned int min_built(unsigned int left, unsigned int right)
{
    return exact_record_min(&s_program, left, right);
}
static LaneValue min_expected(LaneValue left, LaneValue right)
{
    return (left < right) ? left : right;
}
static unsigned int max_built(unsigned int left, unsigned int right)
{
    return exact_record_max(&s_program, left, right);
}
static LaneValue max_expected(LaneValue left, LaneValue right)
{
    return (left > right) ? left : right;
}
static unsigned int wrap_built(unsigned int left, unsigned int right)
{
    (void)right;
    return exact_record_wrap(&s_program, left, 8u);
}
static LaneValue wrap_expected(LaneValue left, LaneValue right)
{
    (void)right;
    return ((left + 128) & 255) - 128;
}
static unsigned int wide_wrap_built(unsigned int left, unsigned int right)
{
    (void)right;
    return exact_record_wrap(&s_program, left, 64u);
}
static LaneValue wide_wrap_expected(LaneValue left, LaneValue right)
{
    (void)right;
    return left;
}
static unsigned int narrow_built(unsigned int left, unsigned int right)
{
    (void)right;
    return exact_record_narrow(&s_program, left, 8u);
}
static LaneValue narrow_expected(LaneValue left, LaneValue right)
{
    (void)right;
    return left & 255;
}
static unsigned int bit_built(unsigned int left, unsigned int right)
{
    (void)right;
    return exact_record_bit(&s_program, left, 3u);
}
static LaneValue bit_expected(LaneValue left, LaneValue right)
{
    (void)right;
    return ((left & 8) != 0) ? 1 : 0;
}

static const RecordCase s_cases[] = {
    {"sum", sum_built, sum_expected, 0},
    {"difference", difference_built, difference_expected, 0},
    {"product", product_built, product_expected, 0},
    {"quotient", quotient_built, toward_zero, 1},
    {"remainder", remainder_built, remainder_expected, 1},
    {"down", down_built, down_expected, 1},
    {"up", up_built, up_expected, 1},
    {"negate", negate_built, negate_expected, 0},
    {"absolute", absolute_built, absolute_expected, 0},
    {"xor", xor_built, xor_expected, 0},
    {"above", above_built, above_expected, 0},
    {"equal", equal_built, equal_expected, 0},
    {"min", min_built, min_expected, 0},
    {"max", max_built, max_expected, 0},
    {"wrap", wrap_built, wrap_expected, 0},
    {"wide wrap", wide_wrap_built, wide_wrap_expected, 0},
    {"narrow", narrow_built, narrow_expected, 0},
    {"bit", bit_built, bit_expected, 0},
};

void test_each_operation_gives_the_value_of_the_same_arithmetic_in_c(void)
{
    for (unsigned int each = 0u; each < (sizeof(s_cases) / sizeof(s_cases[0])); each += 1u)
    {
        for (unsigned int pair = 0u; pair < (PAIR_VALUES * PAIR_VALUES * 4u); pair += 1u)
        {
            const long long fields[2] = {s_values[(pair / 4u) / PAIR_VALUES], s_values[(pair / 4u) % PAIR_VALUES]};
            if (s_cases[each].divides && (fields[1] == 0LL))
            {
                continue;
            }
            exact_record_open(&s_program);
            (void)exact_record_field(&s_program, 64u);
            (void)exact_record_field(&s_program, 64u);
            const unsigned int left = operand(fields[0], (pair & 1u) != 0u, 0u);
            const unsigned int right = operand(fields[1], (pair & 2u) != 0u, 1u);
            const unsigned int out = s_cases[each].built(left, right);
            lane_run(&s_program, fields, 0ULL);
            const LaneValue expected = s_cases[each].expected(fields[0], fields[1]);
            TEST_ASSERT_TRUE_MESSAGE(s_lane[out] == expected, s_cases[each].name);
            // a program that knows both operands knows each value below 2^62 in size
            long long known = 0LL;
            if (((pair & 3u) == 3u) && (lane_bits(expected) <= 62u) && (lane_size(expected) != ((LaneSize)1 << 62u)))
            {
                TEST_ASSERT_TRUE_MESSAGE(exact_record_known(&s_program, out, &known), s_cases[each].name);
                TEST_ASSERT_TRUE_MESSAGE((LaneValue)known == expected, s_cases[each].name);
            }
            exact_record_close(&s_program);
        }
    }
}

void test_an_exact_quotient_gives_back_a_factor(void)
{
    static const long long s_factors[5] = {1LL, -1LL, 12LL, -35LL, 1LL << 30u};
    for (unsigned int pair = 0u; pair < 100u; pair += 1u)
    {
        const long long factor = s_factors[(pair / 4u) / 5u];
        const long long other = s_factors[(pair / 4u) % 5u];
        const long long fields[2] = {factor * other, other};
        exact_record_open(&s_program);
        (void)exact_record_field(&s_program, 64u);
        (void)exact_record_field(&s_program, 64u);
        const unsigned int out = exact_record_exact_quotient(&s_program, operand(fields[0], (pair & 1u) != 0u, 0u),
                                                             operand(fields[1], (pair & 2u) != 0u, 1u));
        lane_run(&s_program, fields, 0ULL);
        TEST_ASSERT_TRUE(s_lane[out] == factor);
        exact_record_close(&s_program);
    }
}

void test_a_division_by_a_known_zero_stays_a_step(void)
{
    static const EngineRecordOperation s_divisions[3] = {ENGINE_RECORD_QUOTIENT, ENGINE_RECORD_REMAINDER,
                                                         ENGINE_RECORD_EXACT_QUOTIENT};
    for (unsigned int each = 0u; each < 3u; each += 1u)
    {
        const unsigned int out =
            exact_record_step(&s_program, s_divisions[each], operand(5LL, 1, 0u), operand(0LL, 1, 0u), 0u);
        long long known = 0LL;
        TEST_ASSERT_FALSE(exact_record_known(&s_program, out, &known));
        TEST_ASSERT_EQUAL_INT(s_divisions[each], s_program.steps[out].operation);
    }
    // a known remainder keeps the step too, and the lane then gives its error
    const unsigned int uneven = exact_record_exact_quotient(&s_program, operand(5LL, 1, 0u), operand(2LL, 1, 0u));
    TEST_ASSERT_EQUAL_INT(ENGINE_RECORD_EXACT_QUOTIENT, s_program.steps[uneven].operation);
}

void test_a_select_takes_the_side_that_its_flag_names(void)
{
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        const long long fields[3] = {(long long)(each & 1u), 40LL, -3LL};
        exact_record_open(&s_program);
        for (unsigned int field = 0u; field < 3u; field += 1u)
        {
            (void)exact_record_field(&s_program, 64u);
        }
        const unsigned int out = exact_record_select(&s_program, operand(fields[0], (each & 2u) != 0u, 0u),
                                                     operand(0LL, 0, 1u), operand(0LL, 0, 2u));
        lane_run(&s_program, fields, 0ULL);
        TEST_ASSERT_TRUE(s_lane[out] == fields[(each & 1u) ? 1u : 2u]);
        exact_record_close(&s_program);
    }
}

void test_constants_hold_every_value_of_64_bits(void)
{
    static const long long s_signed[8] = {0LL,
                                          5LL,
                                          -5LL,
                                          (1LL << 62u) - 1LL,
                                          1LL << 62u,
                                          -(1LL << 62u),
                                          9223372036854775807LL,
                                          -9223372036854775807LL - 1LL};
    unsigned int out[8];
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        out[each] = exact_record_signed(&s_program, s_signed[each]);
    }
    const unsigned int largest = exact_record_constant(&s_program, ~0ULL);
    lane_run(&s_program, EMBED_NULL, 0ULL);
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        TEST_ASSERT_TRUE(s_lane[out[each]] == s_signed[each]);
    }
    TEST_ASSERT_TRUE(s_lane[largest] == (LaneValue)~0ULL);
    long long known = 0LL;
    TEST_ASSERT_TRUE(exact_record_known(&s_program, out[3], &known));
    TEST_ASSERT_FALSE(exact_record_known(&s_program, largest, &known));
    TEST_ASSERT_FALSE(exact_record_known(&s_program, s_program.count, &known));
}

void test_a_power_of_two_and_a_mask_have_any_width(void)
{
    static const unsigned int s_widths[8] = {0u, 1u, 31u, 62u, 63u, 64u, 100u, 125u};
    unsigned int power[8];
    unsigned int mask[8];
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        power[each] = exact_record_power_two(&s_program, s_widths[each]);
        mask[each] = exact_record_mask(&s_program, s_widths[each]);
    }
    lane_run(&s_program, EMBED_NULL, 0ULL);
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        TEST_ASSERT_TRUE(s_lane[power[each]] == lane_two_to(s_widths[each]));
        TEST_ASSERT_TRUE(s_lane[mask[each]] == (lane_two_to(s_widths[each]) - 1));
    }
}

void test_fields_lie_one_after_another_and_a_read_keeps_or_drops_the_sign(void)
{
    // more fields than the first room of the program
    long long fields[40];
    unsigned int sum = 0u;
    LaneValue expected = 0;
    for (unsigned int each = 0u; each < 40u; each += 1u)
    {
        fields[each] = (long long)each - 20LL;
        expected += fields[each];
        TEST_ASSERT_EQUAL_UINT(each, exact_record_field(&s_program, each + 6u));
        TEST_ASSERT_EQUAL_UINT(each + 6u, s_program.field_bits[each]);
        TEST_ASSERT_EQUAL_UINT((each * 6u) + ((each * (each - 1u)) / 2u), s_program.field_offset[each]);
        const unsigned int read = exact_record_read(&s_program, each, 0u);
        sum = (each == 0u) ? read : exact_record_sum(&s_program, sum, read);
    }
    const unsigned int member = exact_record_member_field(&s_program, 9u, 77u);
    TEST_ASSERT_EQUAL_UINT(77u, s_program.field_offset[member]);
    const unsigned int residue = exact_record_read_unsigned(&s_program, 2u, 1u);
    TEST_ASSERT_EQUAL_UINT(1u, s_program.steps[residue].member);
    lane_run(&s_program, fields, 0ULL);
    TEST_ASSERT_TRUE(s_lane[sum] == expected);
    // the field 2 has 8 bits and holds -18
    TEST_ASSERT_TRUE(s_lane[residue] == 238);
}

void test_the_number_of_the_lane_is_a_value(void)
{
    const unsigned int lane = exact_record_lane_below(&s_program, 10u);
    lane_run(&s_program, EMBED_NULL, 1000ULL);
    TEST_ASSERT_TRUE(s_lane[lane] == 1000);
}

void test_a_lookup_gives_the_row_of_the_low_bits(void)
{
    // more tables than the first room of the program, each of 4 rows of 40 bits
    unsigned int row[20];
    (void)exact_record_field(&s_program, 64u);
    const unsigned int index = exact_record_read(&s_program, 0u, 0u);
    for (unsigned int table = 0u; table < 20u; table += 1u)
    {
        unsigned int values[8];
        for (unsigned int each = 0u; each < 4u; each += 1u)
        {
            values[2u * each] = (100u * table) + each;
            values[(2u * each) + 1u] = each;
        }
        TEST_ASSERT_EQUAL_UINT(table, exact_record_table(&s_program, 2u, 40u, values));
        row[table] = exact_record_lookup(&s_program, index, table);
    }
    const long long fields[1] = {14LL};
    lane_run(&s_program, fields, 0ULL);
    for (unsigned int table = 0u; table < 20u; table += 1u)
    {
        TEST_ASSERT_TRUE(s_lane[row[table]] == (((LaneValue)2 << 32u) + (100 * table) + 2));
    }
}

static LaneValue power_expected(LaneValue base, unsigned int exponent)
{
    LaneValue power = 1;
    for (unsigned int each = 0u; each < exponent; each += 1u)
    {
        power = lane_product(power, base);
    }
    return power;
}

void test_a_power_takes_every_exponent_below_its_bound(void)
{
    static const long long s_bases[6] = {0LL, 1LL, 2LL, 3LL, -5LL, 70000LL};
    static const unsigned int s_bits[6] = {4u, 4u, 6u, 6u, 5u, 2u};
    for (unsigned int each = 0u; each < 6u; each += 1u)
    {
        for (unsigned int turn = 0u; turn < (2u << s_bits[each]); turn += 1u)
        {
            const long long fields[2] = {s_bases[each], (long long)(turn / 2u)};
            exact_record_open(&s_program);
            (void)exact_record_field(&s_program, 64u);
            (void)exact_record_field(&s_program, 64u);
            const unsigned int exponent = operand(fields[1], (turn & 1u) != 0u, 1u);
            const unsigned int power = exact_record_power(&s_program, operand(0LL, 0, 0u), exponent, s_bits[each]);
            const int constant = s_bases[each] >= 0LL;
            const unsigned int power_of =
                constant ? exact_record_power_of(&s_program, (unsigned long long)s_bases[each], exponent, s_bits[each])
                         : power;
            lane_run(&s_program, fields, 0ULL);
            const LaneValue expected = power_expected(fields[0], turn / 2u);
            TEST_ASSERT_TRUE_MESSAGE(s_lane[power] == expected, "power");
            TEST_ASSERT_TRUE_MESSAGE(s_lane[power_of] == expected, "power of a constant");
            exact_record_close(&s_program);
        }
    }
}

void test_a_power_of_no_bits_of_exponent_is_one(void)
{
    (void)exact_record_field(&s_program, 64u);
    const unsigned int exponent = exact_record_read(&s_program, 0u, 0u);
    const unsigned int power = exact_record_power(&s_program, exponent, exponent, 0u);
    const unsigned int power_of = exact_record_power_of(&s_program, 3ULL, exponent, 0u);
    const unsigned int two_to = exact_record_two_to(&s_program, exponent, 0u);
    const long long fields[1] = {0LL};
    lane_run(&s_program, fields, 0ULL);
    TEST_ASSERT_TRUE((s_lane[power] == 1) && (s_lane[power_of] == 1) && (s_lane[two_to] == 1));
}

void test_two_to_an_exponent_is_its_power_of_two(void)
{
    for (unsigned int turn = 0u; turn < 128u; turn += 1u)
    {
        const long long fields[1] = {(long long)(turn / 2u)};
        exact_record_open(&s_program);
        (void)exact_record_field(&s_program, 64u);
        const unsigned int out = exact_record_two_to(&s_program, operand(fields[0], (turn & 1u) != 0u, 0u), 6u);
        lane_run(&s_program, fields, 0ULL);
        TEST_ASSERT_TRUE(s_lane[out] == lane_two_to(turn / 2u));
        exact_record_close(&s_program);
    }
}

void test_the_bits_of_a_value_reach_its_highest_one(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, exact_record_bits_of(0ULL));
    for (unsigned int bit = 0u; bit < 64u; bit += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(bit + 1u, exact_record_bits_of(1ULL << bit));
        TEST_ASSERT_EQUAL_UINT(bit + 1u, exact_record_bits_of(~0ULL >> (63u - bit)));
    }
}

// Every call of a program that failed writes nothing and gives 0
static void assert_failed(void)
{
    TEST_ASSERT_NOT_EQUAL(0, s_program.failed);
    const unsigned int count = s_program.count;
    const unsigned int row[1] = {1u};
    long long known = 0LL;
    TEST_ASSERT_EQUAL_UINT(0u, exact_record_constant(&s_program, 5ULL));
    TEST_ASSERT_EQUAL_UINT(0u, exact_record_field(&s_program, 5u));
    TEST_ASSERT_EQUAL_UINT(0u, exact_record_table(&s_program, 0u, 1u, row));
    TEST_ASSERT_FALSE(exact_record_known(&s_program, 0u, &known));
    TEST_ASSERT_EQUAL_UINT(count, s_program.count);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.shared_bits);
}

void test_a_width_that_no_record_holds_fails_the_program(void)
{
    const unsigned int value = exact_record_constant(&s_program, 1ULL);
    TEST_ASSERT_EQUAL_UINT(0u, exact_record_wrap(&s_program, value, 3u));
    assert_failed();
    exact_record_close(&s_program);
    exact_record_open(&s_program);
    TEST_ASSERT_EQUAL_UINT(0u, exact_record_two_to(&s_program, 0u, 33u));
    assert_failed();
}

void test_a_pool_with_no_room_fails_the_program(void)
{
    static const unsigned int s_row[1] = {1u};
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        exact_record_open(&s_program);
        // the program of the last turn holds a step, whose number the power reads
        const unsigned int step = (each == 3u) ? exact_record_step(&s_program, ENGINE_RECORD_LANE, 0u, 0u, 0u) : 0u;
        cli_unity_pool_filled(g_checks_owner);
        const unsigned int out = (each == 0u)   ? exact_record_constant(&s_program, 1ULL)
                                 : (each == 1u) ? exact_record_field(&s_program, 1u)
                                 : (each == 2u) ? exact_record_table(&s_program, 0u, 1u, s_row)
                                                : exact_record_power_of(&s_program, 3ULL, step, 4u);
        cli_unity_pool_emptied();
        TEST_ASSERT_EQUAL_UINT(0u, out);
        assert_failed();
        exact_record_close(&s_program);
    }
}
