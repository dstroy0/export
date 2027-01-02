// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_regexp_walk.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/export/includes/text/regexp/regexp_walk.c
//
// The cases are characters, classes and quantifiers, anchors and boundaries, alternation, groups and their names. Then
// come lookahead and lookbehind, laziness, backreferences, case, and the properties of Unicode under the u flag. The
// last are the syntax that the reader refuses, a string of any length, and a pattern that goes too deep. Each case runs
// on the thread of the program, whose stack has room for more than a match can use
#include "text/regexp/regexp.h"
#include "utils/test/support/suite.h"

static const char s_string[] = "\"(?:[^\"\\\\]|\\\\.)*\"";

static const char s_keyed[] = "\"(?:[^\"\\\\]|\\\\.)*\"(?=\\s*:)";

static RegexpWorkState s_work_state;

static Regexp s_regexp;

static unsigned int s_characters[1u << 18u];

static unsigned long long s_offset[(1u << 18u) + 1u];

static RegexpSpan s_groups[REGEXP_GROUPS + 1u];

static char s_text[1u << 18u];

static char s_found[1u << 18u];

// `source` with `flags` read: 1, or 0 where the reader refuses it
static int pattern_read(const char *source, const char *flags)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = &s_regexp, .work_state = &s_work_state);
    return EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &s_regexp, .source = source, .flags = flags,
                      .err_msg = &err_msg);
}

// `text` decoded into s_characters, the byte each character starts at into s_offset: the count of characters
static unsigned long long characters_of(const char *text)
{
    const unsigned long long size = CLI_UNITY_LENGTH(text);
    const unsigned long long count =
        EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = text, .size = size, .characters = s_characters,
                   .capacity_u64 = EMBED_SIZEOF(s_characters) / EMBED_SIZEOF(s_characters[0]));
    unsigned long long character = 0ULL;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        if ((((unsigned char)text[at]) & 0xc0u) != 0x80u)
        {
            s_offset[character] = at;
            character += 1ULL;
        }
    }
    s_offset[count] = size;
    return count;
}

// the match of `source` with `flags` at character `from` of `text`, into s_found: 1 with the characters it uses in
// `taken`, or 0 where none matches
static int matched_at(const char *source, const char *flags, const char *text, unsigned long long from,
                      unsigned long long *taken)
{
    const unsigned long long count = characters_of(text);
    if (!pattern_read(source, flags) ||
        !EMBED_CALL(regexp_text_u_32s.match_into, RegexpTextU32sCfg, .regexp = &s_regexp, .text_u32s = s_characters,
                    .length = count, .at = from, .groups = s_groups))
    {
        return 0;
    }
    const unsigned long long start = s_offset[s_groups[0].from];
    const unsigned long long end = s_offset[s_groups[0].to];
    memor.cpy(&(MemoriaCfg){.dst = s_found, .src = text + start, .bytes = end - start});
    s_found[end - start] = '\0';
    *taken = s_groups[0].to - s_groups[0].from;
    return 1;
}

// the match of `source` with `flags` at character `from` of `text` is `wanted`
static void assert_match(const char *wanted, const char *source, const char *flags, const char *text,
                         unsigned long long from)
{
    unsigned long long taken = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(matched_at(source, flags, text, from, &taken), source);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(wanted, s_found, source);
}

// `source` with `flags` does not match at character `from` of `text`
static void assert_no_match(const char *source, const char *flags, const char *text, unsigned long long from)
{
    unsigned long long taken = 0ULL;
    TEST_ASSERT_FALSE_MESSAGE(matched_at(source, flags, text, from, &taken), source);
}

// each group of `source`'s match at the start of `text`, joined by `|`, `-` for one that took no part, is `wanted`
static void assert_groups(const char *wanted, const char *source, const char *text)
{
    const unsigned long long count = characters_of(text);
    char out[256];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    TEST_ASSERT_TRUE(pattern_read(source, ""));
    TEST_ASSERT_TRUE(EMBED_CALL(regexp_text_u_32s.match_into, RegexpTextU32sCfg, .regexp = &s_regexp,
                                .text_u32s = s_characters, .length = count, .at = 0ULL, .groups = s_groups));
    for (unsigned int group = 0u; group <= s_regexp.groups; group += 1u)
    {
        mmgr_line_put(&line, (group > 0u) ? "|" : "");
        if (s_groups[group].set)
        {
            const unsigned long long start = s_offset[s_groups[group].from];
            mmgr_line_put_n(&line, text + start, s_offset[s_groups[group].to] - start);
        }
        else
        {
            mmgr_line_ch(&line, '-');
        }
    }
    CLI_TEST_ASSERT_TEXT(wanted, out, line.at);
}

