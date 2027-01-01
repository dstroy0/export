// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_root.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/machine/root.c
//
// Its cases come from the first suite test_root.
//
// The name of a mount beside the tree gives its folder or its file, and a path may not leave a mount
#include "platform/platform.h"
#include "program/program_names.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/posix_kernel.h"
#endif

static char s_tree[PATH_MAX_LEN];

static char s_folder[NAME_MAX_LEN];

static char s_file[NAME_MAX_LEN];

static char s_other[PATH_MAX_LEN];

static char s_error[1024];

// the file at `path` holds exactly `required`
static void assert_reads(const char *required, const char *path)
{
    char text[256];
    const unsigned long long size = platform_file_sized_read(path, (unsigned char *)text, EMBED_SIZEOF(text));
    TEST_ASSERT_NOT_EQUAL(PLATFORM_UNREAD, size);
    CLI_TEST_ASSERT_TEXT(required, text, size);
}

// `@<mount><rest>` into `relative`
static void mounted_path(char *relative, const char *mount, const char *rest)
{
    VerbaLinea named = {relative, PATH_MAX_LEN, 0ULL};
    mmgr_line_ch(&named, '@');
    mmgr_line_put(&named, mount);
    mmgr_line_put(&named, rest);
    (void)mmgr_line_finish(&named);
}

// `relative` resolved under the tree into `full`. The answer is 1 where the tree or a mount has the path
static int resolved(const char *relative, char *full)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    return EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = s_tree, .relative = relative, .joined = full,
                      .err_msg = &err_msg);
}

void setUp(void)
{
    cli_unity_begun();
    char base[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char lone[PATH_MAX_LEN];
    cli_unity_folder("mounts", base);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "tree", .joined = s_tree);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "other", .joined = s_other);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_other, .relative = "sub", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_tree));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_other, .relative = "sub/a.txt", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = "a", .size = 1ULL));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "lone.txt", .joined = lone);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = lone,
                                .bytes = "lone", .size = 4ULL));
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = s_other,
                                .name_out = s_folder, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = lone, .name_out = s_file,
                                .err_msg = &err_msg));
}

void tearDown(void)
{
    EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = s_folder);
    EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = s_file);
}

void test_mounting_a_folder_again_saves_its_name(void)
{
    char again[NAME_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = s_other, .name_out = again,
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING(s_folder, again);
}

void test_folders_with_one_name_of_no_room_for_a_count_each_get_a_name(void)
{
    // a name of 85 characters of three bytes each, the longest that a name of a mount holds whole
    char longest[NAME_MAX_LEN];
    VerbaLinea line = {longest, EMBED_SIZEOF(longest), 0ULL};
    for (unsigned int at = 0u; at < 85u; at += 1u)
    {
        mmgr_line_put(&line, "\xe5\xad\x97");
    }
    TEST_ASSERT_EQUAL_UINT64(255ULL, mmgr_line_finish(&line));
    static const char *const s_parents[3] = {"one", "two", "three"};
    char names[3][NAME_MAX_LEN];
    char base[PATH_MAX_LEN];
    cli_unity_folder("mounts_long", base);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        char parent[PATH_MAX_LEN];
        char path[PATH_MAX_LEN];
        char inside[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = s_parents[at], .joined = parent);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = parent, .relative = longest, .joined = path);
        TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
        cli_unity_file(path, "its.txt", s_parents[at]);
        VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
        TEST_ASSERT_TRUE(EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = path,
                                    .name_out = names[at], .err_msg = &err_msg));
        char relative[PATH_MAX_LEN];
        mounted_path(relative, names[at], "/its.txt");
        TEST_ASSERT_TRUE(resolved(relative, inside));
        assert_reads(s_parents[at], inside);
    }
    TEST_ASSERT_EQUAL_STRING(longest, names[0]);
    // the count comes after 84 whole characters, the most that leave room for it
    TEST_ASSERT_EQUAL_MEMORY(longest, names[1], 252u);
    TEST_ASSERT_EQUAL_STRING("-2", names[1] + 252u);
    TEST_ASSERT_EQUAL_MEMORY(longest, names[2], 252u);
    TEST_ASSERT_EQUAL_STRING("-3", names[2] + 252u);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = names[at]);
    }
}

