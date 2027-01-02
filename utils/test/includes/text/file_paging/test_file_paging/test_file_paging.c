// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_file_paging.c: the cases of one module, named below.
// Each call of the module gets a case that shows what it does. The module:
// deps/export/includes/text/file_paging/file_paging_index.c, file_paging_lines.c, file_paging_edit.c and
// file_paging_table.c
//
// A file opens and its index reads. Its lines read from anywhere, across the starts that the index records. A put
// takes the place of the lines that it reaches, and a later put cuts the piece of an earlier one. A write gives the
// file's bytes with every put in place.
//
// The code refuses a put past the text. A file opened with no shadow reads, and
// the code refuses each put to it. A close removes the shadow
#include "base/system_calls/command_line_base.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "codecs/zip/zip.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/owners.h"
#include "program/program_names.h"
#include "text/file_paging/file_paging.h"
#include "text/file_paging/file_paging_internal.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/posix_kernel.h"
#endif

static char s_folder[PLATFORM_PATH_BYTES];

static char s_text[1u << 18u];

static FilePaged s_paged;

static int s_open;

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("file_paging", s_folder);
}

void tearDown(void)
{
    if (s_open)
    {
        EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
        s_open = 0;
    }
}

// the path of `name` in the suite's folder, into `path`
static void path_joined(const char *name, char *path)
{
    VerbaLinea line = {path, PLATFORM_PATH_BYTES, 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
}

// the file `name` written with `size` bytes of `text`, open paged with its shadow beside it and its index read whole
static void file_opened(const char *name, const char *text, unsigned long long size)
{
    char path[PLATFORM_PATH_BYTES];
    char shadow[PLATFORM_PATH_BYTES];
    path_joined(name, path);
    path_joined("shadow.~", shadow);
    TEST_ASSERT_TRUE(platform_file_written(path, text, size));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = path, .shadow = shadow, .owner = g_checks_owner));
    s_open = 1;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged);
}

// the line `at` of the open file is `text`
static void line_is(unsigned long long at, const char *text)
{
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &s_paged,
                                                     .from = at, .to = at + 1ULL, .lines = &lines));
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines.count);
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = PLATFORM_PATH_BYTES});
    TEST_ASSERT_EQUAL_UINT64(size, lines.length[0]);
    // Unity refuses a compare of no bytes, and an empty line has none to compare
    if (size != 0ULL)
    {
        TEST_ASSERT_EQUAL_MEMORY(text, lines.text + lines.start[0], size);
    }
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
}

// the lines of the open file in all, with the index whole
static unsigned long long total_whole(void)
{
    int done = 0;
    const unsigned long long total = EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &s_paged, .done = &done);
    TEST_ASSERT_TRUE(done);
    return total;
}

// the put of `text` in place of the lines from `from` to before `to`
static FilePageAnswer put(unsigned long long from, unsigned long long to, const char *text)
{
    return EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged, .from = from, .to = to, .text = text,
                      .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = PLATFORM_PATH_BYTES}));
}

void test_a_file_opened_is_indexed_to_its_lines_and_one_after_its_last_newline(void)
{
    file_opened("three.txt", "a\nb\nc\n", 6ULL);
    TEST_ASSERT_EQUAL_UINT64(4ULL, EMBED_CALL(file_paging_indexed, FilePagingCfg, .paged = &s_paged));
    TEST_ASSERT_EQUAL_UINT64(4ULL, total_whole());
    line_is(0ULL, "a");
    line_is(2ULL, "c");
    line_is(3ULL, "");
}

void test_lines_read_across_the_starts_that_the_index_records_lose_their_carriage_return(void)
{
    VerbaLinea text = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    for (unsigned int number = 0u; number < 5000u; number += 1u)
    {
        mmgr_line_put(&text, "line ");
        mmgr_line_decimal(&text, number, 1u);
        mmgr_line_put(&text, "\r\n");
    }
    file_opened("lines.txt", s_text, text.at);
    TEST_ASSERT_EQUAL_UINT64(5001ULL, total_whole());
    line_is(0ULL, "line 0");
    line_is(1023ULL, "line 1023");
    line_is(1024ULL, "line 1024");
    line_is(4999ULL, "line 4999");
}

void test_a_put_takes_the_place_of_the_lines_it_reaches(void)
{
    file_opened("put.txt", "one\ntwo\nthree\n", 14ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "TWO\nzwei\n"));
    TEST_ASSERT_EQUAL_UINT64(5ULL, total_whole());
    line_is(0ULL, "one");
    line_is(1ULL, "TWO");
    line_is(2ULL, "zwei");
    line_is(3ULL, "three");
    line_is(4ULL, "");
}

void test_a_later_put_cuts_the_piece_of_an_earlier_put(void)
{
    file_opened("cut.txt", "one\ntwo\nthree\n", 14ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "TWO\nzwei\n"));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(2ULL, 3ULL, "drei\n"));
    TEST_ASSERT_EQUAL_UINT64(5ULL, total_whole());
    line_is(1ULL, "TWO");
    line_is(2ULL, "drei");
    line_is(3ULL, "three");
}

void test_a_put_at_the_head_and_before_the_last_line_adds_lines_there(void)
{
    file_opened("ends.txt", "one\ntwo\n", 8ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 0ULL, "zero\n"));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(3ULL, 3ULL, "three\n"));
    TEST_ASSERT_EQUAL_UINT64(5ULL, total_whole());
    line_is(0ULL, "zero");
    line_is(1ULL, "one");
    line_is(3ULL, "three");
    line_is(4ULL, "");
}

void test_a_write_gives_the_file_with_every_put_in_place_and_its_own_end_of_line(void)
{
    file_opened("written.txt", "one\r\ntwo\r\nthree\r\n", 17ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "TWO\nzwei\n"));
    char out[PLATFORM_PATH_BYTES];
    path_joined("out.txt", out);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_write, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = out, .owner = g_checks_owner));
    char read[64];
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(out, read, EMBED_SIZEOF(read), &size));
    TEST_ASSERT_EQUAL_UINT64(23ULL, size);
    TEST_ASSERT_EQUAL_MEMORY("one\r\nTWO\r\nzwei\r\nthree\r\n", read, 23u);
}

void test_a_put_past_the_text_is_refused_and_changes_nothing(void)
{
    file_opened("past.txt", "one\ntwo\n", 8ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, put(4ULL, 5ULL, "x\n"));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, put(2ULL, 1ULL, "x\n"));
    TEST_ASSERT_EQUAL_UINT64(3ULL, total_whole());
    line_is(1ULL, "two");
}

void test_a_file_opened_with_no_shadow_reads_and_refuses_each_put(void)
{
    char path[PLATFORM_PATH_BYTES];
    path_joined("read_only.txt", path);
    TEST_ASSERT_TRUE(platform_file_written(path, "one\ntwo\n", 8ULL));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = path, .shadow = "", .owner = g_checks_owner));
    s_open = 1;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged);
    line_is(1ULL, "two");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNWRITTEN, put(0ULL, 1ULL, "uno\n"));
    TEST_ASSERT_EQUAL_UINT64(3ULL, total_whole());
    line_is(0ULL, "one");
}

void test_a_close_removes_the_shadow_that_a_put_wrote(void)
{
    file_opened("closed.txt", "one\n", 4ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 1ULL, "uno\n"));
    char shadow[PLATFORM_PATH_BYTES];
    path_joined("shadow.~", shadow);
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(platform_file_size(shadow, &size));
    TEST_ASSERT_EQUAL_UINT64(4ULL, size);
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
    s_open = 0;
    TEST_ASSERT_FALSE(platform_file_size(shadow, &size));
}

// `count` lines "line <number>" in s_text: their bytes
static unsigned long long lines_written(unsigned int count)
{
    VerbaLinea text = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    for (unsigned int number = 0u; number < count; number += 1u)
    {
        mmgr_line_put(&text, "line ");
        mmgr_line_decimal(&text, number, 1u);
        mmgr_line_ch(&text, '\n');
    }
    TEST_ASSERT_TRUE(mmgr_line_ok(&text));
    return text.at;
}

// the lines that take an edit of their own, each apart from the next. Their pieces pass 16384
#define SCATTERED 8400u
// the edits of those that go in as one list, and the rest go in one by one
#define SCATTERED_LISTED 8190u

void test_scattered_puts_past_16384_pieces_lose_no_line(void)
{
    file_opened("scattered.txt", s_text, lines_written(2u * SCATTERED));
    static FilePageEdit s_edits[SCATTERED_LISTED];
    for (unsigned int at = 0u; at < SCATTERED_LISTED; at += 1u)
    {
        s_edits[at] = (FilePageEdit){2ULL * at, (2ULL * at) + 1ULL, "put\n", 4ULL};
    }
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_put_each, FilePagingPutEachCfg, .paged = &s_paged,
                                                     .edit = s_edits, .count = SCATTERED_LISTED));
    for (unsigned int at = SCATTERED_LISTED; at < SCATTERED; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(2ULL * at, (2ULL * at) + 1ULL, "put\n"));
    }
    TEST_ASSERT_TRUE(s_paged.pieces > 16384u);
    TEST_ASSERT_EQUAL_UINT64((2ULL * SCATTERED) + 1ULL, total_whole());
    line_is(0ULL, "put");
    line_is(1ULL, "line 1");
    line_is((2ULL * SCATTERED) - 2ULL, "put");
    line_is((2ULL * SCATTERED) - 1ULL, "line 16799");
    line_is(2ULL * SCATTERED, "");
}

// a read of a line reads its whole piece, and thus the pieces of a long put stay short
void test_a_long_put_makes_pieces_of_a_bounded_size(void)
{
    file_opened("long.txt", "head\ntail\n", 10ULL);
    const unsigned long long size = lines_written(16000u);
    TEST_ASSERT_TRUE(size > (2ULL * FILE_PAGE_SPAN));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged, .from = 1ULL,
                                                     .to = 1ULL, .text = s_text, .size = size));
    unsigned long long bytes = 0ULL;
    unsigned long long lines = 0ULL;
    for (unsigned int at = 0u; at < s_paged.pieces; at += 1u)
    {
        FilePagePiece piece = {0};
        TEST_ASSERT_TRUE(
            g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_paged.piece,
                                                                   .offset = (embed_word)at * EMBED_SIZEOF(piece),
                                                                   .dst = &piece,
                                                                   .bytes = EMBED_SIZEOF(piece)}));
        if (piece.written)
        {
            // the line that passes the bound ends the piece
            TEST_ASSERT_TRUE((piece.to - piece.from) < (FILE_PAGE_SPAN + 64ULL));
            bytes += piece.to - piece.from;
            lines += piece.lines;
        }
    }
    TEST_ASSERT_EQUAL_UINT64(size, bytes);
    TEST_ASSERT_EQUAL_UINT64(16000ULL, lines);
    TEST_ASSERT_EQUAL_UINT64(16003ULL, total_whole());
    line_is(0ULL, "head");
    line_is(1ULL, "line 0");
    line_is(9000ULL, "line 8999");
    line_is(16000ULL, "line 15999");
    line_is(16001ULL, "tail");
}

void test_a_put_that_cuts_a_shadow_cut_short_is_refused(void)
{
    file_opened("short.txt", "one\ntwo\n", 8ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 1ULL, "a\nb\nc\n"));
    char shadow[PLATFORM_PATH_BYTES];
    path_joined("shadow.~", shadow);
    unsigned long long size = 0ULL;
    char bytes[16];
    TEST_ASSERT_TRUE(platform_file_read(shadow, bytes, EMBED_SIZEOF(bytes), &size));
    // another program cuts the shadow to its first line
    TEST_ASSERT_TRUE(platform_file_written(shadow, bytes, 2ULL));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNREAD, put(1ULL, 2ULL, "x\n"));
    // the text is as it was once the shadow is back
    TEST_ASSERT_TRUE(platform_file_written(shadow, bytes, size));
    TEST_ASSERT_EQUAL_UINT64(5ULL, total_whole());
    line_is(0ULL, "a");
    line_is(1ULL, "b");
    line_is(2ULL, "c");
    line_is(3ULL, "two");
}

void test_a_put_before_the_index_is_whole_keeps_the_lines_that_it_did_not_read(void)
{
    char path[PLATFORM_PATH_BYTES];
    char shadow[PLATFORM_PATH_BYTES];
    path_joined("early.txt", path);
    path_joined("shadow.~", shadow);
    TEST_ASSERT_TRUE(platform_file_written(path, "one\ntwo\nthree\n", 14ULL));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = path, .shadow = shadow, .owner = g_checks_owner));
    s_open = 1;
    // the index knows the first line alone
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 1ULL, "uno\n"));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 1ULL, "due\n"));
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged);
    TEST_ASSERT_EQUAL_UINT64(5ULL, total_whole());
    line_is(0ULL, "uno");
    line_is(1ULL, "due");
    line_is(2ULL, "two");
    line_is(3ULL, "three");
}

// `count` edits put as one list
static FilePageAnswer edits_put(const FilePageEdit *edit, unsigned long long count)
{
    return EMBED_CALL(file_paging_put_each, FilePagingPutEachCfg, .paged = &s_paged, .edit = edit, .count = count);
}

void test_a_list_of_edits_goes_in_as_one_put_by_the_lines_before_it(void)
{
    file_opened("list.txt", "one\ntwo\nthree\nfour\nfive\n", 24ULL);
    // a piece of the shadow that the list then cuts at two places
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "a\nb\nc\nd\ne\n"));
    const FilePageEdit edits[5] = {{0ULL, 0ULL, "zero\n", 5ULL},
                                   {2ULL, 3ULL, "B\n", 2ULL},
                                   {4ULL, 7ULL, "D\nto\nthree\n", 11ULL},
                                   {8ULL, 8ULL, "x\n", 2ULL},
                                   {8ULL, 9ULL, "", 0ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, edits_put(edits, 5ULL));
    static const char *const s_lines[10] = {"zero", "one", "a", "B", "c", "D", "to", "three", "four", "x"};
    TEST_ASSERT_EQUAL_UINT64(11ULL, total_whole());
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        line_is(at, s_lines[at]);
    }
    line_is(10ULL, "");
}

void test_a_list_out_of_order_or_past_the_text_changes_nothing(void)
{
    file_opened("order.txt", "one\ntwo\nthree\n", 14ULL);
    const FilePageEdit crossed[2] = {{1ULL, 2ULL, "x\n", 2ULL}, {0ULL, 1ULL, "y\n", 2ULL}};
    const FilePageEdit past[2] = {{1ULL, 2ULL, "x\n", 2ULL}, {3ULL, 5ULL, "y\n", 2ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, edits_put(crossed, 2ULL));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, edits_put(past, 2ULL));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, edits_put(EMBED_NULL, 0ULL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, total_whole());
    line_is(1ULL, "two");
}

// the ranges of a list read into `lines`
static FilePageAnswer ranges_read(const FilePageRange *range, unsigned long long count, FilePageLines *lines)
{
    return EMBED_CALL(file_paging_ranges_get, FilePagingRangesCfg, .paged = &s_paged, .range = range, .count = count,
                      .lines = lines);
}

