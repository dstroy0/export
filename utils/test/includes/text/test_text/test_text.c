// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_text.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/text/text.c
//
// Its cases come from the first suite test_text_walks.
//
// test_text_walks.c: the scans over the bytes of a text give the answer of a scan of one byte at a time. They do so
// from every position and over every length around the width of a lane and of a word. They read nothing past their
// bounds
#include "embed_types.h"
#include "text/text.h"
#include "utils/test/support/suite.h"

#define WALK_BYTES 300u

static char s_text[WALK_BYTES + 1u];

static int byte_in_set(char byte, const char *set)
{
    // Explicit cast reads the byte as its code point. A byte of 0 is the set's terminator, which no set holds
    return (byte != '\0') &&
           (cellul.chr(&(CatenaFinitaCfg){.src = set, .cap = POOL_BYTES, .byte = (embed_u8)byte}) != EMBED_NULL);
}

// the text filled with a newline every `every` bytes, 0 for none. The scans of a word and of a lane turn on them
static void text_filled(unsigned int every)
{
    for (unsigned int at = 0u; at < WALK_BYTES; at += 1u)
    {
        s_text[at] = ((every != 0u) && ((at % every) == (every - 1u))) ? '\n' : ((at % 2u) != 0u) ? ' ' : 'x';
    }
    s_text[WALK_BYTES] = '\n';
}

// the four scans over `set` answer as a scan of one byte at a time, for every position and length
static void assert_scans_agree(const char *set, unsigned int every)
{
    text_filled(every);
    for (unsigned int size = 0u; size <= WALK_BYTES; size += (size < 80u) ? 1u : 37u)
    {
        for (unsigned int at = 0u; at <= size; at += (at < 80u) ? 1u : 29u)
        {
            unsigned int to = at;
            unsigned int end = at;
            unsigned int back = at;
            unsigned int back_end = at;
            while ((to < size) && !byte_in_set(s_text[to], set))
            {
                to += 1u;
            }
            while ((end < size) && byte_in_set(s_text[end], set))
            {
                end += 1u;
            }
            while ((back > 0u) && !byte_in_set(s_text[back - 1u], set))
            {
                back -= 1u;
            }
            while ((back_end > 0u) && byte_in_set(s_text[back_end - 1u], set))
            {
                back_end -= 1u;
            }
            TEST_ASSERT_EQUAL_UINT64(to, EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = s_text,
                                                    .at = at, .size = size, .set = set));
            TEST_ASSERT_EQUAL_UINT64(end, EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = s_text,
                                                     .at = at, .size = size, .set = set));
            TEST_ASSERT_EQUAL_UINT64(back, EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                                                      .text = s_text, .at = at, .set = set));
            TEST_ASSERT_EQUAL_UINT64(back_end, EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                                                          .text = s_text, .at = at, .set = set));
        }
    }
}

void setUp(void)
{
    cli_unity_begun();
    text_filled(0u);
}

void tearDown(void)
{
}

// `out` begun empty over `buffer`
static VerbaLinea begun(char *buffer, unsigned long long capacity)
{
    return mmgr_line_over(buffer, capacity);
}

void test_a_byte_the_text_does_not_contain_scans_to_each_end(void)
{
    assert_scans_agree("\n", 0u);
}

void test_one_byte_is_found_at_its_first_and_last_position(void)
{
    assert_scans_agree("\n", 7u);
}

void test_one_byte_is_found_end_a_lanes_width(void)
{
    assert_scans_agree("\n", 97u);
}

void test_a_set_of_two_scans_to_the_first_and_end_the_run(void)
{
    assert_scans_agree(" x", 7u);
}

void test_the_whitespace_set_agrees(void)
{
    assert_scans_agree(TEXT_WHITE, 31u);
}

void test_a_position_end_the_bound_stays_for_the_forward_scan(void)
{
    TEST_ASSERT_EQUAL_UINT64(9ULL, EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = s_text,
                                              .at = 9u, .size = 3u, .set = "x"));
}

void test_a_position_end_the_bound_stays_for_the_end_scan(void)
{
    TEST_ASSERT_EQUAL_UINT64(9ULL, EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = s_text,
                                              .at = 9u, .size = 3u, .set = "x"));
}

void test_a_line_stops_at_its_newline_and_cuts_before_its_carriage_return(void)
{
    const TextLine line =
        EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = "ab\r\ncd\n\ne\r", .at = 0ULL, .size = 11ULL);
    TEST_ASSERT_EQUAL_UINT64(3ULL, line.stop);
    TEST_ASSERT_EQUAL_UINT64(2ULL, line.cut);
    TEST_ASSERT_EQUAL_UINT64(4ULL, line.next);
}

void test_a_line_with_no_carriage_return_cuts_where_it_stops(void)
{
    const TextLine line =
        EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = "ab\r\ncd\n\ne\r", .at = 4ULL, .size = 11ULL);
    TEST_ASSERT_EQUAL_UINT64(6ULL, line.stop);
    TEST_ASSERT_EQUAL_UINT64(6ULL, line.cut);
    TEST_ASSERT_EQUAL_UINT64(7ULL, line.next);
}

void test_an_empty_line_has_no_characters(void)
{
    const TextLine line =
        EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = "ab\r\ncd\n\ne\r", .at = 7ULL, .size = 11ULL);
    TEST_ASSERT_EQUAL_UINT64(7ULL, line.stop);
    TEST_ASSERT_EQUAL_UINT64(7ULL, line.cut);
    TEST_ASSERT_EQUAL_UINT64(8ULL, line.next);
}

