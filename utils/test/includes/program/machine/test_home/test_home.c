// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_home.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/machine/home.c
#include "program/command_line/reader_menus.h"
#include "program/program_names.h"
#include "utils/test/support/suite.h"

static char s_error[1024];

static char s_text[1u << 16u];

// the generated menus file parsed: its tree, its root in `*made`
static const Json *menus_created(unsigned int *made)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    char path[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(path_err_msg_type_internal.home_ensure_menus, PathErrMsgTypeCtx, .path_out = path,
                                .err_msg = &err_msg));
    const unsigned long long size = platform_file_sized_read(path, (unsigned char *)s_text, EMBED_SIZEOF(s_text));
    TEST_ASSERT_NOT_EQUAL(PLATFORM_UNREAD, size);
    return cli_unity_parsed(s_text, size, made);
}

// the member `key` of the generated menus file is an empty list
static void assert_empty_list(const char *key)
{
    unsigned int made = JSON_NONE;
    const Json *const json = menus_created(&made);
    const unsigned int list =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = made, .name = key);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = list, .type = CFG_JSON_ARRAY),
                             key);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0u, json->node[list].count, key);
}

void setUp(void)
{
    cli_unity_begun();
    char home[PATH_MAX_LEN];
    cli_unity_folder("home_home", home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SETTING "_HOME", .value = home));
}

void tearDown(void)
{
}

void test_the_menus_file_describes_hide(void)
{
    unsigned int made = JSON_NONE;
    (void)menus_created(&made);
    CLI_TEST_ASSERT_CONTAINS("hide", cli_unity_member_text(made, "about"));
}

void test_the_menus_list_starts_empty(void)
{
    assert_empty_list("menus");
}

void test_the_hide_list_starts_empty(void)
{
    assert_empty_list("hide");
}

void test_the_toolbar_list_starts_empty(void)
{
    assert_empty_list("toolbar");
}

void test_a_path_past_its_room_makes_no_file(void)
{
    static char s_path[PATH_MAX_LEN + 40u];
    memor.set(&(MemoriaCfg){.dst = s_path, .val = 'p', .bytes = sizeof(s_path) - 1u});
    static char s_why[(2u * PATH_MAX_LEN) + 256u];
    static const unsigned int s_lengths[] = {PATH_MAX_LEN + 39u, PATH_MAX_LEN};
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        s_path[s_lengths[each]] = '\0';
        VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
        TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(path_text_err_msg_internal.home_file_ensure, PathTextErrMsgCtx,
                                            .path = s_path, .text = "x", .err_msg = &why));
        (void)mmgr_line_finish(&why);
        CLI_TEST_ASSERT_CONTAINS("too long", s_why);
    }
}

void test_each_folder_of_the_home_is_under_it(void)
{
    char path[PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_INT(1, machine_home_plugins(&(FolderCtx){.folder_out = path}));
    CLI_TEST_ASSERT_CONTAINS("home_home/plugins", path);
    TEST_ASSERT_EQUAL_INT(1, machine_home_languages(&(FolderCtx){.folder_out = path}));
    CLI_TEST_ASSERT_CONTAINS("home_home/languages", path);
    TEST_ASSERT_EQUAL_INT(0, machine_home_also(&(FolderCtx){.folder_out = path}));
    TEST_ASSERT_EQUAL_STRING("", path);
    TEST_ASSERT_EQUAL_INT(1, machine_shared_folder(&(FolderCtx){.folder_out = path}));
    CLI_TEST_ASSERT_CONTAINS("home_home", path);
}

void test_the_home_comes_from_the_folders_of_the_system(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the folders of Windows come from variables that this process keeps");
#else
    char path[PATH_MAX_LEN];
    char kept[PATH_MAX_LEN];
    const unsigned long long home = platform_environment("HOME", kept, sizeof(kept));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", ""));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("XDG_CONFIG_HOME", "/config"));
    const int first = machine_home_folder(&(FolderCtx){.folder_out = path});
    const int is_first =
        cellul.eq(&(CatenaFinitaCfg){.src = path, .other = "/config/" PROGRAM_HOME_NAME, .cap = PATH_MAX_LEN});
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("XDG_CONFIG_HOME", ""));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("HOME", "/home/suite"));
    const int second = machine_home_folder(&(FolderCtx){.folder_out = path});
    // the folder of the settings under the home is the system's own
    char under[PATH_MAX_LEN];
    VerbaLinea wanted = mmgr_line_over(under, sizeof(under));
    mmgr_line_put(&wanted, "/home/suite");
    mmgr_line_put(&wanted, system_facts()->config_folders[1].path);
    mmgr_line_put(&wanted, "/" PROGRAM_HOME_NAME);
    (void)mmgr_line_finish(&wanted);
    const int is_second = cellul.eq(&(CatenaFinitaCfg){.src = path, .other = under, .cap = PATH_MAX_LEN});
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("HOME", ""));
    const int none = machine_home_folder(&(FolderCtx){.folder_out = path});
    const int no_plugins = machine_home_plugins(&(FolderCtx){.folder_out = path});
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    const int no_menus = command_line_home_ensure_menus(&(PathErrMsgTypeCtx){.path_out = path, .err_msg = &err_msg});
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("HOME", (home != 0ULL) ? kept : ""));
    TEST_ASSERT_TRUE(first && is_first);
    TEST_ASSERT_TRUE(second && is_second);
    TEST_ASSERT_FALSE(none);
    TEST_ASSERT_FALSE(no_plugins);
    TEST_ASSERT_FALSE(no_menus);
    TEST_ASSERT_TRUE(mmgr_line_finish(&err_msg) != 0u);