// `count` characters a and the string `after` into s_text
static void run_written(unsigned int count, const char *after)
{
    memor.set(&(MemoriaCfg){.dst = s_text, .val = 'a', .bytes = count});
    memor.cpy(&(MemoriaCfg){.dst = s_text + count, .src = after, .bytes = CLI_UNITY_LENGTH(after) + 1ULL});
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// whether the ASCII byte `byte` is among the first characters `first`
static int first_has(const RegexpFirst *first, unsigned char byte)
{
    return (int)((first->ascii_set[byte >> 6u] >> (byte & 63u)) & 1ULL);
}

// the repeat node of the pattern read whose child is of `child_type`, REGEXP_NONE where none is
static unsigned int repeat_found(unsigned int child_type)
{
    for (unsigned int at = 0u; at < s_regexp.nodes; at += 1u)
    {
        if ((s_regexp.node[at].type == REGEXP_REPEAT) && (s_regexp.node[s_regexp.node[at].child].type == child_type))
        {
            return at;
        }
    }
    return REGEXP_NONE;
}

void test_a_digit_class_repeats(void)
{
    assert_match("123", "\\d+", "", "123abc", 0ULL);
}

void test_a_repeat_goes_past_a_character_outside_ascii(void)
{
    assert_match("ab\xc3\xa9"
                 "cd",
                 "[a-z\xc3\xa9]+", "",
                 "ab\xc3\xa9"
                 "cd1",
                 0ULL);
    assert_match("ab", "[a-z]+", "",
                 "ab\xc3\xa9"
                 "cd",
                 0ULL);
    assert_match("\xc3\xa9"
                 "a\xc3\xa9"
                 "b",
                 "[^,]{2,4}", "",
                 "\xc3\xa9"
                 "a\xc3\xa9"
                 "bcd",
                 0ULL);
    assert_match("aaaa", "a{2,4}", "", "aaaaaa", 0ULL);
    assert_match("aaa", "a*", "", "aaa", 0ULL);
    assert_match("", "a*", "", "baa", 0ULL);
    assert_match("ab\xc3\xa9"
                 "c",
                 "[^,]+c", "",
                 "ab\xc3\xa9"
                 "cd",
                 0ULL);
    assert_no_match("a{3,}", "",
                    "aa\xc3\xa9"
                    "a",
                    0ULL);
}

void test_a_set_of_ranges_and_a_word_class(void)
{
    assert_match("abc_1$", "[a-z_][\\w$]*", "", "abc_1$ x", 0ULL);
}

void test_a_negated_set_with_escapes(void)
{
    assert_match("ab", "[^\\]\\\\]+", "", "ab\\]", 0ULL);
}

void test_a_hexadecimal_number_with_a_suffix(void)
{
    assert_match("0xFFul", "0[xX][\\da-fA-F_]+[uUlLzZ]*", "", "0xFFul;", 0ULL);
}

void test_a_bounded_repeat_ends_at_a_boundary(void)
{
    assert_match("#fff", "#[\\da-fA-F]{3,8}\\b", "", "#fff;", 0ULL);
}

void test_a_bounded_repeat_with_no_boundary_does_not_match(void)
{
    assert_no_match("#[\\da-fA-F]{3,8}\\b", "", "#ffg", 0ULL);
}

void test_an_exact_repeat(void)
{
    assert_match("aa", "a{2}", "", "aaa", 0ULL);
}

void test_an_open_repeat(void)
{
    assert_match("aaaa", "a{2,}", "", "aaaa", 0ULL);
}

void test_a_brace_with_no_least_is_literal(void)
{
    assert_match("a{,2}", "a{,2}", "", "a{,2}", 0ULL);
}

void test_an_escaped_dot_is_a_dot(void)
{
    assert_no_match("\\.", "", "x", 0ULL);
}

void test_a_dot_stops_at_a_line_end(void)
{
    assert_match("ab", ".*", "", "ab\ncd", 0ULL);
}

void test_hexadecimal_and_code_point_escapes(void)
{
    assert_match("ABC", "A\\x42\\u{43}", "", "ABC", 0ULL);
    // U+04AF, with a digit of each kind
    assert_match("\xD2\xAF", "\\u{4aF}", "", "\xD2\xAF", 0ULL);
}

void test_a_match_is_sticky_at_its_position(void)
{
    assert_match("word", "\\w+", "", "  word", 2ULL);
}

void test_a_match_does_not_search_ahead(void)
{
    assert_no_match("\\w+", "", "  word", 0ULL);
}

void test_a_start_anchor_at_the_start(void)
{
    assert_match("  :label", "^\\s*:\\w+", "", "  :label", 0ULL);
}

void test_a_start_anchor_past_the_start_does_not_match(void)
{
    assert_no_match("^:\\w+", "", "x:label", 1ULL);
}

void test_an_end_anchor_at_the_end(void)
{
    assert_match("// note", "\\/\\/.*$", "", "a // note", 2ULL);
}

void test_an_end_anchor_alone_matches_nothing_at_the_end(void)
{
    assert_match("", "$", "", "ab", 2ULL);
}

void test_word_boundaries_around_a_word(void)
{
    assert_match("if", "\\bif\\b", "", "if(", 0ULL);
}

void test_word_boundaries_inside_a_longer_word_do_not_match(void)
{
    assert_no_match("\\bif\\b", "", "iff", 0ULL);
}

void test_optional_groups_read_a_number(void)
{
    assert_match("3.25e-4", "(?:\\d[\\d_']*)?\\.?\\d[\\d_']*(?:[eE][\\-+]?\\d+)?", "", "3.25e-4 ", 0ULL);
}

void test_a_lookahead_that_holds(void)
{
    assert_match("color", "[\\w-]+(?=\\s*:)", "", "color : red", 0ULL);
}

void test_a_lookahead_that_fails(void)
{
    assert_no_match("[\\w-]+(?=\\s*:)", "", "color red", 0ULL);
}

void test_a_negative_lookahead_backs_off(void)
{
    assert_match("cal", "\\w+(?!\\()", "", "call(", 0ULL);
}

void test_the_first_alternative_wins(void)
{
    assert_match("cat", "cat|category", "", "category", 0ULL);
}

void test_a_lazy_repeat_stops_early(void)
{
    assert_match("<a>", "<.*?>", "", "<a><b>", 0ULL);
}

void test_a_greedy_repeat_runs_far(void)
{
    assert_match("<a><b>", "<.*>", "", "<a><b>", 0ULL);
}

void test_a_repeated_group(void)
{
    assert_match("abab", "(ab)+", "", "ababx", 0ULL);
}

void test_groups_backtrack_to_a_whole_match(void)
{
    assert_match("abcd", "(a|ab)(c|bcd)(d*)", "", "abcd", 0ULL);
}

void test_a_repeated_repeat_ends(void)
{
    assert_match("aaab", "(a*)*b", "", "aaab", 0ULL);
}

void test_a_repeat_of_nothing_ends(void)
{
    assert_match("", "(x?)+$", "", "", 0ULL);
}

void test_an_empty_set_matches_nothing(void)
{
    assert_no_match("[]a", "", "a", 0ULL);
}

void test_a_negated_empty_set_matches_anything(void)
{
    assert_match("a]b", "[^]+", "", "a]b", 0ULL);
}

void test_each_group_reads_its_part(void)
{
    assert_groups("one two|one|two", "(\\w+)\\s(\\w+)", "one two");
}

void test_a_group_that_took_no_part_is_not_set(void)
{
    assert_groups("b|-|b", "(a)|(b)", "b");
}

void test_a_backreference_with_two_groups(void)
{
    assert_match("r\"-(x)-\"", "[rR](['\"])(-*)[\\[({].*?[\\])}]\\2\\1", "", "r\"-(x)-\" tail", 0ULL);
}

void test_a_backreference_to_the_opening_quote(void)
{
    assert_match("'a\"b'", "(['\"]).*?\\1", "", "'a\"b' c", 0ULL);
}

void test_the_case_flag_folds_a_literal(void)
{
    assert_match("SELECT", "select", "i", "SELECT x", 0ULL);
}

void test_the_case_flag_folds_a_range(void)
{
    assert_match("MiXed", "[a-z]+", "i", "MiXed1", 0ULL);
}

void test_a_lookbehind_that_holds(void)
{
    assert_match("b", "(?<=a)b", "", "ab", 1ULL);
    assert_no_match("(?<=a)b", "", "cb", 1ULL);
    assert_no_match("(?<=a)b", "", "b", 0ULL);
}

void test_a_negative_lookbehind(void)
{
    assert_match("b", "(?<!a)b", "", "cb", 1ULL);
    assert_match("b", "(?<!a)b", "", "b", 0ULL);
    assert_no_match("(?<!a)b", "", "ab", 1ULL);
}

void test_a_lookbehind_reads_a_sequence_in_its_order(void)
{
    assert_match("7", "(?<=map_)\\d", "", "map_7", 4ULL);
    assert_no_match("(?<=map_)\\d", "", "_pam7", 4ULL);
    assert_match("7", "(?<=^(?:map|room)_\\d*)\\d", "", "room_127", 7ULL);
    assert_no_match("(?<=^(?:map|room)_\\d*)\\d", "", "rooms_127", 8ULL);
}

void test_a_lookbehind_repeats_a_group(void)
{
    assert_match("!", "(?<=^(?:ab|c){3})!", "", "abcab!", 5ULL);
    assert_no_match("(?<=^(?:ab|c){3})!", "", "abab!", 4ULL);
    assert_match("!", "(?<=^(a|bc)+?)!", "", "abca!", 4ULL);
}

void test_a_lookbehind_stops_at_a_boundary(void)
{
    assert_match("x", "(?<=\\b\\w{2})x", "", "a bcx", 4ULL);
    assert_no_match("(?<=\\b\\w{2})x", "", "abcx", 3ULL);
}

// the captures of a lookbehind go from its end to its start, as in JavaScript: the last group takes the most
void test_a_lookbehind_takes_its_groups_from_its_end(void)
{
    assert_match("!", "(?<=(\\d+)(\\d+))!", "", "1053!", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_groups[1].from);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_groups[1].to);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_groups[2].from);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_groups[2].to);
}

