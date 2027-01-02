// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_calls.c: the cases of the calls of the platform on the files, the pages, the threads and the
// environment (includes/platform/posix/platform_posix.c, includes/platform/windows/platform_windows.c). On Linux the
// kernel refuses some calls in a child of the suite, and each call of the platform then gives its refusal
#include "embed_atomic.h"
#include "platform/platform.h"
#include "platform/platform_internal.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

static char s_folder[PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN];
static char s_other[PATH_MAX_LEN];

static void path_named(char path[PATH_MAX_LEN], const char *name)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
}

// the text of the file at `path` is `text`
static void file_is(const char *path, const char *text)
{
    char held[256];
    unsigned long long bytes = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(path, held, sizeof(held), &bytes));
    CLI_TEST_ASSERT_TEXT(text, held, bytes);
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("platform_calls", s_folder);
    cli_unity_file(s_folder, "one.txt", "hello world");
    path_named(s_path, "one.txt");
    path_named(s_other, "other.txt");
}

void tearDown(void)
{
}

// ---- pages ----

void test_reserved_pages_open_and_close(void)
{
    const unsigned long long page = platform_page_bytes();
    const unsigned long long bytes = page * 64ULL;
    TEST_ASSERT_TRUE((page >= 4096ULL) && ((page & (page - 1ULL)) == 0ULL));
    unsigned char *const at = (unsigned char *)platform_pages_reserved(bytes);
    TEST_ASSERT_NOT_NULL(at);
    TEST_ASSERT_EQUAL_INT(1, platform_pages_committed(at + page, page));
    TEST_ASSERT_EQUAL_UINT8(0u, at[page]);
    at[page] = 9u;
    platform_pages_decommitted(at + page, page);
    TEST_ASSERT_EQUAL_INT(1, platform_pages_committed(at + page, page));
    TEST_ASSERT_EQUAL_UINT8(0u, at[page]);
    platform_pages_released(at, bytes);
    TEST_ASSERT_NULL(platform_pages_reserved(1ULL << 62u));
    TEST_ASSERT_NULL(platform_pages_mapped(1ULL << 62u));
}

// ---- threads ----

static embed_atomic_u32 s_ran = EMBED_ATOMIC_INIT(0u);

static void thread_ran(void *context)
{
    (void)context;
    (void)EMBED_ATOMIC_ADD_32(&s_ran, 1u);
}

void test_the_platform_keeps_the_records_of_few_threads(void)
{
    EMBED_ATOMIC_STORE(&s_ran, 0u);
    unsigned int started = 0u;
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        started += (platform_thread_started(thread_ran, EMBED_NULL) != 0) ? 1u : 0u;
    }
    TEST_ASSERT_TRUE((started > 0u) && (started < 16u));
    for (unsigned int tries = 0u; (EMBED_ATOMIC_LOAD(&s_ran) < started) && (tries < 1000u); tries += 1u)
    {
        platform_paused(tries % 4u);
    }
    TEST_ASSERT_EQUAL_UINT(started, EMBED_ATOMIC_LOAD(&s_ran));
}

void test_a_worker_that_did_not_start_has_no_join(void)
{
    PlatformWorker worker;
    TEST_ASSERT_EQUAL_INT(1, platform_worker_started(&worker, thread_ran, EMBED_NULL));
    platform_worker_joined(&worker);
    // the second join finds a worker that no longer runs
    platform_worker_joined(&worker);
    TEST_ASSERT_EQUAL_INT(0, worker.running);
}

void test_a_wait_of_no_time_reads_the_word_alone(void)
{
    embed_atomic_word word = EMBED_ATOMIC_INIT(5u);
    TEST_ASSERT_EQUAL_INT(0, embed_word_wait(&(EmbedWordWaitCfg){.word = &word, .old_value = 5u, .nanoseconds = 0u}));
    TEST_ASSERT_EQUAL_INT(1, embed_word_wait(&(EmbedWordWaitCfg){.word = &word, .old_value = 4u, .nanoseconds = 0u}));
    TEST_ASSERT_EQUAL_INT(0,
                          embed_word_wait(&(EmbedWordWaitCfg){.word = &word, .old_value = 5u, .nanoseconds = 1000u}));
}