void test_a_list_of_ranges_reads_as_the_ranges_one_by_one_do(void)
{
    file_opened("ranges.txt", s_text, lines_written(2u * SCATTERED));
    const unsigned int count = SCATTERED / 7u;
    // the last two ranges would pass the end of the text
    const unsigned int ranges = 2u * (count - 1u);
    static FilePageEdit s_edits[SCATTERED / 7u];
    static FilePageRange s_ranges[2u * (SCATTERED / 7u)];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_edits[at] = (FilePageEdit){14ULL * at, (14ULL * at) + 1ULL, "put\nmore\n", 9ULL};
        // a range that starts in the file, goes over a put and ends in the file, and one line that touches it
        s_ranges[2u * at] = (FilePageRange){(15ULL * at) + 13ULL, (15ULL * at) + 18ULL};
        s_ranges[(2u * at) + 1u] = (FilePageRange){(15ULL * at) + 18ULL, (15ULL * at) + 19ULL};
    }
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, edits_put(s_edits, count));
    FilePageLines all = {0};
    FilePageLines one = {0};
    all.owner = g_checks_owner;
    one.owner = g_checks_owner;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(s_ranges, ranges, &all));
    TEST_ASSERT_FALSE(all.full);
    unsigned long long seen = 0ULL;
    for (unsigned int at = 0u; at < ranges; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                              EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &s_paged,
                                         .from = s_ranges[at].from, .to = s_ranges[at].to, .lines = &one));
        for (unsigned long long line = 0ULL; line < one.count; line += 1ULL)
        {
            TEST_ASSERT_TRUE(seen < all.count);
            TEST_ASSERT_EQUAL_UINT64(one.length[line], all.length[seen]);
            if (one.length[line] != 0ULL)
            {
                TEST_ASSERT_EQUAL_MEMORY(one.text + one.start[line], all.text + all.start[seen], one.length[line]);
            }
            seen += 1ULL;
        }
    }
    TEST_ASSERT_EQUAL_UINT64(seen, all.count);
    TEST_ASSERT_EQUAL_UINT64(6ULL * (count - 1u), all.count);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &one);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &all);
}

// the first line of the read that a list past the bound leaves out
#define RANGES_LINES 40000u

void test_two_lines_with_many_between_them_read_with_none_of_those(void)
{
    file_opened("apart.txt", s_text, lines_written(2u * SCATTERED));
    FilePageLines lines = {0};
    FilePageLines one = {0};
    lines.owner = g_checks_owner;
    one.owner = g_checks_owner;
    // one read of the file has both lines, and it is longer than the text of the two
    const FilePageRange ranges[2] = {{3ULL, 4ULL}, {15000ULL, 15001ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(ranges, 2ULL, &lines));
    TEST_ASSERT_FALSE(lines.full);
    TEST_ASSERT_EQUAL_UINT64(2ULL, lines.count);
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &s_paged,
                                                         .from = ranges[at].from, .to = ranges[at].to, .lines = &one));
        TEST_ASSERT_EQUAL_UINT64(one.length[0], lines.length[at]);
        TEST_ASSERT_EQUAL_MEMORY(one.text + one.start[0], lines.text + lines.start[at], one.length[0]);
    }
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &one);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
}

void test_a_list_past_the_bound_of_a_read_gives_its_first_lines_with_none_left_out(void)
{
    file_opened("bound.txt", s_text, lines_written(16800u));
    // two copies of the lines put after the file's own, which make more lines than one read gives
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged, .from = 16800ULL,
                                     .to = 16800ULL, .text = s_text, .size = lines_written(16800u)));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged, .from = 33600ULL,
                                     .to = 33600ULL, .text = s_text, .size = lines_written(16800u)));
    const FilePageRange ranges[2] = {{0ULL, 100ULL}, {200ULL, RANGES_LINES}};
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(ranges, 2ULL, &lines));
    TEST_ASSERT_TRUE(lines.full);
    TEST_ASSERT_EQUAL_UINT64(FILE_PAGE_READ_LINES, lines.count);
    // the last line of the read is line 32867 of the text, which is line 16067 of the first copy
    const unsigned long long last = lines.count - 1ULL;
    CLI_TEST_ASSERT_TEXT("line 16067", lines.text + lines.start[last], lines.length[last]);
    // the caller goes on after the lines that it has
    const FilePageRange rest[1] = {{200ULL + (lines.count - 100ULL), RANGES_LINES}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(rest, 1ULL, &lines));
    TEST_ASSERT_FALSE(lines.full);
    TEST_ASSERT_EQUAL_UINT64(RANGES_LINES - 32868ULL, lines.count);
    CLI_TEST_ASSERT_TEXT("line 16068", lines.text + lines.start[0], lines.length[0]);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
}

void test_a_list_of_ranges_that_does_not_go_up_is_refused(void)
{
    file_opened("down.txt", "one\ntwo\nthree\n", 14ULL);
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    const FilePageRange crossed[2] = {{1ULL, 3ULL}, {2ULL, 4ULL}};
    const FilePageRange turned[1] = {{2ULL, 1ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, ranges_read(crossed, 2ULL, &lines));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, ranges_read(turned, 1ULL, &lines));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(EMBED_NULL, 0ULL, &lines));
    TEST_ASSERT_EQUAL_UINT64(0ULL, lines.count);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
}

// the `count` lines at s_text put into the shadow alone, their pieces after the `runs` at `run`
static FilePageAnswer shadow_lines(unsigned int count, FilePagePiece *run, unsigned long long *runs)
{
    return EMBED_CALL(file_paging_shadow_lines, FilePagingShadowCfg, .paged = &s_paged, .text = s_text,
                      .size = lines_written(count), .run = run, .runs = runs);
}

void test_lines_put_into_the_shadow_go_in_with_one_edit_that_writes_no_byte(void)
{
    file_opened("runs.txt", "one\ntwo\nthree", 13ULL);
    FilePagePiece run[16];
    unsigned long long runs = 0ULL;
    // the lines come in two parts, and an edit of the text comes between them
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, shadow_lines(9000u, run, &runs));
    TEST_ASSERT_EQUAL_UINT64(3ULL, total_whole());
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 1ULL, "first\n"));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, shadow_lines(5000u, run, &runs));
    TEST_ASSERT_TRUE(runs > 2ULL);
    line_is(1ULL, "two");
    const unsigned long long used = s_paged.shadow_used;
    const FilePageEdit in = {.from = 1ULL, .to = 1ULL, .run = run, .runs = runs};
    const FilePageEdit out = {.from = 1ULL, .to = 14001ULL};
    // the lines go in, out and in again, as a paste, its undo and its redo do
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, edits_put(&in, 1ULL));
        TEST_ASSERT_EQUAL_UINT64(14003ULL, total_whole());
        line_is(0ULL, "first");
        line_is(1ULL, "line 0");
        line_is(9000ULL, "line 8999");
        line_is(9001ULL, "line 0");
        line_is(14000ULL, "line 4999");
        line_is(14001ULL, "two");
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, edits_put(&out, 1ULL));
        TEST_ASSERT_EQUAL_UINT64(3ULL, total_whole());
        line_is(1ULL, "two");
    }
    TEST_ASSERT_EQUAL_UINT64(used, s_paged.shadow_used);
}

void test_lines_that_the_shadow_does_not_have_are_refused(void)
{
    file_opened("no_runs.txt", "one\ntwo\n", 8ULL);
    FilePagePiece run[2] = {{0}};
    unsigned long long runs = 0ULL;
    // a text whose last line has no end is no whole line
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT,
                          EMBED_CALL(file_paging_shadow_lines, FilePagingShadowCfg, .paged = &s_paged, .text = "a\nb",
                                     .size = 3ULL, .run = run, .runs = &runs));
    TEST_ASSERT_EQUAL_UINT64(0ULL, runs);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, shadow_lines(2u, run, &runs));
    TEST_ASSERT_EQUAL_UINT64(1ULL, runs);
    run[0].to += 1ULL;
    const FilePageEdit past = {.from = 1ULL, .to = 1ULL, .run = run, .runs = 1ULL};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNREAD, edits_put(&past, 1ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, total_whole());
    line_is(1ULL, "two");
}

void test_a_text_in_the_shadow_gives_the_pieces_of_its_whole_lines(void)
{
    file_opened("placed.txt", "one\ntwo\n", 8ULL);
    unsigned long long at = 0ULL;
    // the text starts inside a line and ends inside a line, and it has pieces of more than one window
    const unsigned long long size = lines_written(20000u);
    for (unsigned int copy = 0u; copy < 6u; copy += 1u)
    {
        unsigned long long copy_at = 0ULL;
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                                         .text = s_text, .size = size, .at_out = &copy_at));
        at = (copy == 0u) ? copy_at : at;
    }
    TEST_ASSERT_TRUE((6ULL * size) > FILE_PAGE_CHUNK);
    static FilePagePiece s_run[64];
    unsigned long long runs = 0ULL;
    unsigned long long opening = 0ULL;
    unsigned long long closing = 0ULL;
    const unsigned long long text = (6ULL * size) - 5ULL;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_runs, FilePagingShadowCfg, .paged = &s_paged,
                                                     .at = at + 2ULL, .size = text, .run = s_run, .runs = &runs,
                                                     .opening = &opening, .closing = &closing));
    // the first line is "ne 0", and the last one "line 199"
    TEST_ASSERT_EQUAL_UINT64(5ULL, opening);
    TEST_ASSERT_EQUAL_UINT64(text - 8ULL, closing);
    unsigned long long lines = 0ULL;
    unsigned long long next = at + 2ULL + opening;
    for (unsigned long long each = 0ULL; each < runs; each += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT64(next, s_run[each].from);
        TEST_ASSERT_TRUE((s_run[each].to - s_run[each].from) < (FILE_PAGE_SPAN + 16ULL));
        next = s_run[each].to;
        lines += s_run[each].lines;
    }
    TEST_ASSERT_EQUAL_UINT64(at + 2ULL + closing, next);
    TEST_ASSERT_EQUAL_UINT64(119998ULL, lines);
    // an edit of text, the pieces and an edit of text go in as one put
    const FilePageEdit edits[3] = {{.from = 1ULL, .to = 1ULL, .text = "head\n", .size = 5ULL},
                                   {.from = 1ULL, .to = 1ULL, .run = s_run, .runs = runs},
                                   {.from = 1ULL, .to = 2ULL, .text = "tail\n", .size = 5ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, edits_put(edits, 3ULL));
    line_is(0ULL, "one");
    line_is(1ULL, "head");
    line_is(2ULL, "line 1");
    line_is(20001ULL, "line 0");
    line_is(119999ULL, "line 19998");
    line_is(120000ULL, "tail");
}

void test_a_text_in_the_shadow_with_no_line_end_gives_no_piece(void)
{
    file_opened("short.txt", "one\n", 4ULL);
    unsigned long long at = 0ULL;
    FilePagePiece run[1] = {{0}};
    unsigned long long runs = 0ULL;
    unsigned long long opening = 0ULL;
    unsigned long long closing = 0ULL;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                                     .text = "word\n", .size = 5ULL, .at_out = &at));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_runs, FilePagingShadowCfg, .paged = &s_paged,
                                                     .at = at, .size = 4ULL, .run = run, .runs = &runs,
                                                     .opening = &opening, .closing = &closing));
    TEST_ASSERT_EQUAL_UINT64(0ULL, runs);
    TEST_ASSERT_EQUAL_UINT64(4ULL, opening);
    TEST_ASSERT_EQUAL_UINT64(4ULL, closing);
    // a text past the end of the shadow does not read
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNREAD, EMBED_CALL(file_paging_shadow_runs, FilePagingShadowCfg,
                                                              .paged = &s_paged, .at = at, .size = 6ULL, .run = run,
                                                              .runs = &runs, .opening = &opening, .closing = &closing));
}

// the pieces of a text in the shadow, as a call gives them
typedef struct
{
    FilePagePiece run[512];
    unsigned long long runs;
    unsigned long long opening;
    unsigned long long closing;
} TestRuns;

static FilePageAnswer runs_read(unsigned long long at, unsigned long long size, unsigned long long table, TestRuns *out)
{
    memor.set(&(MemoriaCfg){.dst = out, .val = 0, .bytes = EMBED_SIZEOF(*out)});
    return EMBED_CALL(file_paging_shadow_runs, FilePagingShadowCfg, .paged = &s_paged, .at = at, .size = size,
                      .table = table, .run = out->run, .runs = &out->runs, .opening = &out->opening,
                      .closing = &out->closing);
}

static void runs_same(const TestRuns *want, const TestRuns *have)
{
    TEST_ASSERT_EQUAL_UINT64(want->opening, have->opening);
    TEST_ASSERT_EQUAL_UINT64(want->closing, have->closing);
    TEST_ASSERT_EQUAL_UINT64(want->runs, have->runs);
    for (unsigned long long at = 0ULL; at < want->runs; at += 1ULL)
    {
        TEST_ASSERT_EQUAL_INT(want->run[at].written, have->run[at].written);
        TEST_ASSERT_EQUAL_UINT64(want->run[at].from, have->run[at].from);
        TEST_ASSERT_EQUAL_UINT64(want->run[at].to, have->run[at].to);
        TEST_ASSERT_EQUAL_UINT64(want->run[at].lines, have->run[at].lines);
    }
}

// a text of `copies` times the first `size` bytes of s_text put into the shadow, with its table made `step` bytes at a
// time. The place of the text goes into `at`, and the return is the place of the table
static unsigned long long text_tabled(unsigned int copies, unsigned long long size, unsigned long long step,
                                      unsigned long long *at)
{
    FilePageTable table = {0};
    for (unsigned int copy = 0u; copy < copies; copy += 1u)
    {
        unsigned long long copy_at = 0ULL;
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                                         .text = s_text, .size = size, .at_out = &copy_at));
        *at = (copy == 0u) ? copy_at : *at;
        table.at = *at;
        for (unsigned long long from = 0ULL; from < size; from += step)
        {
            file_paging_table_text(&(FilePagingTableCfg){.table = &table,
                                                         .text = s_text + from,
                                                         .size = ((size - from) < step) ? (size - from) : step,
                                                         .owner = g_checks_owner});
        }
    }
    const unsigned long long placed =
        file_paging_table_put(&(FilePagingTableCfg){.table = &table, .paged = &s_paged, .owner = g_checks_owner});
    TEST_ASSERT_NULL(table.cell);
    return placed;
}

void test_a_table_gives_the_pieces_that_the_walk_of_its_text_gives(void)
{
    file_opened("tabled.txt", "one\n", 4ULL);
    const unsigned long long whole = lines_written(20000u);
    static TestRuns s_walked;
    static TestRuns s_tabled;
    // a text that ends inside a line, one that ends at a line end, one line with no end, and parts of any size. The
    // pieces of the last one pass the first room of the table twice
    const unsigned long long size[5] = {whole - 5ULL, whole, 4ULL, whole, whole};
    const unsigned long long step[5] = {7777ULL, whole, 1ULL, 65536ULL, whole};
    const unsigned int copies[5] = {6u, 6u, 1u, 1u, 70u};
    for (unsigned int each = 0u; each < 5u; each += 1u)
    {
        unsigned long long at = 0ULL;
        const unsigned long long table = text_tabled(copies[each], size[each], step[each], &at);
        const unsigned long long bytes = copies[each] * size[each];
        TEST_ASSERT_TRUE(table >= (at + bytes));
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(at, bytes, 0ULL, &s_walked));
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(at, bytes, table, &s_tabled));
        runs_same(&s_walked, &s_tabled);
    }
    TEST_ASSERT_TRUE(s_tabled.runs > 128ULL);
}

void test_a_table_is_read_with_no_byte_of_its_text(void)
{
    file_opened("unread.txt", "one\n", 4ULL);
    const unsigned long long size = lines_written(20000u);
    static TestRuns s_walked;
    static TestRuns s_tabled;
    unsigned long long at = 0ULL;
    const unsigned long long table = text_tabled(1u, size, size, &at);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(at, size, 0ULL, &s_walked));
    // the shadow again with its table alone, and with no line end where the text was
    static char s_shadow[(1u << 18u) + 4096u];
    const unsigned long long used = s_paged.shadow_used;
    TEST_ASSERT_TRUE(used <= EMBED_SIZEOF(s_shadow));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_read, FilePagingShadowCfg, .paged = &s_paged,
                                                     .at = 0ULL, .bytes = s_shadow, .size = used));
    memor.set(&(MemoriaCfg){.dst = s_shadow + at, .val = 'x', .bytes = size});
    TEST_ASSERT_TRUE(platform_file_written(s_paged.shadow, s_shadow, used));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(at, size, table, &s_tabled));
    runs_same(&s_walked, &s_tabled);
}