void test_a_last_line_with_no_newline_stops_at_the_end(void)
{
    const TextLine line =
        EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = "ab\r\ncd\n\ne\r", .at = 8ULL, .size = 11ULL);
    TEST_ASSERT_EQUAL_UINT64(11ULL, line.stop);
    TEST_ASSERT_EQUAL_UINT64(11ULL, line.cut);
    TEST_ASSERT_EQUAL_UINT64(11ULL, line.next);
}

void test_utf16_units_are_counted_across_words(void)
{
    // ten ASCII bytes past a word's width, then a two, a three and a four byte character: 10, 1, 1 and 2 units
    const char text[] = "abcdefghij\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80";
    TEST_ASSERT_EQUAL_UINT64(
        14ULL, EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = text, .size = EMBED_SIZEOF(text) - 1u));
    TEST_ASSERT_EQUAL_UINT64(10ULL, EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = text, .size = 10ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = text, .size = 0ULL));
}

void test_characters_are_counted_across_words(void)
{
    // ten ASCII characters past a word's width, then a two, a three and a four byte character
    const char text[] = "abcdefghij\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80";
    TEST_ASSERT_EQUAL_UINT64(
        13ULL, EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = text, .size = EMBED_SIZEOF(text) - 1u));
    TEST_ASSERT_EQUAL_UINT64(11ULL,
                             EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = text, .size = 12ULL));
}

void test_characters_are_alphabetic_or_alphanumeric_as_unicode_reads_them(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(text_table.alphabetic, TextCfg, .character = 'a'));
    TEST_ASSERT_TRUE(EMBED_CALL(text_table.alphabetic, TextCfg, .character = 0xE9u));
    TEST_ASSERT_FALSE(EMBED_CALL(text_table.alphabetic, TextCfg, .character = '7'));
    TEST_ASSERT_TRUE(EMBED_CALL(text_table.alphanumeric, TextCfg, .character = '7'));
    TEST_ASSERT_TRUE(EMBED_CALL(text_table.alphanumeric, TextCfg, .character = 0xE9u));
    TEST_ASSERT_FALSE(EMBED_CALL(text_table.alphanumeric, TextCfg, .character = ' '));
}

void test_a_text_is_written_marked_doubled_replaced_filled_lowered_swapped_and_unescaped(void)
{
    char buffer[64];
    VerbaLinea out = begun(buffer, EMBED_SIZEOF(buffer));
    EMBED_CALL(text_size_set.append_mark, TextSizeSetCfg, .text = "a'b", .set = "'", .mark = '\\', .out = &out);
    CLI_TEST_ASSERT_TEXT("a\\'b", buffer, out.at);
    out = begun(buffer, EMBED_SIZEOF(buffer));
    EMBED_CALL(text_size_set.append_marked_n, TextSizeSetCfg, .text = "a'b'c", .size = 3ULL, .set = "'", .mark = '\\',
               .out = &out);
    CLI_TEST_ASSERT_TEXT("a\\'b", buffer, out.at);
    out = begun(buffer, EMBED_SIZEOF(buffer));
    EMBED_CALL(text_set_table.append_double, TextSetCfg, .text = "it's", .set = "'", .out = &out);
    CLI_TEST_ASSERT_TEXT("it''s", buffer, out.at);
    out = begun(buffer, EMBED_SIZEOF(buffer));
    EMBED_CALL(text_set_table.append_replace, TextSetCfg, .text = "a-b_c", .set = "-_", .with = ".", .out = &out);
    CLI_TEST_ASSERT_TEXT("a.b.c", buffer, out.at);
    out = begun(buffer, EMBED_SIZEOF(buffer));
    EMBED_CALL(text_out_name.append_fill, TextOutNameCfg, .text = "x=<n>,<n>", .name = "<n>", .value = "7",
               .out = &out);
    CLI_TEST_ASSERT_TEXT("x=7,7", buffer, out.at);
    out = begun(buffer, EMBED_SIZEOF(buffer));
    EMBED_CALL(text_out_name.append_lower, TextOutNameCfg, .text = "AbC", .out = &out);
    CLI_TEST_ASSERT_TEXT("abc", buffer, out.at);
    out = begun(buffer, EMBED_SIZEOF(buffer));
    TEST_ASSERT_EQUAL_UINT64(5ULL, EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .text = "a.b.c",
                                              .from = '.', .to = '/', .out = &out));
    CLI_TEST_ASSERT_TEXT("a/b/c", buffer, out.at);
    out = begun(buffer, EMBED_SIZEOF(buffer));
    EMBED_CALL(text_size_set.append_unescaped, TextSizeSetCfg, .text = "a%20b%2Fc", .size = 9ULL, .out = &out);
    CLI_TEST_ASSERT_TEXT("a b/c", buffer, out.at);
    out = begun(buffer, EMBED_SIZEOF(buffer));
    EMBED_CALL(text_classes.append_save, TextClassesCfg, .text = "a b_c", .classes = TEXT_CHARACTERS | TEXT_DIGITS,
               .set = "_", .other = '-', .out = &out);
    CLI_TEST_ASSERT_TEXT("a-b_c", buffer, out.at);
}

