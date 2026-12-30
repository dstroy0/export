// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_windows.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/windows/platform_windows.c
//
// The permission bits of a file on Windows. A mode with no bit of a read refuses the data of the file. A mode with a
// bit of a read gives it back. A mode with no bit of a write makes the file read only
#include "utils/test/support/suite.h"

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