void test_a_table_that_is_not_the_one_of_the_text_is_not_taken(void)
{
    file_opened("damaged.txt", "one\n", 4ULL);
    const unsigned long long size = lines_written(20000u);
    static TestRuns s_walked;
    static TestRuns s_read;
    unsigned long long first = 0ULL;
    unsigned long long second = 0ULL;
    const unsigned long long first_table = text_tabled(1u, size, size, &first);
    const unsigned long long second_table = text_tabled(1u, size, size, &second);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(first, size, 0ULL, &s_walked));
    // the table of another text, a place inside the text, a place inside the table, and one past the shadow
    const unsigned long long wrong[4] = {second_table, first + 8ULL, first_table + 8ULL, s_paged.shadow_used};
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(first, size, wrong[each], &s_read));
        runs_same(&s_walked, &s_read);
    }
    // each byte of the table changed in turn: the walk gives the pieces, or the change is in no member
    static char s_shadow[(1u << 18u) + 4096u];
    const unsigned long long used = first_table + 256ULL;
    TEST_ASSERT_TRUE(used <= EMBED_SIZEOF(s_shadow));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_read, FilePagingShadowCfg, .paged = &s_paged,
                                                     .at = 0ULL, .bytes = s_shadow, .size = used));
    for (unsigned long long byte = first_table; byte < (first_table + 40ULL); byte += 1ULL)
    {
        s_shadow[byte] ^= 0x55;
        TEST_ASSERT_TRUE(platform_file_written(s_paged.shadow, s_shadow, used));
        s_shadow[byte] ^= 0x55;
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(first, size, first_table, &s_read));
        runs_same(&s_walked, &s_read);
    }
}

// the lines of the text of a case as an array has them, each by its number, and the most that it has room for
#define MODEL_LINES 4096u
static unsigned int s_model[MODEL_LINES];
static unsigned int s_modeled;

// the lines from `from` to before `to` of the array changed to `count` lines numbered from `number`
static void model_put(unsigned int from, unsigned int to, unsigned int count, unsigned int number)
{
    static unsigned int s_after[MODEL_LINES];
    const unsigned int rest = s_modeled - to;
    TEST_ASSERT_TRUE((from + count + rest) <= MODEL_LINES);
    memor.cpy(&(MemoriaCfg){.dst = s_after, .src = &s_model[to], .bytes = rest * EMBED_SIZEOF(s_after[0])});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_model[from + at] = number + at;
    }
    memor.cpy(&(MemoriaCfg){.dst = &s_model[from + count], .src = s_after, .bytes = rest * EMBED_SIZEOF(s_after[0])});
    s_modeled = from + count + rest;
}

// the text of the line numbered `number`, into `text`
static void model_line(unsigned int number, char *text)
{
    VerbaLinea line = {text, 32u, 0ULL};
    mmgr_line_put(&line, "line ");
    mmgr_line_decimal(&line, number, 1u);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
}

void test_many_edits_give_the_lines_that_an_array_gives(void)
{
    // the lines of the file, with none after its last line end
    s_modeled = 1000u;
    const unsigned long long size = lines_written(s_modeled) - 1ULL;
    file_opened("modeled.txt", s_text, size);
    for (unsigned int at = 0u; at < s_modeled; at += 1u)
    {
        s_model[at] = at;
    }
    unsigned int number = 100000u;
    unsigned int seed = 2463534242u;
    FilePageLines lines = {.owner = g_checks_owner};
    for (unsigned int edit = 0u; edit < 400u; edit += 1u)
    {
        seed ^= seed << 13u;
        seed ^= seed >> 17u;
        seed ^= seed << 5u;
        const unsigned int from = seed % (s_modeled + 1u);
        const unsigned int room = s_modeled - from;
        const unsigned int taken = (seed >> 12u) % 5u;
        const unsigned int to = from + ((taken < room) ? taken : room);
        const unsigned int count = (seed >> 20u) % 5u;
        char text[256];
        VerbaLinea put = {text, EMBED_SIZEOF(text), 0ULL};
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            char one[32];
            model_line(number + at, one);
            mmgr_line_put(&put, one);
            mmgr_line_ch(&put, '\n');
        }
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged,
                                                         .from = from, .to = to, .text = text, .size = put.at));
        model_put(from, to, count, number);
        number += count;
        int done = 0;
        TEST_ASSERT_EQUAL_UINT64(s_modeled,
                                 EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &s_paged, .done = &done));
        // three lines far apart in one read, one of them at the edit, and the last line
        const unsigned int last = s_modeled - 1u;
        const unsigned int near = (from < last) ? from : last;
        const unsigned int place[3] = {near / 2u, near, last};
        FilePageRange range[3];
        unsigned int ranges = 0u;
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            if ((ranges == 0u) || (place[at] >= range[ranges - 1u].to))
            {
                range[ranges] = (FilePageRange){place[at], place[at] + 1ULL};
                ranges += 1u;
            }
        }
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_ranges_get, FilePagingRangesCfg, .paged = &s_paged,
                                                         .range = range, .count = ranges, .lines = &lines));
        TEST_ASSERT_EQUAL_UINT64(ranges, lines.count);
        for (unsigned int at = 0u; at < ranges; at += 1u)
        {
            char want[32];
            model_line(s_model[range[at].from], want);
            // the lines of a read have no zero between them
            TEST_ASSERT_EQUAL_UINT64(cellul.len(&(CatenaFinitaCfg){.src = want, .cap = EMBED_SIZEOF(want)}),
                                     lines.length[at]);
            TEST_ASSERT_EQUAL_MEMORY(want, lines.text + lines.start[at], lines.length[at]);
        }
    }
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    // each line of the text on its own at the end
    for (unsigned int at = 0u; at < s_modeled; at += 1u)
    {
        char want[32];
        model_line(s_model[at], want);
        line_is(at, want);
    }
}

// the parts of a scattered text that a case put, and the part that it refuses, 0 for none
static unsigned int s_parts;
static unsigned int s_part_refused;

// a part put into the shadow with other bytes after it, as an edit in that time puts them
static FilePageAnswer part_put(const FilePagingPartCfg *part)
{
    unsigned long long other = 0ULL;
    s_parts += 1u;
    TEST_ASSERT_EQUAL_INT('\n', part->text[part->size - 1ULL]);
    if (s_parts == s_part_refused)
    {
        return FILE_PAGE_SHADOW_UNWRITTEN;
    }
    const FilePageAnswer put = EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                          .text = part->text, .size = part->size, .at_out = part->at_out);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                                     .text = "other", .size = 5ULL, .at_out = &other));
    return put;
}

// The span of `copy` from the byte `from_byte` of the line `from` to the byte `to_byte` of the line `to` made a
// scattered text. The first line is `first` and the last one `last`. The size goes into `size`, and the return is the
// byte of the table
static unsigned long long span_tabled(FilePaged *copy, unsigned int from, unsigned int from_byte, unsigned int to,
                                      unsigned int to_byte, unsigned long long *size)
{
    char first[40];
    char last[32];
    model_line(s_model[from], first);
    model_line(s_model[to], last);
    unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = first, .cap = 32u});
    first[length] = '\n';
    length += 1ULL;
    FilePageTable table = {.at = FILE_PAGE_SCATTERED, .opened = 1};
    table.opening = length - from_byte;
    table.size = table.opening;
    table.tail = to_byte;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                     .text = first + from_byte, .size = table.opening, .at_out = &table.opening_at));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                                     .text = last, .size = to_byte, .at_out = &table.tail_at));
    TEST_ASSERT_EQUAL_INT(
        FILE_PAGE_DONE,
        file_paging_table_lines(&(FilePagingSpanCfg){
            .table = &table, .copy = copy, .from = from + 1ULL, .to = to, .put = part_put, .owner = g_checks_owner}));
    *size = table.size + table.tail;
    return file_paging_table_put(&(FilePagingTableCfg){.table = &table, .paged = &s_paged, .owner = g_checks_owner});
}

// the text of the model with some of its lines in the shadow
static void model_opened(const char *name, unsigned int count)
{
    s_parts = 0u;
    s_part_refused = 0u;
    s_modeled = count;
    file_opened(name, s_text, lines_written(count) - 1ULL);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_model[at] = at;
    }
    for (unsigned int at = 0u; at < 30u; at += 1u)
    {
        char text[32];
        const unsigned int place = (at * 37u) % s_modeled;
        model_line(500000u + at, text);
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = EMBED_SIZEOF(text)});
        text[length] = '\n';
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                              EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged, .from = place,
                                         .to = place + (at % 2u), .text = text, .size = length + 1ULL));
        model_put(place, place + (at % 2u), 1u, 500000u + at);
    }
}

void test_a_copy_has_an_index_that_no_thread_reads(void)
{
    file_opened("copied.txt", "one\r\ntwo\nthree\n", 15ULL);
    // the thread of the index stores `done` first and clears `read_state` after that, and a copy can fall between the
    // two
    EMBED_ATOMIC_STORE(&s_paged.index.read_state, 1u);
    EMBED_ATOMIC_STORE(&s_paged.index.cancel, 1u);
    FilePaged copy;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = &s_paged, .copy = &copy));
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&copy.index.done));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&copy.index.read_state));
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&copy.index.cancel));
    TEST_ASSERT_EQUAL_UINT64(EMBED_ATOMIC_LOAD(&s_paged.index.starts), EMBED_ATOMIC_LOAD(&copy.index.starts));
    TEST_ASSERT_EQUAL_UINT64(EMBED_ATOMIC_LOAD(&s_paged.index.lines), EMBED_ATOMIC_LOAD(&copy.index.lines));
    // the plain fields on both sides of the words
    TEST_ASSERT_EQUAL_STRING(s_paged.path, copy.path);
    TEST_ASSERT_EQUAL_PTR(s_paged.index.start, copy.index.start);
    TEST_ASSERT_EQUAL_PTR(s_paged.index.line, copy.index.line);
    TEST_ASSERT_EQUAL_UINT64(s_paged.index.starts_max, copy.index.starts_max);
    TEST_ASSERT_EQUAL_INT(1, copy.index.mixed);
    TEST_ASSERT_EQUAL_UINT64(s_paged.index.read_to, copy.index.read_to);
    TEST_ASSERT_EQUAL_UINT(s_paged.index.tail_size, copy.index.tail_size);
    TEST_ASSERT_EQUAL_MEMORY(s_paged.index.tail, copy.index.tail, sizeof(copy.index.tail));
    TEST_ASSERT_EQUAL_PTR(s_paged.owner, copy.owner);
    TEST_ASSERT_EQUAL_UINT(s_paged.pieces, copy.pieces);
    EMBED_ATOMIC_STORE(&s_paged.index.read_state, 0u);
    EMBED_ATOMIC_STORE(&s_paged.index.cancel, 0u);
    EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &copy);
}

void test_a_span_taken_from_a_copy_reads_as_its_lines_after_edits(void)
{
    model_opened("scattered.txt", 1000u);
    FilePaged copy;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = &s_paged, .copy = &copy));
    const unsigned int from[4] = {0u, 3u, 36u, 500u};
    const unsigned int to[4] = {s_modeled - 1u, 4u, 700u, 502u};
    // the text goes out of the paged text, and the copy has it still
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged, .from = 0ULL,
                                                     .to = s_modeled, .text = "end\n", .size = 4ULL));
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        static char s_want[1u << 16u];
        static char s_have[1u << 16u];
        VerbaLinea want = {s_want, EMBED_SIZEOF(s_want), 0ULL};
        for (unsigned int at = from[each]; at <= to[each]; at += 1u)
        {
            char line[32];
            model_line(s_model[at], line);
            const unsigned int skip = (at == from[each]) ? 2u : 0u;
            mmgr_line_put_n(&want, line + skip,
                            (at == to[each]) ? 3ULL : (cellul.len(&(CatenaFinitaCfg){.src = line, .cap = 32u}) - skip));
            mmgr_line_put_n(&want, "\n", (at < to[each]) ? 1ULL : 0ULL);
        }
        unsigned long long size = 0ULL;
        const unsigned long long table = span_tabled(&copy, from[each], 2u, to[each], 3u, &size);
        TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, table);
        TEST_ASSERT_EQUAL_UINT64(want.at, size);
        FilePagingShadowCfg call = {.paged = &s_paged, .at = FILE_PAGE_SCATTERED, .size = size, .table = table};
        call.run_max = file_paging_shadow_runs_max(&call);
        static FilePagePiece s_run[256];
        TEST_ASSERT_TRUE(call.run_max <= 256ULL);
        unsigned long long runs = 0ULL;
        unsigned long long opening = 0ULL;
        unsigned long long closing = 0ULL;
        unsigned long long opening_at = 0ULL;
        unsigned long long closing_at = 0ULL;
        call.run = s_run;
        call.runs = &runs;
        call.opening = &opening;
        call.closing = &closing;
        call.opening_at = &opening_at;
        call.closing_at = &closing_at;
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_shadow_runs(&call));
        // the first line, the pieces and the last line, one after the other
        unsigned long long have = 0ULL;
        for (unsigned long long at = 0ULL; at < (runs + 2ULL); at += 1ULL)
        {
            const int head = at == 0ULL;
            const int tail = at == (runs + 1ULL);
            const unsigned long long begin = head ? opening_at : (tail ? closing_at : s_run[at - 1ULL].from);
            const unsigned long long bytes = head ? opening : (tail ? (size - closing) : (s_run[at - 1ULL].to - begin));
            TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                                  EMBED_CALL(file_paging_shadow_read, FilePagingShadowCfg, .paged = &s_paged,
                                             .at = begin, .bytes = s_have + have, .size = bytes));
            have += bytes;
        }
        TEST_ASSERT_EQUAL_UINT64(size, have);
        TEST_ASSERT_EQUAL_MEMORY(s_want, s_have, size);
        // no walk can read a text in many places, and a table that is not its own gives no line
        call.table = table + 8ULL;
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNREAD, file_paging_shadow_runs(&call));
        call.table = 0ULL;
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNREAD, file_paging_shadow_runs(&call));
    }
    EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &copy);
}

void test_lines_that_the_shadow_has_are_in_a_table_with_no_new_byte(void)
{
    file_opened("shared.txt", "one\ntwo\n", 8ULL);
    const unsigned long long size = lines_written(20000u);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged, .from = 1ULL,
                                                     .to = 1ULL, .text = s_text, .size = size));
    FilePaged copy;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = &s_paged, .copy = &copy));
    s_parts = 0u;
    s_part_refused = 0u;
    FilePageTable table = {.at = FILE_PAGE_SCATTERED, .opened = 1};
    FilePagingSpanCfg span = {
        .table = &table, .copy = &copy, .from = 1ULL, .to = 20001ULL, .put = part_put, .owner = g_checks_owner};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_table_lines(&span));
    TEST_ASSERT_EQUAL_UINT(0u, s_parts);
    TEST_ASSERT_EQUAL_UINT64(size, table.size);
    // a line of the file needs a part, and the refusal of a part is the answer
    s_part_refused = 1u;
    span.to = 20002ULL;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNWRITTEN, file_paging_table_lines(&span));
    // lines past the text are no lines to take
    s_part_refused = 0u;
    span.to = 30000ULL;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, file_paging_table_lines(&span));
    file_paging_table_free(&(FilePagingTableCfg){.table = &table, .owner = g_checks_owner});
    EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &copy);
}

// the next number of the generator at `state`, below `below`
static unsigned int next_random(unsigned int *state, unsigned int below)
{
    *state ^= *state << 13u;
    *state ^= *state >> 17u;
    *state ^= *state << 5u;
    return *state % below;
}