void test_a_file_in_a_mounted_folder_is_reached_by_its_name(void)
{
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    mounted_path(relative, s_folder, "/sub/a.txt");
    TEST_ASSERT_TRUE(resolved(relative, reached));
    assert_reads("a", reached);
}

void test_a_mounted_file_is_reached_by_its_name_alone(void)
{
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    mounted_path(relative, s_file, "");
    TEST_ASSERT_TRUE(resolved(relative, reached));
    assert_reads("lone", reached);
}

void test_a_mounted_path_written_relative_to_the_tree_names_the_mount(void)
{
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    char back[PATH_MAX_LEN];
    mounted_path(relative, s_folder, "/sub/a.txt");
    TEST_ASSERT_TRUE(resolved(relative, reached));
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = s_tree, .path = reached, .relative_out = back);
    TEST_ASSERT_EQUAL_STRING(relative, back);
}

void test_a_path_of_the_tree_is_written_from_its_top(void)
{
    char path[PATH_MAX_LEN];
    char back[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "x/y.rs", .joined = path);
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = s_tree, .path = path, .relative_out = back);
    TEST_ASSERT_EQUAL_STRING("x/y.rs", back);
}

void test_a_path_under_no_tree_is_empty_and_a_whole_one_stays(void)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = EMBED_NULL, .relative = "x/y.rs", .joined = path);
    TEST_ASSERT_EQUAL_STRING("", path);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = EMBED_NULL, .relative = "/x/y.rs", .joined = path);
    TEST_ASSERT_EQUAL_STRING("/x/y.rs", path);
}

void test_a_path_climbing_out_of_a_mount_is_refused(void)
{
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    mounted_path(relative, s_folder, "/../escape");
    TEST_ASSERT_FALSE(resolved(relative, reached));
}

void test_a_mount_that_does_not_exist_is_refused(void)
{
    char reached[PATH_MAX_LEN];
    TEST_ASSERT_FALSE(resolved("@nothing/a", reached));
}

void test_mounts_past_the_cells_first_size_are_each_reached(void)
{
    static char s_names[6][NAME_MAX_LEN];
    char base[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    char name[NAME_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    cli_unity_folder("mounts", base);
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&line, "many");
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = name, .joined = folder);
        TEST_ASSERT_TRUE(
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
        TEST_ASSERT_TRUE(EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = folder,
                                    .name_out = s_names[at], .err_msg = &err_msg));
    }
    // the mounts set up before and the six here outgrow the cell's first four records
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        mounted_path(relative, s_names[at], "");
        TEST_ASSERT_TRUE(resolved(relative, reached));
        EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = s_names[at]);
    }
    mounted_path(relative, s_folder, "/sub/a.txt");
    TEST_ASSERT_TRUE(resolved(relative, reached));
}

void test_an_unmounted_name_is_no_longer_reached(void)
{
    char relative[PATH_MAX_LEN];
    char reached[PATH_MAX_LEN];
    mounted_path(relative, s_folder, "/sub/a.txt");
    EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = s_folder);
    TEST_ASSERT_FALSE(resolved(relative, reached));
}

static int tree_found(char *tree)
{
    return tree_on_find(&(TreeCtx){.tree = tree});
}