void test_the_cores_of_the_processor_share_no_bit(void)
{
    unsigned long long cores[64];
    const unsigned int count = platform_processor_cores(cores, 64u);
    unsigned long long all = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        TEST_ASSERT_TRUE(cores[at] != 0ULL);
        TEST_ASSERT_EQUAL_HEX64(0ULL, all & cores[at]);
        all |= cores[at];
    }
    TEST_ASSERT_TRUE(platform_processor_cores(cores, 1u) <= 1u);
    TEST_ASSERT_EQUAL_UINT(0u, platform_processor_cores(cores, 0u));
}

// ---- the environment ----

void test_a_value_of_the_environment_goes_in_its_room_or_not_at_all(void)
{
    char out[8] = "before";
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("SUITE_CALLS", "seven77"));
    TEST_ASSERT_EQUAL_UINT64(7ULL, platform_environment("SUITE_CALLS", out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("seven77", out);
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_environment("SUITE_CALLS", out, 7ULL));
    TEST_ASSERT_EQUAL_STRING("", out);
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_environment("SUITE_CALLS", out, 0ULL));
    out[0] = 'x';
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_environment("SUITE_CALLS_NONE", out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("", out);
}

void test_the_locale_comes_from_the_environment_as_a_tag(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the locale of Windows is none of the environment");
#else
    static const struct
    {
        const char *value;
        const char *tag;
    } s_locales[6] = {
        {"de_DE.UTF-8", "de-DE"}, {"sr_RS@latin", "sr-RS"}, {"fr", "fr"}, {"C", ""}, {"POSIX", ""}, {"", ""}};
    char out[32];
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("LC_MESSAGES", ""));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("LANG", ""));
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, platform_environment_set("LC_ALL", s_locales[at].value));
        TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(s_locales[at].tag), platform_locale(out, sizeof(out)));
        TEST_ASSERT_EQUAL_STRING(s_locales[at].tag, out);
    }
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_locale(out, 0ULL));
#endif
}

// ---- the facts of a file ----

void test_the_facts_of_a_file_are_set_and_read(void)
{
    unsigned long long value = 7ULL;
    unsigned int mode = 7u;
    TEST_ASSERT_EQUAL_INT(1, platform_file_size(s_path, &value));
    TEST_ASSERT_EQUAL_UINT64(11ULL, value);
    TEST_ASSERT_EQUAL_INT(1, platform_file_modified_set(s_path, 1700000000123456ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_file_modified(s_path, &value));
    TEST_ASSERT_EQUAL_UINT64(1700000000123456ULL, value);
    TEST_ASSERT_EQUAL_INT(1, platform_file_mode(s_path, &mode));
    TEST_ASSERT_EQUAL_INT(1, platform_file_mode_set(s_path, 0600u));
    TEST_ASSERT_EQUAL_INT(0, platform_file_mode_set(s_other, 0600u));
    TEST_ASSERT_TRUE(platform_error_last() != 0);
    TEST_ASSERT_EQUAL_INT(0, platform_path_linked(s_path));
    TEST_ASSERT_EQUAL_INT(0, platform_path_linked(s_other));
    TEST_ASSERT_EQUAL_INT(0, platform_file_size(s_other, &value));
    TEST_ASSERT_EQUAL_UINT64(0ULL, value);
    value = 7ULL;
    TEST_ASSERT_EQUAL_INT(0, platform_file_modified(s_other, &value));
    TEST_ASSERT_EQUAL_UINT64(0ULL, value);
    TEST_ASSERT_EQUAL_INT(0, platform_file_modified_set(s_other, 1ULL));
    TEST_ASSERT_EQUAL_INT(0, platform_file_mode(s_other, &mode));
    TEST_ASSERT_EQUAL_UINT(0u, mode);
}

// ---- the bytes of a file ----

void test_a_file_goes_whole_into_its_room_or_not_at_all(void)
{
    char held[16];
    unsigned long long bytes = 7ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(s_path, held, 11ULL, &bytes));
    CLI_TEST_ASSERT_TEXT("hello world", held, bytes);
    TEST_ASSERT_EQUAL_INT(0, platform_file_read(s_path, held, 10ULL, &bytes));
    TEST_ASSERT_EQUAL_INT(0, platform_file_read(s_other, held, 10ULL, &bytes));
    TEST_ASSERT_EQUAL_UINT64(0ULL, bytes);
#if defined(__linux__)
    // a file of the kernel gives a size of 0 and has a text past the room
    TEST_ASSERT_EQUAL_INT(0, platform_file_read("/proc/self/status", held, sizeof(held), &bytes));
#endif
}

