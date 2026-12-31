// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_windows.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/windows/platform_windows.c
//
// The permission bits of a file on Windows. A mode with no bit of a read refuses the data of the file. A mode with a
// bit of a read gives it back. A mode with no bit of a write makes the file read only
#include "utils/test/support/suite.h"
#if defined(_WIN32)
#include "platform/platform_internal.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

static char s_folder[PATH_MAX_LEN];

static char s_path[PATH_MAX_LEN];

static const char s_text[] = "int closed(void);\n";

// the bytes of the file read into s_read, or PLATFORM_UNREAD where the system refuses them
static unsigned char s_read[64];

static unsigned long long text_read(void)
{
    return platform_file_sized_read(s_path, s_read, EMBED_SIZEOF(s_read));
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("platform_windows", s_folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "closed.c", .joined = s_path);
    TEST_ASSERT_TRUE(platform_file_written(s_path, s_text, EMBED_SIZEOF(s_text) - 1u));
}

void tearDown(void)
{
    // the file takes its bits back, and the folder of the next case then goes
    (void)platform_file_mode_set(s_path, 0644u);
}

void test_a_mode_with_no_read_refuses_the_data_and_a_read_mode_gives_it_back(void)
{
#if defined(_WIN32)
    TEST_ASSERT_EQUAL_UINT64(EMBED_SIZEOF(s_text) - 1u, text_read());
    TEST_ASSERT_TRUE(platform_file_mode_set(s_path, 0u));
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(PLATFORM_UNREAD, text_read(), "no one reads a file of mode 0");
    unsigned int mode = 0777u;
    TEST_ASSERT_TRUE(platform_file_mode(s_path, &mode));
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0u, mode, "the mode has no bit of a read and none of a write");
    // the rule goes once, though the mode asks for it twice
    TEST_ASSERT_TRUE(platform_file_mode_set(s_path, 0u));
    TEST_ASSERT_TRUE(platform_file_mode_set(s_path, 0644u));
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(EMBED_SIZEOF(s_text) - 1u, text_read(), "the file reads again");
    TEST_ASSERT_EQUAL_MEMORY(s_text, s_read, EMBED_SIZEOF(s_text) - 1u);
    TEST_ASSERT_TRUE(platform_file_mode(s_path, &mode));
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0666u, mode, "the file is read and written");
#else
    TEST_IGNORE_MESSAGE("the access list of a file on Windows");
#endif
}

void test_a_mode_with_no_write_makes_the_file_read_only_and_keeps_its_data(void)
{
#if defined(_WIN32)
    TEST_ASSERT_TRUE(platform_file_mode_set(s_path, 0444u));
    unsigned int mode = 0u;
    TEST_ASSERT_TRUE(platform_file_mode(s_path, &mode));
    TEST_ASSERT_EQUAL_UINT(0444u, mode);
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(EMBED_SIZEOF(s_text) - 1u, text_read(), "a file that is read only still reads");
    TEST_ASSERT_FALSE_MESSAGE(platform_file_written(s_path, s_text, 1u), "a file that is read only takes no write");
#else
    TEST_IGNORE_MESSAGE("the attributes of a file on Windows");
#endif
}

void test_a_file_of_mode_0_is_removed_as_on_posix(void)
{
    TEST_ASSERT_TRUE(platform_file_mode_set(s_path, 0u));
    TEST_ASSERT_TRUE_MESSAGE(platform_file_removed(s_path), "the mode of a file does not keep it");
    unsigned int mode = 0u;
    TEST_ASSERT_FALSE(platform_file_mode(s_path, &mode));
}

void test_a_path_with_no_file_has_no_mode(void)
{
    char missing[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "missing.c", .joined = missing);
    unsigned int mode = 0u;
    TEST_ASSERT_FALSE(platform_file_mode(missing, &mode));
    TEST_ASSERT_FALSE(platform_file_mode_set(missing, 0u));
}

#if defined(_WIN32)
// a program that runs for about two seconds, started on a thread, and its answer once it ended
static embed_atomic_u32 s_ran;

static void program_ran(void *context)
{
    static const char *const s_words[] = {"ping.exe", "-n", "3", "127.0.0.1", EMBED_NULL};
    // Explicit cast reads the context as the path of the output
    const long code = platform_program_run(s_words, (const char *)context);
    EMBED_ATOMIC_STORE(&s_ran, (code == 0L) ? 1u : 2u);
}

