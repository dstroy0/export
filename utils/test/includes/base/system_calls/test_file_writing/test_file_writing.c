// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_file_writing.c: the cases of a file written whole through a stage (includes/base/system_calls/file_writing.c). A
// write that fails leaves the old file as it was
#include "platform/platform.h"
#include "program/program_names.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

static char s_folder[PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN];

// the file at s_path has exactly `size` bytes `bytes`
static void file_is(const char *bytes, unsigned long long size)
{
    unsigned long long read = 0ULL;
    unsigned char *const whole = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_path,
                                            .size_pointer = &read, .owner = g_platform_owner);
    TEST_ASSERT_NOT_NULL(whole);
    const int same = (read == size) &&
                     ((size == 0ULL) || (memor.cmp(&(MemoriaCfg){.src = whole, .other = bytes, .bytes = size}) == 0));
    g_platform_guard->buf_release(whole, g_platform_owner);
    TEST_ASSERT_EQUAL_UINT64(size, read);
    TEST_ASSERT_TRUE(same);
}

// the text `context` put into the line, more than one stage of it where it starts with '*'
static int text_put(VerbaLinea *line, void *context)
{
    const char *const text = (const char *)context;
    for (unsigned int at = 0u; (text[0] == '*') && (at < (STAGE_BYTES / 4u)); at += 1u)
    {
        mmgr_line_put(line, "12345678");
    }
    mmgr_line_put(line, text);
    return text[0] != '!';
}

static int text_written(const char *path, const char *text)
{
    // the call gives the text back to text_put, which only reads it
    return command_line_file_put_write(
        &(PathPutCtx){.path = path, .put = text_put, .context = (void *)(embed_address)text});
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("file_writing", s_folder);
    cli_unity_file(s_folder, "one.txt", "the old text");
    VerbaLinea line = mmgr_line_over(s_path, sizeof(s_path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/one.txt");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_write_replaces_the_file_whole(void)
{
    TEST_ASSERT_EQUAL_INT(1, text_written(s_path, "new"));
    file_is("new", 3u);
    TEST_ASSERT_EQUAL_INT(1, text_written(s_path, ""));
    file_is("", 0u);
}

void test_a_text_of_more_than_one_stage_is_whole(void)
{
    TEST_ASSERT_EQUAL_INT(1, text_written(s_path, "*end"));
    unsigned long long size = 0ULL;
    unsigned char *const whole = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_path,
                                            .size_pointer = &size, .owner = g_platform_owner);
    TEST_ASSERT_NOT_NULL(whole);
    TEST_ASSERT_EQUAL_UINT64(((STAGE_BYTES / 4u) * 8ULL) + 4ULL, size);
    TEST_ASSERT_EQUAL_MEMORY("5678*end", whole + size - 8u, 8u);
    g_platform_guard->buf_release(whole, g_platform_owner);
}

void test_a_put_that_fails_leaves_the_old_file(void)
{
    TEST_ASSERT_EQUAL_INT(0, text_written(s_path, "!"));
    file_is("the old text", 12u);
}

void test_a_path_with_no_folder_is_not_written(void)
{
    char path[PATH_MAX_LEN + 16];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/none/one.txt");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    const FilePiece piece = {"x", 1u};
    TEST_ASSERT_EQUAL_INT(0, text_written(path, "x"));
    TEST_ASSERT_EQUAL_INT(0,
                          system_calls_file_pieces_write(&(PathCountCtx){.path = path, .count = 1u, .pieces = &piece}));
}

void test_pieces_go_in_turn_and_a_piece_with_no_bytes_is_zeros(void)
{
    static char s_requested[5010];
    const FilePiece pieces[3] = {{"head", 4u}, {EMBED_NULL, 5000u}, {"tail", 4u}};
    memor.set(&(MemoriaCfg){.dst = s_requested, .val = 0, .bytes = sizeof(s_requested)});
    memor.cpy(&(MemoriaCfg){.dst = s_requested, .src = "head", .bytes = 4u});
    memor.cpy(&(MemoriaCfg){.dst = s_requested + 5004, .src = "tail", .bytes = 4u});
    TEST_ASSERT_EQUAL_INT(
        1, system_calls_file_pieces_write(&(PathCountCtx){.path = s_path, .count = 3u, .pieces = pieces}));
    file_is(s_requested, 5008u);
    TEST_ASSERT_EQUAL_INT(
        1, system_calls_file_pieces_write(&(PathCountCtx){.path = s_path, .count = 0u, .pieces = pieces}));
    file_is("", 0u);
}

void test_a_write_with_no_cell_changes_no_file(void)
{
    const FilePiece piece = {"x", 1u};
    cli_unity_pool_filled(g_command_line_owner);
    const int text = text_written(s_path, "x");
    const int pieces = system_calls_file_pieces_write(&(PathCountCtx){.path = s_path, .count = 1u, .pieces = &piece});
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(0, text);
    TEST_ASSERT_EQUAL_INT(0, pieces);
    file_is("the old text", 12u);
}

void test_a_temporary_path_has_a_name_of_its_own(void)
{
    char one[PATH_MAX_LEN];
    char other[PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_INT(1, temporary_path_named(one, '/', ".part"));
    TEST_ASSERT_EQUAL_INT(1, temporary_path_named(other, '/', ".part"));
    CLI_TEST_ASSERT_CONTAINS("/" PROGRAM_NAME "-", one);
    CLI_TEST_ASSERT_CONTAINS(".part", one);
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = PATH_MAX_LEN}));
    // an end past the room of the path gives no name
    static char s_end[PATH_MAX_LEN + 1];
    memor.set(&(MemoriaCfg){.dst = s_end, .val = 'e', .bytes = PATH_MAX_LEN});
    TEST_ASSERT_EQUAL_INT(0, temporary_path_named(one, '/', s_end));
}

#if defined(__linux__)
static int child_without_random_bytes(void)
{
    char path[PATH_MAX_LEN];
    return temporary_path_named(path, '/', ".part") ? 1 : 0;
}
#endif

void test_a_temporary_path_needs_the_random_bytes_of_the_system(void)
{
#if defined(__linux__)
    const CliUnityRefusal refusals[2] = {{.call = LINUX_CALL_GETRANDOM, .error = KERNEL_EPERM},
                                         {.call = LINUX_CALL_OPENAT, .error = KERNEL_EACCES}};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(refusals, 2u, child_without_random_bytes));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}