void test_a_backreference_in_a_lookbehind(void)
{
    // the walk goes back, and thus it takes the group on the right of the number before the number
    assert_match("!", "(?<=\\1(ab))!", "", "abab!", 4ULL);
    assert_no_match("(?<=\\1(ab))!", "", "cbab!", 4ULL);
    assert_no_match("(?<=\\1(ab))!", "", "bab!", 3ULL);
}

void test_a_lookahead_in_a_lookbehind_looks_ahead(void)
{
    assert_match("c", "(?<=a(?=bc)b)c", "", "abc", 2ULL);
    assert_no_match("(?<=a(?=bd)b)c", "", "abc", 2ULL);
    assert_match("a", "a(?=b(?<=ab)c)", "", "abc", 0ULL);
}

void test_a_lookbehind_over_a_long_line_ends(void)
{
    run_written(100000u, "b");
    unsigned long long taken = 0ULL;
    TEST_ASSERT_TRUE(matched_at("(?<=^a*)b", "", s_text, 100000ULL, &taken));
    TEST_ASSERT_FALSE(matched_at("(?<=c)b", "", s_text, 100000ULL, &taken));
}

void test_named_groups_have_the_number_of_their_place(void)
{
    assert_groups("map_3_4|3|4", "map_(?<x>\\d+)_(?P<y>\\d+)", "map_3_4.tmx");
    assert_groups("abc|a|b|c", "(a)(?'mid'b)(c)", "abc");
}