// `count` lines into `text`: empty ones, short ones, and some that a span of the index does not have. Each ends in the
// end that `ends` gives in its turn, and the last one has no end where `open` is 1
static unsigned long long ends_written(char *text, unsigned long long capacity, unsigned int count,
                                       const char *const ends[4], int open, unsigned int *state)
{
    VerbaLinea line = {text, capacity, 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int size = (next_random(state, 200u) == 0u) ? 3000u : next_random(state, 12u);
        for (unsigned int each = 0u; each < size; each += 1u)
        {
            mmgr_line_ch(&line, (char)('a' + (int)next_random(state, 26u)));
        }
        if (!open || ((at + 1u) < count))
        {
            mmgr_line_put(&line, ends[at % 4u]);
        }
    }
    TEST_ASSERT_TRUE(mmgr_line_ok(&line));
    return line.at;
}

// the whole file at `path`, `size` bytes, in a cell that the caller gives back
static char *file_whole(const char *path, unsigned long long *size)
{
    unsigned long long got = 0ULL;
    TEST_ASSERT_TRUE(platform_file_size(path, size));
    char *const bytes = g_platform_guard->temporary_buf_alloc(*size + 1ULL, g_checks_owner);
    TEST_ASSERT_NOT_NULL(bytes);
    TEST_ASSERT_TRUE((*size == 0ULL) || platform_file_read_at(path, 0ULL, bytes, *size, &got));
    TEST_ASSERT_EQUAL_UINT64(*size, got);
    return bytes;
}

// The write of the open text gives the bytes of the write a line at a time. Its index has the lines and the starts of
// the file, as a read of the file tells them
static void write_is_whole(int expects_known)
{
    char fast[PLATFORM_PATH_BYTES];
    char slow[PLATFORM_PATH_BYTES];
    path_joined("fast.txt", fast);
    path_joined("slow.txt", slow);
    FilePageStarts starts = {0};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_write, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = fast, .starts = &starts));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_lines_write, FilePagingOpenCfg, .paged = &s_paged, .path = slow));
    unsigned long long size = 0ULL;
    unsigned long long slow_size = 0ULL;
    char *const bytes = file_whole(fast, &size);
    char *const slow_bytes = file_whole(slow, &slow_size);
    TEST_ASSERT_EQUAL_UINT64(slow_size, size);
    TEST_ASSERT_TRUE((size == 0ULL) ||
                     (memor.cmp(&(MemoriaCfg){.src = bytes, .other = slow_bytes, .bytes = (embed_word)size}) == 0));
    static FilePaged s_given;
    static FilePaged s_read;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_given, .path = fast, .shadow = "",
                                     .starts = &starts, .owner = g_checks_owner));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_read,
                                                     .path = fast, .shadow = "", .owner = g_checks_owner));
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_read);
    if (expects_known)
    {
        TEST_ASSERT_TRUE(starts.known);
    }
    if (EMBED_ATOMIC_LOAD(&s_given.index.done))
    {
        TEST_ASSERT_EQUAL_UINT64(EMBED_ATOMIC_LOAD(&s_read.index.lines), EMBED_ATOMIC_LOAD(&s_given.index.lines));
        TEST_ASSERT_EQUAL_INT(s_read.index.mixed, s_given.index.mixed);
        unsigned long long line = 0ULL;
        unsigned long long at = 0ULL;
        FilePageRecord before = {0};
        for (FilePageRecord record = {0}; file_paging_record_at(&s_given, &record); record.at_index += 1ULL)
        {
            while ((line < record.line) && (at < size))
            {
                line += (bytes[at] == '\n') ? 1ULL : 0ULL;
                at += 1ULL;
            }
            TEST_ASSERT_EQUAL_UINT64(line, record.line);
            TEST_ASSERT_EQUAL_UINT64(at, record.at);
            // the lines between two starts stay few, and thus a read of one line stays short
            TEST_ASSERT_LESS_THAN_UINT64(4ULL * FILE_PAGE_STEP, record.line - before.line);
            before = record;
        }
    }
    else
    {
        TEST_ASSERT_FALSE(expects_known);
    }
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_given);
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_read);
    file_paging_starts_free(&starts);
    g_platform_guard->buf_release(bytes, g_checks_owner);
    g_platform_guard->buf_release(slow_bytes, g_checks_owner);
}

// random edits of a text with the ends `ends`, with a write after some of them
static void writes_after_edits(const char *name, const char *const ends[4], int open, int expects_known)
{
    static char s_put[1u << 18u];
    static const char *const s_ends_put[4] = {"\n", "\n", "\n", "\n"};
    static const char *const s_ends_odd[4] = {"\n", "\r\n", "\n", "\n"};
    unsigned int state = 88172645u + (unsigned int)open;
    const unsigned long long size = ends_written(s_text, EMBED_SIZEOF(s_text), 9000u, ends, open, &state);
    file_opened(name, s_text, size);
    write_is_whole(expects_known);
    for (unsigned int step = 0u; step < 60u; step += 1u)
    {
        const unsigned long long total = total_whole();
        const unsigned long long from = next_random(&state, (unsigned int)total + 1u);
        const unsigned int most = ((step % 9u) == 8u) ? 4000u : 4u;
        const unsigned long long taken = next_random(&state, most);
        const unsigned long long to = ((from + taken) < total) ? (from + taken) : total;
        const unsigned int count = ((step % 7u) == 6u) ? 3000u : next_random(&state, 4u);
        const unsigned long long bytes =
            ends_written(s_put, EMBED_SIZEOF(s_put), count, ((step % 11u) == 10u) ? s_ends_odd : s_ends_put, 0, &state);
        // a text has one line at least
        if (((to - from) < total) || (count != 0u))
        {
            TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged,
                                                             .from = from, .to = to, .text = s_put, .size = bytes));
        }
        if ((step % 4u) == 3u)
        {
            write_is_whole(expects_known);
        }
    }
}

void test_a_write_by_ranges_gives_the_bytes_of_a_write_by_lines_and_the_index_of_its_file(void)
{
    static const char *const s_ends[4] = {"\n", "\n", "\n", "\n"};
    writes_after_edits("ends.txt", s_ends, 0, 1);
}

void test_a_write_by_ranges_of_a_text_with_no_last_line_end(void)
{
    static const char *const s_ends[4] = {"\n", "\n", "\n", "\n"};
    writes_after_edits("open.txt", s_ends, 1, 1);
}

void test_a_write_by_ranges_puts_a_carriage_return_after_each_line_of_the_shadow(void)
{
    static const char *const s_ends[4] = {"\r\n", "\r\n", "\r\n", "\r\n"};
    writes_after_edits("carriage.txt", s_ends, 0, 1);
}

void test_a_file_with_two_kinds_of_line_ends_gets_the_first_kind(void)
{
    static const char *const s_ends[4] = {"\n", "\n", "\r\n", "\n"};
    static const char *const s_carriage[4] = {"\r\n", "\r\n", "\n", "\r\n"};
    writes_after_edits("mixed.txt", s_ends, 0, 0);
    tearDown();
    writes_after_edits("mixed_carriage.txt", s_carriage, 1, 0);
}

// `text` put after the bytes of the open file by another program
static void file_appended(const char *text, unsigned long long size)
{
    TEST_ASSERT_TRUE(platform_file_appended(s_paged.path, text, size));
}

void test_a_file_that_grows_has_its_new_bytes_read_alone(void)
{
    file_opened("grown.txt", "one\ntwo\nthr", 11ULL);
    TEST_ASSERT_EQUAL_UINT64(11ULL, s_paged.index.read_to);
    TEST_ASSERT_FALSE(EMBED_CALL(file_paging_grown, FilePagingCfg, .paged = &s_paged));
    file_appended("ee\nfour\n", 8ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(file_paging_grown, FilePagingCfg, .paged = &s_paged));
    // the lines before the new bytes read while the index is open
    line_is(1ULL, "two");
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged);
    TEST_ASSERT_EQUAL_UINT64(5ULL, total_whole());
    TEST_ASSERT_EQUAL_UINT64(19ULL, s_paged.index.read_to);
    line_is(2ULL, "three");
    line_is(3ULL, "four");
    line_is(4ULL, "");
    // an edit and a write come after it as they do after an open
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(3ULL, 4ULL, "4\n"));
    line_is(3ULL, "4");
    write_is_whole(0);
    // a text with an edit does not grow
    file_appended("five\n", 5ULL);
    TEST_ASSERT_FALSE(EMBED_CALL(file_paging_grown, FilePagingCfg, .paged = &s_paged));
}

void test_a_file_that_grows_many_times_reads_as_one_opened_whole(void)
{
    unsigned long long size = 0ULL;
    char line[32];
    static char s_all[1u << 18u];
    for (unsigned int at = 0u; at < 6000u; at += 1u)
    {
        VerbaLinea put_line = {line, EMBED_SIZEOF(line), 0ULL};
        mmgr_line_put(&put_line, "row ");
        mmgr_line_decimal(&put_line, at, 1u);
        mmgr_line_ch(&put_line, '\n');
        const unsigned long long length = mmgr_line_finish(&put_line);
        memor.cpy(&(MemoriaCfg){.dst = s_all + size, .src = line, .bytes = length});
        size += length;
    }
    file_opened("many.txt", s_all, 1000ULL);
    // parts of every size, which end inside lines too
    unsigned long long part = 1ULL;
    for (unsigned long long at = 1000ULL; at < size;)
    {
        const unsigned long long take = (part < (size - at)) ? part : (size - at);
        file_appended(s_all + at, take);
        if (!EMBED_CALL(file_paging_grown, FilePagingCfg, .paged = &s_paged))
        {
            // the cell of the starts is full, and a new open makes a larger one
            char path[PLATFORM_PATH_BYTES];
            memor.cpy(&(MemoriaCfg){.dst = path, .src = s_paged.path, .bytes = EMBED_SIZEOF(path)});
            EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
            TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged,
                                                             .path = path, .shadow = "", .owner = g_checks_owner));
        }
        EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged);
        at += take;
        part = (part * 3ULL) + 1ULL;
        part = (part > 9000ULL) ? 1ULL : part;
    }
    TEST_ASSERT_EQUAL_UINT64(6001ULL, total_whole());
    line_is(0ULL, "row 0");
    line_is(1025ULL, "row 1025");
    line_is(5999ULL, "row 5999");
    line_is(6000ULL, "");
}

void test_a_file_with_other_bytes_before_its_growth_is_not_taken_as_grown(void)
{
    file_opened("other.txt", "one\ntwo\nthree\n", 14ULL);
    TEST_ASSERT_TRUE(platform_file_written(s_paged.path, "one\nx\ntwo\nthree\nfour\n", 21ULL));
    TEST_ASSERT_FALSE(EMBED_CALL(file_paging_grown, FilePagingCfg, .paged = &s_paged));
    TEST_ASSERT_TRUE(platform_file_written(s_paged.path, "one\n", 4ULL));
    TEST_ASSERT_FALSE(EMBED_CALL(file_paging_grown, FilePagingCfg, .paged = &s_paged));
    TEST_ASSERT_EQUAL_UINT64(4ULL, total_whole());
}

// the index that a reader made of the file, and the one of its open, are the same, and an open takes it
static void starts_are_the_index(const FilePageStarts *made, const char *text)
{
    FilePageStarts have = {0};
    TEST_ASSERT_TRUE(file_paging_starts_of(&s_paged, &have));
    TEST_ASSERT_EQUAL_UINT64(have.count, made->count);
    TEST_ASSERT_EQUAL_UINT64(have.lines, made->lines);
    TEST_ASSERT_EQUAL_UINT64(have.size, made->size);
    TEST_ASSERT_EQUAL_INT(have.crlf, made->crlf);
    TEST_ASSERT_EQUAL_INT(have.mixed, made->mixed);
    for (unsigned long long at = 0ULL; at < have.count; at += 1ULL)
    {
        unsigned long long found[4] = {1ULL, 2ULL, 3ULL, 4ULL};
        const void *const cells[4] = {have.at, made->at, have.line, made->line};
        for (unsigned int cell = 0u; cell < 4u; cell += 1u)
        {
            TEST_ASSERT_TRUE(
                platform_movable_read(cells[cell], at * EMBED_SIZEOF(found[0]), &found[cell], EMBED_SIZEOF(found[0])));
        }
        TEST_ASSERT_EQUAL_UINT64(found[0], found[1]);
        TEST_ASSERT_EQUAL_UINT64(found[2], found[3]);
    }
    file_paging_starts_free(&have);
    char path[PLATFORM_PATH_BYTES];
    memor.cpy(&(MemoriaCfg){.dst = path, .src = s_paged.path, .bytes = EMBED_SIZEOF(path)});
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged, .path = path, .shadow = "",
                                     .starts = made, .owner = g_checks_owner));
    TEST_ASSERT_TRUE(EMBED_ATOMIC_LOAD(&s_paged.index.done));
    line_is(0ULL, text);
}

void test_a_reader_of_a_file_makes_the_index_that_its_open_takes(void)
{
    static const char *const s_ends[3] = {"\n", "\r\n", "\n\r\n"};
    static const unsigned long long s_steps[5] = {1ULL, 7ULL, 1000ULL, 65536ULL, 1ULL << 20u};
    for (unsigned int kind = 0u; kind < 3u; kind += 1u)
    {
        VerbaLinea all = {s_text, EMBED_SIZEOF(s_text), 0ULL};
        while (all.at < 200000ULL)
        {
            mmgr_line_put(&all, "row");
            mmgr_line_put(&all, s_ends[kind]);
        }
        mmgr_line_put(&all, "the end");
        const unsigned long long size = mmgr_line_finish(&all);
        for (unsigned int step = 0u; step < 5u; step += 1u)
        {
            file_opened("starts.txt", s_text, size);
            FilePageStarts made = {0};
            TEST_ASSERT_TRUE(file_paging_starts_begun(&made, g_checks_owner));
            for (unsigned long long at = 0ULL; at < size; at += s_steps[step])
            {
                const unsigned long long most = size - at;
                // Explicit cast reads the text as the bytes of the file
                file_paging_starts_read(&made, (const unsigned char *)s_text + at,
                                        (s_steps[step] < most) ? s_steps[step] : most);
            }
            starts_are_the_index(&made, "row");
            file_paging_starts_free(&made);
            tearDown();
        }
    }
}

void test_a_text_with_an_edit_gives_no_index_of_its_file(void)
{
    file_opened("edited.txt", "one\ntwo\n", 8ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 1ULL, "1\n"));
    FilePageStarts none = {0};
    TEST_ASSERT_FALSE(file_paging_starts_of(&s_paged, &none));
    TEST_ASSERT_NULL(none.at);
}

void test_a_shadow_with_no_text_gives_its_bytes_back(void)
{
    char shadow[PLATFORM_PATH_BYTES];
    char bytes[8] = {0};
    unsigned long long at = 9ULL;
    unsigned long long size = 0ULL;
    path_joined("alone.~", shadow);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged, .path = "",
                                                     .shadow = shadow, .owner = g_checks_owner));
    s_open = 1;
    TEST_ASSERT_FALSE(platform_file_size(shadow, &size));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                                     .text = "first", .size = 5ULL, .at_out = &at));
    TEST_ASSERT_EQUAL_UINT64(0ULL, at);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                                     .text = "next", .size = 4ULL, .at_out = &at));
    TEST_ASSERT_EQUAL_UINT64(5ULL, at);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_read, FilePagingShadowCfg, .paged = &s_paged,
                                                     .bytes = bytes, .size = 6ULL, .at = 3ULL));
    TEST_ASSERT_EQUAL_MEMORY("stnext", bytes, 6);
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
    s_open = 0;
    TEST_ASSERT_FALSE(platform_file_size(shadow, &size));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_UNREAD, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged,
                                                       .path = "", .shadow = "", .owner = g_checks_owner));
}