void test_a_part_of_a_file_is_read_and_written_in_place(void)
{
    char held[16];
    unsigned long long got = 7ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_file_read_at(s_path, 6ULL, held, 16ULL, &got));
    CLI_TEST_ASSERT_TEXT("world", held, got);
    TEST_ASSERT_EQUAL_INT(0, platform_file_read_at(s_other, 6ULL, held, 16ULL, &got));
    TEST_ASSERT_EQUAL_UINT64(0ULL, got);
    TEST_ASSERT_EQUAL_INT(1, platform_file_written_at(s_path, 6ULL, "WORLD", 5ULL));
    file_is(s_path, "hello WORLD");
    TEST_ASSERT_EQUAL_INT(0, platform_file_written_at(s_other, 0ULL, "x", 1ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_file_appended(s_path, "!", 1ULL));
    file_is(s_path, "hello WORLD!");
    TEST_ASSERT_EQUAL_INT(0, platform_file_appended(s_other, "x", 1ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(s_other, "new", 3ULL));
    file_is(s_other, "new");
}

void test_a_read_past_the_cache_gives_the_bytes_of_the_file(void)
{
    static unsigned char s_bytes[70000];
    static unsigned char s_held[70000];
    unsigned long long got = 0ULL;
    for (unsigned int at = 0u; at < sizeof(s_bytes); at += 1u)
    {
        s_bytes[at] = (unsigned char)(at * 31u);
    }
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(s_path, s_bytes, sizeof(s_bytes)));
    TEST_ASSERT_EQUAL_INT(1, platform_file_read_uncached(s_path, 4097ULL, s_held, 60000ULL, &got));
    TEST_ASSERT_EQUAL_UINT64(60000ULL, got);
    TEST_ASSERT_EQUAL_MEMORY(s_bytes + 4097, s_held, 60000u);
    TEST_ASSERT_EQUAL_INT(0, platform_file_read_uncached(s_other, 0ULL, s_held, 1ULL, &got));
    TEST_ASSERT_EQUAL_UINT64(0ULL, got);
#if defined(__linux__)
    // the file system of the kernel has no direct read, and the read then goes the other way
    TEST_ASSERT_EQUAL_INT(1, platform_file_read_uncached("/proc/self/stat", 0ULL, s_held, 8ULL, &got));
#endif
}

void test_a_file_is_mapped_whole(void)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(s_path, &size);
    TEST_ASSERT_NOT_NULL(bytes);
    CLI_TEST_ASSERT_TEXT("hello world", bytes, size);
    platform_file_unmapped(bytes, size);
    TEST_ASSERT_NULL(platform_file_mapped(s_other, &size));
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(s_other, "", 0ULL));
    const unsigned char *const none = platform_file_mapped(s_other, &size);
    TEST_ASSERT_NOT_NULL(none);
    TEST_ASSERT_EQUAL_UINT64(0ULL, size);
    platform_file_unmapped(none, 0ULL);
    platform_file_unmapped(EMBED_NULL, 4ULL);
}