void test_a_backreference_to_a_name(void)
{
    assert_match("'a\"b'", "(?<quote>['\"]).*?\\k<quote>", "", "'a\"b' c", 0ULL);
    assert_match("abab", "(?<two>ab)\\k{two}", "", "abab", 0ULL);
    assert_match("abab", "(?P<two>ab)(?P=two)", "", "abab", 0ULL);
    assert_match("abab", "(?'two'ab)\\k'two'", "", "abab", 0ULL);
    // a name can come before its group, which took no part there
    assert_match("ab", "\\k<late>a(?<late>b)", "", "ab", 0ULL);
}

void test_with_no_case_flag_case_matters(void)
{
    assert_no_match("select", "", "SELECT", 0ULL);
}

void test_character_and_number_properties_under_the_u_flag(void)
{
    assert_match("\xCE\xB1\xCE\xB2_1'", "[\\p{L}_][\\p{L}\\p{N}_']*", "u", "\xCE\xB1\xCE\xB2_1' x", 0ULL);
}

void test_a_negated_property(void)
{
    assert_match("ab", "\\P{N}+", "u", "ab3", 0ULL);
}

void test_case_properties(void)
{
    assert_match("\xC3\x8Atre", "\\p{Lu}\\p{Ll}+", "u", "\xC3\x8Atre!", 0ULL);
}

void test_with_no_u_flag_a_property_is_literal(void)
{
    assert_match("p{L}", "\\p{L}", "", "p{L}", 0ULL);
}

void test_a_string_with_escapes_matches(void)
{
    assert_match("\"a\\\"b\\\\\"", s_string, "", "\"a\\\"b\\\\\" rest", 0ULL);
}

void test_a_string_followed_by_a_colon_is_a_key(void)
{
    assert_match("\"key\"", s_keyed, "", "\"key\" : 1", 0ULL);
}

void test_a_string_with_no_colon_is_not_a_key(void)
{
    assert_no_match(s_keyed, "", "\"value\", 1", 0ULL);
}

void test_a_string_of_any_length_is_taken_a_pass_at_a_time(void)
{
    unsigned long long taken = 0ULL;
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_ch(&line, '"');
    for (unsigned int at = 0u; at < 200000u; at += 1u)
    {
        mmgr_line_ch(&line, ((at % 997u) == 0u) ? '\\' : 'x');
    }
    mmgr_line_put(&line, "\", next");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(matched_at(s_string, "", s_text, 0ULL, &taken));
    TEST_ASSERT_EQUAL_UINT64(200002ULL, taken);
}

void test_a_repetition_a_pass_at_a_time_matches_as_backtracking_does(void)
{
    assert_match("ababc", "(?:ab|c)*", "", "ababcx", 0ULL);
    assert_match("abc", "(?:ab|c)+?c", "", "abcc", 0ULL);
    assert_match("abab", "(?:ab|c){2}", "", "ababab", 0ULL);
    assert_match("ababcc", "(?:ab|c){2,3}c", "", "ababcc", 0ULL);
    assert_match("ababcde", "(?:ab|cd)*e", "", "ababcde", 0ULL);
    assert_no_match("(?:ab|cd)+", "", "ac", 0ULL);
    assert_match("aba", "(?:ab|a)*", "", "aba", 0ULL);
    assert_match("AbA", "(?:a|b)+", "i", "AbAc", 0ULL);
    assert_match("1x2", "(?:\\d|x)+", "", "1x2y", 0ULL);
}

void test_a_repetition_that_goes_too_deep_gives_up(void)
{
    unsigned long long taken = 0ULL;
    run_written(100000u, "!");
    TEST_ASSERT_FALSE(matched_at("(?:a|ab)*!", "", s_text, 0ULL, &taken));
}

void test_a_repetition_inside_its_stack_matches(void)
{
    unsigned long long taken = 0ULL;
    run_written(20u, "!");
    TEST_ASSERT_TRUE(matched_at("(?:a|ab)*!", "", s_text, 0ULL, &taken));
    TEST_ASSERT_EQUAL_UINT64(21ULL, taken);
}

void test_a_runaway_pattern_gives_up(void)
{
    unsigned long long taken = 0ULL;
    run_written(40u, "!");
    TEST_ASSERT_FALSE(matched_at("(a|aa)+$", "", s_text, 0ULL, &taken));
}