void test_a_tree_at_a_path_is_a_folder(void)
{
    char full[PATH_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    TEST_ASSERT_EQUAL_INT(
        1, command_line_tree_at(&(PathErrMsgFullCtx){.path = s_tree, .full = full, .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_INT(
        0, command_line_tree_at(&(PathErrMsgFullCtx){.path = "/no/such/folder", .full = full, .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&err_msg) != 0u);
    CLI_TEST_ASSERT_CONTAINS("no", s_error);
    // a path past its room has no full path
    static char s_long[PATH_MAX_LEN + 2];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = PATH_MAX_LEN + 1});
    static char s_why[(2u * PATH_MAX_LEN) + 256u];
    err_msg = mmgr_line_over(s_why, sizeof(s_why));
    TEST_ASSERT_EQUAL_INT(
        0, command_line_tree_at(&(PathErrMsgFullCtx){.path = s_long, .full = full, .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&err_msg) != 0u);
}

void test_the_tree_is_the_one_that_the_environment_names(void)
{
    char tree[PATH_MAX_LEN];
    char full[PATH_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    TEST_ASSERT_EQUAL_INT(
        1, command_line_tree_at(&(PathErrMsgFullCtx){.path = s_tree, .full = full, .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SHARED_SETTING "_ROOT", s_tree));
    const int named = tree_found(tree);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SHARED_SETTING "_ROOT", ""));
    TEST_ASSERT_EQUAL_INT(1, named);
    TEST_ASSERT_EQUAL_STRING(full, tree);
}

void test_the_tree_is_above_the_folder_of_the_process(void)
{
    // each suite runs under the top of its own repository, which has the marker of a tree
    char tree[PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SHARED_SETTING "_ROOT", "/no/such/folder"));
    const int found = tree_found(tree);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SHARED_SETTING "_ROOT", ""));
    TEST_ASSERT_EQUAL_INT(1, found);
    TEST_ASSERT_TRUE(command_line_is_tree_root(&(WordsErrMsgCtx){.folder = tree}));
    TEST_ASSERT_FALSE(command_line_is_tree_root(&(WordsErrMsgCtx){.folder = s_tree}));
}

void test_a_mount_of_no_file_or_with_no_cell_says_why(void)
{
    char name[NAME_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    TEST_ASSERT_EQUAL_INT(
        0, command_line_mount(&(PathErrMsgNameCtx){.path = "/no/such/file", .err_msg = &err_msg, .name_out = name}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&err_msg) != 0u);
    CLI_TEST_ASSERT_CONTAINS("/no/such/file", s_error);
}

#if defined(__linux__)
// the top of the system: no tree above it, and a mount whose name is its separator
static int child_at_the_top(void)
{
    char tree[PATH_MAX_LEN];
    char name[NAME_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    if ((kernel_chdir("/") != 0) || !platform_environment_set(PROGRAM_SHARED_SETTING "_ROOT", ""))
    {
        return 1;
    }
    // the program of the suite is under the tree, and the search goes up from it after the folder of the process
    if (!tree_found(tree))
    {
        return 2;
    }
    if (!command_line_mount(&(PathErrMsgNameCtx){.path = "/", .err_msg = &err_msg, .name_out = name}))
    {
        return 3;
    }
    return cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "_", .cap = NAME_MAX_LEN}) ? 0 : 4;
}
#endif

void test_the_tree_is_above_the_program_where_the_process_is_in_none(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_at_the_top));
#else
    TEST_IGNORE_MESSAGE("the case forks the suite");
#endif
}

void test_mounts_grow_until_no_cell_is_left(void)
{
    char names[6][PATH_MAX_LEN];
    char name[NAME_MAX_LEN];
    int mounted = 1;
    unsigned int refused = 0u;
    unmounted_all();
    TEST_ASSERT_EQUAL_UINT(0u, command_line_mounts().count);
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        static const char *const s_names[6] = {"m0", "m1", "m2", "m3", "m4", "m5"};
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_other, .relative = s_names[at], .joined = names[at]);
        TEST_ASSERT_EQUAL_INT(1, platform_folder_made(names[at]));
    }
    // the mounts go in until their cell is full, and the pool then has no larger one
    cli_unity_pool_filled(g_machine_owner);
    for (unsigned int round = 0u; mounted && (round < 200u); round += 1u)
    {
        char more[PATH_MAX_LEN];
        char part[16];
        VerbaLinea line = mmgr_line_over(part, sizeof(part));
        mmgr_line_put(&line, "n");
        mmgr_line_decimal(&line, round, 1u);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_other, .relative = part, .joined = more);
        (void)platform_folder_made(more);
        VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
        mounted = command_line_mount(&(PathErrMsgNameCtx){.path = more, .err_msg = &err_msg, .name_out = name});
        refused += (!mounted && (mmgr_line_finish(&err_msg) != 0u)) ? 1u : 0u;
    }
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_UINT(1u, refused);
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    TEST_ASSERT_EQUAL_INT(
        1, command_line_mount(&(PathErrMsgNameCtx){.path = names[0], .err_msg = &err_msg, .name_out = name}));
    TEST_ASSERT_EQUAL_STRING("m0", name);
    unmounted_all();
}
