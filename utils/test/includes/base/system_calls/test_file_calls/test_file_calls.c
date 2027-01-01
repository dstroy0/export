// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_file_calls.c: the cases of the file calls of the command line (includes/platform/posix/posix_files.c,
// includes/platform/windows/windows_files.c). They are the tops of a path, the reason of an error, and a temporary file
#include "base/system_calls/command_line_base.h"
#include "platform/platform.h"
#include "utils/test/support/suite.h"
#if !defined(_WIN32)
#include "platform/posix/posix_kernel.h"
#endif
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#endif

static char s_folder[PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN];
static char s_text[ERR_MSG_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("file_calls", s_folder);
    cli_unity_file(s_folder, "one.txt", "hello world");
    VerbaLinea line = mmgr_line_over(s_path, sizeof(s_path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/one.txt");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
}

void tearDown(void)
{
}

void test_a_path_from_the_top_goes_onto_no_root(void)
{
    VerbaLinea line = mmgr_line_over(s_text, sizeof(s_text));
    path_onto(&(PathJoinCtx){.root = "root", .path = "part/file", .out = &line});
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_STRING((platform_list_separator() == ';') ? "root\\part/file" : "root/part/file", s_text);
    line = mmgr_line_over(s_text, sizeof(s_text));
    path_onto(&(PathJoinCtx){.root = "root", .path = s_path, .out = &line});
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_STRING(s_path, s_text);
    TEST_ASSERT_TRUE(path_absolute(&(CommandLinePathCtx){.path = s_path}));
    TEST_ASSERT_FALSE(path_absolute(&(CommandLinePathCtx){.path = "part/file"}));
    TEST_ASSERT_TRUE(path_top(&(CommandLinePathCtx){.path = s_path}) != 0ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, path_top(&(CommandLinePathCtx){.path = "part/file"}));
}

void test_the_reason_of_an_error_has_its_number(void)
{
    VerbaLinea line = mmgr_line_over(s_text, sizeof(s_text));
    command_line_system_reason(&(ErrorCtx){.error = 2u, .err_msg = &line});
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    CLI_TEST_ASSERT_CONTAINS("2", s_text);
#if !defined(_WIN32)
    CLI_TEST_ASSERT_CONTAINS("ENOENT ", s_text);
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT(0, platform_file_stamp(&(PathSizeCtx){.path = "/no/such/file", .size_pointer = &size}));
    TEST_ASSERT_EQUAL_UINT((unsigned int)KERNEL_ENOENT, system_error());
#endif
}

void test_the_stamp_of_a_file_is_its_size_and_its_change(void)
{
    unsigned long long size = 0ULL;
    unsigned long long changed = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_file_modified_set(s_path, 1700000000123000ULL));
    TEST_ASSERT_EQUAL_INT(
        1, platform_file_stamp(&(PathSizeCtx){.path = s_path, .size_pointer = &size, .changed = &changed}));
    TEST_ASSERT_EQUAL_UINT64(11ULL, size);
    TEST_ASSERT_TRUE(changed != 0ULL);
    unsigned char held[8];
    unsigned long long got = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, files_read_at(&(PathFromCtx){
                                 .path = s_path, .from = 6ULL, .bytes_bytes = held, .count_u64 = 5ULL, .got = &got}));
    CLI_TEST_ASSERT_TEXT("world", held, got);
}

void test_a_resource_goes_in_no_file_of_this_system(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a program of Windows alone has resources");
#else
    VerbaLinea line = mmgr_line_over(s_text, sizeof(s_text));
    TEST_ASSERT_EQUAL_INT(0, platform_resource_add(&(PathErrMsgCtx){.path = s_path, .err_msg = &line}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    CLI_TEST_ASSERT_CONTAINS(s_path, s_text);
#endif
}

void test_a_temporary_file_keeps_its_bytes_until_it_goes(void)
{
    TemporaryFile file = {0ULL};
    char held[8];
    TEST_ASSERT_EQUAL_INT(
        1, command_line_temporary_file_init(&(FileTemporaryFileCtx){.file_temporary_file_pointer = &file}));
    TEST_ASSERT_EQUAL_INT(
        1, command_line_temporary_file_write(&(BytesCtx){
               .bytes = "abcdef", .size = 6ULL, .file_temporary_file_pointer_other = &file, .at = 100000ULL}));
    TEST_ASSERT_EQUAL_INT(
        1, command_line_temporary_file_read(&(SizeCtx){
               .size = 3ULL, .file_temporary_file_pointer_other = &file, .at = 100002ULL, .bytes_out = held}));
    TEST_ASSERT_EQUAL_MEMORY("cde", held, 3u);
    // a read past the end of the file is none
    TEST_ASSERT_EQUAL_INT(
        0, command_line_temporary_file_read(&(SizeCtx){
               .size = 8ULL, .file_temporary_file_pointer_other = &file, .at = 100002ULL, .bytes_out = held}));
    command_line_temporary_file_let_go(&(FileTemporaryFileCtx){.file_temporary_file_pointer = &file});
    TEST_ASSERT_EQUAL_UINT64(0ULL, file.handle);
    command_line_temporary_file_let_go(&(FileTemporaryFileCtx){.file_temporary_file_pointer = &file});
}

#if defined(__linux__)
static int child_without_a_temporary_file(void)
{
    TemporaryFile file = {0ULL};
    return command_line_temporary_file_init(&(FileTemporaryFileCtx){.file_temporary_file_pointer = &file}) ? 1 : 0;
}

static int child_without_writes(void)
{
    TemporaryFile file = {0ULL};
    if (!command_line_temporary_file_init(&(FileTemporaryFileCtx){.file_temporary_file_pointer = &file}))
    {
        return 1;
    }
    return command_line_temporary_file_write(
               &(BytesCtx){.bytes = "x", .size = 1ULL, .file_temporary_file_pointer_other = &file})
               ? 2
               : 0;
}
#endif

void test_a_temporary_file_needs_the_kernel(void)
{
#if defined(__linux__)
    const CliUnityRefusal random[2] = {{.call = LINUX_CALL_GETRANDOM, .error = KERNEL_EPERM},
                                       {.call = LINUX_CALL_OPENAT, .error = KERNEL_EACCES}};
    const CliUnityRefusal writes = {.call = LINUX_CALL_PWRITE64, .error = KERNEL_ENOSPC};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(random, 2u, child_without_a_temporary_file));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(random + 1, 1u, child_without_a_temporary_file));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&writes, 1u, child_without_writes));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}