// whether the first repeat over a node of `type` can have `character` after it
static int rest_has(unsigned int type, unsigned char character)
{
    const RegexpNode *const node = &s_regexp.node[repeat_found(type)];
    return !node->ascii_known || (((node->ascii_set[character / 64u] >> (character % 64u)) & 1ULL) != 0ULL);
}

void test_a_repeat_has_the_characters_that_its_rest_can_start_with(void)
{
    TEST_ASSERT_TRUE(pattern_read("[a-z]*(?=\\s*\\()", ""));
    TEST_ASSERT_TRUE(rest_has(REGEXP_CLASS, (unsigned char)'('));
    TEST_ASSERT_TRUE(rest_has(REGEXP_CLASS, (unsigned char)' '));
    TEST_ASSERT_FALSE(rest_has(REGEXP_CLASS, (unsigned char)'a'));
    // out of a group, and past a part that can take nothing
    TEST_ASSERT_TRUE(pattern_read("([a-z]*)b?(?:c|d)", ""));
    TEST_ASSERT_TRUE(rest_has(REGEXP_CLASS, (unsigned char)'b'));
    TEST_ASSERT_TRUE(rest_has(REGEXP_CLASS, (unsigned char)'d'));
    TEST_ASSERT_FALSE(rest_has(REGEXP_CLASS, (unsigned char)'e'));
    // the next pass of a repeat outside it can follow
    TEST_ASSERT_TRUE(pattern_read("(?:x[a-z]*)*;", ""));
    TEST_ASSERT_TRUE(rest_has(REGEXP_CLASS, (unsigned char)'x'));
    TEST_ASSERT_TRUE(rest_has(REGEXP_CLASS, (unsigned char)';'));
    TEST_ASSERT_FALSE(rest_has(REGEXP_CLASS, (unsigned char)'y'));
    // a refused character, the end of the text, the end of a match, and a lookbehind
    TEST_ASSERT_TRUE(pattern_read("[a-z]*(?!b)", ""));
    TEST_ASSERT_FALSE(rest_has(REGEXP_CLASS, (unsigned char)'b'));
    TEST_ASSERT_TRUE(rest_has(REGEXP_CLASS, (unsigned char)'c'));
    TEST_ASSERT_TRUE(pattern_read("[a-z]*$", ""));
    TEST_ASSERT_FALSE(rest_has(REGEXP_CLASS, (unsigned char)'c'));
    TEST_ASSERT_TRUE(pattern_read("[a-z]*", ""));
    TEST_ASSERT_TRUE(rest_has(REGEXP_CLASS, (unsigned char)'c'));
    TEST_ASSERT_TRUE(pattern_read("(?<=b[a-z]*)c", ""));
    TEST_ASSERT_TRUE(rest_has(REGEXP_CLASS, (unsigned char)'a'));
}

void test_a_match_that_skips_the_lengths_of_a_repeat_is_the_match_of_a_walk_of_each(void)
{
    static const char *const s_sources[] = {"[ab]+(?=\\s*\\()",
                                            "([ab]*)(b)",
                                            "([ab]*?)(b)(\\s*)$",
                                            "(\\s+)(?=(?!(?:a|b )\\b)[ab]+(?:\\s+|\\s*\\(+\\s*))",
                                            "(^\\s*\\(\\s*)(a+)(b?)",
                                            "(?:(a*)(b*))*\\(",
                                            "(?:a+|\\s*b)*(\\(|$)",
                                            "([ab]+)\\s*\\1",
                                            "(a*)(?!b)(.?)",
                                            "(a*)(?!b\\()(.?)",
                                            "(a*)(?!(b))(.*)",
                                            "(?<=a*)(b+)(?=\\s|$)",
                                            "(?<!a )(b*)(a|\\()",
                                            "\\w+\\b(\\s*)(?:$|\\()",
                                            "(a{0,2})(a{1,3})(b|$)",
                                            "((?:ab?)+)(b|\\()",
                                            "((?:ab?)+?)(b|\\()",
                                            "((?:a|ab)*)(b*)$",
                                            "(\\s*)(?:|a)(b)",
                                            "([^(]*)[^ab(]",
                                            "(.*)(?:a|b)(.*)\\(",
                                            "(A*)([^a]*)B",
                                            "(a*)(?=(a*))(\\2)(.)",
                                            "((a*)*)(b)",
                                            "\\D*(?=\\W)"};
    static const char s_alphabet[] = {'a', 'b', ' ', '(', '\xc3'};
    for (unsigned int source = 0u; source < (EMBED_SIZEOF(s_sources) / EMBED_SIZEOF(s_sources[0])); source += 1u)
    {
        static RegexpNode s_walked[REGEXP_NODES];
        TEST_ASSERT_TRUE_MESSAGE(pattern_read(s_sources[source], "i"), s_sources[source]);
        memor.cpy(
            &(MemoriaCfg){.dst = s_walked, .src = s_regexp.node, .bytes = s_regexp.nodes * EMBED_SIZEOF(s_walked[0])});
        for (unsigned int node = 0u; node < s_regexp.nodes; node += 1u)
        {
            s_walked[node].ascii_known = (s_walked[node].type != REGEXP_REPEAT) && s_walked[node].ascii_known;
        }
        Regexp walked = s_regexp;
        walked.node = s_walked;
        // each text of six characters of the alphabet, and each start in it, the end too. A start past the first gives
        // the shorter texts
        for (unsigned int text = 0u; text < 15625u; text += 1u)
        {
            unsigned int characters[6];
            unsigned int left = text;
            for (unsigned int at = 0u; at < 6u; at += 1u)
            {
                const unsigned char byte = (unsigned char)s_alphabet[left % 5u];
                characters[at] = (byte < 128u) ? byte : 0xe9u;
                left /= 5u;
            }
            for (unsigned long long at = 0ULL; at <= 6ULL; at += 1ULL)
            {
                RegexpSpan skips[REGEXP_GROUPS + 1u] = {{0ULL, 0ULL, 0}};
                RegexpSpan walks[REGEXP_GROUPS + 1u] = {{0ULL, 0ULL, 0}};
                const int skip = EMBED_CALL(regexp_text_u_32s.match_into, RegexpTextU32sCfg, .regexp = &s_regexp,
                                            .text_u32s = characters, .length = 6ULL, .at = at, .groups = skips);
                const int walk = EMBED_CALL(regexp_text_u_32s.match_into, RegexpTextU32sCfg, .regexp = &walked,
                                            .text_u32s = characters, .length = 6ULL, .at = at, .groups = walks);
                TEST_ASSERT_EQUAL_INT_MESSAGE(walk, skip, s_sources[source]);
                for (unsigned int group = 0u; walk && (group <= s_regexp.groups); group += 1u)
                {
                    TEST_ASSERT_EQUAL_INT_MESSAGE(walks[group].set, skips[group].set, s_sources[source]);
                    TEST_ASSERT_EQUAL_UINT64_MESSAGE(walks[group].from, skips[group].from, s_sources[source]);
                    TEST_ASSERT_EQUAL_UINT64_MESSAGE(walks[group].to, skips[group].to, s_sources[source]);
                }
            }
        }
    }
}