void test_a_text_is_sorted_searched_trimmed_lowered_and_measured(void)
{
    unsigned long long at = 9ULL;
    unsigned long long length = 0ULL;
    unsigned long long end = 0ULL;
    char lowered[8];
    TEST_ASSERT_TRUE(EMBED_CALL(text_size_one.before_folded, TextSizeOneCfg, .one = "Apple", .size = 5ULL,
                                .other_pointer = "banana"));
    TEST_ASSERT_FALSE(EMBED_CALL(text_size_one.before_folded, TextSizeOneCfg, .one = "banana", .size = 6ULL,
                                 .other_pointer = "Apple"));
    TEST_ASSERT_TRUE(EMBED_CALL(text_size_at.find_last, TextSizeAtCfg, .text = "ab ab", .length_value = 5ULL,
                                .required = "ab", .size = 2ULL, .at_pointer = &at));
    TEST_ASSERT_EQUAL_UINT64(3ULL, at);
    TEST_ASSERT_FALSE(EMBED_CALL(text_size_at.find_last, TextSizeAtCfg, .text = "ab ab", .length_value = 5ULL,
                                 .required = "zz", .size = 2ULL, .at_pointer = &at));
    TEST_ASSERT_EQUAL_UINT(15u, EMBED_CALL(text_byte.hex_digit, TextByteCfg, .byte = 'f'));
    TEST_ASSERT_EQUAL_UINT(16u, EMBED_CALL(text_byte.hex_digit, TextByteCfg, .byte = 'G'));
    TEST_ASSERT_EQUAL_UINT64(2ULL,
                             EMBED_CALL(text_size_byte.trimmed_end, TextSizeByteCfg, .text = "ab  \n", .size = 5ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, EMBED_CALL(text_set_table.upto, TextSetCfg, .text = "abc=def", .set = "=:"));
    TEST_ASSERT_EQUAL_UINT64(3ULL, EMBED_CALL(text_out_capacity.lowered_into, TextOutCapacityCfg, .text = "AbC",
                                              .out_capacity = lowered, .capacity = EMBED_SIZEOF(lowered)));
    TEST_ASSERT_EQUAL_STRING("abc", lowered);
    // a room of 1 holds the end alone, and a room of 0 takes nothing
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(text_out_capacity.lowered_into, TextOutCapacityCfg, .text = "XyZ",
                                              .out_capacity = lowered, .capacity = 0ULL));
    TEST_ASSERT_EQUAL_STRING("abc", lowered);
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(text_out_capacity.lowered_into, TextOutCapacityCfg, .text = "XyZ",
                                              .out_capacity = lowered, .capacity = 1ULL));
    TEST_ASSERT_EQUAL_STRING("", lowered);
    TEST_ASSERT_EQUAL_UINT(0xE9u, EMBED_CALL(text_text_length.character_before, TextLengthCfg, .text = "a\xc3\xa9",
                                             .end_value = 3ULL, .length = &length));
    TEST_ASSERT_EQUAL_UINT64(2ULL, length);
    TEST_ASSERT_TRUE(EMBED_CALL(text_size_type.utf8_valid, TextSizeTypeCfg,
                                .text_bytes = (const unsigned char *)"a\xc3\xa9", .size = 3ULL));
    TEST_ASSERT_FALSE(EMBED_CALL(text_size_type.utf8_valid, TextSizeTypeCfg,
                                 .text_bytes = (const unsigned char *)"a\xc3", .size = 2ULL));
    // a quote at 2 runs to the quote that closes it. The backslash carries the quote after it
    TEST_ASSERT_TRUE(EMBED_CALL(text_at_size.quoted_end, TextAtSizeCfg, .text = "x 'a\\'b' y", .at = 2ULL,
                                .size = 10ULL, .end = &end));
    TEST_ASSERT_EQUAL_UINT64(8ULL, end);
    TEST_ASSERT_FALSE(
        EMBED_CALL(text_at_size.quoted_end, TextAtSizeCfg, .text = "x 'a' y", .at = 0ULL, .size = 7ULL, .end = &end));
}

void test_the_byte_of_a_utf16_unit_is_found_across_words(void)
{
    // ten ASCII bytes, then a two, a three and a four byte character. The units start at bytes 0 to 9, 10, 12 and 15.
    // The second unit of the four byte character is inside it. The byte of the next character is 19, the end
    const char text[] = "abcdefghij\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80";
    const unsigned long long size = EMBED_SIZEOF(text) - 1u;
    TEST_ASSERT_EQUAL_UINT64(0ULL,
                             EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = text, .size = size, .at = 0ULL));
    TEST_ASSERT_EQUAL_UINT64(9ULL,
                             EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = text, .size = size, .at = 9ULL));
    TEST_ASSERT_EQUAL_UINT64(
        10ULL, EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = text, .size = size, .at = 10ULL));
    TEST_ASSERT_EQUAL_UINT64(
        12ULL, EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = text, .size = size, .at = 11ULL));
    TEST_ASSERT_EQUAL_UINT64(
        15ULL, EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = text, .size = size, .at = 12ULL));
    TEST_ASSERT_EQUAL_UINT64(
        19ULL, EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = text, .size = size, .at = 14ULL));
    TEST_ASSERT_EQUAL_UINT64(
        19ULL, EMBED_CALL(text_at_size.unit_byte, TextAtSizeCfg, .text = text, .size = size, .at = 40ULL));
}

