// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_line_read.c: the cases of the reader of lines, words and numbers (includes/text/parsers/line_read.c)
#include "text/parsers/line_read.h"
#include "utils/test/support/suite.h"

static char s_line[64];
static const char *s_at;

static int line_of(const char *text, unsigned long long size, unsigned long long *at, embed_word room)
{
    // Explicit cast reads the text as its bytes
    return line_read((const unsigned char *)text, size, at, s_line, room);
}

void setUp(void)
{
}

void tearDown(void)
{
}

void test_a_text_gives_its_lines_one_at_a_time(void)
{
    static const char s_text[] = "one\n\nthree 3\r\nlast";
    unsigned long long at = 0ULL;
    static const char *const s_want[] = {"one", "", "three 3\r", "last"};
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, line_of(s_text, sizeof(s_text) - 1u, &at, sizeof(s_line)));
        TEST_ASSERT_EQUAL_STRING(s_want[each], s_line);
    }
    TEST_ASSERT_EQUAL_INT(0, line_of(s_text, sizeof(s_text) - 1u, &at, sizeof(s_line)));
    // a text that ends with its newline has no empty line after it, and a text of no bytes has no line
    at = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, line_of("a\n", 2ULL, &at, sizeof(s_line)));
    TEST_ASSERT_EQUAL_INT(0, line_of("a\n", 2ULL, &at, sizeof(s_line)));
    at = 0ULL;
    TEST_ASSERT_EQUAL_INT(0, line_of("", 0ULL, &at, sizeof(s_line)));
}

void test_a_line_past_its_room_is_cut_and_passed_whole(void)
{
    unsigned long long at = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, line_of("abcdef\ngh", 9ULL, &at, 4u));
    TEST_ASSERT_EQUAL_STRING("abc", s_line);
    TEST_ASSERT_EQUAL_INT(1, line_of("abcdef\ngh", 9ULL, &at, 3u));
    TEST_ASSERT_EQUAL_STRING("gh", s_line);
}

