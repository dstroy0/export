// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_whole_file_seal.c: the cases of a whole file and the seal beside it (includes/base/whole_file/whole_file.c). The
// suite brings a seal of its own, which is a head and then the bytes of the file. A seal thus matches its file where it
// holds the same bytes. The suite includes the source, and its moves and its removals go through a counter. The counter
// stops the write after each step, as a program that ends there does
#define WHOLE_FILE_SEALS 1
#define KSG_SUFFIX ".ksg"
#define KSG_PATH_MAX_LEN 4096u
#define KSG_SIGNUM_BYTES 32u
#define KSG_TRAILER_BYTES 56u
#define KREP_HEAD_BYTES 16u

typedef int (*KsgLeaf)(void *context, const unsigned char *leaf, unsigned long long line);
typedef struct
{
    KsgLeaf leaf;
    void *context;
    unsigned char bytes[KSG_TRAILER_BYTES];
    unsigned long long size;
} KsgSeal;

static int ksg_type_sealed(const char *path);
static void ksg_head(unsigned char *head);
static int ksg_seal_begun(KsgSeal *seal, KsgLeaf leaf, void *context);
static int ksg_seal_bytes(KsgSeal *seal, const void *bytes, unsigned long long size);
static int ksg_seal_ended(KsgSeal *seal, unsigned char *root, unsigned char *trailer);

// the writer of this suite has names of its own, because the library holds the writer with no seal
#define whole_file_type_sealed sealed_file_type_sealed
#define whole_file_begun sealed_file_begun
#define whole_file_begun_as sealed_file_begun_as
#define whole_file_put sealed_file_put
#define whole_file_ended sealed_file_ended
#define whole_file_opened sealed_file_opened
#define whole_file_opened_as sealed_file_opened_as
#define whole_file_closed sealed_file_closed
#define whole_file_written sealed_file_written
#define whole_file_written_as sealed_file_written_as

#include "base/whole_file/whole_file.h"
#include "platform/platform.h"
#include "utils/test/support/suite.h"

// a count of steps that no write reaches
#define STEPS_ALL 1000u
#define SEAL_BYTES (KREP_HEAD_BYTES + KSG_SIGNUM_BYTES + KSG_TRAILER_BYTES)

// the steps that still go, the steps that went, and the step that the system refuses, the first 1 and 0 for none
static unsigned int s_steps_left;
static unsigned int s_steps_gone;
static unsigned int s_step_refused;

static int step_goes(void)
{
    if (s_steps_left == 0u)
    {
        return 0;
    }
    s_steps_left -= 1u;
    s_steps_gone += 1u;
    return 1;
}

static int step_removed(const char *path)
{
    return step_goes() && (s_steps_gone != s_step_refused) && platform_file_removed(path);
}

static int step_placed(const char *beside, const char *placed)
{
    if (!step_goes())
    {
        return 0;
    }
    if (s_steps_gone == s_step_refused)
    {
        // a move that fails takes the file beside the place away
        (void)platform_file_removed(beside);
        return 0;
    }
    return platform_file_placed(beside, placed);
}

#define platform_file_removed step_removed
#define platform_file_placed step_placed
#include "base/whole_file/whole_file.c"
#undef platform_file_removed
#undef platform_file_placed

static int ksg_type_sealed(const char *path)
{
    return cellul.has(&(CatenaFinitaCfg){.src = path, .cap = KSG_PATH_MAX_LEN, .other = ".kcr", .other_cap = 4u}) ? 1 : 0;
}

static void ksg_head(unsigned char *head)
{
    memor.set(&(MemoriaCfg){.dst = head, .val = 'K', .bytes = KREP_HEAD_BYTES});
}

static int ksg_seal_begun(KsgSeal *seal, KsgLeaf leaf, void *context)
{
    memor.set(&(MemoriaCfg){.dst = seal, .val = 0, .bytes = sizeof(*seal)});
    seal->leaf = leaf;
    seal->context = context;
    return 1;
}

static int ksg_seal_bytes(KsgSeal *seal, const void *bytes, unsigned long long size)
{
    if (size > (KSG_TRAILER_BYTES - seal->size))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = seal->bytes + seal->size, .src = bytes, .bytes = (embed_word)size});
    seal->size += size;
    return 1;
}

static int ksg_seal_ended(KsgSeal *seal, unsigned char *root, unsigned char *trailer)
{
    memor.set(&(MemoriaCfg){.dst = root, .val = 'r', .bytes = KSG_SIGNUM_BYTES});
    memor.cpy(&(MemoriaCfg){.dst = trailer, .src = seal->bytes, .bytes = KSG_TRAILER_BYTES});
    return seal->leaf(seal->context, root, 0ULL);
}