void test_characters_are_raised_to_upper_case(void)
{
    char upper[4] = "aZ9";
    EMBED_CALL(text_size_from.raise, TextSizeFromCfg, .text_out = upper, .size = 3ULL);
    TEST_ASSERT_EQUAL_STRING("AZ9", upper);
}

void test_a_number_reads_its_digits_and_reports_where_they_stop(void)
{
    unsigned long long end = 0ULL;
    TEST_ASSERT_EQUAL_UINT64(
        42ULL, EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = "  42x", .at = 2ULL, .size = 5ULL, .end = &end));
    TEST_ASSERT_EQUAL_UINT64(4ULL, end);
}

void test_a_pair_is_found_where_it_is(void)
{
    TEST_ASSERT_EQUAL_UINT64(2ULL, EMBED_CALL(text_at_size_first.to_pair, TextAtSizeFirstCfg, .text = "a--b",
                                              .at = 0ULL, .size = 4ULL, .first = '-', .second = 'b'));
}

void test_a_pair_that_is_absent_reports_the_end(void)
{
    TEST_ASSERT_EQUAL_UINT64(4ULL, EMBED_CALL(text_at_size_first.to_pair, TextAtSizeFirstCfg, .text = "a--b",
                                              .at = 0ULL, .size = 4ULL, .first = 'x', .second = 'y'));
}

void test_a_scan_end_classes_stops_at_the_first_byte_of_neither(void)
{
    TEST_ASSERT_EQUAL_UINT64(3ULL,
                             EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = "ab1 ",
                                        .at = 0ULL, .size = 4ULL, .classes = TEXT_CHARACTERS | TEXT_DIGITS, .set = ""));
}

void test_a_control_byte_is_found_by_its_class(void)
{
    // ten ASCII characters past a word's width, then a control byte; a tab first; a byte past ASCII is no control
    TEST_ASSERT_EQUAL_UINT64(10ULL,
                             EMBED_CALL(text_at_size_classes.to_class, TextAtSizeClassesCfg, .text = "abcdefghij\x01k",
                                        .at = 0ULL, .size = 12ULL, .classes = TEXT_CONTROLS, .set = ""));
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(text_at_size_classes.to_class, TextAtSizeClassesCfg, .text = "\tab",
                                              .at = 0ULL, .size = 3ULL, .classes = TEXT_CONTROLS, .set = ""));
    TEST_ASSERT_EQUAL_UINT64(5ULL,
                             EMBED_CALL(text_at_size_classes.to_class, TextAtSizeClassesCfg, .text = "abc\xc3\xa9",
                                        .at = 0ULL, .size = 5ULL, .classes = TEXT_CONTROLS, .set = ""));
}

void test_the_folded_compare_agrees_across_words(void)
{
    // the capitals alone fold to their small characters. A byte past ASCII that differs in the same bit stays
    // different. A bracket and a brace also stay different
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(text_size_one.same_folded, TextSizeOneCfg, .one = "HelloWorldABC",
                                        .size = 13ULL, .other_pointer = "helloworldabc"));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(text_size_one.same_folded, TextSizeOneCfg, .one = "HelloWorldABD",
                                        .size = 13ULL, .other_pointer = "helloworldabc"));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(text_size_one.same_folded, TextSizeOneCfg, .one = "HelloWorld", .size = 10ULL,
                                        .other_pointer = "helloworldabc"));
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(text_size_one.same_folded, TextSizeOneCfg, .one = "abcdefghij\xc3\xa9",
                                        .size = 12ULL, .other_pointer = "ABCDEFGHIJ\xc3\xa9"));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(text_size_one.same_folded, TextSizeOneCfg, .one = "abcdefghij\xc3",
                                        .size = 11ULL, .other_pointer = "abcdefghij\xe3"));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(text_size_one.same_folded, TextSizeOneCfg, .one = "abcdefghij[", .size = 11ULL,
                                        .other_pointer = "abcdefghij{"));
}

void test_the_place_past_the_last_byte_outside_a_set_before_a_place_is_found_and_zero_where_none_is(void)
{
    const char text[] = "ab  cd e";
    TEST_ASSERT_EQUAL_UINT64(5ULL, EMBED_CALL(text_at_size_classes.back_end_class, TextAtSizeClassesCfg, .text = text,
                                              .at = 5ULL, .size = 8ULL, .classes = 0u, .set = " "));
    TEST_ASSERT_EQUAL_UINT64(2ULL, EMBED_CALL(text_at_size_classes.back_end_class, TextAtSizeClassesCfg, .text = text,
                                              .at = 4ULL, .size = 8ULL, .classes = 0u, .set = " "));
    TEST_ASSERT_EQUAL_UINT64(6ULL, EMBED_CALL(text_at_size_classes.back_end_class, TextAtSizeClassesCfg, .text = text,
                                              .at = 7ULL, .size = 8ULL, .classes = 0u, .set = " "));
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(text_at_size_classes.back_end_class, TextAtSizeClassesCfg, .text = "  x",
                                              .at = 2ULL, .size = 3ULL, .classes = 0u, .set = " "));
}

void test_paths_sort_in_byte_order_and_keep_each_path(void)
{
    // five paths with a pair the same and a path that is the start of another: the sort puts the shorter one first
    static char s_paths[5][PATH_MAX_LEN] = {"src/b.c", "src/a.c", "lib", "src/a.c", "lib/x"};
    EMBED_CALL(text_paths.paths_sort, TextPathsCfg, .paths = s_paths, .count = 5u);
    TEST_ASSERT_EQUAL_STRING("lib", s_paths[0]);
    TEST_ASSERT_EQUAL_STRING("lib/x", s_paths[1]);
    TEST_ASSERT_EQUAL_STRING("src/a.c", s_paths[2]);
    TEST_ASSERT_EQUAL_STRING("src/a.c", s_paths[3]);
    TEST_ASSERT_EQUAL_STRING("src/b.c", s_paths[4]);
}