// a handle of the file at s_path that shares nothing, or INVALID_HANDLE_VALUE where another handle of it is open
static HANDLE file_alone(BOOL inherited)
{
    wchar_t wide[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(MultiByteToWideChar(CP_UTF8, 0u, s_path, -1, wide, PATH_MAX_LEN) != 0);
    SECURITY_ATTRIBUTES passed = {sizeof(SECURITY_ATTRIBUTES), EMBED_NULL, inherited};
    return CreateFileW(wide, GENERIC_READ, 0u, &passed, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, EMBED_NULL);
}
#endif

void test_a_program_gives_its_exit_code_its_output_and_its_errors(void)
{
#if defined(_WIN32)
    static char s_out[PATH_MAX_LEN];
    static char s_errors[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "out.txt", .joined = s_out);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "errors.txt", .joined = s_errors);
    static char s_batch[PATH_MAX_LEN];
    static const char s_lines[] = "@echo said\r\n@echo wrong>&2\r\n@exit /b 7\r\n";
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "say.bat", .joined = s_batch);
    TEST_ASSERT_TRUE(platform_file_written(s_batch, s_lines, sizeof(s_lines) - 1u));
    const char *const words[] = {s_batch, EMBED_NULL};
    unsigned long long size = 0ULL;
    char read[64] = {0};
    TEST_ASSERT_EQUAL_INT(7, (int)platform_program_run_in(words, s_folder, s_out, s_errors, 0));
    TEST_ASSERT_TRUE(platform_file_read(s_out, read, sizeof(read) - 1u, &size));
    TEST_ASSERT_EQUAL_MEMORY("said", read, 4u);
    TEST_ASSERT_TRUE(platform_file_read(s_errors, read, sizeof(read) - 1u, &size));
    TEST_ASSERT_EQUAL_MEMORY("wrong", read, 5u);
    // one file for both, after what it has
    TEST_ASSERT_EQUAL_INT(7, (int)platform_program_run_in(words, EMBED_NULL, s_out, EMBED_NULL, 1));
    memor.set(&(MemoriaCfg){.dst = read, .val = 0, .bytes = sizeof(read)});
    TEST_ASSERT_TRUE(platform_file_read(s_out, read, sizeof(read) - 1u, &size));
    TEST_ASSERT_EQUAL_MEMORY("said\r\nsaid\r\nwrong", read, 17u);
    static const char *const s_absent[] = {"no_program_of_this_name.exe", EMBED_NULL};
    TEST_ASSERT_EQUAL_INT(-1, (int)platform_program_run(s_absent, s_out));
#else
    TEST_IGNORE_MESSAGE("a program of Windows");
#endif
}

void test_a_program_gets_no_handle_that_the_start_does_not_name(void)
{
#if defined(_WIN32)
    static char s_out[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "ping.txt", .joined = s_out);
    // a handle that another part of this process made to pass on to a program of its own
    const HANDLE passed = file_alone(TRUE);
    TEST_ASSERT_TRUE(passed != INVALID_HANDLE_VALUE);
    EMBED_ATOMIC_STORE(&s_ran, 0u);
    TEST_ASSERT_EQUAL_INT(1, platform_thread_started(program_ran, s_out));
    // the output file comes before the start, and a short time later the program runs
    unsigned long long size = 0ULL;
    for (unsigned int turn = 0u; ((platform_file_size(s_out, &size) == 0) || (size == 0ULL)) && (turn < 500u); turn += 1u)
    {
        platform_paused(10ULL);
    }
    TEST_ASSERT_TRUE(CloseHandle(passed));
    const int running = EMBED_ATOMIC_LOAD(&s_ran) == 0u;
    const HANDLE again = file_alone(FALSE);
    if (again != INVALID_HANDLE_VALUE)
    {
        (void)CloseHandle(again);
    }
    while (EMBED_ATOMIC_LOAD(&s_ran) == 0u)
    {
        platform_paused(10ULL);
    }
    TEST_ASSERT_TRUE_MESSAGE(running, "the program ended before the check");
    TEST_ASSERT_TRUE_MESSAGE(again != INVALID_HANDLE_VALUE, "the program holds the file");
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&s_ran));
#else
    TEST_IGNORE_MESSAGE("a program of Windows");
#endif
}
