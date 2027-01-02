// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_exact_decimal.c: the read, the order and the multiples of decimal numbers (exact_decimal.c).
//
// Small numbers have an oracle of their own. The test writes a text from an integer and a power of ten. It then takes
// the order and the remainder of the same values as 64-bit integers, all at one power of ten.
#include "base/exact_types/decimal/exact_decimal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"
#include "verba_scribo/verba_linea.h"

// the bytes of a long text, with room past the divisor's bound
#define DECIMAL_TEXT 5000u

static char s_text[DECIMAL_TEXT + 1u];
static char s_other[DECIMAL_TEXT + 1u];

void setUp(void)
{
}

void tearDown(void)
{
}

static embed_word decimal_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = DECIMAL_TEXT + 1u);
}

static ExactDecimal decimal_of(const char *text)
{
    ExactDecimal made;
    TEST_ASSERT_EQUAL_INT_MESSAGE(EXACT_DECIMAL_MADE, exact_decimal_read(text, decimal_length(text), &made), text);
    return made;
}

static int decimal_order(const char *left, const char *right)
{
    const ExactDecimal one = decimal_of(left);
    const ExactDecimal other = decimal_of(right);
    const int order = exact_decimal_compare(&one, &other);
    TEST_ASSERT_EQUAL_INT(-order, exact_decimal_compare(&other, &one));
    return order;
}

static int decimal_multiple(const char *number, const char *divisor)
{
    const ExactDecimal one = decimal_of(number);
    const ExactDecimal other = decimal_of(divisor);
    int multiple = -1;
    TEST_ASSERT_EQUAL_INT(EXACT_DECIMAL_MADE, exact_decimal_multiple(&one, &other, &multiple));
    return multiple;
}

void test_exact_decimal_reads_one_value_from_each_form_of_it(void)
{
    static const char *const ONES[] = {"1",       "1.0",     "1.000", "10e-1", "0.1E+1",
                                       "0.001e3", "1000e-3", "1e0",   "1E-0",  "1e+00000000000000000000"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(ONES) / EMBED_SIZEOF(ONES[0])); at += 1u)
    {
        const ExactDecimal made = decimal_of(ONES[at]);
        TEST_ASSERT_EQUAL_INT(1, made.sign);
        TEST_ASSERT_EQUAL_UINT(1u, (unsigned int)(made.first_count + made.second_count));
        TEST_ASSERT_TRUE(made.exponent == 0LL);
        TEST_ASSERT_EQUAL_INT(0, decimal_order(ONES[at], "1"));
    }
    const ExactDecimal parts = decimal_of("-120.0340e2");
    TEST_ASSERT_EQUAL_INT(-1, parts.sign);
    TEST_ASSERT_EQUAL_UINT(3u, (unsigned int)parts.first_count);
    TEST_ASSERT_EQUAL_UINT(3u, (unsigned int)parts.second_count);
    TEST_ASSERT_TRUE(parts.exponent == -1LL);
}