void test_a_sweep_keeps_the_shadow_of_this_process_alone(void)
{
    char own[PATH_MAX_LEN];
    char left[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(
        EMBED_CALL(file_paging_shadow_named, FilePagingNameCfg, .name = "swept", .number = 7ULL, .path = own));
    TEST_ASSERT_TRUE(platform_file_written(own, "a", 1ULL));
    // a process that no system has: its number is past each limit
    VerbaLinea line = mmgr_line_over(left, EMBED_SIZEOF(left));
    char folder[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_path_parent, PathOutTypeCtx, .path = own, .out = folder));
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, 0x2f);
    mmgr_line_put(&line, "2000000011-7");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    TEST_ASSERT_TRUE(platform_file_written(left, "a", 1ULL));
    EMBED_CALL(file_paging_shadows_swept, FilePagingNameCfg, .name = "swept");
    TEST_ASSERT_TRUE(platform_file_size(own, &size));
    TEST_ASSERT_FALSE(platform_file_size(left, &size));
    TEST_ASSERT_TRUE(platform_file_removed(own));
}

void test_a_small_text_is_written_by_ranges_as_by_lines(void)
{
    static const char *const s_texts[8] = {"", "\n", "a", "a\r", "a\n", "a\r\n", "\r\n\r\n", "a\n\r\nb\r"};
    static const char *const s_puts[4] = {"\n", "x\n", "x\r\n", "x\n\n"};
    for (unsigned int at = 0u; at < 32u; at += 1u)
    {
        const char *const text = s_texts[at % 8u];
        file_opened("small.txt", text, cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 16u}));
        write_is_whole(0);
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 0ULL, s_puts[at / 8u]));
        write_is_whole(0);
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(total_whole(), total_whole(), s_puts[at / 8u]));
        write_is_whole(0);
        tearDown();
    }
}

#if defined(__linux__)
// the ends of the lines of the file of a swept run, by turns
static const char *const *s_swept_ends;

// the bytes of the file at `path` into `bytes`: their count, or ~0 where it does not read
static unsigned long long swept_read(const char *path, char *bytes, unsigned long long capacity)
{
    unsigned long long size = 0ULL;
    return platform_file_read(path, bytes, capacity, &size) ? size : ~0ULL;
}

// A file opened, read, changed and written, with each answer taken as it comes. The write that succeeds gives every
// line of the model, and a put that the code refuses changes none. 0, or the number of the step that is wrong
static int swept_run(void)
{
    static char s_made[1u << 18u];
    static char s_want[1u << 18u];
    char path[PLATFORM_PATH_BYTES];
    char shadow[PLATFORM_PATH_BYTES];
    char out[PLATFORM_PATH_BYTES];
    path_joined("swept.txt", path);
    path_joined("swept.~", shadow);
    path_joined("swept_out.txt", out);
    VerbaLinea text = mmgr_line_over(s_text, sizeof(s_text));
    s_modeled = 1500u;
    for (unsigned int at = 0u; at < s_modeled; at += 1u)
    {
        char line[32];
        s_model[at] = at;
        model_line(at, line);
        mmgr_line_put(&text, line);
        mmgr_line_put(&text, ((at + 1u) < s_modeled) ? s_swept_ends[at % 2u] : "");
    }
    FilePaged paged;
    if (!platform_file_written(path, s_text, text.at) ||
        (EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &paged, .path = path, .shadow = shadow,
                    .owner = g_checks_owner) != FILE_PAGE_DONE))
    {
        return 0;
    }
    int wrong = 0;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &paged);
    FilePageStarts starts = {0};
    (void)file_paging_starts_of(&paged, &starts);
    file_paging_starts_free(&starts);
    // two edits in one list, one edit alone, and lines that go into the shadow first
    const FilePageEdit edits[2] = {{2ULL, 4ULL, "line 7000\n", 10ULL}, {10ULL, 10ULL, "line 8000\nline 8001\n", 20ULL}};
    if (EMBED_CALL(file_paging_put_each, FilePagingPutEachCfg, .paged = &paged, .edit = edits, .count = 2ULL) ==
        FILE_PAGE_DONE)
    {
        model_put(10u, 10u, 2u, 8000u);
        model_put(2u, 4u, 1u, 7000u);
    }
    if (EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &paged, .from = 11ULL, .to = 12ULL,
                   .text = "line 9000\nline 9001\n", .size = 20ULL) == FILE_PAGE_DONE)
    {
        model_put(11u, 12u, 2u, 9000u);
    }
    FilePagePiece run[4];
    unsigned long long runs = 0ULL;
    if (EMBED_CALL(file_paging_shadow_lines, FilePagingShadowCfg, .paged = &paged, .text = "line 6000\n", .size = 10ULL,
                   .run = run, .runs = &runs) == FILE_PAGE_DONE)
    {
        const FilePageEdit in = {.from = 1ULL, .to = 1ULL, .run = run, .runs = runs};
        if (EMBED_CALL(file_paging_put_each, FilePagingPutEachCfg, .paged = &paged, .edit = &in, .count = 1ULL) ==
            FILE_PAGE_DONE)
        {
            model_put(1u, 1u, 1u, 6000u);
        }
    }
    // the lines of three ranges, over the file and the shadow
    const FilePageRange range[3] = {{0ULL, 3ULL}, {9ULL, 15ULL}, {1200ULL, 1202ULL}};
    FilePageLines lines = {.owner = g_checks_owner};
    if (EMBED_CALL(file_paging_ranges_get, FilePagingRangesCfg, .paged = &paged, .range = range, .count = 3ULL,
                   .lines = &lines) == FILE_PAGE_DONE)
    {
        unsigned long long line = 0ULL;
        for (unsigned int each = 0u; each < 3u; each += 1u)
        {
            for (unsigned long long at = range[each].from; (at < range[each].to) && (line < lines.count); at += 1ULL)
            {
                char want[32];
                model_line(s_model[at], want);
                const unsigned long long size = CLI_UNITY_LENGTH(want);
                wrong = ((lines.length[line] == size) &&
                         (memor.cmp(&(MemoriaCfg){
                              .src = lines.text + lines.start[line], .other = want, .bytes = (embed_word)size}) == 0))
                            ? wrong
                            : 1;
                line += 1ULL;
            }
        }
    }
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    // a text with its table, and the pieces that the table gives
    FilePageTable table = {0};
    unsigned long long at = 0ULL;
    if (EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &paged, .text = "a\nb\nc", .size = 5ULL,
                   .at_out = &at) == FILE_PAGE_DONE)
    {
        table.at = at;
        file_paging_table_text(
            &(FilePagingTableCfg){.table = &table, .text = "a\nb\nc", .size = 5ULL, .owner = g_checks_owner});
        const unsigned long long placed =
            file_paging_table_put(&(FilePagingTableCfg){.table = &table, .paged = &paged, .owner = g_checks_owner});
        unsigned long long opening = 0ULL;
        unsigned long long closing = 0ULL;
        runs = 0ULL;
        if (EMBED_CALL(file_paging_shadow_runs, FilePagingShadowCfg, .paged = &paged, .at = at, .size = 5ULL,
                       .table = placed, .run = run, .runs = &runs, .opening = &opening,
                       .closing = &closing) == FILE_PAGE_DONE)
        {
            wrong = ((runs == 1ULL) && (opening == 2ULL) && (closing == 4ULL)) ? wrong : 2;
        }
    }
    // a copy of the text, the lines of it that go into a table, and its write
    FilePaged copy;
    if (EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = &paged, .copy = &copy) == FILE_PAGE_DONE)
    {
        FilePageTable span = {.at = FILE_PAGE_SCATTERED, .opened = 1};
        s_parts = 0u;
        s_part_refused = 1u;
        (void)file_paging_table_lines(&(FilePagingSpanCfg){
            .table = &span, .copy = &copy, .from = 0ULL, .to = 20ULL, .put = part_put, .owner = g_checks_owner});
        file_paging_table_free(&(FilePagingTableCfg){.table = &span, .owner = g_checks_owner});
        if (EMBED_CALL(file_paging_write, FilePagingOpenCfg, .paged = &copy, .path = out, .starts = &starts) ==
            FILE_PAGE_DONE)
        {
            file_paging_starts_free(&starts);
            VerbaLinea want = mmgr_line_over(s_want, sizeof(s_want));
            for (unsigned int each = 0u; each < s_modeled; each += 1u)
            {
                char line[32];
                model_line(s_model[each], line);
                mmgr_line_put(&want, (each != 0u) ? s_swept_ends[0] : "");
                mmgr_line_put(&want, line);
            }
            const unsigned long long size = swept_read(out, s_made, sizeof(s_made));
            wrong = ((size == ~0ULL) ||
                     ((size == want.at) &&
                      (memor.cmp(&(MemoriaCfg){.src = s_made, .other = s_want, .bytes = (embed_word)size}) == 0)))
                        ? wrong
                        : 3;
        }
        EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &copy);
    }
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &paged);
    return wrong;
}

static const char *const s_swept_line[2] = {"\n", "\n"};
static const char *const s_swept_carriage[2] = {"\r\n", "\r\n"};
static const char *const s_swept_mixed[2] = {"\n", "\r\n"};
static const char *const *const s_swept[3] = {s_swept_line, s_swept_carriage, s_swept_mixed};
#endif

void test_a_cell_that_the_pool_refuses_loses_no_line_of_a_text(void)
{
#if defined(__linux__)
    for (unsigned int each = 0u; each < 3u; each += 1u)
    {
        s_swept_ends = s_swept[each];
        cli_unity_takes_swept(g_checks_owner, swept_run);
    }
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_a_call_that_the_kernel_refuses_loses_no_line_of_a_text(void)
{
#if CLI_UNITY_CALLS_SWEPT
    for (unsigned int each = 0u; each < 3u; each += 1u)
    {
        s_swept_ends = s_swept[each];
        cli_unity_calls_swept(KERNEL_EIO, swept_run);
        // a signal that breaks a call changes nothing, as the call runs again
        cli_unity_calls_swept(KERNEL_EINTR, swept_run);
    }
#else
    TEST_IGNORE_MESSAGE("the suites refuse one call on Linux on x86-64 alone");
#endif
}

// ---- a file whose lists pass their first room ----

// the lines of a few bytes, and the bytes of the one long line after them, more than a stage of a write
#define LARGE_SHORT 1600000u
#define LARGE_LONG ((unsigned int)FILE_PAGE_WRITE_STAGE + 300000u)
#define LARGE_LINES (LARGE_SHORT + 2u)

static char s_large[6u << 20u];

// Lines of 0 to 3 bytes, a line longer than a stage, and the last line with no line end: the bytes in all
static unsigned long long large_written(void)
{
    unsigned long long size = 0ULL;
    for (unsigned int line = 0u; line < LARGE_SHORT; line += 1u)
    {
        memor.set(&(MemoriaCfg){.dst = s_large + size, .val = 'a', .bytes = line & 3u});
        size += line & 3u;
        s_large[size] = '\n';
        size += 1ULL;
    }
    memor.set(&(MemoriaCfg){.dst = s_large + size, .val = 'b', .bytes = LARGE_LONG});
    size += LARGE_LONG;
    memor.cpy(&(MemoriaCfg){.dst = s_large + size, .src = "\nend", .bytes = 4u});
    return size + 4ULL;
}

void test_a_large_file_has_each_start_of_its_lines(void)
{
    const unsigned long long size = large_written();
    file_opened("large.txt", s_large, size);
    TEST_ASSERT_EQUAL_UINT64(LARGE_LINES, total_whole());
    FilePageStarts made = {0};
    TEST_ASSERT_TRUE(file_paging_starts_begun(&made, g_checks_owner));
    for (unsigned long long at = 0ULL; at < size; at += FILE_PAGE_CHUNK)
    {
        // Explicit cast reads the text as the bytes of the file
        file_paging_starts_read(&made, (const unsigned char *)s_large + at,
                                ((size - at) < FILE_PAGE_CHUNK) ? (size - at) : FILE_PAGE_CHUNK);
    }
    // the cells grew twice, and each start is still the one of the index
    TEST_ASSERT_TRUE(made.count > (2ULL * FILE_PAGE_STARTS_FIRST));
    starts_are_the_index(&made, "");
    line_is(LARGE_SHORT - 1u, "aaa");
    line_is(LARGE_LINES - 1u, "end");
    file_paging_starts_free(&made);
}

void test_a_large_file_with_edits_writes_whole(void)
{
    const unsigned long long size = large_written();
    file_opened("large_edited.txt", s_large, size);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1000ULL, 1001ULL, "new\nlines\n"));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(900000ULL, 900002ULL, "one\n"));
    TEST_ASSERT_EQUAL_UINT64(LARGE_LINES, total_whole());
    line_is(1001ULL, "lines");
    line_is(900000ULL, "one");
    line_is(LARGE_LINES - 1u, "end");
    write_is_whole(1);
}

// the sum of the parts that a span put, and the bytes of them
static unsigned long long s_summed;
static unsigned long long s_summed_bytes;

static FilePageAnswer part_summed(const FilePagingPartCfg *part)
{
    // Explicit cast reads the text as its bytes
    s_summed = zip_crc32_continue(s_summed, (const unsigned char *)part->text, part->size);
    s_summed_bytes += part->size;
    *part->at_out = s_summed_bytes;
    return FILE_PAGE_DONE;
}

void test_a_large_span_goes_out_in_whole_lines(void)
{
    const unsigned long long size = large_written();
    file_opened("large_span.txt", s_large, size);
    FilePaged copy;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = &s_paged, .copy = &copy));
    // from the second line to the long one, with its line end
    const unsigned long long bytes = size - 4ULL;
    s_summed = 0ULL;
    s_summed_bytes = 0ULL;
    FilePageTable table = {.at = FILE_PAGE_SCATTERED, .opened = 1};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_table_lines(&(FilePagingSpanCfg){.table = &table,
                                                                                       .copy = &copy,
                                                                                       .from = 1ULL,
                                                                                       .to = LARGE_LINES - 1u,
                                                                                       .put = part_summed,
                                                                                       .owner = g_checks_owner}));
    TEST_ASSERT_EQUAL_UINT64(bytes, s_summed_bytes);
    TEST_ASSERT_EQUAL_UINT64(bytes, table.size);
    // Explicit cast reads the text as its bytes
    TEST_ASSERT_EQUAL_HEX64(zip_crc32((const unsigned char *)s_large + 1, bytes), s_summed);
    file_paging_table_free(&(FilePagingTableCfg){.table = &table, .owner = g_checks_owner});
    EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &copy);
}

void test_the_reach_of_lines_is_the_bytes_that_their_read_takes(void)
{
    file_opened("reach.txt", "one\ntwo\nthree\n", 14ULL);
    TEST_ASSERT_EQUAL_UINT64(
        14ULL, file_paging_reach(&(FilePagingReadCfg){.paged = &s_paged, .from = 0ULL, .to = total_whole()}));
    TEST_ASSERT_EQUAL_UINT64(0ULL,
                             file_paging_reach(&(FilePagingReadCfg){.paged = &s_paged, .from = 2ULL, .to = 2ULL}));
}