void test_a_patterns_first_characters_are_read_at_its_root_and_a_plain_run_takes_the_text_one_way(void)
{
    TEST_ASSERT_TRUE(pattern_read("[ab]c", ""));
    const RegexpFirst first =
        EMBED_CALL(regexp_index.first_get, RegexpIndexCfg, .regexp = &s_regexp, .index = s_regexp.root);
    TEST_ASSERT_TRUE(first_has(&first, (unsigned char)'a'));
    TEST_ASSERT_TRUE(first_has(&first, (unsigned char)'b'));
    TEST_ASSERT_FALSE(first_has(&first, (unsigned char)'c'));
    TEST_ASSERT_FALSE(first.empty);
    TEST_ASSERT_TRUE(EMBED_CALL(regexp_index.one_way, RegexpIndexCfg, .regexp = &s_regexp, .index = s_regexp.root));
    // a character node leaves every character outside ASCII to the match
    TEST_ASSERT_TRUE(first.other);
    TEST_ASSERT_TRUE(pattern_read("a*", ""));
    const RegexpFirst any =
        EMBED_CALL(regexp_index.first_get, RegexpIndexCfg, .regexp = &s_regexp, .index = s_regexp.root);
    TEST_ASSERT_TRUE(first_has(&any, (unsigned char)'a'));
    TEST_ASSERT_TRUE(any.empty);
    // a repeat of one character takes the text one way; a repeat of a group that repeats does not
    unsigned int repeat = repeat_found(REGEXP_CHAR);
    TEST_ASSERT_NOT_EQUAL(REGEXP_NONE, repeat);
    TEST_ASSERT_TRUE(
        EMBED_CALL(regexp_index.one_way, RegexpIndexCfg, .regexp = &s_regexp, .index = s_regexp.node[repeat].child));
    TEST_ASSERT_TRUE(s_regexp.node[repeat].one_way);
    TEST_ASSERT_TRUE(pattern_read("(a*)+", ""));
    repeat = repeat_found(REGEXP_GROUP);
    TEST_ASSERT_NOT_EQUAL(REGEXP_NONE, repeat);
    TEST_ASSERT_FALSE(
        EMBED_CALL(regexp_index.one_way, RegexpIndexCfg, .regexp = &s_regexp, .index = s_regexp.node[repeat].child));
    TEST_ASSERT_FALSE(s_regexp.node[repeat].one_way);
}

#define COUNT_OF(array_) (sizeof(array_) / sizeof((array_)[0]))

// a pattern, its flags, a text, and the match at the start of the text, EMBED_NULL for none
typedef struct
{
    const char *source;
    const char *flags;
    const char *text;
    const char *wanted;
} PatternRow;

static void rows_checked(const PatternRow *rows, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (rows[at].wanted != EMBED_NULL)
        {
            assert_match(rows[at].wanted, rows[at].source, rows[at].flags, rows[at].text, 0ULL);
        }
        else
        {
            assert_no_match(rows[at].source, rows[at].flags, rows[at].text, 0ULL);
        }
    }
}

