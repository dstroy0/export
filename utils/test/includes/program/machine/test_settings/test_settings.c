// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_settings.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/machine/settings.c
//
// Its cases come from the first suite test_settings_chain.
//
// test_settings_chain.c: the settings of a tree follow the chain of `takes`, and the file that a file takes comes
// first. Each is a problem: a repeat in the chain, a file not found, a file that is not an object, and a bad
// `takes`
#include "platform/platform.h"
#include "program/machine/settings.h"
#include "program/machine/settings_internal.h"
#include "program/program_names.h"
#include "utils/test/support/suite.h"

static char s_root[PATH_MAX_LEN];

static MachineChain s_chain;

// the tree's chain read into s_chain, the one before given back
static void chain_read(void)
{
    EMBED_CALL(settings_path_table.tree, SettingsPathCfg, .root = s_root, .chain = &s_chain);
}

void setUp(void)
{
    cli_unity_begun();
    char settings[PATH_MAX_LEN];
    cli_unity_folder("settings_chain", s_root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "." PROGRAM_NAME, .joined = settings);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = settings));
}

void tearDown(void)
{
    g_platform_guard->buf_release(s_chain.json.node, mmgr_owner_of_buf(platform_pool_series(), s_chain.json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_chain.json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    s_chain.files = 0u;
    s_chain.problems = 0u;
}

void test_a_chain_follows_each_file_taken_the_one_taken_first(void)
{
    cli_unity_file(s_root, "." PROGRAM_NAME "/settings.json", "{\"takes\": \"base.json\", \"a\": 1}");
    cli_unity_file(s_root, "." PROGRAM_NAME "/base.json", "{\"takes\": \"deeper.json\", \"b\": 2}");
    cli_unity_file(s_root, "." PROGRAM_NAME "/deeper.json", "{\"c\": 3}");
    chain_read();
    TEST_ASSERT_EQUAL_UINT(3u, s_chain.files);
    TEST_ASSERT_EQUAL_UINT(0u, s_chain.problems);
    CLI_TEST_ASSERT_CONTAINS("deeper.json", s_chain.file[0]);
    CLI_TEST_ASSERT_CONTAINS("base.json", s_chain.file[1]);
    CLI_TEST_ASSERT_CONTAINS("settings.json", s_chain.file[2]);
}

void test_a_file_taken_twice_is_read_once_and_a_problem(void)
{
    cli_unity_file(s_root, "." PROGRAM_NAME "/settings.json", "{\"takes\": \"base.json\"}");
    cli_unity_file(s_root, "." PROGRAM_NAME "/base.json", "{\"takes\": \"settings.json\"}");
    chain_read();
    TEST_ASSERT_EQUAL_UINT(2u, s_chain.files);
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.problems);
    CLI_TEST_ASSERT_CONTAINS("is included twice in one chain", s_chain.problem[0]);
}

void test_a_file_taken_that_is_not_there_is_a_problem(void)
{
    cli_unity_file(s_root, "." PROGRAM_NAME "/settings.json", "{\"takes\": \"gone.json\"}");
    chain_read();
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.files);
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.problems);
    CLI_TEST_ASSERT_CONTAINS("gone.json: file not found", s_chain.problem[0]);
}

void test_a_file_that_is_no_object_and_a_takes_that_is_no_path_are_problems(void)
{
    cli_unity_file(s_root, "." PROGRAM_NAME "/settings.json", "{\"takes\": \"list.json\"}");
    cli_unity_file(s_root, "." PROGRAM_NAME "/list.json", "[1, 2]");
    chain_read();
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.files);
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.problems);
    CLI_TEST_ASSERT_CONTAINS("is not an object of settings", s_chain.problem[0]);
    g_platform_guard->buf_release(s_chain.json.node, mmgr_owner_of_buf(platform_pool_series(), s_chain.json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_chain.json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    s_chain.files = 0u;
    s_chain.problems = 0u;
    cli_unity_file(s_root, "." PROGRAM_NAME "/settings.json", "{\"takes\": 3}");
    chain_read();
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.files);
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.problems);
    CLI_TEST_ASSERT_CONTAINS("`takes` must be the path of a file", s_chain.problem[0]);
}

void test_a_tree_with_no_settings_has_an_empty_chain_and_no_problem(void)
{
    chain_read();
    TEST_ASSERT_EQUAL_UINT(0u, s_chain.files);
    TEST_ASSERT_EQUAL_UINT(0u, s_chain.problems);
}

void test_a_settings_files_own_keys_are_no_settings(void)
{
    TEST_ASSERT_NOT_NULL(settings_system());
    TEST_ASSERT_TRUE(EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = "takes"));
    TEST_ASSERT_TRUE(EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = "machine"));
    TEST_ASSERT_TRUE(EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = settings_system()));
    static const char *const s_names[] = {"windows", "linux", "macos", "ios", "playstation", "switch"};
    for (unsigned int at = 0u; at < (sizeof(s_names) / sizeof(s_names[0])); at += 1u)
    {
        TEST_ASSERT_TRUE_MESSAGE(settings_is_file_key(&(SettingsKeyCfg){.key = s_names[at]}), s_names[at]);
    }
    TEST_ASSERT_FALSE(EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = "editor.fontSize"));
}