void test_a_file_goes_to_the_disk_and_to_its_place(void)
{
    const long long file = platform_file_made(s_other);
    TEST_ASSERT_TRUE(file >= 0LL);
    TEST_ASSERT_EQUAL_INT(1, platform_file_put(file, (const unsigned char *)"placed", 6ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_file_durable(file));
    TEST_ASSERT_EQUAL_INT(1, platform_file_closed(file));
    TEST_ASSERT_EQUAL_INT(1, platform_file_synced(s_other));
    TEST_ASSERT_EQUAL_INT(1, platform_file_placed(s_other, s_path));
    file_is(s_path, "placed");
    TEST_ASSERT_EQUAL_INT(0, platform_file_synced(s_other));
    TEST_ASSERT_EQUAL_INT(0, platform_file_placed(s_other, s_path));
    TEST_ASSERT_EQUAL_INT(PLATFORM_MOVE_FAILED, platform_file_relocated(s_other, s_path));
    path_named(s_other, "none/file.txt");
    TEST_ASSERT_TRUE(platform_file_made(s_other) < 0LL);
    TEST_ASSERT_EQUAL_INT(1, platform_folder_synced(s_folder));
    TEST_ASSERT_EQUAL_INT(0, platform_folder_synced(s_other));
    TEST_ASSERT_EQUAL_INT(1, platform_file_removed(s_path));
    TEST_ASSERT_EQUAL_INT(0, platform_file_removed(s_path));
}

void test_a_lock_keeps_a_second_one_out(void)
{
    long long lock = 0LL;
    long long second = 0LL;
    TEST_ASSERT_EQUAL_INT(0, platform_file_locked(s_other, &lock));
    TEST_ASSERT_EQUAL_INT(1, platform_file_locked(s_path, &lock));
    TEST_ASSERT_EQUAL_INT(0, platform_file_locked(s_path, &second));
    platform_file_unlocked(lock);
    TEST_ASSERT_EQUAL_INT(1, platform_file_locked(s_path, &lock));
    platform_file_unlocked(lock);
}

void test_a_file_is_cut_and_never_grown(void)
{
    TEST_ASSERT_EQUAL_INT(0, platform_file_cut(s_path, 12ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_file_cut(s_path, 5ULL));
    file_is(s_path, "hello");
    TEST_ASSERT_EQUAL_INT(0, platform_file_cut(s_other, 0ULL));
}

// ---- streams ----

void test_a_stream_has_the_type_that_opened_it(void)
{
    char held[16];
    // a write, a write after the end, and a read, each alone and then with the other
    unsigned long long stream = platform_stream_opened(s_path, 1);
    TEST_ASSERT_TRUE(stream != 0ULL);
    TEST_ASSERT_EQUAL_UINT64(3ULL, platform_stream_put(stream, "abc", 3ULL));
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(PLATFORM_UNREAD, platform_stream_got(stream, held, 3ULL),
                                     "a stream that writes alone");
    TEST_ASSERT_EQUAL_INT(1, platform_stream_shut(stream));
    stream = platform_stream_opened(s_path, 2);
    TEST_ASSERT_EQUAL_UINT64(1ULL, platform_stream_put(stream, "d", 1ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_stream_shut(stream));
    stream = platform_stream_opened(s_path, 0);
    TEST_ASSERT_EQUAL_INT64(1LL, platform_stream_placed(stream, 1LL, 0));
    TEST_ASSERT_EQUAL_INT64(2LL, platform_stream_placed(stream, 1LL, 1));
    TEST_ASSERT_EQUAL_INT64(3LL, platform_stream_placed(stream, -1LL, 2));
    TEST_ASSERT_EQUAL_INT64(-1LL, platform_stream_placed(stream, -9LL, 2));
    TEST_ASSERT_EQUAL_UINT64(1ULL, platform_stream_got(stream, held, 16ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_stream_got(stream, held, 16ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_stream_put(stream, "x", 1ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_stream_shut(stream));
    stream = platform_stream_opened(s_path, PLATFORM_STREAM_UPDATE);
    TEST_ASSERT_EQUAL_UINT64(1ULL, platform_stream_put(stream, "A", 1ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_stream_shut(stream));
    file_is(s_path, "Abcd");
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_stream_opened(s_other, 0));
    TEST_ASSERT_TRUE(platform_stream_input() != 0ULL);
}

// ---- folders ----

typedef struct
{
    unsigned int files;
    unsigned int folders;
} EntriesCounted;

static void entry_counted(void *context, const char *name, int folder)
{
    EntriesCounted *const counted = (EntriesCounted *)context;
    TEST_ASSERT_TRUE(name[0] != '.');
    counted->folders += (folder != 0) ? 1u : 0u;
    counted->files += (folder == 0) ? 1u : 0u;
}

void test_a_folder_lists_its_files_and_its_folders(void)
{
    EntriesCounted counted = {0u, 0u};
    path_named(s_other, "inside");
    TEST_ASSERT_EQUAL_INT(1, platform_folder_made_as(s_other, 0755u));
    TEST_ASSERT_EQUAL_INT(1, platform_folder_made_as(s_other, 0755u));
    TEST_ASSERT_EQUAL_INT(0, platform_folder_made_as(s_path, 0755u));
#if defined(__linux__)
    // a link to a folder is a folder, and a link to nothing is a file
    char link[PATH_MAX_LEN];
    path_named(link, "link");
    TEST_ASSERT_EQUAL_INT(0, kernel_symlink(s_other, link));
    TEST_ASSERT_EQUAL_INT(1, platform_path_linked(link));
    path_named(link, "link_to_none");
    TEST_ASSERT_EQUAL_INT(0, kernel_symlink("/no/such/path", link));
    path_named(link, "link_to_file");
    TEST_ASSERT_EQUAL_INT(0, kernel_symlink(s_path, link));
    const EntriesCounted expected = {3u, 2u};
#else
    const EntriesCounted expected = {1u, 1u};
#endif
    TEST_ASSERT_EQUAL_INT(1, platform_folder_listed(s_folder, entry_counted, &counted));
    TEST_ASSERT_EQUAL_UINT(expected.files, counted.files);
    TEST_ASSERT_EQUAL_UINT(expected.folders, counted.folders);
    TEST_ASSERT_EQUAL_INT(1, platform_folder_removed(s_other));
    TEST_ASSERT_EQUAL_INT(0, platform_folder_removed(s_other));
    TEST_ASSERT_EQUAL_INT(0, platform_folder_listed(s_other, entry_counted, &counted));
}

// ---- programs ----

void test_a_program_runs_in_its_folder_with_its_output_in_a_file(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if defined(_WIN32)
    char script[PATH_MAX_LEN];
    cli_unity_file(s_folder, "run.cmd", "@cd\r\n@echo bad 1>&2\r\n@exit 3\r\n");
    path_named(script, "run.cmd");
    const char *const words[4] = {"cmd", "/c", script, EMBED_NULL};
#else
    const char *const words[4] = {"sh", "-c", "pwd; echo bad >&2; exit 3", EMBED_NULL};
#endif
    static const char *const s_none[2] = {"no-such-program-of-the-suite", EMBED_NULL};
    char errors[PATH_MAX_LEN];
    char held[PATH_MAX_LEN + 1];
    unsigned long long bytes = 0ULL;
    path_named(errors, "errors.txt");
    TEST_ASSERT_EQUAL_INT64(3L, platform_program_run_in(words, s_folder, s_other, errors, 0));
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(s_other, held, sizeof(held) - 1u, &bytes));
    held[bytes] = '\0';
    CLI_TEST_ASSERT_CONTAINS("platform_calls", held);
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(errors, held, sizeof(held) - 1u, &bytes));
    held[bytes] = '\0';
    CLI_TEST_ASSERT_CONTAINS("bad", held);
    TEST_ASSERT_EQUAL_INT64(3L, platform_program_run_in(words, EMBED_NULL, s_other, EMBED_NULL, 1));
    TEST_ASSERT_EQUAL_INT64(3L, platform_program_run(words, s_other));
    TEST_ASSERT_EQUAL_INT64(-1L, platform_program_run(s_none, s_other));
    TEST_ASSERT_EQUAL_INT64(-1L, platform_program_run_in(words, "/no/such/folder", s_other, EMBED_NULL, 0));
#if !defined(_WIN32)
    // a program that a signal ends has no code
    static const char *const s_killed[] = {"/bin/sh", "-c", "kill -9 $$", EMBED_NULL};
    TEST_ASSERT_EQUAL_INT64(-1L, platform_program_run(s_killed, s_other));
#endif
    // no file for the output, and none for the errors
    path_named(errors, "none/errors.txt");
    TEST_ASSERT_EQUAL_INT64(-1L, platform_program_run_in(words, EMBED_NULL, errors, s_other, 0));
    TEST_ASSERT_EQUAL_INT64(-1L, platform_program_run(words, errors));
    TEST_ASSERT_EQUAL_INT64(-1L, platform_program_run_in(words, EMBED_NULL, s_other, errors, 0));
}

// ---- the process ----

void test_the_process_knows_its_program_and_its_time(void)
{
    char path[PATH_MAX_LEN];
    PlatformCalendar calendar;
    TEST_ASSERT_TRUE(platform_program_path(path, sizeof(path)) != 0u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_program_path(path, 0u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_module_path(path, 0u));
    TEST_ASSERT_TRUE(platform_process_id() != 0ULL);
    TEST_ASSERT_TRUE(platform_epoch_microseconds() > 1700000000000000ULL);
    TEST_ASSERT_EQUAL_INT(1, platform_calendar_read(&calendar));
    TEST_ASSERT_TRUE(platform_terminal_is(0) <= 1);
    TEST_ASSERT_TRUE(platform_terminal_is(1) <= 1);
    TEST_ASSERT_NULL(platform_library_opened("no_such_library_of_the_suite"));
    TEST_ASSERT_TRUE(platform_module_path(path, sizeof(path)) != 0u);
    CLI_TEST_ASSERT_CONTAINS(platform_separator(), platform_separators());
    TEST_ASSERT_TRUE((platform_list_separator() == ':') || (platform_list_separator() == ';'));
    platform_thread_yield();
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    platform_stack_put(&line);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    CLI_TEST_ASSERT_CONTAINS("0x", path);
}

// ---- the calls that the kernel refuses ----

#if defined(__linux__)
// 1 where the one call of a child passes, and its code where it does not. The code names the first check that failed
#define CHILD_NEEDS(code_, condition_)                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition_))                                                                                             \
        {                                                                                                              \
            return (code_);                                                                                            \
        }                                                                                                              \
    } while (0)

static char s_held[64];

static int child_without_reads(void)
{
    unsigned long long bytes = 7ULL;
    CHILD_NEEDS(1, !platform_file_read(s_path, s_held, sizeof(s_held), &bytes) && (bytes == 0ULL));
    // a read that the system refuses is no end of the file
    CHILD_NEEDS(2, !platform_file_read_at(s_path, 0ULL, s_held, 4ULL, &bytes) && (bytes == 0ULL));
    return 0;
}

static int child_without_facts(void)
{
    unsigned long long bytes = 7ULL;
    CHILD_NEEDS(1, !platform_file_read(s_path, s_held, sizeof(s_held), &bytes));
    CHILD_NEEDS(2, !platform_file_cut(s_path, 1ULL));
    CHILD_NEEDS(3, platform_file_mapped(s_path, &bytes) == EMBED_NULL);
    CHILD_NEEDS(4, !platform_folder_is(s_folder));
    return 0;
}

static int child_without_writes(void)
{
    CHILD_NEEDS(1, !platform_file_written(s_other, "x", 1ULL));
    CHILD_NEEDS(2, !platform_file_written_at(s_path, 0ULL, "x", 1ULL));
    const unsigned long long stream = platform_stream_opened(s_path, 1);
    CHILD_NEEDS(3, platform_stream_put(stream, "x", 1ULL) == 0ULL);
    platform_terminal_write(0, "x", 1ULL);
    return 0;
}

static int child_without_closes(void)
{
    CHILD_NEEDS(1, !platform_file_written(s_other, "x", 1ULL));
    CHILD_NEEDS(2, !platform_file_written_at(s_path, 0ULL, "x", 1ULL));
    CHILD_NEEDS(3, !platform_file_cut(s_path, 1ULL));
    CHILD_NEEDS(4, !platform_file_synced(s_path));
    return 0;
}

static int child_without_cuts_and_maps(void)
{
    unsigned long long bytes = 7ULL;
    PlatformWorker worker;
    CHILD_NEEDS(1, !platform_file_cut(s_path, 1ULL));
    CHILD_NEEDS(2, platform_file_mapped(s_path, &bytes) == EMBED_NULL);
    CHILD_NEEDS(3, platform_pages_mapped(4096ULL) == EMBED_NULL);
    CHILD_NEEDS(4, !platform_worker_started(&worker, thread_ran, EMBED_NULL));
    CHILD_NEEDS(5, platform_file_relocated(s_path, s_other) == PLATFORM_MOVE_ACROSS);
    CHILD_NEEDS(6, platform_epoch_microseconds() == 0ULL);
    PlatformCalendar calendar;
    CHILD_NEEDS(7, !platform_calendar_read(&calendar));
    return 0;
}

static int child_without_pipes(void)
{
    static const char *const s_words[2] = {"true", EMBED_NULL};
    char errors[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(errors, sizeof(errors));
    mmgr_line_put(&line, s_path);
    mmgr_line_put(&line, ".errors");
    CHILD_NEEDS(1, mmgr_line_finish(&line) != 0u);
    CHILD_NEEDS(2, platform_program_run_in(s_words, EMBED_NULL, s_other, errors, 0) == -1L);
    return 0;
}

static int child_without_files(void)
{
    TemporaryFile file;
    CHILD_NEEDS(1, !command_line_temporary_file_init(&(FileTemporaryFileCtx){.file_temporary_file_pointer = &file}));
    return 0;
}

static int child_without_ends(void)
{
    static const char *const s_words[2] = {"true", EMBED_NULL};
    return (platform_program_run(s_words, s_other) == -1L) ? 0 : 1;
}

static int child_without_forks(void)
{
    static const char *const s_words[2] = {"true", EMBED_NULL};
    return (platform_program_run(s_words, s_other) == -1L) ? 0 : 1;
}

static int child_aborted(void)
{
    platform_process_aborted();
    return 0;
}

static int child_exited(void)
{
    platform_process_exited(7);
    return 0;
}

// `run` in a child where the kernel refuses each of the `count` calls `calls` with `error`
static int refused(const long *calls, unsigned int count, int error, int (*run)(void))
{
    CliUnityRefusal refusals[8];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        refusals[at] = (CliUnityRefusal){.call = calls[at], .error = error};
    }
    return cli_unity_refused(refusals, count, run);
}
#endif

void test_each_call_gives_the_refusal_of_the_kernel(void)
{
#if defined(__linux__)
    static const long s_reads[2] = {LINUX_CALL_READ, LINUX_CALL_PREAD64};
    static const long s_facts[1] = {LINUX_CALL_STATX};
    static const long s_writes[2] = {LINUX_CALL_WRITE, LINUX_CALL_PWRITE64};
    static const long s_closes[1] = {LINUX_CALL_CLOSE};
    static const long s_maps[4] = {LINUX_CALL_FTRUNCATE, LINUX_CALL_MMAP, LINUX_CALL_RENAMEAT2,
                                   LINUX_CALL_CLOCK_GETTIME};
    static const long s_pipes[1] = {LINUX_CALL_PIPE2};
    static const long s_ends[1] = {LINUX_CALL_DUP3};
    static const long s_opens[1] = {LINUX_CALL_OPENAT};
    static const long s_waits[1] = {LINUX_CALL_WAIT4};
    TEST_ASSERT_EQUAL_INT(0, refused(s_reads, 2u, KERNEL_EIO, child_without_reads));
    TEST_ASSERT_EQUAL_INT(0, refused(s_facts, 1u, KERNEL_EACCES, child_without_facts));
    TEST_ASSERT_EQUAL_INT(0, refused(s_writes, 2u, KERNEL_ENOSPC, child_without_writes));
    TEST_ASSERT_EQUAL_INT(0, refused(s_closes, 1u, KERNEL_EIO, child_without_closes));
    TEST_ASSERT_EQUAL_INT(0, refused(s_maps, 4u, KERNEL_EXDEV, child_without_cuts_and_maps));
    TEST_ASSERT_EQUAL_INT(0, refused(s_pipes, 1u, KERNEL_EMFILE, child_without_pipes));
    TEST_ASSERT_EQUAL_INT(0, refused(s_opens, 1u, KERNEL_EACCES, child_without_files));
    // the output goes to no file, and the end of a program does not come
    TEST_ASSERT_EQUAL_INT(0, refused(s_ends, 1u, KERNEL_EMFILE, child_without_ends));
    TEST_ASSERT_EQUAL_INT(0, refused(s_waits, 1u, KERNEL_ECHILD, child_without_ends));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_a_program_does_not_run_where_the_kernel_makes_no_process(void)
{
#if defined(__linux__)
#if defined(LINUX_CALL_FORK)
    static const long s_forks[2] = {LINUX_CALL_CLONE, LINUX_CALL_FORK};
#else
    static const long s_forks[1] = {LINUX_CALL_CLONE};
#endif
    TEST_ASSERT_EQUAL_INT(
        0, refused(s_forks, (unsigned int)(sizeof(s_forks) / sizeof(s_forks[0])), KERNEL_EAGAIN, child_without_forks));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_the_ends_of_a_process_have_their_codes(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(7, cli_unity_refused(EMBED_NULL, 0u, child_exited));
    // the signal ends the child before its code does
    TEST_ASSERT_EQUAL_INT(-1, cli_unity_refused(EMBED_NULL, 0u, child_aborted));
    const CliUnityRefusal signal = {.call = LINUX_CALL_KILL, .error = KERNEL_EPERM};
    TEST_ASSERT_EQUAL_INT(134, cli_unity_refused(&signal, 1u, child_aborted));
#else
    TEST_IGNORE_MESSAGE("the case forks the suite");
#endif
}

// ---- the calls that each system shares ----

// each item works but the one whose number the context has
static int item_worked(void *context, unsigned long long item)
{
    const unsigned long long *const failing = context;
    return item != *failing;
}

void test_a_run_of_items_tells_of_one_that_failed(void)
{
    unsigned long long failing = 40ULL;
    TEST_ASSERT_EQUAL_INT(0, platform_each(100ULL, 1ULL, item_worked, &failing));
    TEST_ASSERT_EQUAL_INT(0, platform_each(100ULL, 4ULL, item_worked, &failing));
    failing = 100ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_each(100ULL, 1ULL, item_worked, &failing));
    TEST_ASSERT_EQUAL_INT(1, platform_each(100ULL, 4ULL, item_worked, &failing));
    TEST_ASSERT_EQUAL_INT(1, platform_each(0ULL, 4ULL, item_worked, &failing));
}

void test_the_seconds_are_those_of_the_microseconds(void)
{
    const unsigned long long before = platform_epoch_microseconds() / 1000000ULL;
    const unsigned long long seconds = platform_epoch_seconds();
    const unsigned long long after = platform_epoch_microseconds() / 1000000ULL;
    TEST_ASSERT_TRUE((before <= seconds) && (seconds <= after));
}

void test_folders_with_a_path_past_its_bound_are_not_made(void)
{
    static char s_long[PLATFORM_PATH_BYTES + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    TEST_ASSERT_EQUAL_INT(0, platform_folders_made(s_long, 0755u));
}

#if defined(__linux__)
static int child_without_entries(void)
{
    EntriesCounted counted = {0u, 0u};
    CHILD_NEEDS(1, !platform_folder_listed(s_folder, entry_counted, &counted));
    CHILD_NEEDS(2, (counted.files == 0u) && (counted.folders == 0u));
    return 0;
}
#endif

void test_a_folder_that_stops_before_its_last_entry_is_not_listed(void)
{
#if defined(__linux__)
    const CliUnityRefusal entries = {.call = LINUX_CALL_GETDENTS64, .error = KERNEL_EIO};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&entries, 1u, child_without_entries));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_a_file_goes_in_place_by_a_path_with_no_folder(void)
{
    static const char s_beside[] = "platform_calls_beside.txt";
    static const char s_placed[] = "platform_calls_placed.txt";
    unsigned long long bytes = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(s_placed, "old", 3ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(s_beside, "newer", 5ULL));
    const int placed = platform_file_placed(s_beside, s_placed);
    const int sized = platform_file_size(s_placed, &bytes);
    const int left = platform_file_size(s_beside, &(unsigned long long){0ULL});
    TEST_ASSERT_EQUAL_INT(1, platform_file_removed(s_placed));
    TEST_ASSERT_EQUAL_INT(1, placed);
    TEST_ASSERT_EQUAL_INT(1, sized);
    TEST_ASSERT_EQUAL_UINT64(5ULL, bytes);
    TEST_ASSERT_EQUAL_INT(0, left);
}