void test_each_escape_is_its_character(void)
{
    static const PatternRow s_rows[] = {{"\\x4a\\x4A\\x4f", "", "JJO", "JJO"},
                                        {"\\xzz", "", "xzz", "xzz"},
                                        {"\\x4", "", "x4", "x4"},
                                        {"\\u0041\\u00e9", "", "A\xc3\xa9", "A\xc3\xa9"},
                                        {"\\u20aC", "", "\xe2\x82\xac", "\xe2\x82\xac"},
                                        {"\\ud800", "", "u", "u"},
                                        {"\\udfffx", "", "ux", "ux"},
                                        {"\\ue000", "", "\xee\x80\x80", "\xee\x80\x80"},
                                        {"\\u12", "", "u12", "u12"},
                                        {"\\u{1F600}", "", "\xf0\x9f\x98\x80", "\xf0\x9f\x98\x80"},
                                        {"\\u{1f600}", "", "\xf0\x9f\x98\x80", "\xf0\x9f\x98\x80"},
                                        {"\\u{110000}", "", "u", "u"},
                                        {"\\u{d800}", "", "u", "u"},
                                        {"\\u{dfff}", "", "u", "u"},
                                        {"\\u{e000}", "", "\xee\x80\x80", "\xee\x80\x80"},
                                        {"\\u{}", "", "u", "u"},
                                        {"\\u{0000041}", "", "u", "u"},
                                        {"\\cA\\cz", "", "\x01\x1a", "\x01\x1a"},
                                        {"\\t\\n\\r\\f\\v", "", "\t\n\r\x0c\x0b", "\t\n\r\x0c\x0b"},
                                        {"[\\b]", "", "\x08", "\x08"},
                                        {"\\.\\-", "", ".-", ".-"},
                                        {"[a-\\d]+", "", "a-5b", "a-5"},
                                        {"[a-]+", "", "a-b", "a-"},
                                        {"[\\w-]+", "", "a-b c", "a-b"},
                                        {"[+--]+", "", "+,-.", "+,-"},
                                        {"[a-\\x63]+", "", "abcd", "abc"},
                                        {"a\\Bb", "", "ab", "ab"},
                                        {"a\\B", "", "a", EMBED_NULL},
                                        {"\\P{L}+", "u", "12a", "12"}};
    rows_checked(s_rows, COUNT_OF(s_rows));
}

void test_a_brace_that_opens_no_quantifier_is_a_character(void)
{
    static const PatternRow s_rows[] = {{"a{", "", "a{", "a{"},
                                        {"a{2", "", "a{2", "a{2"},
                                        {"a{2,3", "", "a{2,3", "a{2,3"},
                                        {"a{2,", "", "a{2,", "a{2,"},
                                        {"a{2,x}", "", "a{2,x}", "a{2,x}"},
                                        {"a{1,2}", "", "aaa", "aa"},
                                        {"a{1,2}?", "", "aaa", "a"},
                                        {"a{4294967295}", "", "aaa", EMBED_NULL},
                                        {"a{18446744073709551617}", "", "aaa", EMBED_NULL},
                                        {"a{0,18446744073709551617}", "", "aaa", "aaa"}};
    rows_checked(s_rows, COUNT_OF(s_rows));
}

void test_a_fold_takes_the_small_and_the_capital_of_each_alphabet(void)
{
    static const PatternRow s_rows[] = {{"\xc3\xa9", "i", "\xc3\x89", "\xc3\x89"},
                                        {"\xc4\x80", "i", "\xc4\x81", "\xc4\x81"},
                                        {"\xc4\xb9", "i", "\xc4\xba", "\xc4\xba"},
                                        {"\xd0\x96", "i", "\xd0\xb6", "\xd0\xb6"},
                                        {"\xc5\xb8", "i", "\xc3\xbf", "\xc3\xbf"},
                                        {"\xc4\xb0", "i", "i", "i"},
                                        {"[\xc5\xb8]", "i", "\xc3\xbf", "\xc3\xbf"},
                                        {"[I]", "i", "\xc4\xb1", "\xc4\xb1"},
                                        {"[\xce\xa3]", "i", "\xcf\x82", "\xcf\x82"},
                                        {"[\xce\x9c]", "i", "\xc2\xb5", "\xc2\xb5"},
                                        {"[a-z]", "i", "Z", "Z"},
                                        {"[^a]", "i", "A", EMBED_NULL},
                                        {"\xc4\x81", "", "\xc4\x80", EMBED_NULL},
                                        {"\\p{Ll}+", "u",
                                         "\xc3\x9f\xc4\xb8\xc5\x89\xc2\xaa\xc2\xba"
                                         "A",
                                         "\xc3\x9f\xc4\xb8\xc5\x89\xc2\xaa\xc2\xba"},
                                        {"\\p{Ll}", "u", "\xe4\xb8\x80", EMBED_NULL},
                                        {"\\p{Lu}", "u", "\xc4\xb9", "\xc4\xb9"},
                                        {"\\p{L}", "u", "\xe4\xb8\x80", "\xe4\xb8\x80"},
                                        {"\\p{N}", "u", "\xe2\x85\xa0", "\xe2\x85\xa0"}};
    rows_checked(s_rows, COUNT_OF(s_rows));
}