static char s_folder[PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN];
static char s_seal[PATH_MAX_LEN];
static unsigned int s_entries;

static void entry_counted(void *context, const char *name, int folder)
{
    (void)context;
    (void)name;
    (void)folder;
    s_entries += 1u;
}

static unsigned int folder_entries(void)
{
    s_entries = 0u;
    TEST_ASSERT_EQUAL_INT(1, platform_folder_listed(s_folder, entry_counted, EMBED_NULL));
    return s_entries;
}

static void path_named(const char *name)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = s_path);
    VerbaLinea line = mmgr_line_over(s_seal, sizeof(s_seal));
    mmgr_line_put(&line, s_path);
    mmgr_line_put(&line, KSG_SUFFIX);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
}

static int seal_there(void)
{
    unsigned long long size = 0ULL;
    return platform_file_size(s_seal, &size);
}

static void place_holds(const char *text)
{
    static char s_back[256];
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(s_path, s_back, sizeof(s_back) - 1u, &size));
    s_back[size] = '\0';
    TEST_ASSERT_EQUAL_STRING(text, s_back);
}

// 1 where the seal beside the place holds the bytes of the file there
static int seal_matches(void)
{
    static unsigned char s_file[KSG_TRAILER_BYTES + 1u];
    static unsigned char s_sealed[SEAL_BYTES + 1u];
    unsigned long long size = 0ULL;
    memor.set(&(MemoriaCfg){.dst = s_file, .val = 0, .bytes = sizeof(s_file)});
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(s_path, (char *)s_file, KSG_TRAILER_BYTES, &size));
    s_file[size] = 0u;
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(s_seal, (char *)s_sealed, SEAL_BYTES, &size));
    return (size == SEAL_BYTES) &&
           (memor.cmp(&(MemoriaCfg){.src = s_sealed + KREP_HEAD_BYTES + KSG_SIGNUM_BYTES, .other = s_file, .bytes = KSG_TRAILER_BYTES}) == 0);
}

static void steps_set(unsigned int left, unsigned int refused)
{
    s_steps_left = left;
    s_steps_gone = 0u;
    s_step_refused = refused;
}

// a folder with the sealed file `x.kcr` alone, which holds "old"
static void old_begun(void)
{
    steps_set(STEPS_ALL, 0u);
    cli_unity_folder("whole_file_seal", s_folder);
    path_named("x.kcr");
    TEST_ASSERT_EQUAL_INT(1, whole_file_written(s_path, "old", 3ULL));
    TEST_ASSERT_EQUAL_UINT(2u, folder_entries());
    TEST_ASSERT_TRUE(seal_matches());
}

void setUp(void)
{
    cli_unity_begun();
    old_begun();
}

void tearDown(void)
{
}

void test_a_sealed_write_leaves_a_seal_that_matches(void)
{
    TEST_ASSERT_EQUAL_INT(1, whole_file_written(s_path, "new file", 8ULL));
    place_holds("new file");
    TEST_ASSERT_TRUE(seal_matches());
    TEST_ASSERT_EQUAL_UINT(2u, folder_entries());
}

void test_a_write_with_no_seal_takes_the_old_seal_away(void)
{
    TEST_ASSERT_EQUAL_INT(1, whole_file_written_as(s_path, "new", 3ULL, WHOLE_FILE_SEAL_NONE));
    place_holds("new");
    TEST_ASSERT_EQUAL_UINT(1u, folder_entries());
    // no old seal is no fault
    TEST_ASSERT_EQUAL_INT(1, whole_file_written_as(s_path, "newer", 5ULL, WHOLE_FILE_SEAL_NONE));
    place_holds("newer");
    TEST_ASSERT_EQUAL_UINT(1u, folder_entries());
}