void test_the_longest_line_counts_no_newline(void)
{
    TEST_ASSERT_EQUAL_UINT64(5ULL, line_longest((const unsigned char *)"ab\nabcde\nabc", 12ULL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, line_longest((const unsigned char *)"ab\nabcd", 7ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, line_longest((const unsigned char *)"\n\n", 2ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, line_longest((const unsigned char *)"", 0ULL));
}

void test_a_line_gives_its_words(void)
{
    char word[6];
    s_at = " \t one\ttwo  three\r\nfour";
    static const char *const s_want[] = {"one", "two", "three"};
    for (unsigned int each = 0u; each < 3u; each += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, line_word(&s_at, word, sizeof(word)));
        TEST_ASSERT_EQUAL_STRING(s_want[each], word);
    }
    // the end of the line stops the words
    TEST_ASSERT_EQUAL_INT(0, line_word(&s_at, word, sizeof(word)));
    s_at = "";
    TEST_ASSERT_EQUAL_INT(0, line_word(&s_at, word, sizeof(word)));
    // a word that does not fit with its end stays
    s_at = "sixsix after";
    TEST_ASSERT_EQUAL_INT(0, line_word(&s_at, word, sizeof(word)));
    TEST_ASSERT_EQUAL_STRING("sixsix after", s_at);
}

void test_a_text_goes_up_to_its_end(void)
{
    char text[6];
    s_at = "a b=c\nd";
    TEST_ASSERT_EQUAL_INT(1, line_until(&s_at, '=', text, sizeof(text)));
    TEST_ASSERT_EQUAL_STRING("a b", text);
    TEST_ASSERT_EQUAL_STRING("=c\nd", s_at);
    TEST_ASSERT_EQUAL_INT(0, line_until(&s_at, '=', text, sizeof(text)));
    s_at += 1;
    TEST_ASSERT_EQUAL_INT(1, line_until(&s_at, '=', text, sizeof(text)));
    TEST_ASSERT_EQUAL_STRING("c", text);
    s_at = "rest";
    TEST_ASSERT_EQUAL_INT(1, line_until(&s_at, '\0', text, sizeof(text)));
    TEST_ASSERT_EQUAL_STRING("rest", text);
    s_at = "sixsix=";
    TEST_ASSERT_EQUAL_INT(0, line_until(&s_at, '=', text, sizeof(text)));
}

void test_a_number_reads_in_decimal_and_in_hex(void)
{
    static const struct
    {
        const char *text;
        int hex;
        int read;
        unsigned long long value;
        const char *after;
    } s_cases[] = {{"0", 0, 1, 0ULL, ""},
                   {" \t42 x", 0, 1, 42ULL, " x"},
                   {"18446744073709551615", 0, 1, ~0ULL, ""},
                   {"18446744073709551616", 0, 0, 7ULL, "18446744073709551616"},
                   {"99999999999999999999", 0, 0, 7ULL, "99999999999999999999"},
                   {"12ab", 0, 1, 12ULL, "ab"},
                   {"ab", 0, 0, 7ULL, "ab"},
                   {"", 0, 0, 7ULL, ""},
                   {"-1", 0, 0, 7ULL, "-1"},
                   {"0x1F", 1, 1, 31ULL, ""},
                   {"0XfFg", 1, 1, 255ULL, "g"},
                   {"1f", 1, 1, 31ULL, ""},
                   {"07 ", 1, 1, 7ULL, " "},
                   {"0x", 1, 0, 7ULL, "0x"},
                   {"0x10", 0, 1, 0ULL, "x10"},
                   {"ffffffffffffffff", 1, 1, ~0ULL, ""},
                   {"10000000000000000", 1, 0, 7ULL, "10000000000000000"}};
    for (unsigned int each = 0u; each < (sizeof(s_cases) / sizeof(s_cases[0])); each += 1u)
    {
        unsigned long long value = 7ULL;
        s_at = s_cases[each].text;
        TEST_ASSERT_EQUAL_INT_MESSAGE(s_cases[each].read, line_number(&s_at, s_cases[each].hex, &value), s_cases[each].text);
        TEST_ASSERT_EQUAL_UINT64_MESSAGE(s_cases[each].value, value, s_cases[each].text);
        TEST_ASSERT_EQUAL_STRING(s_cases[each].after, s_at);
    }
}

void test_a_number_stays_inside_its_type(void)
{
    unsigned int small = 7u;
    s_at = "4294967295 4294967296";
    TEST_ASSERT_EQUAL_INT(1, line_unsigned(&s_at, &small));
    TEST_ASSERT_EQUAL_UINT(4294967295u, small);
    TEST_ASSERT_EQUAL_INT(0, line_unsigned(&s_at, &small));
    TEST_ASSERT_EQUAL_STRING(" 4294967296", s_at);
    s_at = "x";
    TEST_ASSERT_EQUAL_INT(0, line_unsigned(&s_at, &small));
    int number = 7;
    s_at = " 2147483647 -2147483648 2147483648";
    TEST_ASSERT_EQUAL_INT(1, line_signed(&s_at, &number));
    TEST_ASSERT_EQUAL_INT(2147483647, number);
    TEST_ASSERT_EQUAL_INT(1, line_signed(&s_at, &number));
    TEST_ASSERT_EQUAL_INT(-2147483647 - 1, number);
    TEST_ASSERT_EQUAL_INT(0, line_signed(&s_at, &number));
    TEST_ASSERT_EQUAL_STRING("2147483648", s_at);
    s_at = "-2147483649";
    TEST_ASSERT_EQUAL_INT(0, line_signed(&s_at, &number));
    s_at = "-";
    TEST_ASSERT_EQUAL_INT(0, line_signed(&s_at, &number));
    s_at = "-0";
    TEST_ASSERT_EQUAL_INT(1, line_signed(&s_at, &number));
    TEST_ASSERT_EQUAL_INT(0, number);
}

void test_characters_are_passed_where_they_are_there(void)
{
    s_at = " \tname=value";
    TEST_ASSERT_EQUAL_INT(0, line_characters(&s_at, "names"));
    TEST_ASSERT_EQUAL_STRING("name=value", s_at);
    TEST_ASSERT_EQUAL_INT(1, line_characters(&s_at, "name="));
    TEST_ASSERT_EQUAL_STRING("value", s_at);
    TEST_ASSERT_EQUAL_INT(0, line_characters(&s_at, "value and more"));
    TEST_ASSERT_EQUAL_INT(1, line_characters(&s_at, "value"));
    TEST_ASSERT_EQUAL_STRING("", s_at);
}