void test_edits_past_the_stage_go_in_whole(void)
{
    // three edits that pass one stage together, and one that passes it alone
    const unsigned long long part = 700000ULL;
    (void)large_written();
    file_opened("edits_large.txt", "one\ntwo\nthree\nfour\nfive\n", 24ULL);
    // each part is whole lines, from a line start of the large text to a line end
    unsigned long long start[5] = {0ULL};
    for (unsigned int at = 1u; at < 5u; at += 1u)
    {
        const unsigned long long wanted = start[at - 1u] + ((at == 4u) ? (2ULL * part) : part);
        const char *const newline =
            memor.chr(&(MemoriaCfg){.src = s_large + wanted, .val = '\n', .bytes = sizeof(s_large) - wanted});
        TEST_ASSERT_NOT_NULL(newline);
        // the line end is past the byte that the search starts at
        start[at] = (unsigned long long)(newline - s_large) + 1ULL;
    }
    const FilePageEdit edits[4] = {{0ULL, 1ULL, s_large + start[0], start[1] - start[0]},
                                   {1ULL, 2ULL, s_large + start[1], start[2] - start[1]},
                                   {2ULL, 3ULL, s_large + start[3], start[4] - start[3]},
                                   {3ULL, 4ULL, s_large + start[2], start[3] - start[2]}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, edits_put(edits, 4ULL));
    write_is_whole(1);
    // the file that the write made has the parts in the order of the edits, and then the lines that stayed
    char fast[PLATFORM_PATH_BYTES];
    unsigned long long size = 0ULL;
    path_joined("fast.txt", fast);
    char *const bytes = file_whole(fast, &size);
    unsigned long long at = 0ULL;
    unsigned int wrong = 0u;
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        wrong += (memor.cmp(&(MemoriaCfg){
                      .src = bytes + at, .other = edits[each].text, .bytes = (embed_word)edits[each].size}) != 0)
                     ? 1u
                     : 0u;
        at += edits[each].size;
    }
    TEST_ASSERT_EQUAL_UINT(0u, wrong);
    TEST_ASSERT_EQUAL_UINT64(at + 5ULL, size);
    TEST_ASSERT_EQUAL_MEMORY("five\n", bytes + at, 5u);
    g_platform_guard->buf_release(bytes, g_checks_owner);
    // an edit past the most that a put takes changes nothing
    const unsigned long long lines = total_whole();
    const FilePageEdit past = {0ULL, 1ULL, "x\n", FILE_PAGE_PUT + 1ULL};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PUT_LARGER, edits_put(&past, 1ULL));
    TEST_ASSERT_EQUAL_UINT64(lines, total_whole());
}

// the bytes that a write took from the file, and the ranges of them
static void range_taken(const FilePageTakenCfg *args)
{
    unsigned long long *const counts = args->context;
    counts[0] += 1ULL;
    counts[1] += args->span.size;
    TEST_ASSERT_TRUE(args->span.size != 0ULL);
}

void test_a_write_gives_the_ranges_that_it_took_from_the_file(void)
{
    char path[PLATFORM_PATH_BYTES];
    unsigned long long counts[2] = {0ULL, 0ULL};
    FilePageStarts starts = {0};
    path_joined("taken.txt", path);
    file_opened("ranges.txt", "one\ntwo\nthree\n", 14ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "2\n"));
    TEST_ASSERT_EQUAL_INT(
        FILE_PAGE_DONE,
        file_paging_write(&(FilePagingOpenCfg){
            .paged = &s_paged, .path = path, .starts = &starts, .taken = range_taken, .context = counts}));
    file_paging_starts_free(&starts);
    // the end of the last line goes in as an end of line, and it is of no range
    TEST_ASSERT_EQUAL_UINT64(2ULL, counts[0]);
    TEST_ASSERT_EQUAL_UINT64(9ULL, counts[1]);
}

void test_a_write_needs_the_index_and_the_bytes_of_the_file(void)
{
    char path[PLATFORM_PATH_BYTES];
    char out[PLATFORM_PATH_BYTES];
    path_joined("unread_large.txt", path);
    path_joined("unread_out.txt", out);
    const unsigned long long size = large_written();
    TEST_ASSERT_TRUE(platform_file_written(path, s_large, size));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_open(&(FilePagingOpenCfg){
                                              .paged = &s_paged, .path = path, .shadow = "", .owner = g_checks_owner}));
    s_open = 1;
    FilePageStarts starts = {0};
    const FilePagingOpenCfg call = {.paged = &s_paged, .path = out, .starts = &starts};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_INDEX_OPEN, file_paging_write(&call));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_INDEX_OPEN, file_paging_lines_write(&call));
    file_paging_index_read(&(FilePagingCfg){.paged = &s_paged});
    // another program cuts the file short, and no write gives a part of it as the whole
    TEST_ASSERT_TRUE(platform_file_written(path, s_large, size / 2ULL));
    TEST_ASSERT_NOT_EQUAL_INT(FILE_PAGE_DONE, file_paging_write(&call));
    TEST_ASSERT_NOT_EQUAL_INT(FILE_PAGE_DONE, file_paging_lines_write(&call));
    file_paging_starts_free(&starts);
}

void test_a_file_cut_short_gives_no_empty_lines_in_place_of_its_own(void)
{
    // the two kinds of line ends make the write go a line at a time
    static const char s_mixed[] = "one\r\ntwo\nthree\nfour\nfive\n";
    char path[PLATFORM_PATH_BYTES];
    char out[PLATFORM_PATH_BYTES];
    file_opened("short.txt", s_mixed, sizeof(s_mixed) - 1u);
    path_joined("short.txt", path);
    path_joined("short_out.txt", out);
    FilePageStarts starts = {0};
    const FilePagingOpenCfg call = {.paged = &s_paged, .path = out, .starts = &starts};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "2\n"));
    TEST_ASSERT_TRUE(platform_file_written(path, s_mixed, 9ULL));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_UNREAD, file_paging_write(&call));
    file_paging_starts_free(&starts);
    // the write leaves no file of its own behind
    unsigned long long size = 0ULL;
    TEST_ASSERT_FALSE(platform_file_size(out, &size));
    // a span of those lines does not go out
    FilePaged copy;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = &s_paged, .copy = &copy));
    FilePageTable table = {.at = FILE_PAGE_SCATTERED, .opened = 1};
    TEST_ASSERT_EQUAL_INT(
        FILE_PAGE_UNREAD,
        file_paging_table_lines(&(FilePagingSpanCfg){
            .table = &table, .copy = &copy, .from = 0ULL, .to = 4ULL, .put = part_summed, .owner = g_checks_owner}));
    file_paging_table_free(&(FilePagingTableCfg){.table = &table, .owner = g_checks_owner});
    EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &copy);
    // a text that the shadow has whole needs no byte of the file, and the file can be absent
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, total_whole(), "all\nnew\n"));
    TEST_ASSERT_TRUE(platform_file_removed(path));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_lines_write(&call));
    char *const bytes = file_whole(out, &size);
    TEST_ASSERT_EQUAL_MEMORY("all\r\nnew", bytes, 8u);
    g_platform_guard->buf_release(bytes, g_checks_owner);
}

// the file `name` with one line of `first` parts of 256 KiB, one of `second` of them, and a short one, open and indexed
static void long_lines_opened(const char *name, unsigned int first, unsigned int second)
{
    char path[PLATFORM_PATH_BYTES];
    path_joined(name, path);
    TEST_ASSERT_TRUE(platform_file_written(path, "", 0ULL));
    const unsigned int parts[2] = {first, second};
    for (unsigned int line = 0u; line < 2u; line += 1u)
    {
        memor.set(&(MemoriaCfg){.dst = s_text, .val = (line == 0u) ? 'a' : 'b', .bytes = EMBED_SIZEOF(s_text)});
        for (unsigned int part = 0u; part < parts[line]; part += 1u)
        {
            TEST_ASSERT_TRUE(platform_file_appended(path, s_text, EMBED_SIZEOF(s_text)));
        }
        TEST_ASSERT_TRUE(platform_file_appended(path, "\n", 1ULL));
    }
    TEST_ASSERT_TRUE(platform_file_appended(path, "end\n", 4ULL));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = path, .shadow = "", .owner = g_checks_owner));
    s_open = 1;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged);
    TEST_ASSERT_EQUAL_UINT64(4ULL, total_whole());
}

// the lines of the file `name` written one by one to a file with the same bytes
static void lines_written_same(const char *name)
{
    char from[PLATFORM_PATH_BYTES];
    char out[PLATFORM_PATH_BYTES];
    path_joined(name, from);
    path_joined("long_out.txt", out);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_lines_write, FilePagingOpenCfg, .paged = &s_paged, .path = out));
    unsigned long long size = 0ULL;
    unsigned long long out_size = 0ULL;
    char *const bytes = file_whole(from, &size);
    char *const out_bytes = file_whole(out, &out_size);
    const int same = (size == out_size) &&
                     (memor.cmp(&(MemoriaCfg){.src = bytes, .other = out_bytes, .bytes = (embed_word)size}) == 0);
    g_platform_guard->buf_release(bytes, g_checks_owner);
    g_platform_guard->buf_release(out_bytes, g_checks_owner);
    TEST_ASSERT_TRUE(same);
}

void test_a_line_of_any_length_goes_out_as_it_is(void)
{
    // each line fits a read, and the two together do not
    long_lines_opened("long.txt", 40u, 30u);
    lines_written_same("long.txt");
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
    // no read holds the second line
    long_lines_opened("longer.txt", 1u, 65u);
    lines_written_same("longer.txt");
}

void test_a_read_of_a_block_stops_before_a_line_that_it_does_not_hold(void)
{
    long_lines_opened("block.txt", 1u, 65u);
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    unsigned long long block = FILE_PAGE_BLOCK;
    unsigned long long to = 0ULL;
    unsigned long long longer = 0ULL;
    static const unsigned long long s_to[3] = {1ULL, 1ULL, 4ULL};
    for (unsigned int from = 0u; from < 3u; from += 1u)
    {
        // the line before the long one, the long one, and the two after it in one read
        const FilePageAnswer answer =
            EMBED_CALL(file_paging_block_read, FilePagingBlockCfg, .paged = &s_paged, .from = from, .total = 4ULL,
                       .block_max = &block, .to = &to, .line = &longer, .lines = &lines);
        TEST_ASSERT_EQUAL_INT((from == 1u) ? FILE_PAGE_LINE_LONGER : FILE_PAGE_DONE, answer);
        TEST_ASSERT_EQUAL_UINT64(s_to[from], to);
    }
    TEST_ASSERT_EQUAL_UINT64(2ULL, longer);
    TEST_ASSERT_EQUAL_UINT64(FILE_PAGE_BLOCK, block);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
}

// `want` is what a read of `size` bytes of the line `line` from its byte `offset` gives, and `length` its whole length
static void part_is(unsigned long long line, unsigned long long offset, unsigned long long size, const char *want,
                    unsigned long long length)
{
    char bytes[32];
    unsigned long long got = 99ULL;
    unsigned long long whole = 99ULL;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_line_read, FilePagingLineCfg, .paged = &s_paged, .line = line,
                                     .offset = offset, .bytes = bytes, .size = size, .got = &got, .length = &whole));
    TEST_ASSERT_EQUAL_UINT64(length, whole);
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(want), got);
    if (got != 0ULL)
    {
        TEST_ASSERT_EQUAL_MEMORY(want, bytes, got);
    }
}

// the answer of a read of the line `line` that gives no byte
static FilePageAnswer part_refused(unsigned long long line)
{
    char bytes[4];
    unsigned long long got = 99ULL;
    unsigned long long whole = 99ULL;
    const FilePageAnswer answer =
        EMBED_CALL(file_paging_line_read, FilePagingLineCfg, .paged = &s_paged, .line = line, .offset = 0ULL,
                   .bytes = bytes, .size = sizeof(bytes), .got = &got, .length = &whole);
    TEST_ASSERT_EQUAL_UINT64(0ULL, got);
    return answer;
}

void test_a_line_reads_by_offset(void)
{
    file_opened("offset.txt", "one\r\n\r\nthree\nfo\rur", 18ULL);
    part_is(0ULL, 0ULL, 32ULL, "one", 3ULL);
    part_is(0ULL, 1ULL, 1ULL, "n", 3ULL);
    part_is(0ULL, 2ULL, 32ULL, "e", 3ULL);
    // an offset at the end of a line or past it does not go on into the next line
    part_is(0ULL, 3ULL, 32ULL, "", 3ULL);
    part_is(0ULL, 6ULL, 32ULL, "", 3ULL);
    part_is(0ULL, 0ULL, 0ULL, "", 3ULL);
    part_is(1ULL, 0ULL, 32ULL, "", 0ULL);
    part_is(2ULL, 2ULL, 32ULL, "ree", 5ULL);
    part_is(3ULL, 0ULL, 32ULL, "fo\rur", 5ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, part_refused(4ULL));
    // lines of the shadow, where a carriage return is a part of the line
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "put\r\n\nlast\n"));
    part_is(0ULL, 0ULL, 32ULL, "one", 3ULL);
    part_is(1ULL, 1ULL, 32ULL, "ut\r", 4ULL);
    part_is(2ULL, 0ULL, 32ULL, "", 0ULL);
    part_is(3ULL, 2ULL, 32ULL, "st", 4ULL);
    part_is(4ULL, 0ULL, 32ULL, "three", 5ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, part_refused(6ULL));
    // another program cuts the file and the shadow
    char path[PLATFORM_PATH_BYTES];
    path_joined("offset.txt", path);
    TEST_ASSERT_TRUE(platform_file_written(path, "on", 2ULL));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_UNREAD, part_refused(0ULL));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_UNREAD, part_refused(4ULL));
    path_joined("shadow.~", path);
    TEST_ASSERT_TRUE(platform_file_written(path, "pu", 2ULL));
    for (unsigned long long line = 1ULL; line < 4ULL; line += 1ULL)
    {
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNREAD, part_refused(line));
    }
}

void test_each_line_of_a_long_text_reads_by_offset_as_a_read_of_it_gives(void)
{
    file_opened("offsets.txt", s_text, lines_written(9000u));
    for (unsigned int line = 0u; line < 9000u; line += 89u)
    {
        char want[32];
        model_line(line, want);
        part_is(line, 3ULL, 32ULL, want + 3u, CLI_UNITY_LENGTH(want));
    }
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
    // the ends of a line that no read holds, and the line after it
    long_lines_opened("parts.txt", 1u, 65u);
    const unsigned long long size = 65ULL << 18u;
    part_is(1ULL, 0ULL, 3ULL, "bbb", size);
    part_is(1ULL, size / 2ULL, 3ULL, "bbb", size);
    part_is(1ULL, size - 2ULL, 32ULL, "bb", size);
    part_is(1ULL, size, 32ULL, "", size);
    part_is(2ULL, 0ULL, 32ULL, "end", 3ULL);
    part_is(3ULL, 0ULL, 32ULL, "", 0ULL);
    // after its close, a text has no line
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
    s_open = 0;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, part_refused(0ULL));
}

// a part put into the shadow, where a later read finds it
static unsigned long long s_part_at[4];
static unsigned long long s_part_size[4];

static FilePageAnswer part_noted(const FilePagingPartCfg *part)
{
    TEST_ASSERT_TRUE(s_parts < 4u);
    const FilePageAnswer answer = EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                             .text = part->text, .size = part->size, .at_out = part->at_out);
    s_part_at[s_parts] = *part->at_out;
    s_part_size[s_parts] = part->size;
    s_parts += 1u;
    return answer;
}

