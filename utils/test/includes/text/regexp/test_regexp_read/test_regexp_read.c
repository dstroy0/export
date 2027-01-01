// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_regexp_read.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/export/includes/text/regexp/regexp_read.c
//
// The cases are characters, classes and quantifiers, anchors and boundaries, alternation, groups and their names. Then
// come lookahead and lookbehind, laziness, backreferences, case, and the properties of Unicode under the u flag. The
// last are the syntax that the reader refuses, a string of any length, and a pattern that goes too deep. Each case runs
// on the thread of the program, whose stack has room for more than a match can use
#include "text/regexp/regexp.h"
#include "utils/test/support/suite.h"

static RegexpWorkState s_work_state;

static Regexp s_regexp;

// `source` with `flags` read: 1, or 0 where the reader refuses it
static int pattern_read(const char *source, const char *flags)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = &s_regexp, .work_state = &s_work_state);
    return EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &s_regexp, .source = source, .flags = flags,
                      .err_msg = &err_msg);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_lookbehind_reads(void)
{
    TEST_ASSERT_TRUE(pattern_read("(?<=a)b(?<!c)", ""));
    TEST_ASSERT_EQUAL_UINT(0u, s_regexp.groups);
}

void test_an_unclosed_lookbehind_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<=a", ""));
}

void test_a_quantifier_after_a_lookbehind_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<=a)*b", ""));
}

void test_a_named_group_reads_in_each_form(void)
{
    TEST_ASSERT_TRUE(pattern_read("(?<name>a)(?P<other>b)(?'last_1'c)", ""));
    TEST_ASSERT_EQUAL_UINT(3u, s_regexp.groups);
}

void test_a_group_with_no_name_or_a_wrong_one_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<>a)", ""));
    TEST_ASSERT_FALSE(pattern_read("(?<1a>a)", ""));
    TEST_ASSERT_FALSE(pattern_read("(?<a-b>a)", ""));
    TEST_ASSERT_FALSE(pattern_read("(?<name", ""));
    TEST_ASSERT_FALSE(pattern_read("(?P(a)", ""));
}

void test_two_groups_of_one_name_are_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<name>a)(?<name>b)", ""));
    TEST_ASSERT_TRUE(pattern_read("(?<name>a)(?<name2>b)", ""));
}

void test_a_backreference_to_a_name_of_no_group_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<name>a)\\k<nam>", ""));
}

void test_a_property_not_read_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("\\p{Script=Greek}", "u"));
}

void test_an_unclosed_group_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(a", ""));
}

void test_an_unopened_group_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("a)", ""));
}

void test_a_quantifier_of_nothing_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("*a", ""));
}

#define COUNT_OF(array_) (sizeof(array_) / sizeof((array_)[0]))

static char s_why[8192];
static char s_source[16384];

// `source` with `flags` read, with the reason of a refusal in s_why
static int read_why(const char *source, const char *flags)
{
    VerbaLinea err_msg = mmgr_line_over(s_why, sizeof(s_why));
    EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = &s_regexp, .work_state = &s_work_state);
    const int read = EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &s_regexp, .source = source,
                                .flags = flags, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return read;
}

// `part` put `count` times after what `line` has
static void repeated(VerbaLinea *line, const char *part, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, part);
    }
}

void test_an_escape_that_does_not_end_is_refused(void)
{
    static const char *const s_sources[] = {"a\\", "\\c",     "\\c1",    "\\u{41",   "\\pL",    "\\p{L",
                                            "\\k", "[a",      "[a\\",    "[\\c]",    "[b-a]",   "[a-\\c]",
                                            "[a-", "\\u{4G}", "\\u{4:}", "(?<-a>b)", "(?<:>b)", "[a-\\",
                                            "(?",  "(?<!a",   "(?=a",    "(?:a",     "(?P=b",   "\\k<a"};
    for (unsigned int at = 0u; at < COUNT_OF(s_sources); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, read_why(s_sources[at], "u"), s_sources[at]);
        CLI_TEST_ASSERT_CONTAINS(s_sources[at], s_why);
    }
}

void test_a_quantifier_after_each_assertion_is_refused(void)
{
    static const char *const s_sources[] = {"^*", "$+", "\\b?", "(?=a){2}", "(?<=a)*", "+a", "?a"};
    for (unsigned int at = 0u; at < COUNT_OF(s_sources); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, read_why(s_sources[at], ""), s_sources[at]);
        CLI_TEST_ASSERT_CONTAINS("quantifier", s_why);
    }
}

void test_a_property_has_its_short_name_and_its_long_one(void)
{
    static const char *const s_names[] = {"\\p{L}",  "\\p{Letter}",           "\\p{N}",  "\\p{Number}",
                                          "\\p{Lu}", "\\p{Uppercase_Letter}", "\\p{Ll}", "\\P{Lowercase_Letter}"};
    for (unsigned int at = 0u; at < COUNT_OF(s_names); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, read_why(s_names[at], "u"), s_names[at]);
    }
    TEST_ASSERT_EQUAL_INT(0, read_why("\\p{Lettes}", "u"));
}

