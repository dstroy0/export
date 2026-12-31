// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_whole_file.c: the cases of a whole file in one write (includes/base/whole_file/whole_file.c). The folder of the suite
// shows what a write leaves: the file in its place, the old file as it was, and nothing beside them. This program has no
// ksg, and thus no file here takes a seal
#include "base/whole_file/whole_file.h"
#include "platform/owners.h"
#include "platform/platform.h"
#include "utils/test/support/suite.h"

static char s_folder[PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN];
static char s_back[256];
static char s_seen[256];
static unsigned int s_entries;
// a writer that the caller holds, too large for a stack
static WholeFile s_writing;

static const char *path_of(const char *name)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = s_path);
    return s_path;
}

static void place_holds(const char *text)
{
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(s_path, s_back, sizeof(s_back) - 1u, &size));
    s_back[size] = '\0';
    TEST_ASSERT_EQUAL_STRING(text, s_back);
}

// an entry of the folder heard, its name kept
static void entry_heard(void *context, const char *name, int folder)
{
    (void)context;
    (void)folder;
    s_entries += 1u;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_seen, .cap = sizeof(s_seen), .src = name, .other_cap = sizeof(s_seen)});
}

static unsigned int folder_entries(void)
{
    s_entries = 0u;
    TEST_ASSERT_EQUAL_INT(1, platform_folder_listed(s_folder, entry_heard, EMBED_NULL));
    return s_entries;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("whole_file", s_folder);
}

void tearDown(void)
{
}

void test_a_file_goes_whole_into_its_place(void)
{
    path_of("one.txt");
    TEST_ASSERT_EQUAL_INT(0, whole_file_type_sealed(s_path));
    TEST_ASSERT_EQUAL_INT(1, whole_file_written(s_path, "first", 5ULL));
    place_holds("first");
    TEST_ASSERT_EQUAL_INT(1, whole_file_written_as(s_path, "second", 6ULL, WHOLE_FILE_SEAL_NONE));
    place_holds("second");
    TEST_ASSERT_EQUAL_INT(1, whole_file_written(s_path, "", 0ULL));
    place_holds("");
    TEST_ASSERT_EQUAL_UINT(1u, folder_entries());
}

void test_the_old_file_stays_until_the_end_of_the_write(void)
{
    path_of("kept.txt");
    TEST_ASSERT_EQUAL_INT(1, whole_file_written(s_path, "old", 3ULL));
    WholeFile *const writing = whole_file_opened_as(s_path, WHOLE_FILE_SEAL_NONE);
    TEST_ASSERT_NOT_NULL(writing);
    TEST_ASSERT_EQUAL_INT(1, whole_file_put(writing, "new ", 4ULL));
    TEST_ASSERT_EQUAL_INT(1, whole_file_put(writing, "file", 4ULL));
    place_holds("old");
    TEST_ASSERT_EQUAL_UINT(2u, folder_entries());
    TEST_ASSERT_EQUAL_INT(1, whole_file_closed(writing, 1));
    place_holds("new file");
    TEST_ASSERT_EQUAL_UINT(1u, folder_entries());
}

void test_an_end_that_is_not_whole_leaves_the_place_as_it_was(void)
{
    path_of("left.txt");
    TEST_ASSERT_EQUAL_INT(1, whole_file_written(s_path, "old", 3ULL));
    WholeFile *const writing = whole_file_opened(s_path);
    TEST_ASSERT_NOT_NULL(writing);
    TEST_ASSERT_EQUAL_INT(1, whole_file_put(writing, "lost", 4ULL));
    TEST_ASSERT_EQUAL_INT(0, whole_file_closed(writing, 0));
    place_holds("old");
    TEST_ASSERT_EQUAL_UINT(1u, folder_entries());
    TEST_ASSERT_EQUAL_INT(0, whole_file_closed(EMBED_NULL, 1));
}