void test_exact_decimal_has_one_zero(void)
{
    static const char *const ZEROS[] = {"0", "-0", "0.0", "-0.000", "0e5", "0.00E-7"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(ZEROS) / EMBED_SIZEOF(ZEROS[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, decimal_of(ZEROS[at]).sign);
        TEST_ASSERT_EQUAL_INT(0, decimal_order(ZEROS[at], "0"));
        TEST_ASSERT_EQUAL_INT(-1, decimal_order(ZEROS[at], "1e-999999"));
        TEST_ASSERT_EQUAL_INT(1, decimal_order(ZEROS[at], "-1e-999999"));
    }
}

void test_exact_decimal_refuses_what_json_refuses_and_leaves_the_result(void)
{
    static const char *const BAD[] = {"",    "-",   "+1",       "01",    "-01", "00",  ".5", "1.",   "1.e2",
                                      "1e",  "1e+", "1e-",      "1e1.5", " 1",  "1 ",  "1a", "0x10", "1..2",
                                      "--1", "NaN", "Infinity", "1e2e3", "1,5", "-.5", "1E", "e5"};
    ExactDecimal made = decimal_of("7");
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(BAD) / EMBED_SIZEOF(BAD[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(EXACT_DECIMAL_NO_NUMBER,
                                      exact_decimal_read(BAD[at], decimal_length(BAD[at]), &made), BAD[at]);
    }
    // the read takes 18 digits of an exponent, and it refuses 19
    TEST_ASSERT_TRUE(decimal_of("1e999999999999999999").exponent == 999999999999999999LL);
    TEST_ASSERT_TRUE(decimal_of("1e-000999999999999999999").exponent == -999999999999999999LL);
    TEST_ASSERT_EQUAL_INT(EXACT_DECIMAL_EXPONENT, exact_decimal_read("1e1000000000000000000", 21u, &made));
    // the read stops at the length that the caller gives
    TEST_ASSERT_EQUAL_INT(EXACT_DECIMAL_NO_NUMBER, exact_decimal_read("1.5", 2u, &made));
    TEST_ASSERT_EQUAL_CHAR('7', made.first[0]);
    TEST_ASSERT_EQUAL_INT(EXACT_DECIMAL_MADE, exact_decimal_read("1.5", 1u, &made));
    TEST_ASSERT_EQUAL_UINT(1u, (unsigned int)(made.first_count + made.second_count));
}

// the integer `value` at the power of ten `power` as a text, with a point or with an e
static void decimal_written(char *text, long long value, int power, int point)
{
    VerbaLinea line = mmgr_line_over(text, 64u);
    unsigned long long digits = (value < 0) ? (0ULL - (unsigned long long)value) : (unsigned long long)value;
    if (value < 0)
    {
        mmgr_line_ch(&line, '-');
    }
    if (point && (power < 0))
    {
        unsigned long long scale = 1ULL;
        for (int at = power; at < 0; at += 1)
        {
            scale *= 10ULL;
        }
        mmgr_line_decimal(&line, digits / scale, 1u);
        mmgr_line_ch(&line, '.');
        // Explicit cast takes a count of at most three places
        mmgr_line_decimal(&line, digits % scale, (unsigned int)-power);
    }
    else
    {
        mmgr_line_decimal(&line, digits, 1u);
        mmgr_line_ch(&line, 'e');
        mmgr_line_put(&line, (power < 0) ? "-" : "");
        mmgr_line_decimal(&line, (unsigned long long)((power < 0) ? -power : power), 1u);
    }
    (void)mmgr_line_finish(&line);
}

// each pair of small values at the powers -3 to 3, against 64-bit integers at the power -3
void test_exact_decimal_agrees_with_integers_on_small_values(void)
{
    static const long long VALUES[] = {0,  1,  2,  3,  4,  5,   7,   8,   10,  12,  15,
                                       20, 25, 30, 64, 99, 100, 101, 125, 250, 999, 1000};
    static const long long SCALES[7] = {1LL, 10LL, 100LL, 1000LL, 10000LL, 100000LL, 1000000LL};
    const unsigned int count = EMBED_SIZEOF(VALUES) / EMBED_SIZEOF(VALUES[0]);
    for (unsigned int pair = 0u; pair < (count * 7u * count * 7u); pair += 1u)
    {
        const int power = (int)((pair / count) % 7u) - 3;
        const int other_power = (int)(pair / (count * 7u * count)) - 3;
        // signs and forms take turns
        const long long value = ((pair % 3u) == 0u) ? -VALUES[pair % count] : VALUES[pair % count];
        const long long other =
            ((pair % 5u) == 0u) ? -VALUES[(pair / (count * 7u)) % count] : VALUES[(pair / (count * 7u)) % count];
        decimal_written(s_text, value, power, (int)(pair % 2u));
        decimal_written(s_other, other, other_power, (int)((pair / 2u) % 2u));
        const long long left = value * SCALES[power + 3];
        const long long right = other * SCALES[other_power + 3];
        TEST_ASSERT_EQUAL_INT_MESSAGE((left > right) - (left < right), decimal_order(s_text, s_other), s_text);
        if (right != 0LL)
        {
            TEST_ASSERT_EQUAL_INT_MESSAGE((left % right) == 0LL, decimal_multiple(s_text, s_other), s_text);
        }
    }
}

// the cases where a double gives the wrong answer
void test_exact_decimal_is_exact_where_a_double_rounds(void)
{
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple("0.3", "0.1"));
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple("4.35", "0.01"));
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple("1e308", "1e-308"));
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple("1e400", "0.5"));
    TEST_ASSERT_EQUAL_INT(0, decimal_multiple("0.35", "0.1"));
    TEST_ASSERT_EQUAL_INT(0, decimal_multiple("1e999999999999999999", "3"));
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple("3e999999999999999999", "3e-999999999999999999"));
    TEST_ASSERT_EQUAL_INT(-1, decimal_order("9007199254740992", "9007199254740993"));
    TEST_ASSERT_EQUAL_INT(-1, decimal_order("0.1", "0.1000000000000000055511151231257827"));
    TEST_ASSERT_EQUAL_INT(1, decimal_order("1e999999999999999999", "9e999999999999999998"));
    TEST_ASSERT_EQUAL_INT(-1, decimal_order("-1e400", "-1e399"));
}