// what a line passed on, one piece after another
static char s_passed[256];
static unsigned int s_passed_bytes;

static int passed_on(void *context, const char *bytes, embed_word size)
{
    (void)context;
    TEST_ASSERT_TRUE((s_passed_bytes + size) < sizeof(s_passed));
    memor.cpy(&(MemoriaCfg){.dst = s_passed + s_passed_bytes, .src = bytes, .bytes = size});
    // the pieces are far inside an unsigned int
    s_passed_bytes += (unsigned int)size;
    return 1;
}

void test_a_swap_goes_whole_through_a_line_that_passes_its_bytes_on(void)
{
    static const char s_text[] = "\\a\\folder\\with\\a\\long\\path\\that\\passes\\its\\line\\";
    static const char s_want[] = "/a/folder/with/a/long/path/that/passes/its/line/";
    // each room from the least on, with bytes in the line before the swap
    for (unsigned int room = 2u; room < 60u; room += 1u)
    {
        char bytes[80];
        memor.set(&(MemoriaCfg){.dst = bytes, .val = 0x5A, .bytes = sizeof(bytes)});
        memor.set(&(MemoriaCfg){.dst = s_passed, .val = 0, .bytes = sizeof(s_passed)});
        s_passed_bytes = 0u;
        VerbaLinea line = {bytes, room, 0u, passed_on, EMBED_NULL, 0u};
        mmgr_line_put(&line, "\\:");
        TEST_ASSERT_EQUAL_UINT64(sizeof(s_text) - 1u,
                                 EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &line,
                                            .text = s_text, .from = '\\', .to = '/'));
        TEST_ASSERT_TRUE(mmgr_line_flush(&line));
        // the bytes before the swap stay as they were
        TEST_ASSERT_EQUAL_STRING_LEN("\\:", s_passed, 2);
        TEST_ASSERT_EQUAL_STRING(s_want, s_passed + 2);
        for (unsigned int at = room; at < sizeof(bytes); at += 1u)
        {
            TEST_ASSERT_EQUAL_HEX8(0x5A, bytes[at]);
        }
    }
    // a line with no flush that fills has the start of the text, with its swap
    char few[8];
    VerbaLinea line = mmgr_line_over(few, sizeof(few));
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_text) - 1u, EMBED_CALL(command_line_text_from.append_swap, TextFromCfg,
                                                             .out = &line, .text = s_text, .from = '\\', .to = '/'));
    TEST_ASSERT_FALSE(mmgr_line_ok(&line));
    TEST_ASSERT_EQUAL_STRING("/a/fold", few);
}

// what the two writes below leave after the line, with a room of `room` bytes for it: the bytes past the room are as
// before
static void passed_through(unsigned int room, int lower, const char *text, const char *want)
{
    char bytes[80];
    memor.set(&(MemoriaCfg){.dst = bytes, .val = 0x5A, .bytes = sizeof(bytes)});
    memor.set(&(MemoriaCfg){.dst = s_passed, .val = 0, .bytes = sizeof(s_passed)});
    s_passed_bytes = 0u;
    VerbaLinea line = {bytes, room, 0u, passed_on, EMBED_NULL, 0u};
    mmgr_line_put(&line, "A:");
    if (lower)
    {
        EMBED_CALL(text_out_name.append_lower, TextOutNameCfg, .text = text, .out = &line);
    }
    else
    {
        EMBED_CALL(text_classes.append_save, TextClassesCfg, .text = text, .classes = TEXT_CHARACTERS, .set = ".",
                   .other = '-', .out = &line);
    }
    TEST_ASSERT_TRUE(mmgr_line_flush(&line));
    TEST_ASSERT_EQUAL_STRING_LEN("A:", s_passed, 2);
    TEST_ASSERT_EQUAL_STRING(want, s_passed + 2);
    for (unsigned int at = room; at < sizeof(bytes); at += 1u)
    {
        TEST_ASSERT_EQUAL_HEX8(0x5A, bytes[at]);
    }
}

void test_a_lower_case_and_a_saved_text_go_whole_through_a_line_that_passes_its_bytes_on(void)
{
    for (unsigned int room = 2u; room < 60u; room += 1u)
    {
        passed_through(room, 1, "A Long TEXT That Passes ITS Line \xC3\x84 AND Goes On",
                       "a long text that passes its line \xC3\x84 and goes on");
        passed_through(room, 0, "a long/text that.passes 1 line and/goes on!",
                       "a-long-text-that.passes---line-and-goes-on-");
    }
    // a line with no flush that fills has the start of the text
    char few[6];
    VerbaLinea line = mmgr_line_over(few, sizeof(few));
    EMBED_CALL(text_out_name.append_lower, TextOutNameCfg, .text = "ABCDEFGH", .out = &line);
    TEST_ASSERT_FALSE(mmgr_line_ok(&line));
    TEST_ASSERT_EQUAL_STRING("abcde", few);
    line = mmgr_line_over(few, sizeof(few));
    EMBED_CALL(text_classes.append_save, TextClassesCfg, .text = "a b c d e", .classes = TEXT_CHARACTERS, .set = "",
               .other = '-', .out = &line);
    TEST_ASSERT_FALSE(mmgr_line_ok(&line));
    TEST_ASSERT_EQUAL_STRING("a-b-c", few);
}