// the chain of a settings file that takes the file at `takes`
static void chain_taken(const char *takes)
{
    char text[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "{\"takes\": \"");
    mmgr_line_put(&line, takes);
    mmgr_line_put(&line, "\"}");
    (void)mmgr_line_finish(&line);
    tearDown();
    cli_unity_file(s_root, "." PROGRAM_NAME "/settings.json", text);
    chain_read();
}

// the chain has the file that the settings take, and no problem
static void base_was_read(void)
{
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", (s_chain.problems != 0u) ? s_chain.problem[0] : "", "a problem");
    TEST_ASSERT_EQUAL_UINT(2u, s_chain.files);
    CLI_TEST_ASSERT_CONTAINS("base.json", s_chain.file[0]);
}

void test_a_path_taken_can_climb_and_can_pass_through_any_count_of_folders(void)
{
    static const char *const s_paths[5] = {"./base.json", "gone/../base.json", "../." PROGRAM_NAME "/base.json",
                                           "gone//deeper/../../base.json", "gone\\\\..\\\\base.json"};
    cli_unity_file(s_root, "." PROGRAM_NAME "/base.json", "{\"b\": 2}");
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        chain_taken(s_paths[at]);
        base_was_read();
    }
    // seventy folders down, and the same seventy up
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    for (unsigned int at = 0u; at < 70u; at += 1u)
    {
        mmgr_line_put(&line, "d/");
    }
    for (unsigned int at = 0u; at < 70u; at += 1u)
    {
        mmgr_line_put(&line, "../");
    }
    mmgr_line_put(&line, "base.json");
    (void)mmgr_line_finish(&line);
    chain_taken(path);
    base_was_read();
}

void test_a_path_taken_can_name_the_home_folder_and_a_variable(void)
{
    char home[PATH_MAX_LEN];
    char kept[PATH_MAX_LEN];
    cli_unity_folder("settings_home", home);
    cli_unity_file(home, "base.json", "{\"b\": 2}");
    (void)platform_environment(system_facts()->home_variable, kept, sizeof(kept));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(system_facts()->home_variable, home));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("SETTINGS_BASE", home));
    chain_taken("${home}/base.json");
    const unsigned int by_home = s_chain.files;
    chain_taken("${env:SETTINGS_BASE}/base.json");
    const unsigned int by_variable = s_chain.files;
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(system_facts()->home_variable, ""));
    chain_taken("${home}/base.json");
    const unsigned int with_none = s_chain.files;
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(system_facts()->home_variable, kept));
    TEST_ASSERT_EQUAL_UINT(2u, by_home);
    TEST_ASSERT_EQUAL_UINT(2u, by_variable);
    TEST_ASSERT_EQUAL_UINT(1u, with_none);
    // a name that the walk does not know stays in the path
    chain_taken("${nothing}/base.json");
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.problems);
    CLI_TEST_ASSERT_CONTAINS("${nothing}", s_chain.problem[0]);
    chain_taken("${env:SETTINGS_NO_SUCH}/base.json");
    CLI_TEST_ASSERT_CONTAINS("${env:SETTINGS_NO_SUCH}", s_chain.problem[0]);
    chain_taken("${homes}${env:}/base.json");
    CLI_TEST_ASSERT_CONTAINS("${homes}${env:}", s_chain.problem[0]);
}

void test_a_chain_past_its_depth_and_a_file_past_its_size_are_problems(void)
{
    for (unsigned int at = 0u; at <= SETTINGS_DEEPEST; at += 1u)
    {
        char name[NAME_MAX_LEN] = "." PROGRAM_NAME "/a.json";
        char text[NAME_MAX_LEN] = "{\"takes\": \"b.json\"}";
        name[sizeof("." PROGRAM_NAME "/") - 1u] = (char)('a' + (char)at);
        text[sizeof("{\"takes\": \"") - 1u] = (char)('b' + (char)at);
        cli_unity_file(s_root, name, text);
    }
    chain_taken("a.json");
    TEST_ASSERT_EQUAL_UINT(SETTINGS_DEEPEST, s_chain.files);
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.problems);
    static char s_large[(1u << 20u) + 16u];
    memor.set(&(MemoriaCfg){.dst = s_large, .val = ' ', .bytes = sizeof(s_large) - 1u});
    s_large[0] = '{';
    s_large[sizeof(s_large) - 2u] = '}';
    cli_unity_file(s_root, "." PROGRAM_NAME "/large.json", s_large);
    chain_taken("large.json");
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.files);
    TEST_ASSERT_EQUAL_UINT(1u, s_chain.problems);
    CLI_TEST_ASSERT_CONTAINS("large.json", s_chain.problem[0]);
}