// digits that lie in other runs of the two texts
void test_exact_decimal_compares_across_the_points_of_two_texts(void)
{
    TEST_ASSERT_EQUAL_INT(0, decimal_order("123456.789e-3", "1.23456789e2"));
    TEST_ASSERT_EQUAL_INT(-1, decimal_order("123456.788e-3", "1.23456789e2"));
    TEST_ASSERT_EQUAL_INT(1, decimal_order("12.34567891e1", "123.456789"));
    TEST_ASSERT_EQUAL_INT(1, decimal_order("1.5", "1.05"));
}

// A number of 5000 digits, each of them 9. It is a multiple of 9, and of 11 too, as the count of its digits is even. It
// is no multiple of 2 or 5. The number after it is a power of ten
void test_exact_decimal_takes_a_number_of_any_length(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_text, .bytes = DECIMAL_TEXT, .val = '9');
    s_text[DECIMAL_TEXT] = '\0';
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple(s_text, "3"));
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple(s_text, "9"));
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple(s_text, "0.11"));
    TEST_ASSERT_EQUAL_INT(0, decimal_multiple(s_text, "2"));
    TEST_ASSERT_EQUAL_INT(0, decimal_multiple(s_text, "5"));
    TEST_ASSERT_EQUAL_INT(-1, decimal_order(s_text, "1e5000"));
    TEST_ASSERT_EQUAL_INT(1, decimal_order(s_text, "9.99e4999"));
    // the same digits but the last
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_other, .src = s_text, .bytes = DECIMAL_TEXT + 1u);
    s_other[DECIMAL_TEXT - 1u] = '8';
    TEST_ASSERT_EQUAL_INT(1, decimal_order(s_text, s_other));
}

void test_exact_decimal_refuses_a_divisor_past_its_bound_and_zero(void)
{
    const ExactDecimal number = decimal_of("12");
    const ExactDecimal zero = decimal_of("0.0");
    int multiple = -1;
    TEST_ASSERT_EQUAL_INT(EXACT_DECIMAL_ZERO, exact_decimal_multiple(&number, &zero, &multiple));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_other, .bytes = DECIMAL_TEXT, .val = '9');
    s_other[EXACT_DECIMAL_DIVISOR_DIGITS + 1u] = '\0';
    const ExactDecimal past = decimal_of(s_other);
    TEST_ASSERT_EQUAL_INT(EXACT_DECIMAL_DIVISOR, exact_decimal_multiple(&number, &past, &multiple));
    TEST_ASSERT_EQUAL_INT(-1, multiple);
    // the longest divisor divides itself, twice as many digits of the same form, and no number below it
    s_other[EXACT_DECIMAL_DIVISOR_DIGITS] = '\0';
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple(s_other, s_other));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_text, .bytes = DECIMAL_TEXT, .val = '9');
    s_text[2u * EXACT_DECIMAL_DIVISOR_DIGITS] = '\0';
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple(s_text, s_other));
    TEST_ASSERT_EQUAL_INT(0, decimal_multiple("12", s_other));
    // zeros at the two ends of a divisor do not count
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple("0", s_other));
    TEST_ASSERT_EQUAL_INT(1, decimal_multiple("-12", "0.000300"));
}