void test_a_span_with_a_line_of_any_length_goes_into_the_shadow(void)
{
    long_lines_opened("span.txt", 1u, 65u);
    path_joined("span.~", s_paged.shadow);
    FilePaged copy;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = &s_paged, .copy = &copy));
    s_parts = 0u;
    FilePageTable table = {.at = FILE_PAGE_SCATTERED, .opened = 1};
    const FilePageAnswer answer = file_paging_table_lines(&(FilePagingSpanCfg){
        .table = &table, .copy = &copy, .from = 0ULL, .to = 3ULL, .put = part_noted, .owner = g_checks_owner});
    file_paging_table_free(&(FilePagingTableCfg){.table = &table, .owner = g_checks_owner});
    EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &copy);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, answer);
    // the line before, the long line as one part, and the line after
    TEST_ASSERT_EQUAL_UINT(3u, s_parts);
    TEST_ASSERT_EQUAL_UINT64((1ULL << 18u) + 1ULL, s_part_size[0]);
    TEST_ASSERT_EQUAL_UINT64((65ULL << 18u) + 1ULL, s_part_size[1]);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_part_size[2]);
    char from[PLATFORM_PATH_BYTES];
    path_joined("span.txt", from);
    unsigned long long size = 0ULL;
    unsigned long long shadow_size = 0ULL;
    char *const bytes = file_whole(from, &size);
    char *const shadow = file_whole(s_paged.shadow, &shadow_size);
    unsigned long long at = 0ULL;
    int same = 1;
    for (unsigned int part = 0u; part < s_parts; part += 1u)
    {
        same = same && (memor.cmp(&(MemoriaCfg){.src = bytes + at,
                                                .other = shadow + s_part_at[part],
                                                .bytes = (embed_word)s_part_size[part]}) == 0);
        at += s_part_size[part];
    }
    g_platform_guard->buf_release(bytes, g_checks_owner);
    g_platform_guard->buf_release(shadow, g_checks_owner);
    TEST_ASSERT_TRUE(same);
    TEST_ASSERT_EQUAL_UINT64(size, at);
}

void test_a_list_with_a_range_past_the_text_has_the_lines_before_it(void)
{
    file_opened("few.txt", "one\ntwo\nthree\n", 14ULL);
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    const FilePageRange ranges[2] = {{1ULL, 2ULL}, {100ULL, 101ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(ranges, 2ULL, &lines));
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines.count);
    CLI_TEST_ASSERT_TEXT("two", lines.text + lines.start[0], lines.length[0]);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
}

void test_the_lines_that_a_file_lost_read_as_empty(void)
{
    file_opened("lost.txt", "one\ntwo\nthree\nfour\n", 19ULL);
    char path[PLATFORM_PATH_BYTES];
    path_joined("lost.txt", path);
    // another program cuts the file in its second line
    TEST_ASSERT_TRUE(platform_file_written(path, "one\ntw", 6ULL));
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    const FilePageRange range[1] = {{0ULL, 4ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(range, 1ULL, &lines));
    TEST_ASSERT_EQUAL_UINT64(4ULL, lines.count);
    CLI_TEST_ASSERT_TEXT("one", lines.text + lines.start[0], lines.length[0]);
    CLI_TEST_ASSERT_TEXT("tw", lines.text + lines.start[1], lines.length[1]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, lines.length[2]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, lines.length[3]);
    // a list that starts past its end has empty lines alone
    const FilePageRange rest[1] = {{2ULL, 4ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(rest, 1ULL, &lines));
    TEST_ASSERT_EQUAL_UINT64(2ULL, lines.count);
    TEST_ASSERT_EQUAL_UINT64(0ULL, lines.length[0]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, lines.length[1]);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
}

#if defined(__linux__)
// a part that the shadow takes with no byte of it written
static FilePageAnswer part_dropped(const FilePagingPartCfg *part)
{
    *part->at_out = 0ULL;
    return FILE_PAGE_DONE;
}

// The lines of the open file put into the shadow through a copy. The answer is whole, or it says what the pool refused
static int span_run(void)
{
    FilePaged copy;
    if (EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = &s_paged, .copy = &copy) != FILE_PAGE_DONE)
    {
        return 0;
    }
    FilePageTable table = {.at = FILE_PAGE_SCATTERED, .opened = 1};
    const FilePageAnswer answer = file_paging_table_lines(&(FilePagingSpanCfg){
        .table = &table, .copy = &copy, .from = 0ULL, .to = 3ULL, .put = part_dropped, .owner = g_checks_owner});
    const unsigned long long size = table.size;
    file_paging_table_free(&(FilePagingTableCfg){.table = &table, .owner = g_checks_owner});
    EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &copy);
    // a window that the pool refuses is a file that does not read
    const int refused = (answer == FILE_PAGE_NO_ROOM) || (answer == FILE_PAGE_UNREAD);
    return (refused || ((answer == FILE_PAGE_DONE) && (size == ((73ULL << 18u) + 6ULL)))) ? 0 : 1;
}
#endif

void test_each_cell_of_a_copy_of_long_lines_that_the_pool_refuses(void)
{
#if defined(__linux__)
    // a line longer than the stage of the copy, and one longer than a read
    long_lines_opened("refused.txt", 8u, 65u);
    TEST_ASSERT_EQUAL_INT(0, span_run());
    cli_unity_takes_swept(g_checks_owner, span_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

#if CLI_UNITY_CALLS_SWEPT
// The lines of a text read, where two are in the file and one is in the shadow. Each read gives its lines whole, or it
// says that it gives none. 0, or the number of the step that is wrong
static int lines_run(void)
{
    static FilePaged s_text_read;
    static const char *const s_wanted[3] = {"one", "TWO", "three"};
    char path[PLATFORM_PATH_BYTES];
    char shadow[PLATFORM_PATH_BYTES];
    path_joined("swept.txt", path);
    path_joined("swept.~", shadow);
    if (!platform_file_written(path, "one\ntwo\nthree\n", 14ULL) ||
        (EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_text_read, .path = path, .shadow = shadow,
                    .owner = g_checks_owner) != FILE_PAGE_DONE))
    {
        return 0;
    }
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_text_read);
    const int put_in = EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_text_read, .from = 1ULL, .to = 2ULL,
                                  .text = "TWO\n", .size = 4ULL) == FILE_PAGE_DONE;
    int wrong = 0;
    // each line in a read of its own, and then the three in one
    for (unsigned int turn = 0u; put_in && (turn < 4u); turn += 1u)
    {
        const unsigned int from = (turn < 3u) ? turn : 0u;
        const unsigned int to = (turn < 3u) ? (turn + 1u) : 3u;
        FilePageLines lines = {.owner = g_checks_owner};
        const FilePageAnswer answer = EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &s_text_read,
                                                 .from = from, .to = to, .lines = &lines);
        if (answer != FILE_PAGE_DONE)
        {
            wrong = (lines.count <= (to - from)) ? wrong : 1;
        }
        else if (lines.full || (lines.count != (to - from)))
        {
            wrong = 2;
        }
        else
        {
            for (unsigned int at = from; at < to; at += 1u)
            {
                const unsigned int length = CLI_UNITY_LENGTH(s_wanted[at]);
                const int same =
                    (lines.length[at - from] == length) &&
                    (memor.cmp(&(MemoriaCfg){
                         .src = lines.text + lines.start[at - from], .other = s_wanted[at], .bytes = length}) == 0);
                wrong = same ? wrong : 3;
            }
        }
        EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    }
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_text_read);
    return wrong;
}
#endif

void test_a_read_of_lines_with_a_call_refused_gives_them_whole_or_says_so(void)
{
#if CLI_UNITY_CALLS_SWEPT
    cli_unity_calls_swept(KERNEL_EIO, lines_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one call on Linux on x86-64 alone");
#endif
}

#if defined(__linux__)
// the lines of the open file, all of them empty but the last one, which an edit made
#define EMPTY_LINES (3ULL << 18u)

// The open file written with the index of the new one. The index needs more room as it grows. Where the pool has none,
// the file is whole and has no index
static int starts_run(void)
{
    char out[PLATFORM_PATH_BYTES];
    path_joined("starts_out.txt", out);
    FilePageStarts starts = {0};
    const FilePageAnswer answer =
        EMBED_CALL(file_paging_write, FilePagingOpenCfg, .paged = &s_paged, .path = out, .starts = &starts);
    unsigned long long size = 0ULL;
    int wrong = 0;
    if (answer == FILE_PAGE_DONE)
    {
        wrong = (platform_file_size(out, &size) && (size == (EMPTY_LINES + 3ULL))) ? 0 : 1;
        wrong = (!starts.known || ((starts.lines == (EMPTY_LINES + 1ULL)) && (starts.count > FILE_PAGE_STARTS_FIRST)))
                    ? wrong
                    : 2;
    }
    file_paging_starts_free(&starts);
    return wrong;
}
#endif

void test_a_write_whose_index_finds_no_room_has_its_file_whole(void)
{
#if defined(__linux__)
    char path[PLATFORM_PATH_BYTES];
    char shadow[PLATFORM_PATH_BYTES];
    path_joined("starts.~", shadow);
    path_joined("starts.txt", path);
    memor.set(&(MemoriaCfg){.dst = s_text, .val = '\n', .bytes = EMBED_SIZEOF(s_text)});
    TEST_ASSERT_TRUE(platform_file_written(path, s_text, EMBED_SIZEOF(s_text)));
    TEST_ASSERT_TRUE(platform_file_appended(path, s_text, EMBED_SIZEOF(s_text)));
    TEST_ASSERT_TRUE(platform_file_appended(path, s_text, EMBED_SIZEOF(s_text)));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = path, .shadow = shadow, .owner = g_checks_owner));
    s_open = 1;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged);
    TEST_ASSERT_EQUAL_UINT64(EMPTY_LINES + 1ULL, total_whole());
    // the line of the shadow comes after the lines whose starts can find no room
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(EMPTY_LINES, EMPTY_LINES + 1ULL, "end\n"));
    TEST_ASSERT_EQUAL_UINT64(EMPTY_LINES + 1ULL, total_whole());
    TEST_ASSERT_EQUAL_INT(0, starts_run());
    cli_unity_takes_swept(g_checks_owner, starts_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

#if CLI_UNITY_CALLS_SWEPT
// 1 where the files at `one` and at `other` have the same bytes. The maps of the two take few calls of the system, and
// a sweep runs one time for each call
static int files_same(const char *one, const char *other)
{
    unsigned long long size = 0ULL;
    unsigned long long other_size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(one, &size);
    const unsigned char *const other_bytes = platform_file_mapped(other, &other_size);
    const int same = (bytes != EMBED_NULL) && (other_bytes != EMBED_NULL) && (size == other_size) &&
                     (memor.cmp(&(MemoriaCfg){.src = bytes, .other = other_bytes, .bytes = (embed_word)size}) == 0);
    if (bytes != EMBED_NULL)
    {
        platform_file_unmapped(bytes, size);
    }
    if (other_bytes != EMBED_NULL)
    {
        platform_file_unmapped(other_bytes, other_size);
    }
    return same;
}

// the file that the save of the open text must give, and the one that it gives
static char s_save_wanted[PLATFORM_PATH_BYTES];
static char s_save_out[PLATFORM_PATH_BYTES];

// The open text saved a line at a time. A save that succeeds gives the whole file, and one that fails leaves none. The
// kernel refuses one call alone, and thus a second look at the files tells. 0, or the number of the step that is wrong
static int save_run(void)
{
    (void)platform_file_removed(s_save_out);
    const FilePageAnswer answer =
        EMBED_CALL(file_paging_lines_write, FilePagingOpenCfg, .paged = &s_paged, .path = s_save_out);
    if (answer == FILE_PAGE_DONE)
    {
        return (files_same(s_save_wanted, s_save_out) || files_same(s_save_wanted, s_save_out)) ? 0 : 1;
    }
    unsigned long long size = 0ULL;
    return (platform_file_size(s_save_out, &size) || platform_file_size(s_save_out, &size)) ? 2 : 0;
}
#endif

void test_a_save_by_lines_with_a_call_refused_is_whole_or_leaves_no_file(void)
{
#if CLI_UNITY_CALLS_SWEPT
    // lines of the file and of the shadow, and then a line that no read holds
    file_opened("swept_save.txt", "one\ntwo\nthree\n", 14ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "TWO\n"));
    path_joined("swept_wanted.txt", s_save_wanted);
    path_joined("swept_out.txt", s_save_out);
    TEST_ASSERT_TRUE(platform_file_written(s_save_wanted, "one\nTWO\nthree\n", 14ULL));
    cli_unity_calls_swept(KERNEL_EIO, save_run);
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
    s_open = 0;
    long_lines_opened("swept_long.txt", 1u, 65u);
    path_joined("swept_long.txt", s_save_wanted);
    cli_unity_calls_swept(KERNEL_ENOSPC, save_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one call on Linux on x86-64 alone");
#endif
}

void test_a_file_grows_for_no_index_that_is_open_or_stopped(void)
{
    file_opened("grows.txt", "one\ntwo\nthree\n", 14ULL);
    file_appended("four\n", 5ULL);
    const FilePagingCfg grown = {.paged = &s_paged};
    EMBED_ATOMIC_STORE(&s_paged.index.done, 0u);
    TEST_ASSERT_FALSE(file_paging_grown(&grown));
    EMBED_ATOMIC_STORE(&s_paged.index.done, 1u);
    EMBED_ATOMIC_STORE(&s_paged.index.read_state, 1u);
    TEST_ASSERT_FALSE(file_paging_grown(&grown));
    EMBED_ATOMIC_STORE(&s_paged.index.read_state, 0u);
    EMBED_ATOMIC_STORE(&s_paged.index.cancel, 1u);
    TEST_ASSERT_FALSE(file_paging_grown(&grown));
    EMBED_ATOMIC_STORE(&s_paged.index.cancel, 0u);
    TEST_ASSERT_TRUE(file_paging_grown(&grown));
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged);
    TEST_ASSERT_EQUAL_UINT64(5ULL, total_whole());
    // a file that went away, and one cut short
    char path[PLATFORM_PATH_BYTES];
    path_joined("grows.txt", path);
    TEST_ASSERT_TRUE(platform_file_written(path, "one\n", 4ULL));
    TEST_ASSERT_FALSE(file_paging_grown(&grown));
    TEST_ASSERT_TRUE(platform_file_removed(path));
    TEST_ASSERT_FALSE(file_paging_grown(&grown));
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
    // a file with one line does not tell its end of line, and an empty one has no last bytes
    file_opened("line.txt", "one", 3ULL);
    file_appended("\r\n", 2ULL);
    TEST_ASSERT_FALSE(file_paging_grown(&grown));
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
    file_opened("empty.txt", "", 0ULL);
    file_appended("one\ntwo\n", 8ULL);
    TEST_ASSERT_FALSE(file_paging_grown(&grown));
}

void test_an_index_of_another_file_is_not_taken(void)
{
    char out[PLATFORM_PATH_BYTES];
    file_opened("starts_of.txt", "one\ntwo\nthree\n", 14ULL);
    path_joined("starts_to.txt", out);
    FilePageStarts starts = {0};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_write, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = out, .starts = &starts));
    TEST_ASSERT_TRUE(starts.known);
    // the index as it is, of no known file, of a file of another size, of another end of line, and of too many starts
    for (unsigned int each = 0u; each < 5u; each += 1u)
    {
        static FilePaged s_taken;
        FilePageStarts other = starts;
        other.known = (each == 1u) ? 0 : starts.known;
        other.size += (each == 2u) ? 1ULL : 0ULL;
        other.crlf = (each == 3u) ? !starts.crlf : starts.crlf;
        other.count = (each == 4u) ? (FILE_PAGE_STARTS + 1ULL) : starts.count;
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                              EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_taken, .path = out,
                                         .shadow = "", .starts = &other, .owner = g_checks_owner));
        TEST_ASSERT_EQUAL_INT(each == 0u, EMBED_ATOMIC_LOAD(&s_taken.index.done) != 0u);
        // the text has the same lines either way
        EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_taken);
        TEST_ASSERT_EQUAL_UINT64(4ULL, EMBED_ATOMIC_LOAD(&s_taken.index.lines));
        EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_taken);
    }
    file_paging_starts_free(&starts);
}

// the numbers of the head of a table, and the place of the count of its pieces among them
#define TABLE_HEAD_NUMBERS 7u
#define TABLE_HEAD_RUNS 6u

// the shadow with a table, as a case changes it
static char s_damaged[(1u << 18u) + 4096u];