void test_the_settings_of_the_reader_are_a_chain_with_whole_paths(void)
{
    char home[PATH_MAX_LEN];
    cli_unity_folder("settings_reader", home);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", home));
    cli_unity_file(home, "settings.json", "{\"takes\": \"base.json\"}");
    cli_unity_file(home, "base.json", "{\"b\": 2}");
    EMBED_CALL(settings_path_table.reader, SettingsPathCfg, .chain = &s_chain);
    TEST_ASSERT_EQUAL_UINT(2u, s_chain.files);
    TEST_ASSERT_EQUAL_UINT(0u, s_chain.problems);
    CLI_TEST_ASSERT_CONTAINS("settings_reader", s_chain.file[0]);
    CLI_TEST_ASSERT_CONTAINS("settings_reader", s_chain.file[1]);
}

#if defined(__linux__)
static int child_without_a_home(void)
{
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", "");
    (void)platform_environment_set("XDG_CONFIG_HOME", "");
    (void)platform_environment_set("HOME", "");
    s_chain.files = 3u;
    s_chain.problems = 3u;
    EMBED_CALL(settings_path_table.reader, SettingsPathCfg, .chain = &s_chain);
    return ((s_chain.files == 0u) && (s_chain.problems == 0u)) ? 0 : 1;
}
#endif

void test_a_reader_with_no_folder_has_an_empty_chain(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

void test_a_chain_that_the_pool_refuses_leaves_no_cell(void)
{
#if defined(__linux__)
    cli_unity_file(s_root, "." PROGRAM_NAME "/settings.json", "{\"takes\": \"base.json\", \"a\": 1}");
    cli_unity_file(s_root, "." PROGRAM_NAME "/base.json", "{\"b\": 2}");
    tearDown();
    const unsigned long long in_use = mmgr_owner_in_use(g_settings_owner);
    unsigned int at = 1u;
    for (int refused = 1; refused; at += 1u)
    {
        cli_unity_take_refused(at);
        chain_read();
        refused = cli_unity_take_ended();
        // a chain that lacks a file says so, where it had the cell of its walk at all
        TEST_ASSERT_EQUAL_UINT(at, ((s_chain.files == 2u) || (s_chain.problems != 0u) || (at == 1u)) ? at : 0u);
        tearDown();
        TEST_ASSERT_EQUAL_UINT64(in_use, mmgr_owner_in_use(g_settings_owner));
    }
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_the_key_of_a_type_has_both_brackets(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = "[rust]"));
    TEST_ASSERT_FALSE(EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = "[rust"));
    TEST_ASSERT_FALSE(EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = "rust]"));
    TEST_ASSERT_FALSE(EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = "[]"));
    TEST_ASSERT_FALSE(EMBED_CALL(settings_key_internal.tree_scope, SettingsKeyCtx, .key = "no.such.setting"));
}

// the files of the chain of the settings file at `path`, shown from `root`
static unsigned int files_of(const char *path, const char *root)
{
    tearDown();
    EMBED_CALL(settings_path_table.chain, SettingsPathCfg, .path = path, .root = root, .chain = &s_chain);
    return s_chain.files;
}

void test_a_chain_takes_a_path_from_the_working_directory(void)
{
    char shorter[PATH_MAX_LEN];
    cli_unity_file(s_root, "." PROGRAM_NAME "/settings.json", "{\"a\": 1}");
    TEST_ASSERT_EQUAL_UINT(1u, files_of("settings_chain/." PROGRAM_NAME "/settings.json", "settings_chain"));
    TEST_ASSERT_EQUAL_STRING("." PROGRAM_NAME "/settings.json", s_chain.file[0]);
    TEST_ASSERT_EQUAL_UINT(1u, files_of("gone/../settings_chain/." PROGRAM_NAME "/settings.json", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("settings_chain/." PROGRAM_NAME "/settings.json", s_chain.file[0]);
    // a root whose name only starts the name of the folder is not its root
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = shorter, .src = s_root, .cap = sizeof(shorter)});
    shorter[CLI_UNITY_LENGTH(shorter) - 1u] = '\0';
    char whole[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "." PROGRAM_NAME "/settings.json",
               .joined = whole);
    TEST_ASSERT_EQUAL_UINT(1u, files_of(whole, shorter));
    CLI_TEST_ASSERT_CONTAINS("settings_chain", s_chain.file[0]);
    // a path that climbs over its start keeps each climb, and names that start with a dot are names
    TEST_ASSERT_EQUAL_UINT(0u, files_of("../../.a/../a./../ab/../..b/../no_such_settings.json", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, s_chain.problems);
    // a path with the working directory before it can pass the room of a path
    char longest[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = longest, .val = 'd', .bytes = sizeof(longest) - 1u});
    longest[sizeof(longest) - 1u] = '\0';
    TEST_ASSERT_EQUAL_UINT(0u, files_of(longest, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, s_chain.problems);
}

void test_a_chain_takes_a_file_beside_a_file_with_no_folder(void)
{
    cli_unity_file(".", "settings_alone.json", "{\"takes\": \"settings_beside.json\"}");
    cli_unity_file(".", "settings_beside.json", "{\"b\": 2}");
    const unsigned int files = files_of("settings_alone.json", EMBED_NULL);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = "settings_alone.json");
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = "settings_beside.json");
    TEST_ASSERT_EQUAL_UINT(2u, files);
}