void test_a_stop_after_each_step_of_a_write_with_no_seal_leaves_a_file_that_is_accepted(void)
{
    static const char *const s_left[3] = {"old", "old", "new"};
    static const int s_sealed[3] = {1, 0, 0};
    for (unsigned int steps = 0u; steps < 3u; steps += 1u)
    {
        old_begun();
        steps_set(steps, 0u);
        const int went = whole_file_written_as(s_path, "new", 3ULL, WHOLE_FILE_SEAL_NONE);
        TEST_ASSERT_EQUAL_UINT(steps, s_steps_gone);
        TEST_ASSERT_EQUAL_INT(steps == 2u, went);
        place_holds(s_left[steps]);
        TEST_ASSERT_EQUAL_INT(s_sealed[steps], seal_there());
        TEST_ASSERT_TRUE(!seal_there() || seal_matches());
    }
    // the write has two steps
    old_begun();
    steps_set(STEPS_ALL, 0u);
    TEST_ASSERT_EQUAL_INT(1, whole_file_written_as(s_path, "new", 3ULL, WHOLE_FILE_SEAL_NONE));
    TEST_ASSERT_EQUAL_UINT(2u, s_steps_gone);
}

void test_a_stop_between_the_file_and_its_new_seal_leaves_a_seal_that_does_not_match(void)
{
    steps_set(0u, 0u);
    TEST_ASSERT_EQUAL_INT(0, whole_file_written(s_path, "new", 3ULL));
    place_holds("old");
    TEST_ASSERT_TRUE(seal_matches());
    old_begun();
    steps_set(1u, 0u);
    TEST_ASSERT_EQUAL_INT(0, whole_file_written(s_path, "new", 3ULL));
    place_holds("new");
    TEST_ASSERT_TRUE(seal_there() && !seal_matches());
}

void test_an_old_seal_that_stays_stops_the_write(void)
{
    steps_set(STEPS_ALL, 1u);
    TEST_ASSERT_EQUAL_INT(0, whole_file_written_as(s_path, "new", 3ULL, WHOLE_FILE_SEAL_NONE));
    place_holds("old");
    TEST_ASSERT_TRUE(seal_matches());
    TEST_ASSERT_EQUAL_UINT(2u, folder_entries());
}

void test_a_move_that_fails_leaves_the_old_file_with_no_seal(void)
{
    steps_set(STEPS_ALL, 2u);
    TEST_ASSERT_EQUAL_INT(0, whole_file_written_as(s_path, "new", 3ULL, WHOLE_FILE_SEAL_NONE));
    place_holds("old");
    TEST_ASSERT_EQUAL_UINT(1u, folder_entries());
}

void test_a_write_that_does_not_end_whole_leaves_the_old_file_and_its_seal(void)
{
    for (int seal = WHOLE_FILE_SEAL_NONE; seal <= WHOLE_FILE_SEAL_BY_TYPE; seal += 1)
    {
        WholeFile *const writing = whole_file_opened_as(s_path, seal);
        TEST_ASSERT_NOT_NULL(writing);
        TEST_ASSERT_EQUAL_INT(1, whole_file_put(writing, "lost", 4ULL));
        TEST_ASSERT_EQUAL_INT(0, whole_file_closed(writing, 0));
        place_holds("old");
        TEST_ASSERT_TRUE(seal_matches());
        TEST_ASSERT_EQUAL_UINT(2u, folder_entries());
    }
}

void test_a_type_with_no_seal_leaves_a_file_that_has_the_name_of_one(void)
{
    cli_unity_file(s_folder, "own.txt.ksg", "own");
    path_named("own.txt");
    TEST_ASSERT_EQUAL_INT(1, whole_file_written_as(s_path, "text", 4ULL, WHOLE_FILE_SEAL_NONE));
    TEST_ASSERT_EQUAL_INT(1, seal_there());
    TEST_ASSERT_EQUAL_INT(1, whole_file_written(s_path, "text", 4ULL));
    TEST_ASSERT_EQUAL_INT(1, seal_there());
    path_named("own.txt.ksg");
    place_holds("own");
}

void test_a_path_with_no_room_for_its_seal(void)
{
    static WholeFile s_writing;
    static char s_long[WHOLE_FILE_PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = WHOLE_FILE_PATH_MAX_LEN - 2u});
    memor.cpy(&(MemoriaCfg){.dst = s_long, .src = "none/x.kcr", .bytes = 10u});
    steps_set(STEPS_ALL, 0u);
    TEST_ASSERT_EQUAL_INT(0, whole_file_begun_as(&s_writing, s_long, "", WHOLE_FILE_SEAL_BY_TYPE));
    TEST_ASSERT_EQUAL_INT(0, whole_file_ended(&s_writing, 0));
    TEST_ASSERT_EQUAL_INT(0, whole_file_begun_as(&s_writing, s_long, "", WHOLE_FILE_SEAL_NONE));
    TEST_ASSERT_EQUAL_INT(0, whole_file_ended(&s_writing, 0));
    TEST_ASSERT_EQUAL_UINT(0u, s_steps_gone);
}