void test_each_white_space_of_unicode_is_white_and_its_neighbors_are_not(void)
{
    static const unsigned int s_white[] = {' ',     '\t',    '\n',    '\v',    '\f',    '\r',    0x85u,   0xA0u,
                                           0x1680u, 0x2000u, 0x200Au, 0x2028u, 0x2029u, 0x202Fu, 0x205Fu, 0x3000u};
    static const unsigned int s_other[] = {0u,      8u,      0xEu,    0x1Fu,   '!',     0x84u,   0x86u,   0xA1u,
                                           0x167Fu, 0x1FFFu, 0x200Bu, 0x2027u, 0x202Au, 0x2030u, 0x2060u, 0x3001u};
    for (unsigned int at = 0u; at < (sizeof(s_white) / sizeof(s_white[0])); at += 1u)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(text_table.white, TextCfg, .character = s_white[at]));
        TEST_ASSERT_FALSE(EMBED_CALL(text_table.white, TextCfg, .character = s_other[at]));
    }
    // the white space of a text in front, behind and between its words, in ASCII and past it
    static const char s_spaced[] = "\xE2\x80\xA8 one\xC2\xA0two \xE3\x80\x80";
    const unsigned long long size = sizeof(s_spaced) - 1u;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = s_spaced, .size = size, .from_u64s = &from,
               .to_u64s = &to);
    TEST_ASSERT_EQUAL_UINT64(4ULL, from);
    TEST_ASSERT_EQUAL_UINT64(size - 4ULL, to);
    EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = " \xC2\xA0 ", .size = 4ULL, .from_u64s = &from,
               .to_u64s = &to);
    TEST_ASSERT_EQUAL_UINT64(from, to);
    unsigned long long at = 0ULL;
    unsigned long long word = 0ULL;
    unsigned long long length = 0ULL;
    const TextSizeLengthCfg words = {
        .text = s_spaced, .size = size, .at_pointer = &at, .word_text = &word, .length = &length};
    TEST_ASSERT_TRUE(text_size_length.word_text(&words));
    TEST_ASSERT_EQUAL_MEMORY("one", s_spaced + word, 3u);
    TEST_ASSERT_EQUAL_UINT64(3ULL, length);
    TEST_ASSERT_TRUE(text_size_length.word_text(&words));
    TEST_ASSERT_EQUAL_MEMORY("two", s_spaced + word, 3u);
    TEST_ASSERT_FALSE(text_size_length.word_text(&words));
}

void test_hexadecimal_digits_read_in_either_case_and_say_where_they_end(void)
{
    static const struct
    {
        const char *text;
        unsigned long long value;
        unsigned long long end;
    } s_read[] = {{"", 0ULL, 0ULL},
                  {"x", 0ULL, 0ULL},
                  {"0", 0ULL, 1ULL},
                  {"aF9", 0xAF9ULL, 3ULL},
                  {"1234567", 0x1234567ULL, 7ULL},
                  {"12345678", 0x12345678ULL, 8ULL},
                  {"DEADbeef0 ", 0xDEADBEEF0ULL, 9ULL},
                  {"0123456789abcdef", 0x0123456789ABCDEFULL, 16ULL},
                  {"fedcba9876543210g", 0xFEDCBA9876543210ULL, 16ULL},
                  {"1fedcba9876543210", ~0ULL, 17ULL},
                  {"12:4", 0x12ULL, 2ULL},
                  {"12@4", 0x12ULL, 2ULL},
                  {"12`4", 0x12ULL, 2ULL},
                  {"12/4", 0x12ULL, 2ULL}};
    for (unsigned int each = 0u; each < (sizeof(s_read) / sizeof(s_read[0])); each += 1u)
    {
        const unsigned long long size = CLI_UNITY_LENGTH(s_read[each].text);
        unsigned long long end = 99ULL;
        TEST_ASSERT_EQUAL_HEX64_MESSAGE(
            s_read[each].value,
            EMBED_CALL(text_at_size.hex, TextAtSizeCfg, .text = s_read[each].text, .size = size, .end = &end),
            s_read[each].text);
        TEST_ASSERT_EQUAL_UINT64_MESSAGE(s_read[each].end, end, s_read[each].text);
    }
    TEST_ASSERT_EQUAL_HEX64(0x2Fu,
                            EMBED_CALL(text_at_size.hex, TextAtSizeCfg, .text = "zz2F", .at = 2ULL, .size = 4ULL));
    TEST_ASSERT_EQUAL_HEX64(
        ~0ULL, EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = "12345678901234567890", .size = 20ULL));
    static const char s_digits[] = "09afAF/:@G`g";
    static const unsigned int s_values[] = {0u, 9u, 10u, 15u, 10u, 15u, 16u, 16u, 16u, 16u, 16u, 16u};
    for (unsigned int each = 0u; each < (sizeof(s_digits) - 1u); each += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_values[each], EMBED_CALL(text_byte.hex_digit, TextByteCfg, .byte = s_digits[each]));
    }
}