// the number at the byte `at` of the shadow made `value`, and the number that was there
static unsigned long long number_changed(unsigned long long at, unsigned long long value)
{
    unsigned long long before = 0ULL;
    memor.cpy(&(MemoriaCfg){.dst = &before, .src = s_damaged + at, .bytes = EMBED_SIZEOF(before)});
    memor.cpy(&(MemoriaCfg){.dst = s_damaged + at, .src = &value, .bytes = EMBED_SIZEOF(value)});
    return before;
}

void test_a_piece_that_no_text_has_is_not_taken_from_a_table(void)
{
    file_opened("pieces.txt", "one\n", 4ULL);
    const unsigned long long size = lines_written(20000u);
    static TestRuns s_walked;
    static TestRuns s_read;
    unsigned long long at = 0ULL;
    const unsigned long long table = text_tabled(1u, size, size, &at);
    const unsigned long long used = s_paged.shadow_used;
    TEST_ASSERT_TRUE(used <= EMBED_SIZEOF(s_damaged));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(at, size, 0ULL, &s_walked));
    TEST_ASSERT_TRUE(s_walked.runs > 1ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_shadow_read, FilePagingShadowCfg, .paged = &s_paged,
                                                     .at = 0ULL, .bytes = s_damaged, .size = used));
    // each number of the head made another one
    for (unsigned int number = 0u; number < TABLE_HEAD_NUMBERS; number += 1u)
    {
        const unsigned long long place = table + (number * EMBED_SIZEOF(unsigned long long));
        const unsigned long long before = number_changed(place, 0ULL);
        (void)number_changed(place, before + 1ULL);
        TEST_ASSERT_TRUE(platform_file_written(s_paged.shadow, s_damaged, used));
        (void)number_changed(place, before);
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(at, size, table, &s_read));
        runs_same(&s_walked, &s_read);
    }
    // the second piece of the table made one that no text has
    const unsigned long long second =
        table + (TABLE_HEAD_NUMBERS * EMBED_SIZEOF(unsigned long long)) + EMBED_SIZEOF(FilePagePiece);
    for (unsigned int change = 0u; change < 7u; change += 1u)
    {
        FilePagePiece piece = {0};
        memor.cpy(&(MemoriaCfg){.dst = &piece, .src = s_damaged + second, .bytes = EMBED_SIZEOF(piece)});
        const FilePagePiece whole = piece;
        piece.written = (change == 0u) ? 0 : piece.written;
        piece.open = (change == 1u) ? 1 : piece.open;
        piece.from += (change == 2u) ? 1ULL : 0ULL;
        piece.to = (change == 3u) ? piece.from : piece.to;
        piece.lines = (change == 4u) ? 0ULL : piece.lines;
        piece.lines = (change == 5u) ? (piece.to - piece.from + 1ULL) : piece.lines;
        piece.to -= (change == 6u) ? 1ULL : 0ULL;
        memor.cpy(&(MemoriaCfg){.dst = s_damaged + second, .src = &piece, .bytes = EMBED_SIZEOF(piece)});
        TEST_ASSERT_TRUE(platform_file_written(s_paged.shadow, s_damaged, used));
        memor.cpy(&(MemoriaCfg){.dst = s_damaged + second, .src = &whole, .bytes = EMBED_SIZEOF(whole)});
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(at, size, table, &s_read));
        runs_same(&s_walked, &s_read);
    }
    // a shadow that ends inside the pieces
    TEST_ASSERT_TRUE(platform_file_written(s_paged.shadow, s_damaged, second));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, runs_read(at, size, table, &s_read));
    runs_same(&s_walked, &s_read);
}

void test_the_room_for_the_pieces_of_a_table_is_that_of_its_text(void)
{
    file_opened("room.txt", "one\n", 4ULL);
    // a scattered text of 100 bytes, whose table says `runs` pieces
    const unsigned long long runs[4] = {1ULL, 50ULL, 100ULL, 101ULL};
    const unsigned long long wanted[4] = {1ULL, 50ULL, 100ULL, 1ULL};
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        unsigned long long head[TABLE_HEAD_NUMBERS] = {FILE_PAGE_SCATTERED, 100ULL, 0ULL, 100ULL};
        unsigned long long table = 0ULL;
        head[TABLE_HEAD_RUNS] = runs[each];
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                              EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = &s_paged,
                                         .text = (const char *)head, .size = EMBED_SIZEOF(head), .at_out = &table));
        const FilePagingShadowCfg call = {.paged = &s_paged, .at = FILE_PAGE_SCATTERED, .size = 100ULL, .table = table};
        TEST_ASSERT_EQUAL_UINT64(wanted[each], file_paging_shadow_runs_max(&call));
        // a table of another text gives no count
        const FilePagingShadowCfg other = {.paged = &s_paged, .at = FILE_PAGE_SCATTERED, .size = 99ULL, .table = table};
        TEST_ASSERT_EQUAL_UINT64(1ULL, file_paging_shadow_runs_max(&other));
    }
}

void test_a_table_with_no_cell_for_its_pieces_is_lost(void)
{
    file_opened("lost_table.txt", "one\n", 4ULL);
    const unsigned long long size = lines_written(20000u);
    TEST_ASSERT_TRUE(size > (2ULL * FILE_PAGE_SPAN));
    FilePageTable table = {0};
    cli_unity_pool_filled(g_checks_owner);
    file_paging_table_text(
        &(FilePagingTableCfg){.table = &table, .text = s_text, .size = size, .owner = g_checks_owner});
    cli_unity_pool_emptied();
    TEST_ASSERT_TRUE(table.lost);
    TEST_ASSERT_EQUAL_UINT64(0ULL, file_paging_table_put(&(FilePagingTableCfg){
                                       .table = &table, .paged = &s_paged, .owner = g_checks_owner}));
}

// the lines of the open file put into the shadow, which refuses the part `refused`
static FilePageAnswer span_refused(unsigned int refused)
{
    FilePaged copy;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = &s_paged, .copy = &copy));
    s_parts = 0u;
    s_part_refused = refused;
    FilePageTable table = {.at = FILE_PAGE_SCATTERED, .opened = 1};
    const FilePageAnswer answer = file_paging_table_lines(&(FilePagingSpanCfg){
        .table = &table, .copy = &copy, .from = 0ULL, .to = 3ULL, .put = part_put, .owner = g_checks_owner});
    file_paging_table_free(&(FilePagingTableCfg){.table = &table, .owner = g_checks_owner});
    EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &copy);
    s_part_refused = 0u;
    return answer;
}

void test_a_part_that_the_shadow_refuses_ends_a_copy_of_long_lines(void)
{
    // a short line before one longer than the stage, and a short line before one longer than a read
    const unsigned int second[2] = {8u, 65u};
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        long_lines_opened("refused_part.txt", 1u, second[each]);
        path_joined("refused_part.~", s_paged.shadow);
        for (unsigned int refused = 1u; refused <= 3u; refused += 1u)
        {
            TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNWRITTEN, span_refused(refused));
            // no part goes to the shadow after the one that it refused
            TEST_ASSERT_EQUAL_UINT(refused, s_parts);
        }
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, span_refused(0u));
        TEST_ASSERT_EQUAL_UINT(3u, s_parts);
        EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
        s_open = 0;
    }
}

void test_an_index_with_no_room_for_a_start_is_not_known(void)
{
    FilePageStarts made = {0};
    TEST_ASSERT_TRUE(file_paging_starts_begun(&made, g_checks_owner));
    memor.set(&(MemoriaCfg){.dst = s_text, .val = '\n', .bytes = 2u * FILE_PAGE_STEP});
    // Explicit cast reads the text as the bytes of the file
    file_paging_starts_read(&made, (const unsigned char *)s_text, FILE_PAGE_STEP);
    TEST_ASSERT_TRUE(made.known);
    TEST_ASSERT_EQUAL_UINT64(2ULL, made.count);
    // the cells are as they were, and the count alone says that the index is full
    made.count = FILE_PAGE_STARTS;
    file_paging_starts_read(&made, (const unsigned char *)s_text, 2u * FILE_PAGE_STEP);
    TEST_ASSERT_FALSE(made.known);
    TEST_ASSERT_EQUAL_UINT64(FILE_PAGE_STARTS, made.count);
    // a read of no byte leaves the last byte as it is
    file_paging_starts_read(&made, EMBED_NULL, 0ULL);
    TEST_ASSERT_EQUAL_INT('\n', made.last);
    file_paging_starts_free(&made);
}

void test_a_text_with_no_shadow_takes_no_bytes_for_it(void)
{
    file_opened("no_shadow.txt", "one\n", 4ULL);
    unsigned long long at = 7ULL;
    const char first = s_paged.shadow[0];
    s_paged.shadow[0] = '\0';
    const FilePageAnswer answer =
        file_paging_shadow_put(&(FilePagingShadowCfg){.paged = &s_paged, .text = "two\n", .size = 4ULL, .at_out = &at});
    s_paged.shadow[0] = first;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNWRITTEN, answer);
    TEST_ASSERT_EQUAL_UINT64(7ULL, at);
}

#if defined(__linux__)
// a program with no folder has no place for a shadow
static int child_without_a_home(void)
{
    (void)platform_environment_set(PROGRAM_SHARED_SETTING "_HOME", "");
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", "");
    (void)platform_environment_set("XDG_CONFIG_HOME", "");
    (void)platform_environment_set("HOME", "");
    char path[PATH_MAX_LEN] = "";
    return file_paging_shadow_named(&(FilePagingNameCfg){.name = "shadows", .number = 1ULL, .path = path}) ? 1 : 0;
}
#endif

void test_a_program_with_no_folder_names_no_shadow(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

void test_an_edit_with_a_part_that_is_no_line_changes_nothing(void)
{
    file_opened("unended.txt", "one\ntwo\n", 8ULL);
    static const char *const s_texts[3] = {"new", "new\nmore", "\r"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, put(0ULL, 1ULL, s_texts[at]));
    }
    // the second edit alone has the fault, and the first one does not go in either
    const FilePageEdit edits[2] = {{0ULL, 1ULL, "good\n", 5ULL}, {1ULL, 2ULL, "bad", 3ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, edits_put(edits, 2ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, total_whole());
    line_is(0ULL, "one");
    line_is(1ULL, "two");
    // an edit with no text takes lines out
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 1ULL, ""));
    line_is(0ULL, "two");
}

void test_an_edit_with_a_piece_that_the_shadow_cannot_have_changes_nothing(void)
{
    file_opened("pieces_wrong.txt", "one\ntwo\n", 8ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 0ULL, "zero\n"));
    const FilePagePiece wrong[3] = {{.written = 0, .from = 0ULL, .to = 5ULL, .lines = 1ULL},
                                    {.written = 1, .from = 5ULL, .to = 0ULL, .lines = 1ULL},
                                    {.written = 1, .from = 0ULL, .to = 6ULL, .lines = 1ULL}};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const FilePageEdit edit = {.from = 1ULL, .to = 2ULL, .run = &wrong[at], .runs = 1ULL};
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNREAD, edits_put(&edit, 1ULL));
    }
    TEST_ASSERT_EQUAL_UINT64(4ULL, total_whole());
    line_is(1ULL, "one");
    // a piece of no line adds nothing in place of the line, and so does a text of no byte
    const FilePagePiece none = {.written = 1, .from = 5ULL, .to = 5ULL};
    const FilePageEdit empty = {.from = 1ULL, .to = 2ULL, .run = &none, .runs = 1ULL};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, edits_put(&empty, 1ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, total_whole());
    line_is(1ULL, "two");
    FilePagePiece run[4];
    unsigned long long runs = 0ULL;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_shadow_lines(&(FilePagingShadowCfg){
                                              .paged = &s_paged, .text = "", .size = 0ULL, .run = run, .runs = &runs}));
    TEST_ASSERT_TRUE((runs == 0ULL) || (run[0].lines == 0ULL));
}

void test_an_empty_range_of_a_list_gives_no_line(void)
{
    file_opened("empty_ranges.txt", "one\ntwo\nthree\n", 14ULL);
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    // empty ranges at the start, and after it
    const FilePageRange before[4] = {{0ULL, 0ULL}, {0ULL, 0ULL}, {1ULL, 1ULL}, {1ULL, 2ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(before, 4ULL, &lines));
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines.count);
    CLI_TEST_ASSERT_TEXT("two", lines.text + lines.start[0], lines.length[0]);
    for (unsigned int count = 1u; count < 4u; count += 1u)
    {
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(before, count, &lines));
        TEST_ASSERT_EQUAL_UINT64(0ULL, lines.count);
    }
    // a read whose end lies before its start is an empty one
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_lines_get(&(FilePagingReadCfg){
                                              .paged = &s_paged, .from = 2ULL, .to = 1ULL, .lines = &lines}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, lines.count);
    file_paging_lines_free(&(FilePagingLinesCfg){.lines = &lines});
}

void test_a_shadow_that_another_program_changed_gives_no_byte_past_it(void)
{
    file_opened("changed.txt", "one\ntwo\nthree\n", 14ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "TWO\nzwei\n"));
    // the same count of bytes, with no line end in them
    TEST_ASSERT_TRUE(platform_file_written(s_paged.shadow, "TWO-zwei-", 9ULL));
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    const FilePageRange range[1] = {{0ULL, 4ULL}};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(range, 1ULL, &lines));
    TEST_ASSERT_EQUAL_UINT64(4ULL, lines.count);
    CLI_TEST_ASSERT_TEXT("one", lines.text + lines.start[0], lines.length[0]);
    CLI_TEST_ASSERT_TEXT("TWO-zwei-", lines.text + lines.start[1], lines.length[1]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, lines.length[2]);
    CLI_TEST_ASSERT_TEXT("three", lines.text + lines.start[3], lines.length[3]);
    file_paging_lines_free(&(FilePagingLinesCfg){.lines = &lines});
}

void test_lines_with_no_start_in_the_index_are_not_indexed(void)
{
    file_opened("no_start.txt", "one\ntwo\nthree\n", 14ULL);
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    const FilePageRange range[1] = {{1ULL, 2ULL}};
    const unsigned long long starts = EMBED_ATOMIC_LOAD(&s_paged.index.starts);
    EMBED_ATOMIC_STORE(&s_paged.index.starts, 0ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_UNINDEXED, ranges_read(range, 1ULL, &lines));
    EMBED_ATOMIC_STORE(&s_paged.index.starts, starts);
    // an index with no room for a further start, which the read did not end yet, gives the lines up to the file's end
    const unsigned long long most = s_paged.index.starts_max;
    s_paged.index.starts_max = starts;
    EMBED_ATOMIC_STORE(&s_paged.index.done, 0u);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, ranges_read(range, 1ULL, &lines));
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines.count);
    CLI_TEST_ASSERT_TEXT("two", lines.text + lines.start[0], lines.length[0]);
    EMBED_ATOMIC_STORE(&s_paged.index.done, 1u);
    s_paged.index.starts_max = most;
    file_paging_lines_free(&(FilePagingLinesCfg){.lines = &lines});
}

void test_lines_that_are_full_stay_full_until_they_are_clear(void)
{
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    // a room asked for with no line and no byte has one of each
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_lines_reserve(&(FilePagingLinesCfg){.lines = &lines}));
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines.lines_max);
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines.text_max);
    const FilePagingLinesCfg one = {.lines = &lines, .lines_more = 1ULL, .text_more = 1ULL};
    const FilePagingLinesCfg two = {.lines = &lines, .lines_more = 2ULL, .text_more = 1ULL};
    TEST_ASSERT_TRUE(file_paging_lines_capacity(&one));
    TEST_ASSERT_FALSE(lines.full);
    TEST_ASSERT_FALSE(file_paging_lines_capacity(&two));
    TEST_ASSERT_TRUE(file_paging_lines_capacity(&one));
    TEST_ASSERT_TRUE(lines.full);
    file_paging_lines_clear(&one);
    TEST_ASSERT_FALSE(lines.full);
    file_paging_lines_free(&one);
}