void test_a_pattern_past_its_characters_is_refused_and_not_cut(void)
{
    // one escape of many digits, then two characters. A read of the most characters alone ends between the two
    VerbaLinea line = mmgr_line_over(s_source, sizeof(s_source));
    mmgr_line_put(&line, "\\u{");
    repeated(&line, "0", REGEXP_CHARACTERS - 5u);
    mmgr_line_put(&line, "}x");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_UINT64(REGEXP_CHARACTERS, line.at);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, read_why(s_source, ""), "a pattern of the most characters");
    mmgr_line_put(&line, "y");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, read_why(s_source, ""), "one character more");
    CLI_TEST_ASSERT_CONTAINS("more parts than a pattern allows", s_why);
}

void test_groups_inside_groups_have_a_bound(void)
{
    VerbaLinea line = mmgr_line_over(s_source, sizeof(s_source));
    repeated(&line, "(?:", 40u);
    mmgr_line_put(&line, "a");
    repeated(&line, ")", 40u);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_INT(1, read_why(s_source, ""));
    // a pattern has room for a thousand, and their read would take more stack than a thread has
    line = mmgr_line_over(s_source, sizeof(s_source));
    repeated(&line, "(?:", 1000u);
    mmgr_line_put(&line, "a");
    repeated(&line, ")", 1000u);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_INT(0, read_why(s_source, ""));
    CLI_TEST_ASSERT_CONTAINS("more groups than a pattern allows", s_why);
}

void test_each_table_of_a_pattern_has_a_bound_and_a_reason(void)
{
    static const struct
    {
        const char *before;
        const char *part;
        unsigned int count;
        const char *after;
        const char *why;
    } s_rows[] = {{"", "a", 257u, "", "more parts than a sequence allows"},
                  {"a", "|a", 256u, "", "more alternatives than an alternation allows"},
                  {"", "()", 64u, "", "more groups than a pattern allows"},
                  {"[", "a", 257u, "]", "more items than a class allows"},
                  {"[", "a", 256u, "-\\d]", "more items than a class allows"},
                  {"[", "a", 255u, "-\\d]", "more items than a class allows"},
                  {"[", "a", 256u, "b-\\d]", "more items than a class allows"}};
    for (unsigned int at = 0u; at < COUNT_OF(s_rows); at += 1u)
    {
        VerbaLinea line = mmgr_line_over(s_source, sizeof(s_source));
        mmgr_line_put(&line, s_rows[at].before);
        repeated(&line, s_rows[at].part, s_rows[at].count);
        mmgr_line_put(&line, s_rows[at].after);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, read_why(s_source, ""), s_rows[at].why);
        CLI_TEST_ASSERT_CONTAINS(s_rows[at].why, s_why);
    }
    // four classes take every item of a pattern, and a fifth class or an escape has no room
    for (unsigned int way = 0u; way < 2u; way += 1u)
    {
        VerbaLinea line = mmgr_line_over(s_source, sizeof(s_source));
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            mmgr_line_put(&line, "[");
            repeated(&line, "a", 256u);
            mmgr_line_put(&line, "]");
        }
        mmgr_line_put(&line, (way == 0u) ? "[b]" : "\\d");
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_EQUAL_INT(0, read_why(s_source, ""));
        CLI_TEST_ASSERT_CONTAINS("more class items than a pattern allows", s_why);
    }
}

void test_each_kind_of_node_can_be_the_one_past_the_most(void)
{
    static const char *const s_tails[] = {"a",       "[b]",     "\\d", "\\b", "\\1",       "(a)", "(?<n>a)\\k<n>",
                                          "(?=a)",   "(?<=a)",  "a*",  ".",   "(?:a|b|c)", "()",  "(?:abc)",
                                          "(?<!ab)", "(?:a*b)+"};
    unsigned int refused = 0u;
    for (unsigned int tail = 0u; tail < COUNT_OF(s_tails); tail += 1u)
    {
        for (unsigned int more = 0u; more < 16u; more += 1u)
        {
            // five groups of 200 characters are 1010 nodes, and each character after them is one more
            VerbaLinea line = mmgr_line_over(s_source, sizeof(s_source));
            for (unsigned int at = 0u; at < 5u; at += 1u)
            {
                mmgr_line_put(&line, "(?:");
                repeated(&line, "a", 200u);
                mmgr_line_put(&line, ")");
            }
            repeated(&line, "a", more);
            mmgr_line_put(&line, s_tails[tail]);
            (void)mmgr_line_finish(&line);
            if (!read_why(s_source, ""))
            {
                CLI_TEST_ASSERT_CONTAINS("more nodes than a pattern allows", s_why);
                refused += 1u;
            }
        }
    }
    TEST_ASSERT_TRUE(refused > COUNT_OF(s_tails));
}

void test_a_pattern_with_no_cell_says_so(void)
{
    cli_unity_pool_filled(g_checks_owner);
    const int read = read_why("a", "");
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(0, read);
    CLI_TEST_ASSERT_CONTAINS("the cells cannot meet it", s_why);
}

void test_a_name_can_have_a_dollar_and_a_character_past_ascii(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, read_why("(?<$\xc3\xa9_1>a)\\k<$\xc3\xa9_1>", ""), s_why);
    TEST_ASSERT_EQUAL_UINT(1u, s_regexp.groups);
}