void test_a_quote_ends_at_its_close_at_its_line_or_at_the_text(void)
{
    static const struct
    {
        const char *text;
        unsigned long long end;
    } s_quoted[] = {{"\"ab\" c", 4ULL}, {"'a\\'b' c", 6ULL}, {"\"ab\nc\"", 4ULL},
                    {"\"ab", 3ULL},     {"\"ab\\", 4ULL},    {"\"\"\"a\"\nb\"\"\" c", 10ULL},
                    {"'''ab", 5ULL},    {"'\"' x", 3ULL}};
    unsigned long long end = 0ULL;
    for (unsigned int each = 0u; each < (sizeof(s_quoted) / sizeof(s_quoted[0])); each += 1u)
    {
        TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(text_at_size.quoted_end, TextAtSizeCfg, .text = s_quoted[each].text,
                                            .size = CLI_UNITY_LENGTH(s_quoted[each].text), .end = &end),
                                 s_quoted[each].text);
        TEST_ASSERT_EQUAL_UINT64_MESSAGE(s_quoted[each].end, end, s_quoted[each].text);
    }
    TEST_ASSERT_FALSE(EMBED_CALL(text_at_size.quoted_end, TextAtSizeCfg, .text = "ab", .size = 2ULL, .end = &end));
    TEST_ASSERT_FALSE(
        EMBED_CALL(text_at_size.quoted_end, TextAtSizeCfg, .text = "ab", .at = 2ULL, .size = 2ULL, .end = &end));
}

void test_an_escape_cut_short_or_with_no_digits_stays_as_it_is(void)
{
    static const char *const s_escaped[][2] = {
        {"%41%4a%4A", "AJJ"}, {"100%", "100%"}, {"a%4", "a%4"}, {"%4g%g4%", "%4g%g4%"}, {"", ""}};
    for (unsigned int each = 0u; each < (sizeof(s_escaped) / sizeof(s_escaped[0])); each += 1u)
    {
        char bytes[32];
        VerbaLinea line = mmgr_line_over(bytes, sizeof(bytes));
        EMBED_CALL(text_size_set.append_unescaped, TextSizeSetCfg, .text = s_escaped[each][0],
                   .size = CLI_UNITY_LENGTH(s_escaped[each][0]), .out = &line);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_EQUAL_STRING(s_escaped[each][1], bytes);
    }
}

void test_a_text_finds_a_part_from_each_side_and_one_of_no_bytes(void)
{
    unsigned long long at = 99ULL;
    TextSizeAtCfg sought = {
        .text = "abcabcab", .length_value = 8ULL, .required = "abc", .size = 3ULL, .at_pointer = &at};
    TEST_ASSERT_TRUE(text_size_at.find(&sought));
    TEST_ASSERT_EQUAL_UINT64(0ULL, at);
    TEST_ASSERT_TRUE(text_size_at.find_last(&sought));
    TEST_ASSERT_EQUAL_UINT64(3ULL, at);
    sought.required = "abd";
    TEST_ASSERT_FALSE(text_size_at.find(&sought));
    TEST_ASSERT_FALSE(text_size_at.find_last(&sought));
    sought.size = 0ULL;
    TEST_ASSERT_TRUE(text_size_at.find(&sought));
    TEST_ASSERT_EQUAL_UINT64(0ULL, at);
    TEST_ASSERT_TRUE(text_size_at.find_last(&sought));
    TEST_ASSERT_EQUAL_UINT64(8ULL, at);
    sought.size = 9ULL;
    TEST_ASSERT_FALSE(text_size_at.find_last(&sought));
}