#endif
}

void test_a_file_of_the_home_is_made_one_time(void)
{
    char home[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char held[8];
    unsigned long long bytes = 0ULL;
    cli_unity_folder("home_home", home);
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, "/inside/settings.json");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    TEST_ASSERT_EQUAL_INT(1, command_line_settings_ensure(&(PathErrMsgTypeCtx){.path_out = path, .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, "kept", 4ULL));
    TEST_ASSERT_EQUAL_INT(1, command_line_settings_ensure(&(PathErrMsgTypeCtx){.path_out = path, .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(path, held, sizeof(held), &bytes));
    CLI_TEST_ASSERT_TEXT("kept", held, bytes);
    // the system makes no folder under a file, and a folder in the place of the file takes no write
    mmgr_line_put(&line, "/below/file");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_INT(0, command_line_settings_ensure(&(PathErrMsgTypeCtx){.path_out = path, .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&err_msg) != 0u);
    err_msg = mmgr_line_over(s_error, sizeof(s_error));
    TEST_ASSERT_EQUAL_INT(0, command_line_settings_ensure(&(PathErrMsgTypeCtx){.path_out = home, .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&err_msg) != 0u);
}

void test_a_folder_with_no_opener_says_so(void)
{
#if defined(__linux__)
    static char s_kept[QUERY_ENVIRONMENT_MAX_LEN];
    const unsigned long long there = platform_environment("PATH", s_kept, sizeof(s_kept));
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("PATH", "/no/such/folder"));
    const int opened = command_line_home_reveal(&(PathErrMsgNameCtx){.path = "/the/folder", .err_msg = &err_msg});
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("PATH", (there != 0ULL) ? s_kept : ""));
    TEST_ASSERT_FALSE(opened);
    TEST_ASSERT_TRUE(mmgr_line_finish(&err_msg) != 0u);
    CLI_TEST_ASSERT_CONTAINS("/the/folder", s_error);
#else
    TEST_IGNORE_MESSAGE("the opener of the system is always there");
#endif
}

void test_the_reader_of_the_menus_names_the_file_of_the_home(void)
{
    char path[PATH_MAX_LEN];
    char own[PATH_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    TEST_ASSERT_EQUAL_INT(1, reader_menus_file(&(ReaderMenusCfg){.path_out = path, .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_INT(1,
                          command_line_home_ensure_menus(&(PathErrMsgTypeCtx){.path_out = own, .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_STRING(own, path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path));
}

void test_a_folder_opens_in_the_opener_of_the_system(void)
{
#if defined(__linux__)
    static char s_kept[QUERY_ENVIRONMENT_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char opener[PATH_MAX_LEN];
    cli_unity_folder("home_opener", folder);
    cli_unity_file(folder, system_facts()->file_opener, "#!/bin/sh\nexit 0\n");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = system_facts()->file_opener,
               .joined = opener);
    TEST_ASSERT_EQUAL_INT(1, platform_file_mode_set(opener, 0755u));
    const unsigned long long there = platform_environment("PATH", s_kept, sizeof(s_kept));
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("PATH", folder));
    const int opened = command_line_home_reveal(&(PathErrMsgNameCtx){.path = folder, .err_msg = &err_msg});
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("PATH", (there != 0ULL) ? s_kept : ""));
    TEST_ASSERT_TRUE(opened);
#else
    TEST_IGNORE_MESSAGE("the case puts an opener of its own before the one of the system");
#endif
}