void test_a_writer_that_the_caller_holds_has_the_name_of_the_process(void)
{
    path_of("held.txt");
    TEST_ASSERT_EQUAL_INT(1, whole_file_begun_as(&s_writing, s_path, EMBED_NULL, WHOLE_FILE_SEAL_NONE));
    TEST_ASSERT_EQUAL_UINT(1u, folder_entries());
    char want[64];
    VerbaLinea line = mmgr_line_over(want, sizeof(want));
    mmgr_line_put(&line, "held.txt.");
    mmgr_line_decimal(&line, platform_process_id(), 1u);
    mmgr_line_put(&line, ".writing");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_STRING(want, s_seen);
    TEST_ASSERT_EQUAL_INT(1, whole_file_put(&s_writing, "held", 4ULL));
    TEST_ASSERT_EQUAL_INT(1, whole_file_ended(&s_writing, 1));
    place_holds("held");
    // a second end has nothing to end, and takes nothing away
    TEST_ASSERT_EQUAL_INT(0, whole_file_ended(&s_writing, 0));
    place_holds("held");
    // the caller can name the file beside the place
    TEST_ASSERT_EQUAL_INT(1, whole_file_begun(&s_writing, s_path, ".part"));
    TEST_ASSERT_EQUAL_UINT(2u, folder_entries());
    TEST_ASSERT_EQUAL_INT(0, whole_file_ended(&s_writing, 0));
    TEST_ASSERT_EQUAL_UINT(1u, folder_entries());
    place_holds("held");
}

void test_a_begin_that_fails_makes_nothing_and_takes_nothing_away(void)
{
    // a folder that is not there
    path_of("none/of/this/name.txt");
    TEST_ASSERT_NULL(whole_file_opened(s_path));
    TEST_ASSERT_EQUAL_INT(0, whole_file_written(s_path, "x", 1ULL));
    TEST_ASSERT_EQUAL_INT(0, whole_file_begun_as(&s_writing, s_path, EMBED_NULL, WHOLE_FILE_SEAL_NONE));
    TEST_ASSERT_EQUAL_INT(0, whole_file_put(&s_writing, "x", 1ULL));
    TEST_ASSERT_EQUAL_INT(0, whole_file_ended(&s_writing, 1));
    // a path with no room for its end, after a write whose names the writer still has
    path_of("stays.txt");
    TEST_ASSERT_EQUAL_INT(1, whole_file_begun(&s_writing, s_path, ""));
    TEST_ASSERT_EQUAL_INT(1, whole_file_put(&s_writing, "stays", 5ULL));
    TEST_ASSERT_EQUAL_INT(1, whole_file_ended(&s_writing, 1));
    static char s_long[WHOLE_FILE_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = WHOLE_FILE_PATH_MAX_LEN - 4u});
    TEST_ASSERT_EQUAL_INT(0, whole_file_begun(&s_writing, s_long, ".part"));
    TEST_ASSERT_EQUAL_INT(0, whole_file_ended(&s_writing, 0));
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = WHOLE_FILE_PATH_MAX_LEN});
    TEST_ASSERT_EQUAL_INT(0, whole_file_begun(&s_writing, s_long, ""));
    TEST_ASSERT_EQUAL_INT(0, whole_file_ended(&s_writing, 0));
    place_holds("stays");
}

void test_a_pool_with_no_cell_writes_nothing(void)
{
    path_of("full.txt");
    cli_unity_pool_filled(g_checks_owner);
    const int written = whole_file_written(s_path, "x", 1ULL);
    // a writer that the caller holds needs no cell
    const int begun = whole_file_begun_as(&s_writing, s_path, EMBED_NULL, WHOLE_FILE_SEAL_NONE);
    const int put = whole_file_put(&s_writing, "held", 4ULL);
    const int ended = whole_file_ended(&s_writing, 1);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(0, written);
    TEST_ASSERT_TRUE(begun && put && ended);
    place_holds("held");
}