void test_utf_8_is_valid_where_each_character_is_whole(void)
{
    static const char s_valid[] = "eight bytes and \xC3\xA4 \xE2\x82\xAC \xF0\x9F\x98\x80 more of them";
    static const char *const s_broken[] = {
        "12345678\xC3", "\x80", "ab\xC0\xAF", "\xED\xA0\x80", "\xF5\x80\x80\x80", "12345678\xE2\x82 12345678"};
    TEST_ASSERT_TRUE(EMBED_CALL(text_size_type.utf8_valid, TextSizeTypeCfg,
                                .text_bytes = (const unsigned char *)s_valid, .size = sizeof(s_valid) - 1u));
    TEST_ASSERT_TRUE(
        EMBED_CALL(text_size_type.utf8_valid, TextSizeTypeCfg, .text_bytes = (const unsigned char *)"", .size = 0ULL));
    for (unsigned int each = 0u; each < (sizeof(s_broken) / sizeof(s_broken[0])); each += 1u)
    {
        TEST_ASSERT_FALSE(EMBED_CALL(text_size_type.utf8_valid, TextSizeTypeCfg,
                                     .text_bytes = (const unsigned char *)s_broken[each],
                                     .size = CLI_UNITY_LENGTH(s_broken[each])));
    }
    // a text of ASCII alone, and one with a byte past it in its last word
    TEST_ASSERT_TRUE(EMBED_CALL(text_size_byte.all_ascii, TextSizeByteCfg, .text = "0123456789", .size = 10ULL));
    TEST_ASSERT_FALSE(EMBED_CALL(text_size_byte.all_ascii, TextSizeByteCfg, .text = "01234567\xC3\xA4", .size = 10ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(text_size_byte.all_ascii, TextSizeByteCfg, .text = "01234567\xC3\xA4", .size = 8ULL));
}

void test_a_name_in_a_text_takes_its_value_and_the_rest_stays(void)
{
    static const struct
    {
        const char *text;
        const char *want;
    } s_rows[] = {{"a {n} b {n}", "a 12 b 12"}, {"{n} end", "12 end"}, {"none", "none"}, {"{n", "{n"}, {"", ""}};
    for (unsigned int at = 0u; at < (sizeof(s_rows) / sizeof(s_rows[0])); at += 1u)
    {
        char out[32];
        VerbaLinea line = mmgr_line_over(out, sizeof(out));
        text_append_fill(&(TextOutNameCfg){.out = &line, .text = s_rows[at].text, .name = "{n}", .value = "12"});
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_EQUAL_STRING(s_rows[at].want, out);
    }
}

void test_a_text_is_saved_in_place_with_one_character_for_each_other(void)
{
    char text[] = "a/b c:d";
    text_save(&(TextSizeCfg){
        .text_out = text, .size = sizeof(text) - 1u, .classes = TEXT_CHARACTERS, .set = " ", .other = '_'});
    TEST_ASSERT_EQUAL_STRING("a_b c_d", text);
    char none[] = "///";
    text_save(&(TextSizeCfg){
        .text_out = none, .size = sizeof(none) - 1u, .classes = TEXT_CHARACTERS, .set = "", .other = '_'});
    TEST_ASSERT_EQUAL_STRING("___", none);
}

void test_numbers_past_ascii_are_alphanumeric_and_folds_compare_whole(void)
{
    // the half, and a digit of Arabic
    TEST_ASSERT_TRUE(text_alphanumeric(&(TextCfg){.character = 0xbdu}));
    TEST_ASSERT_TRUE(text_alphanumeric(&(TextCfg){.character = 0x661u}));
    TEST_ASSERT_FALSE(text_alphanumeric(&(TextCfg){.character = 0x2014u}));
    TEST_ASSERT_EQUAL_INT(0, text_before_folded(&(TextSizeOneCfg){.one = "Same", .other_pointer = "sAME"}));
    TEST_ASSERT_TRUE(text_before_folded(&(TextSizeOneCfg){.one = "a", .other_pointer = "B"}));
    TEST_ASSERT_TRUE(text_text_ends(&(TextSizeSuffixCfg){.text = "a.json", .size = 6ULL, .suffix = ".json"}));
    TEST_ASSERT_FALSE(text_text_ends(&(TextSizeSuffixCfg){.text = "json", .size = 4ULL, .suffix = ".json"}));
}

void test_a_text_of_white_space_alone_trims_to_nothing(void)
{
    static const char *const s_texts[] = {"   ", "\xc2\xa0 \xe2\x80\x83", "\xe2\x80\x83", ""};
    for (unsigned int at = 0u; at < (sizeof(s_texts) / sizeof(s_texts[0])); at += 1u)
    {
        unsigned long long from = 9ULL;
        unsigned long long to = 9ULL;
        text_trim(&(TextSizeFromU64sCfg){
            .text = s_texts[at], .size = CLI_UNITY_LENGTH(s_texts[at]), .from_u64s = &from, .to_u64s = &to});
        TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(s_texts[at]), from);
        TEST_ASSERT_EQUAL_UINT64(from, to);
        TEST_ASSERT_EQUAL_UINT64(
            0ULL, text_trimmed_end(&(TextSizeByteCfg){.text = s_texts[at], .size = CLI_UNITY_LENGTH(s_texts[at])}));
    }
    // the last word of a text ends where the text ends
    unsigned long long at = 0ULL;
    unsigned long long word = 0ULL;
    unsigned long long length = 0ULL;
    const TextSizeLengthCfg words = {
        .text = " one two", .size = 8ULL, .at_pointer = &at, .word_text = &word, .length = &length};
    TEST_ASSERT_TRUE(text_word(&words));
    TEST_ASSERT_TRUE(text_word(&words));
    TEST_ASSERT_EQUAL_UINT64(5ULL, word);
    TEST_ASSERT_EQUAL_UINT64(3ULL, length);
    TEST_ASSERT_FALSE(text_word(&words));
}

void test_paths_with_no_room_to_sort_keep_their_order(void)
{
    static char s_paths[2][PATH_MAX_LEN] = {"b", "a"};
    cli_unity_pool_filled(g_checks_owner);
    text_paths_sort(&(TextPathsCfg){.paths = s_paths, .count = 2u});
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING("b", s_paths[0]);
    text_paths_sort(&(TextPathsCfg){.paths = s_paths, .count = 1u});
    TEST_ASSERT_EQUAL_STRING("b", s_paths[0]);
    text_paths_sort(&(TextPathsCfg){.paths = s_paths, .count = 2u});
    TEST_ASSERT_EQUAL_STRING("a", s_paths[0]);
}

void test_a_scan_to_a_small_letter_passes_each_other_byte(void)
{
    static const char s_mixed[] = "ABCZ@[`{09 \xc3\xa9\xe1q";
    TEST_ASSERT_EQUAL_UINT64(14ULL,
                             EMBED_CALL(text_at_size_classes.to_class, TextAtSizeClassesCfg, .text = s_mixed,
                                        .at = 0ULL, .size = sizeof(s_mixed) - 1u, .classes = TEXT_LOWER, .set = ""));
    TEST_ASSERT_EQUAL_UINT64(14ULL, EMBED_CALL(text_at_size_classes.to_class, TextAtSizeClassesCfg, .text = s_mixed,
                                               .at = 0ULL, .size = 14ULL, .classes = TEXT_LOWER, .set = ""));
}