void test_spaces_and_line_ends_past_ascii(void)
{
    static const PatternRow s_rows[] = {{"\\s+", "", "\xe2\x80\x83\xc2\xa0x", "\xe2\x80\x83\xc2\xa0"},
                                        {"\\S", "", "\xe2\x80\x8b", "\xe2\x80\x8b"},
                                        {"\\s", "", "\xc3\xa9", EMBED_NULL},
                                        {".+", "", "a\xe2\x80\xa8z", "a"},
                                        {".+", "", "a\xe2\x80\xa9z", "a"},
                                        {".+", "", "a\rz", "a"}};
    rows_checked(s_rows, COUNT_OF(s_rows));
}

void test_a_repeat_over_alternatives_takes_each_kind_of_start(void)
{
    static const PatternRow s_rows[] = {{"(?:.|\\n)*z", "", "a\nbz", "a\nbz"},
                                        {"(?:[\xc3\xa9]x|b)*", "", "\xc3\xa9xb", "\xc3\xa9xb"},
                                        {"(?:\xc3\xa9|\xc3\xaa)*", "", "\xc3\xa9\xc3\xaa", "\xc3\xa9\xc3\xaa"},
                                        {"(?:(?:a|b)|c)*", "", "abcd", "abc"},
                                        {"(?:(?:a|\xc3\xa9)|c)*", "",
                                         "a\xc3\xa9"
                                         "cd",
                                         "a\xc3\xa9"
                                         "c"},
                                        {"(?:(a)|b)*", "", "abac", "aba"},
                                        {"(?:(?:\\ba|b)|c)*", "", "abc", "abc"},
                                        {"(?:ab|ac)*", "", "abacad", "abac"},
                                        {"(?:12|13)*", "", "121314", "1213"},
                                        {"(?:\\d|x)*", "", "1x2y", "1x2"},
                                        {"(?:\\D|1)*", "", "a1b2", "a1b"},
                                        {"(?:\\w|-)*", "", "a-b c", "a-b"},
                                        {"(?:[^a]|a)*", "", "ba\xc3\xa9", "ba\xc3\xa9"},
                                        {"(?:a|b)*", "i", "aBAc", "aBA"},
                                        {"(?:1|b)*", "i", "1Bc", "1B"},
                                        {"(?:[a-c]|x)*", "", "abxd", "abx"},
                                        {"(?:[a-c]|1)*", "i", "aB1d", "aB1"},
                                        {"(?:(?:\xc3\xa9|a)|c)*", "",
                                         "a\xc3\xa9"
                                         "cd",
                                         "a\xc3\xa9"
                                         "c"},
                                        {"(?:\\ba|c)*", "", "acb", "ac"},
                                        {"(?:|a)*b", "", "aab", "aab"},
                                        {"(?!.)a", "", "a", EMBED_NULL},
                                        {"(?![ab])c", "", "c", "c"},
                                        {"(?!ab)a", "", "ac", "a"},
                                        {"\\2(a)", "", "a", "a"},
                                        {"(a)?\\1b", "", "b", "b"},
                                        {"a*(?=b)b", "", "aab", "aab"}};
    rows_checked(s_rows, COUNT_OF(s_rows));
}

// a text of 600 passes, past the ends that a match keeps on its stack
static const char *long_text(void)
{
    VerbaLinea line = mmgr_line_over(s_text, sizeof(s_text));
    for (unsigned int at = 0u; at < 600u; at += 1u)
    {
        mmgr_line_put(&line, "abc");
    }
    (void)mmgr_line_finish(&line);
    return s_text;
}

#if defined(__linux__)
static const char *s_swept_source;
static unsigned long long s_swept_taken;

static int swept_run(void)
{
    unsigned long long taken = 0ULL;
    return (!matched_at(s_swept_source, "", s_text, 0ULL, &taken) || (taken == s_swept_taken)) ? 0 : 1;
}
#endif

void test_many_passes_take_a_cell_and_a_refusal_is_no_match(void)
{
    unsigned long long taken = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, matched_at("(?:ab|c)*", "", long_text(), 0ULL, &taken));
    TEST_ASSERT_EQUAL_UINT64(1800ULL, taken);
#if defined(__linux__)
    s_swept_source = "(?:ab|c)*";
    s_swept_taken = 1800ULL;
    cli_unity_takes_swept(g_text_owner, swept_run);
    // the first repeat ends at its most passes and fills the stack, and the second one begins there
    s_swept_source = "(?:ab|c){255}(?:a|bc)*";
    s_swept_taken = 383ULL;
    TEST_ASSERT_EQUAL_INT(0, swept_run());
    cli_unity_takes_swept(g_text_owner, swept_run);
#endif
    // a text of more passes than a match has steps is no match, and the match ends
    memor.set(&(MemoriaCfg){.dst = s_text, .val = 'a', .bytes = sizeof(s_text) - 1u});
    s_text[sizeof(s_text) - 1u] = '\0';
    TEST_ASSERT_TRUE((sizeof(s_text) - 1u) > REGEXP_STEPS);
    TEST_ASSERT_EQUAL_INT(0, matched_at("(?:a|bb)*", "", s_text, 0ULL, &taken));
}
