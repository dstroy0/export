// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_file.c: the cases of a file as a stream and of its fields (includes/platform/platform_file.c). Then
// come the sync, the lock and the cut of a file by its path, which each system defines
#include "platform/owners.h"
#include "platform/platform.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif
#if defined(__APPLE__)
#include "platform/posix/posix_kernel.h"

#include <fcntl.h>
#include <sys/mman.h>
#endif

#define COUNT_OF(array_) (sizeof(array_) / sizeof((array_)[0]))

static char s_folder[PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN];
static char s_bytes[3u * PLATFORM_FILE_BUFFER_BYTES];
static char s_back[3u * PLATFORM_FILE_BUFFER_BYTES];

// the file `name` of the folder of the suite, its path in s_path
static const char *path_of(const char *name)
{
    VerbaLinea line = mmgr_line_over(s_path, sizeof(s_path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    return s_path;
}

// the file `name` with the bytes of `text`
static const char *file_with(const char *name, const char *text)
{
    PlatformFile *const file = platform_file_open(path_of(name), "wb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT(0, platform_file_text_put(text, file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    return s_path;
}

// the bytes of the file at `path` are those of `text`
static void file_holds(const char *path, const char *text)
{
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(path, s_back, sizeof(s_back), &size));
    CLI_TEST_ASSERT_TEXT(text, s_back, size);
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("platform_file", s_folder);
}

void tearDown(void)
{
}

void test_a_mode_that_is_no_mode_opens_nothing(void)
{
    static const char *const s_wrong[] = {"", "x", "rr", "r++", "rbb", "rb+b", "wq", "+r"};
    (void)file_with("mode.txt", "text");
    for (unsigned int each = 0u; each < COUNT_OF(s_wrong); each += 1u)
    {
        TEST_ASSERT_NULL_MESSAGE(platform_file_open(s_path, s_wrong[each]), s_wrong[each]);
    }
    static const char *const s_right[] = {"r", "rb", "r+", "rb+", "r+b", "a", "a+b"};
    for (unsigned int each = 0u; each < COUNT_OF(s_right); each += 1u)
    {
        PlatformFile *const file = platform_file_open(s_path, s_right[each]);
        TEST_ASSERT_NOT_NULL_MESSAGE(file, s_right[each]);
        TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    }
    TEST_ASSERT_NULL(platform_file_open(path_of("absent.txt"), "rb"));
    TEST_ASSERT_EQUAL_INT(PLATFORM_FILE_END, platform_file_close(EMBED_NULL));
}

void test_a_pool_with_no_cell_opens_nothing(void)
{
    (void)file_with("cell.txt", "text");
    cli_unity_pool_filled(g_checks_owner);
    PlatformFile *const file = platform_file_open(s_path, "rb");
    cli_unity_pool_emptied();
    TEST_ASSERT_NULL(file);
}

void test_items_past_the_buffer_come_back(void)
{
    for (unsigned int at = 0u; at < sizeof(s_bytes); at += 1u)
    {
        // the remainder of a division by 251 is a byte
        s_bytes[at] = (char)(unsigned char)(at % 251u);
    }
    PlatformFile *file = platform_file_open(path_of("items.bin"), "wb");
    TEST_ASSERT_NOT_NULL(file);
    const unsigned long long mark = platform_file_mark(file);
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_bytes) / 8u, platform_file_write_items(s_bytes, 8u, sizeof(s_bytes) / 8u, file));
    TEST_ASSERT_EQUAL_UINT64(0u, platform_file_write_items(s_bytes, 0u, 5u, file));
    TEST_ASSERT_EQUAL_UINT64(0u, platform_file_write_items(s_bytes, 5u, 0u, file));
    TEST_ASSERT_EQUAL_INT(sizeof(s_bytes), platform_file_written_since(file, mark));
    TEST_ASSERT_EQUAL_INT64(sizeof(s_bytes), platform_file_tell(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_flush(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_failed(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    file = platform_file_open(s_path, "rb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_UINT64(0u, platform_file_read_items(s_back, 0u, 5u, file));
    TEST_ASSERT_EQUAL_UINT64(0u, platform_file_read_items(s_back, 5u, 0u, file));
    // seven bytes to an item: the last item is not whole, and the count leaves it out
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_bytes) / 7u, platform_file_read_items(s_back, 7u, sizeof(s_bytes) / 7u, file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_ended(file));
    TEST_ASSERT_EQUAL_UINT64(0u, platform_file_read_items(s_back + ((sizeof(s_bytes) / 7u) * 7u), 7u, 1u, file));
    TEST_ASSERT_EQUAL_INT(1, platform_file_ended(file));
    TEST_ASSERT_EQUAL_MEMORY(s_bytes, s_back, sizeof(s_bytes));
    TEST_ASSERT_EQUAL_INT(PLATFORM_FILE_END, platform_file_char_get(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
}

void test_a_file_reads_by_the_line_and_by_the_byte(void)
{
    (void)file_with("lines.txt", "one\ntwo and more\n\nlast");
    PlatformFile *const file = platform_file_open(s_path, "rb");
    TEST_ASSERT_NOT_NULL(file);
    char line[8];
    TEST_ASSERT_EQUAL_STRING("one\n", platform_file_text_read(line, sizeof(line), file));
    // a line past the room comes in parts
    TEST_ASSERT_EQUAL_STRING("two and", platform_file_text_read(line, sizeof(line), file));
    TEST_ASSERT_EQUAL_STRING(" more\n", platform_file_text_read(line, sizeof(line), file));
    TEST_ASSERT_EQUAL_STRING("\n", platform_file_text_read(line, sizeof(line), file));
    TEST_ASSERT_EQUAL_INT('l', platform_file_char_get(file));
    TEST_ASSERT_EQUAL_STRING("", platform_file_text_read(line, 1, file));
    TEST_ASSERT_NULL(platform_file_text_read(line, 0, file));
    TEST_ASSERT_EQUAL_STRING("ast", platform_file_text_read(line, sizeof(line), file));
    TEST_ASSERT_NULL(platform_file_text_read(line, sizeof(line), file));
    // a write to a file read fails the file
    TEST_ASSERT_EQUAL_INT(PLATFORM_FILE_END, platform_file_char_put('x', file));
    TEST_ASSERT_EQUAL_INT(1, platform_file_failed(file));
    TEST_ASSERT_EQUAL_INT(-1, platform_file_written_since(file, 0ULL));
    (void)platform_file_close(file);
}

void test_a_move_of_the_place_counts_from_each_of_the_three(void)
{
    (void)file_with("seek.txt", "0123456789");
    PlatformFile *file = platform_file_open(s_path, "rb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT('0', platform_file_char_get(file));
    TEST_ASSERT_EQUAL_INT64(1, platform_file_tell(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_seek(file, 3, PLATFORM_FILE_FROM_HERE));
    TEST_ASSERT_EQUAL_INT('4', platform_file_char_get(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_seek(file, -2, PLATFORM_FILE_FROM_END));
    TEST_ASSERT_EQUAL_INT('8', platform_file_char_get(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_seek(file, 2, PLATFORM_FILE_FROM_START));
    TEST_ASSERT_EQUAL_INT('2', platform_file_char_get(file));
    TEST_ASSERT_EQUAL_INT(-1, platform_file_seek(file, -99, PLATFORM_FILE_FROM_START));
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    file = platform_file_open(s_path, "ab");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT64(10, platform_file_tell(file));
    TEST_ASSERT_EQUAL_INT('A', platform_file_char_put('A', file));
    TEST_ASSERT_EQUAL_INT64(11, platform_file_tell(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_seek(file, 0, PLATFORM_FILE_FROM_START));
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    file_holds(path_of("seek.txt"), "0123456789A");
}

void test_a_file_for_update_turns_between_reads_and_writes(void)
{
    (void)file_with("update.txt", "abcdef");
    PlatformFile *const file = platform_file_open(s_path, "rb+");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT('a', platform_file_char_get(file));
    TEST_ASSERT_EQUAL_INT('b', platform_file_char_get(file));
    // the write goes to the place that the reads left, whatever the buffer holds past it
    TEST_ASSERT_EQUAL_INT(0, platform_file_text_put("XY", file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_seek(file, 0, PLATFORM_FILE_FROM_HERE));
    TEST_ASSERT_EQUAL_INT('e', platform_file_char_get(file));
    mmgr_line_put(platform_file_line(file), "Z");
    TEST_ASSERT_EQUAL_INT(PLATFORM_FILE_END, platform_file_char_get(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    file_holds(path_of("update.txt"), "abXYeZ");
}

void test_a_text_file_has_the_line_ends_of_the_system(void)
{
    PlatformFile *file = platform_file_open(path_of("text.txt"), "w");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT(0, platform_file_text_put("one\ntwo\n", file));
#if defined(_WIN32)
    TEST_ASSERT_EQUAL_INT64(10, platform_file_tell(file));
#else
    TEST_ASSERT_EQUAL_INT64(8, platform_file_tell(file));
#endif
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
#if defined(_WIN32)
    file_holds(s_path, "one\r\ntwo\r\n");
#else
    file_holds(s_path, "one\ntwo\n");
#endif
    file = platform_file_open(s_path, "r");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_UINT64(8u, platform_file_read_items(s_back, 1u, 100u, file));
    TEST_ASSERT_EQUAL_MEMORY("one\ntwo\n", s_back, 8u);
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
}

void test_the_output_stream_is_one_file(void)
{
    PlatformFile *const file = platform_file_output();
    TEST_ASSERT_EQUAL_PTR(file, platform_file_output());
    const unsigned long long mark = platform_file_mark(file);
    TEST_ASSERT_EQUAL_INT(0, platform_file_text_put("a line of the suite\n", file));
    TEST_ASSERT_EQUAL_INT(20, platform_file_written_since(file, mark));
    TEST_ASSERT_EQUAL_INT(0, platform_file_failed(file));
    // the close flushes the stream and keeps it
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_text_put("and one after its close\n", file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_flush(file));
    PlatformFile *const input = platform_file_input(1);
    if (input != EMBED_NULL)
    {
        // the harness gives a suite no input
        TEST_ASSERT_EQUAL_INT(PLATFORM_FILE_END, platform_file_char_get(input));
        (void)platform_file_close(input);
    }
}

// the numbers of a line, from a text and from a file
static void fields_checked(PlatformFields *fields)
{
    int narrow = 0;
    unsigned int whole = 0u;
    long long wide = 0LL;
    unsigned long long most = 0ULL;
    unsigned int hex = 0u;
    double real = 0.0;
    char word[8];
    TEST_ASSERT_EQUAL_INT(1, platform_field_i32(fields, &narrow));
    TEST_ASSERT_EQUAL_INT(-2147483647 - 1, narrow);
    TEST_ASSERT_EQUAL_INT(1, platform_field_u32(fields, &whole));
    TEST_ASSERT_EQUAL_UINT(4294967295u, whole);
    TEST_ASSERT_EQUAL_INT(1, platform_field_i64(fields, &wide));
    TEST_ASSERT_EQUAL_INT64(-9000000000LL, wide);
    TEST_ASSERT_EQUAL_INT(1, platform_field_u64(fields, &most));
    TEST_ASSERT_EQUAL_UINT64(18446744073709551615ULL, most);
    TEST_ASSERT_EQUAL_INT(1, platform_field_hex(fields, &hex, 0u));
    TEST_ASSERT_EQUAL_HEX(0xbeefu, hex);
    TEST_ASSERT_EQUAL_INT(1, platform_field_hex(fields, &hex, 4u));
    TEST_ASSERT_EQUAL_HEX(0x12abu, hex);
    TEST_ASSERT_EQUAL_INT(1, platform_field_double(fields, &real));
    TEST_ASSERT_EQUAL_DOUBLE(-2.5, real);
    TEST_ASSERT_EQUAL_INT(1, platform_field_word(fields, word, sizeof(word)));
    TEST_ASSERT_EQUAL_STRING("word", word);
    TEST_ASSERT_EQUAL_INT(1, platform_field_text(fields, " of  many"));
    // each read with no place for its value skips the field
    TEST_ASSERT_EQUAL_INT(1, platform_field_i32(fields, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, platform_field_u32(fields, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, platform_field_i64(fields, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, platform_field_u64(fields, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, platform_field_hex(fields, EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_INT(1, platform_field_hex(fields, EMBED_NULL, 2u));
    TEST_ASSERT_EQUAL_INT(1, platform_field_double(fields, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, platform_field_word(fields, EMBED_NULL, 0u));
    // no field comes after the last one
    TEST_ASSERT_EQUAL_INT(0, platform_field_i32(fields, &narrow));
    TEST_ASSERT_EQUAL_INT(0, platform_field_u32(fields, &whole));
    TEST_ASSERT_EQUAL_INT(0, platform_field_hex(fields, &hex, 4u));
    TEST_ASSERT_EQUAL_INT(0, platform_field_double(fields, &real));
    TEST_ASSERT_EQUAL_INT(0, platform_field_word(fields, word, sizeof(word)));
    TEST_ASSERT_EQUAL_INT(0, platform_field_text(fields, "more"));
}

static const char s_fields[] =
    "  -2147483648 4294967295\t-9000000000 18446744073709551615\nbeef 12ab -2.5 word of many "
    "1 2 3 4 5 66 7.0 skipped \n";

void test_the_fields_of_a_text_and_of_a_file_are_the_same(void)
{
    PlatformFields fields;
    TEST_ASSERT_EQUAL_INT(1, platform_fields_text(&fields, s_fields));
    TEST_ASSERT_EQUAL_INT(0, platform_fields_ended(&fields));
    fields_checked(&fields);
    TEST_ASSERT_EQUAL_INT(1, platform_fields_ended(&fields));
    PlatformFile *const file = platform_file_open(file_with("fields.txt", s_fields), "rb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT(1, platform_fields_file(&fields, file));
    fields_checked(&fields);
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
}

void test_a_field_out_of_its_type_refuses(void)
{
    static char s_long[PLATFORM_FIELD_BYTES + 8u];
    PlatformFields fields;
    int narrow = 7;
    unsigned int whole = 7u;
    unsigned int hex = 7u;
    char word[4];
    (void)platform_fields_text(&fields, "2147483648");
    TEST_ASSERT_EQUAL_INT(0, platform_field_i32(&fields, &narrow));
    (void)platform_fields_text(&fields, "4294967296");
    TEST_ASSERT_EQUAL_INT(0, platform_field_u32(&fields, &whole));
    (void)platform_fields_text(&fields, "-1");
    TEST_ASSERT_EQUAL_INT(0, platform_field_u32(&fields, &whole));
    (void)platform_fields_text(&fields, "+1");
    TEST_ASSERT_EQUAL_INT(0, platform_field_u32(&fields, &whole));
    (void)platform_fields_text(&fields, "100000000");
    TEST_ASSERT_EQUAL_INT(0, platform_field_hex(&fields, &hex, 0u));
    TEST_ASSERT_EQUAL_INT(0, platform_field_hex(&fields, &hex, 9u));
    (void)platform_fields_text(&fields, "xyz");
    TEST_ASSERT_EQUAL_INT(0, platform_field_i32(&fields, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, platform_field_hex(&fields, &hex, 2u));
    TEST_ASSERT_EQUAL_INT(0, platform_field_double(&fields, EMBED_NULL));
    (void)platform_fields_text(&fields, "four");
    TEST_ASSERT_EQUAL_INT(0, platform_field_word(&fields, word, sizeof(word)));
    TEST_ASSERT_EQUAL_INT(0, platform_field_text(&fields, "fours"));
    TEST_ASSERT_EQUAL_INT(7, narrow);
    TEST_ASSERT_EQUAL_UINT(7u, whole);
    TEST_ASSERT_EQUAL_UINT(7u, hex);
    // a text goes on after its number, and a run of a file has to be the number alone
    (void)platform_fields_text(&fields, "12px");
    TEST_ASSERT_EQUAL_INT(1, platform_field_i32(&fields, &narrow));
    TEST_ASSERT_EQUAL_INT(1, platform_field_text(&fields, "px"));
    PlatformFile *file = platform_file_open(file_with("run.txt", "12px other"), "rb");
    TEST_ASSERT_NOT_NULL(file);
    (void)platform_fields_file(&fields, file);
    TEST_ASSERT_EQUAL_INT(0, platform_field_i32(&fields, &narrow));
    TEST_ASSERT_EQUAL_INT(0, platform_field_text(&fields, "others"));
    (void)platform_file_close(file);
    // a run past the bytes of a field
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    file = platform_file_open(file_with("long.txt", s_long), "rb");
    TEST_ASSERT_NOT_NULL(file);
    (void)platform_fields_file(&fields, file);
    TEST_ASSERT_EQUAL_INT(0, platform_field_word(&fields, EMBED_NULL, 0u));
    (void)platform_file_close(file);
}

void test_a_lock_has_one_holder(void)
{
    const char *const path = file_with("lock.txt", "locked");
    long long first = -1LL;
    long long second = -1LL;
    TEST_ASSERT_EQUAL_INT(1, platform_file_locked(path, &first));
    TEST_ASSERT_EQUAL_INT(0, platform_file_locked(path, &second));
    TEST_ASSERT_EQUAL_INT64(-1, second);
    // the lock stops no read and no write
    file_holds(path, "locked");
    PlatformFile *const file = platform_file_open(path, "ab");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT(0, platform_file_text_put(" and written", file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    file_holds(path, "locked and written");
    // each other way to change the file works too, as a program takes the lock and then writes
    TEST_ASSERT_EQUAL_INT(1, platform_file_appended(path, "!", 1ULL));
    file_holds(path, "locked and written!");
    TEST_ASSERT_EQUAL_INT(1, platform_file_synced(path));
    TEST_ASSERT_EQUAL_INT(1, platform_file_cut(path, 6ULL));
    file_holds(path, "locked");
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, "new", 3ULL));
    file_holds(path, "new");
    TEST_ASSERT_EQUAL_INT(0, platform_file_locked(path, &second));
    platform_file_unlocked(first);
    TEST_ASSERT_EQUAL_INT(1, platform_file_locked(path, &second));
    platform_file_unlocked(second);
    TEST_ASSERT_EQUAL_INT(0, platform_file_locked(path_of("absent.txt"), &second));
}

void test_a_cut_takes_the_end_of_a_file_alone(void)
{
    const char *const path = file_with("cut.txt", "0123456789");
    TEST_ASSERT_EQUAL_INT(1, platform_file_cut(path, 10ULL));
    file_holds(path, "0123456789");
    TEST_ASSERT_EQUAL_INT(1, platform_file_cut(path, 4ULL));
    file_holds(path, "0123");
    // a cut makes no file longer
    TEST_ASSERT_EQUAL_INT(0, platform_file_cut(path, 5ULL));
    TEST_ASSERT_EQUAL_INT(0, platform_file_cut(path, ~0ULL));
    file_holds(path, "0123");
    TEST_ASSERT_EQUAL_INT(1, platform_file_cut(path, 0ULL));
    file_holds(path, "");
    TEST_ASSERT_EQUAL_INT(0, platform_file_cut(path_of("absent.txt"), 0ULL));
}

void test_a_read_past_the_cache_gives_the_bytes_of_any_place(void)
{
    static const unsigned long long s_spans[][2] = {
        {0ULL, 49152ULL}, {1ULL, 4095ULL}, {4096ULL, 4096ULL}, {4095ULL, 2ULL}, {40000ULL, 9152ULL}};
    for (unsigned int at = 0u; at < sizeof(s_bytes); at += 1u)
    {
        // the remainder of a division by 253 is a byte
        s_bytes[at] = (char)(unsigned char)(at % 253u);
    }
    PlatformFile *const file = platform_file_open(path_of("uncached.bin"), "wb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_bytes), platform_file_write_items(s_bytes, 1u, sizeof(s_bytes), file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    unsigned long long got = 0ULL;
    for (unsigned int each = 0u; each < COUNT_OF(s_spans); each += 1u)
    {
        TEST_ASSERT_TRUE(platform_file_read_uncached(s_path, s_spans[each][0], s_back, s_spans[each][1], &got));
        TEST_ASSERT_EQUAL_UINT64(s_spans[each][1], got);
        TEST_ASSERT_EQUAL_MEMORY(s_bytes + s_spans[each][0], s_back, s_spans[each][1]);
    }
    // a read past the end gives the bytes that are there
    TEST_ASSERT_TRUE(platform_file_read_uncached(s_path, 49000ULL, s_back, 1000ULL, &got));
    TEST_ASSERT_EQUAL_UINT64(152ULL, got);
    TEST_ASSERT_TRUE(platform_file_read_uncached(s_path, 49152ULL, s_back, 1000ULL, &got));
    TEST_ASSERT_EQUAL_UINT64(0ULL, got);
    TEST_ASSERT_TRUE(platform_file_read_uncached(s_path, 5ULL, s_back, 0ULL, &got));
    TEST_ASSERT_EQUAL_UINT64(0ULL, got);
    TEST_ASSERT_FALSE(platform_file_read_uncached(path_of("absent.bin"), 0ULL, s_back, 10ULL, &got));
}

#if defined(__APPLE__)
// the pages of the file at `path` that the cache of the system holds. A mapping of the file asks, and touches no page
static unsigned int pages_cached(const char *path, embed_word bytes)
{
    static char s_held[64];
    const embed_word page = kernel_page_bytes();
    const int file = open(path, O_RDONLY);
    TEST_ASSERT_TRUE(file >= 0);
    void *const mapped = mmap(EMBED_NULL, bytes, PROT_READ, MAP_SHARED, file, 0);
    TEST_ASSERT_TRUE(mapped != MAP_FAILED);
    TEST_ASSERT_EQUAL_INT(0, mincore(mapped, bytes, s_held));
    unsigned int count = 0u;
    for (embed_word at = 0u; at < ((bytes + page - 1u) / page); at += 1u)
    {
        count += ((s_held[at] & MINCORE_INCORE) != 0) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_INT(0, munmap(mapped, bytes));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(file));
    return count;
}
#endif

void test_a_read_past_the_cache_leaves_no_page_of_an_earlier_read(void)
{
#if defined(__APPLE__)
    const char *const path = path_of("cached.bin");
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, s_bytes, sizeof(s_bytes)));
    unsigned long long got = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_file_read_at(path, 0ULL, s_back, sizeof(s_back), &got));
    TEST_ASSERT_TRUE(pages_cached(path, sizeof(s_bytes)) > 0u);
    TEST_ASSERT_EQUAL_INT(1, platform_file_read_uncached(path, 0ULL, s_back, sizeof(s_back), &got));
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_bytes), got);
    TEST_ASSERT_EQUAL_MEMORY(s_bytes, s_back, sizeof(s_bytes));
    TEST_ASSERT_EQUAL_UINT(0u, pages_cached(path, sizeof(s_bytes)));
#else
    TEST_IGNORE_MESSAGE("the cache of macOS");
#endif
}

// the name that the listing gives, and the count of its entries
static char s_listed[2048];
static unsigned int s_entries;

static void entry_heard(void *context, const char *name, int folder)
{
    (void)context;
    (void)folder;
    s_entries += 1u;
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_listed, .cap = sizeof(s_listed), .src = name, .other_cap = sizeof(s_listed)});
}

void test_a_listing_gives_a_long_name_whole(void)
{
    // 100 characters of three bytes each, which Windows and macOS take in a name. Linux takes 255 bytes
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char name[512];
    cli_unity_folder("platform_long_name", folder);
    VerbaLinea line = {name, sizeof(name), 0ULL};
#if defined(__linux__)
    const unsigned int characters = 85u;
#else
    const unsigned int characters = 100u;
#endif
    for (unsigned int at = 0u; at < characters; at += 1u)
    {
        mmgr_line_put(&line, "\xe5\xad\x97");
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, "x", 1ULL));
    s_entries = 0u;
    TEST_ASSERT_EQUAL_INT(1, platform_folder_listed(folder, entry_heard, EMBED_NULL));
    // the file goes first, as some tools of a system cannot remove a path of this length
    TEST_ASSERT_EQUAL_INT(1, platform_file_removed(path));
    TEST_ASSERT_EQUAL_UINT(1u, s_entries);
    TEST_ASSERT_EQUAL_STRING(name, s_listed);
}

void test_a_sync_takes_a_file_that_is_there(void)
{
    TEST_ASSERT_EQUAL_INT(1, platform_file_synced(file_with("sync.txt", "bytes")));
    file_holds(s_path, "bytes");
    TEST_ASSERT_EQUAL_INT(0, platform_file_synced(path_of("absent.txt")));
    TEST_ASSERT_EQUAL_INT(1, platform_folder_synced(s_folder));
    TEST_ASSERT_EQUAL_INT(0, platform_folder_synced(path_of("absent")));
    TEST_ASSERT_EQUAL_INT(0, platform_folder_synced(path_of("sync.txt")));
}

void test_a_read_that_the_system_refuses_is_no_end_of_a_file(void)
{
    // POSIX opens a folder for a read and refuses the read itself. Windows refuses the open
    PlatformFile *const folder = platform_file_open(s_folder, "rb");
    if (folder != EMBED_NULL)
    {
        TEST_ASSERT_EQUAL_INT(PLATFORM_FILE_END, platform_file_char_get(folder));
        TEST_ASSERT_EQUAL_INT(1, platform_file_failed(folder));
        TEST_ASSERT_EQUAL_INT(0, platform_file_ended(folder));
        TEST_ASSERT_EQUAL_INT(PLATFORM_FILE_END, platform_file_char_get(folder));
        (void)platform_file_close(folder);
    }
    PlatformFile *const file = platform_file_open(file_with("end.txt", "x"), "rb");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT('x', platform_file_char_get(file));
    TEST_ASSERT_EQUAL_INT(PLATFORM_FILE_END, platform_file_char_get(file));
    TEST_ASSERT_EQUAL_INT(1, platform_file_ended(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_failed(file));
    TEST_ASSERT_EQUAL_INT(PLATFORM_FILE_END, platform_file_char_get(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_flush(file));
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    // a file written gives no byte to read
    PlatformFile *const written = platform_file_open(path_of("end.txt"), "wb");
    TEST_ASSERT_NOT_NULL(written);
    TEST_ASSERT_EQUAL_INT(PLATFORM_FILE_END, platform_file_char_get(written));
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(written));
}

void test_a_file_read_whole_gives_its_count(void)
{
    char held[8];
    TEST_ASSERT_EQUAL_UINT64(3ULL, platform_file_sized_read(file_with("sized.txt", "abc"), held, sizeof(held)));
    TEST_ASSERT_EQUAL_UINT64(PLATFORM_UNREAD, platform_file_sized_read(path_of("none.txt"), held, sizeof(held)));
}

void test_a_text_or_a_number_that_does_not_match_is_refused(void)
{
    PlatformFields fields;
    long long wide = 0LL;
    unsigned long long most = 0ULL;
    int narrow = 0;
    TEST_ASSERT_EQUAL_INT(1, platform_fields_text(&fields, "-3000000000"));
    TEST_ASSERT_EQUAL_INT(0, platform_field_i32(&fields, &narrow));
    TEST_ASSERT_EQUAL_INT(1, platform_fields_text(&fields, "word"));
    TEST_ASSERT_EQUAL_INT(0, platform_field_i64(&fields, &wide));
    TEST_ASSERT_EQUAL_INT(0, platform_field_u64(&fields, &most));
    TEST_ASSERT_EQUAL_INT(0, platform_field_text(&fields, "ward"));
    TEST_ASSERT_EQUAL_INT(0, platform_field_text(&fields, "words"));
    TEST_ASSERT_EQUAL_INT(1, platform_field_text(&fields, "wo"));
    static const char *const s_wrong[3] = {"abd", "abcd", "abc more"};
    for (unsigned int at = 0u; at < COUNT_OF(s_wrong); at += 1u)
    {
        PlatformFile *const file = platform_file_open(file_with("match.txt", "abc"), "rb");
        TEST_ASSERT_NOT_NULL(file);
        TEST_ASSERT_EQUAL_INT(1, platform_fields_file(&fields, file));
        TEST_ASSERT_EQUAL_INT(0, platform_fields_ended(&fields));
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, platform_field_text(&fields, s_wrong[at]), s_wrong[at]);
        TEST_ASSERT_EQUAL_INT(0, platform_file_close(file));
    }
}

#if CLI_UNITY_CALLS_SWEPT
// A file written past its buffer, changed in place, added to, and read back in two ways. A close that gives 0 leaves
// every byte in the file. 0, or the number of the step that is wrong
static int swept_run(void)
{
    const embed_word size = (embed_word)sizeof(s_bytes);
    int wrong = 0;
    PlatformFile *file = platform_file_open(s_path, "wb");
    if (file == EMBED_NULL)
    {
        return 0;
    }
    (void)platform_file_write_items(s_bytes, 1u, size, file);
    (void)platform_file_tell(file);
    if (platform_file_close(file) != 0)
    {
        return 0;
    }
    file = platform_file_open(s_path, "r+b");
    if (file != EMBED_NULL)
    {
        const int first = platform_file_char_get(file);
        wrong = ((first == PLATFORM_FILE_END) || (first == (int)(unsigned char)s_bytes[0])) ? wrong : 1;
        // the write goes to the second byte, the one after the read
        (void)platform_file_char_put(s_bytes[1], file);
        (void)platform_file_char_put(s_bytes[2], file);
        (void)platform_file_char_get(file);
        (void)platform_file_seek(file, 0LL, 0);
        (void)platform_file_tell(file);
        (void)platform_file_close(file);
    }
    file = platform_file_open(s_path, "ab");
    if (file != EMBED_NULL)
    {
        (void)platform_file_text_put("tail", file);
        (void)platform_file_close(file);
    }
    file = platform_file_open(s_path, "rb");
    if (file != EMBED_NULL)
    {
        const embed_word got = platform_file_read_items(s_back, 1u, size, file);
        // fewer bytes with no failure told is a file that lost some
        wrong = ((got == size) || platform_file_failed(file)) ? wrong : 2;
        wrong = (memor.cmp(&(MemoriaCfg){.src = s_bytes, .other = s_back, .bytes = got}) == 0) ? wrong : 3;
        (void)platform_file_close(file);
    }
    unsigned long long uncached = 0ULL;
    if (platform_file_read_uncached(s_path, 3ULL, s_back, 9000ULL, &uncached))
    {
        wrong = ((uncached == 9000ULL) &&
                 (memor.cmp(&(MemoriaCfg){.src = s_bytes + 3, .other = s_back, .bytes = 9000u}) == 0))
                    ? wrong
                    : 4;
    }
    return wrong;
}
#endif

void test_each_call_of_a_file_that_the_kernel_refuses(void)
{
#if CLI_UNITY_CALLS_SWEPT
    for (unsigned int at = 0u; at < sizeof(s_bytes); at += 1u)
    {
        // a letter fits a char
        s_bytes[at] = (char)('a' + (char)(at % 23u));
    }
    (void)path_of("swept.bin");
    cli_unity_calls_swept(KERNEL_EIO, swept_run);
    cli_unity_calls_swept(KERNEL_EINTR, swept_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one call on Linux on x86-64 alone");
#endif
}

#if defined(__linux__)
static int child_without_pages(void)
{
    unsigned long long got = 7ULL;
    return (!platform_file_read_uncached(s_path, 0ULL, s_back, 4ULL, &got) && (got == 0ULL)) ? 0 : 1;
}
#endif

void test_a_read_past_the_cache_of_no_byte_and_with_no_page(void)
{
    unsigned long long got = 7ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_file_read_uncached(file_with("none.bin", "abcd"), 0ULL, s_back, 0ULL, &got));
    TEST_ASSERT_EQUAL_UINT64(0ULL, got);
#if defined(__linux__)
    const CliUnityRefusal refused = {.call = LINUX_CALL_MMAP, .error = KERNEL_ENOMEM};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&refused, 1u, child_without_pages));
#endif
}
