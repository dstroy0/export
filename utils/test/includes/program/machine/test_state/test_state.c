// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_state.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/machine/state.c
//
// Its cases come from the first suite test_state.
//
// The saved entries of the window read back as the case saved them. Settings go to settings.json, and each theme has
// its own file. A null entry removes it. A save does not replace a stored file that does not read whole
#include "program/machine/state.h"
#include "utils/test/support/suite.h"

#define STATE_ENTRIES 10u

static const char *const s_entries[STATE_ENTRIES][2] = {
    {"scheme", "dark"},
    {"zoom", "1.1"},
    {"fonts", "{\"--code\":\"Fira Code\"}"},
    {"theme.dark", "Night"},
    {"patterns.explorer", "target\n*.log"},
    {"panes", "{\"folder\":true}"},
    {"session.D:/tree", "[\"a.rs\"]"},
    {"search.set", "\"quoted\""},
    {"themes",
     "[{\"name\":\"A/"
     "B\",\"base\":\"light\",\"colors\":{}},{\"name\":\"Night\",\"base\":\"dark\",\"colors\":{\"--bg\":\"#000\"}}]"},
    {"backup.D:/tree\nsrc/a.rs", "unsaved text"},
};

static char s_folder[PATH_MAX_LEN];

static char s_text[1u << 16u];

static char s_read[1u << 16u];

static char s_error[1024];

// whether the file `name` is in the folder
static int file_exists(const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = path);
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

// the entries saved
static void entries_saved(void)
{
    VerbaLinea changes = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_ch(&changes, '{');
    for (unsigned int at = 0u; at < STATE_ENTRIES; at += 1u)
    {
        mmgr_line_put(&changes, (at > 0u) ? "," : "");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &changes, .text = s_entries[at][0],
                   .length = CLI_UNITY_LENGTH(s_entries[at][0]));
        mmgr_line_ch(&changes, ':');
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &changes, .text = s_entries[at][1],
                   .length = CLI_UNITY_LENGTH(s_entries[at][1]));
    }
    mmgr_line_ch(&changes, '}');
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = s_folder, .changes = s_text,
                                .length = changes.at, .err_msg = &err_msg));
}

// what the folder's state reads, parsed: the root's node, the text NUL-terminated in s_read
static unsigned int state_read(void)
{
    VerbaLinea read = {s_read, EMBED_SIZEOF(s_read), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(machine_state_out.read, StateOutCfg, .folder = s_folder, .out = &read));
    unsigned int root = JSON_NONE;
    (void)cli_unity_parsed(s_read, read.at, &root);
    s_read[read.at] = '\0';
    return root;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("state_folder", s_folder);
    cli_unity_file(s_folder, "settings.json", "{\"auto_report\": true}");
}

void tearDown(void)
{
}

void test_nothing_reads_before_anything_is_saved(void)
{
    VerbaLinea read = {s_read, EMBED_SIZEOF(s_read), 0ULL};
    TEST_ASSERT_FALSE(file_exists("state.json"));
    TEST_ASSERT_FALSE(EMBED_CALL(machine_state_out.read, StateOutCfg, .folder = s_folder, .out = &read));
}

void test_a_value_saved_as_null_takes_its_entry_out(void)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(state_value_save(
        &(StateValueCfg){.folder = s_folder, .key = "macro.one", .value = "keys", .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_STRING("keys", cli_unity_member_text(state_read(), "macro.one"));
    TEST_ASSERT_TRUE(state_value_save(
        &(StateValueCfg){.folder = s_folder, .key = "macro.one", .value = EMBED_NULL, .err_msg = &err_msg}));
    CLI_TEST_ASSERT_NOT_CONTAINS("macro.one", (state_read(), s_read));
}

void test_an_entry_is_read_by_its_place_and_its_size_by_its_key(void)
{
    entries_saved();
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_folder, .owner = g_text_owner});
    TEST_ASSERT_NOT_NULL(entries.cell);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(STATE_ENTRIES, entries.count);
    int zoom_read = 0;
    for (unsigned int at = 0u; at < entries.count; at += 1u)
    {
        char key_text[NAME_MAX_LEN];
        char value_text[256];
        const char *const key = state_entry_key(
            &(StateEntryCfg){.entries = &entries, .at = at, .out = key_text, .capacity = EMBED_SIZEOF(key_text)});
        const char *const text = state_entry_text(
            &(StateEntryCfg){.entries = &entries, .at = at, .out = value_text, .capacity = EMBED_SIZEOF(value_text)});
        TEST_ASSERT_NOT_NULL(key);
        TEST_ASSERT_NOT_NULL(text);
        if (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "zoom", .cap = NAME_MAX_LEN}))
        {
            TEST_ASSERT_EQUAL_STRING("1.1", text);
            zoom_read = 1;
        }
    }
    TEST_ASSERT_TRUE(zoom_read);
    TEST_ASSERT_EQUAL_UINT64(3ULL, state_entry_size(&(StateEntryCfg){.entries = &entries, .key = "zoom"}));
    TEST_ASSERT_EQUAL_UINT64(STATE_NONE, state_entry_size(&(StateEntryCfg){.entries = &entries, .key = "none"}));
    state_entries_release(&(StateEntriesCfg){.entries = &entries, .owner = g_text_owner});
}

// a name of `count` times `character`, then `end`, into `name`, sized for PATH_MAX_LEN
static void long_name(char *name, const char *character, unsigned int count, const char *end)
{
    VerbaLinea line = {name, PATH_MAX_LEN, 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&line, character);
    }
    mmgr_line_put(&line, end);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
}

static unsigned int s_themes_there;

static void theme_heard(void *context, const char *name, int folder)
{
    (void)context;
    (void)name;
    (void)folder;
    s_themes_there += 1u;
}

// `named` characters `character` make the name of three themes. Each save writes them to the same three files, the
// names of which have `stems` of those characters before the end and the count. Each load reads three themes
static void themes_named(const char *character, unsigned int named, const unsigned int *stems)
{
    static const char *const s_ends[3] = {".json", " 2.json", " 3.json"};
    char name[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    cli_unity_folder("state_themes", s_folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "themes", .joined = folder);
    long_name(name, character, named, "");
    for (unsigned int time = 0u; time < 2u; time += 1u)
    {
        VerbaLinea themes = {s_read, EMBED_SIZEOF(s_read), 0ULL};
        for (unsigned int theme = 0u; theme < 3u; theme += 1u)
        {
            mmgr_line_put(&themes, (theme == 0u) ? "[{\"name\":\"" : ",{\"name\":\"");
            mmgr_line_put(&themes, name);
            mmgr_line_put(&themes, "\",\"base\":\"dark\",\"colors\":{}}");
        }
        mmgr_line_put(&themes, "]");
        VerbaLinea changes = {s_text, EMBED_SIZEOF(s_text), 0ULL};
        mmgr_line_put(&changes, "{\"themes\":");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &changes, .text = s_read,
                   .length = themes.at);
        mmgr_line_ch(&changes, '}');
        VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
        TEST_ASSERT_TRUE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = s_folder, .changes = s_text,
                                    .length = changes.at, .err_msg = &err_msg));
        s_themes_there = 0u;
        TEST_ASSERT_TRUE(platform_folder_listed(folder, theme_heard, EMBED_NULL));
        TEST_ASSERT_EQUAL_UINT(3u, s_themes_there);
        for (unsigned int theme = 0u; theme < 3u; theme += 1u)
        {
            char file[PATH_MAX_LEN];
            char path[PATH_MAX_LEN];
            long_name(file, (stems != EMBED_NULL) ? character : "theme", (stems != EMBED_NULL) ? stems[theme] : 1u,
                      s_ends[theme]);
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = file, .joined = path);
            TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path));
        }
        // the load gives each theme one time, with its whole name
        VerbaLinea read = {s_read, EMBED_SIZEOF(s_read), 0ULL};
        TEST_ASSERT_TRUE(EMBED_CALL(machine_state_out.read, StateOutCfg, .folder = s_folder, .out = &read));
        TEST_ASSERT_TRUE(mmgr_line_finish(&read) != 0ULL);
        unsigned int loaded = 0u;
        const char *at = s_read;
        while ((at = cellul.find(&(CatenaFinitaCfg){
                    .src = at, .cap = POOL_BYTES, .other = name, .other_cap = POOL_BYTES})) != EMBED_NULL)
        {
            loaded += 1u;
            at += CLI_UNITY_LENGTH(name);
        }
        TEST_ASSERT_EQUAL_UINT(3u, loaded);
    }
}

void test_a_theme_in_a_file_of_a_long_name_loads(void)
{
#if !defined(__linux__)
    // 90 characters of three bytes each and the end, a name that Linux does not take
    char folder[PATH_MAX_LEN];
    char name[PATH_MAX_LEN];
    cli_unity_folder("state_long_file", s_folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "themes", .joined = folder);
    entries_saved();
    long_name(name, "\xe5\xad\x97", 90u, ".json");
    cli_unity_file(folder, name, "{\"name\":\"Long\",\"base\":\"dark\",\"colors\":{}}");
    VerbaLinea read = {s_read, EMBED_SIZEOF(s_read), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(machine_state_out.read, StateOutCfg, .folder = s_folder, .out = &read));
    TEST_ASSERT_TRUE(mmgr_line_finish(&read) != 0ULL);
    // the file goes first, as some tools of a system cannot remove a path of this length
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
    TEST_ASSERT_EQUAL_INT(1, platform_file_removed(path));
    CLI_TEST_ASSERT_CONTAINS("Long", s_read);
#else
    TEST_IGNORE_MESSAGE("a name that Linux does not take");
#endif
}

void test_themes_with_one_name_keep_their_files_from_save_to_save(void)
{
    // a name with room for its count goes whole into the name of its file
    themes_named("n", 20u, (const unsigned int[]){20u, 20u, 20u});
    themes_named("n", 246u, (const unsigned int[]){246u, 246u, 246u});
    themes_named("\xe5\xad\x97", 82u, (const unsigned int[]){82u, 82u, 82u});
}

void test_themes_with_one_name_of_no_room_for_a_count_each_get_a_file(void)
{
    themes_named("n", 248u, (const unsigned int[]){248u, 248u, 248u});
    themes_named("n", 249u, (const unsigned int[]){249u, 248u, 248u});
    themes_named("n", 250u, (const unsigned int[]){250u, 248u, 248u});
    themes_named("n", 255u, (const unsigned int[]){250u, 248u, 248u});
    themes_named("\xe5\xad\x97", 83u, (const unsigned int[]){83u, 82u, 82u});
    themes_named("\xe5\xad\x97", 85u, (const unsigned int[]){83u, 82u, 82u});
    // a name past the room of a name goes into files that `theme` names
    themes_named("n", 256u, EMBED_NULL);
}

void test_the_synced_entries_are_the_settings_and_the_themes_and_a_value_is_read_back_as_the_page_stores_it(void)
{
    static const char s_values[] = "{\"a\":\"text\",\"b\":[1,2]}";
    char text[64];
    VerbaLinea out = {text, EMBED_SIZEOF(text), 0ULL};
    unsigned int root = JSON_NONE;
    TEST_ASSERT_TRUE(EMBED_CALL(state_table.is_synced, StateCfg, .key = "themes"));
    TEST_ASSERT_FALSE(EMBED_CALL(state_table.is_synced, StateCfg, .key = "backup.D:/tree\nsrc/a.rs"));
    TEST_ASSERT_FALSE(EMBED_CALL(state_table.is_synced, StateCfg, .key = "session.D:/tree"));
    const Json *const json = cli_unity_parsed(s_values, EMBED_SIZEOF(s_values) - 1u, &root);
    EMBED_CALL(state_json.read_back, StateJsonCfg, .json = json,
               .value = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = root,
                                   .name = "a"),
               .out = &out);
    CLI_TEST_ASSERT_TEXT("text", text, out.at);
    out.at = 0ULL;
    EMBED_CALL(state_json.read_back, StateJsonCfg, .json = json,
               .value = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = root,
                                   .name = "b"),
               .out = &out);
    CLI_TEST_ASSERT_TEXT("[1,2]", text, out.at);
}

// one change of `key` to `value` saved: the answer, with the reason in s_error
static int value_saved(const char *key, const char *value)
{
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    const int saved =
        state_value_save(&(StateValueCfg){.folder = s_folder, .key = key, .value = value, .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    return saved;
}

void test_a_list_of_themes_that_does_not_read_takes_no_theme_away(void)
{
    static const char *const s_lists[] = {"[{\"name\":\"Night\"", "{\"name\":\"Night\"}", "no list"};
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[{\"name\":\"Night\"},{\"name\":\"Day\"}]"), s_error);
    TEST_ASSERT_TRUE(file_exists("themes/Night.json") && file_exists("themes/Day.json"));
    for (unsigned int at = 0u; at < (sizeof(s_lists) / sizeof(s_lists[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, value_saved("themes", s_lists[at]), s_lists[at]);
        TEST_ASSERT_TRUE_MESSAGE(s_error[0] != '\0', s_lists[at]);
        TEST_ASSERT_TRUE_MESSAGE(file_exists("themes/Night.json") && file_exists("themes/Day.json"), s_lists[at]);
    }
    // a list with one theme less takes its file out, and no list takes out each
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[{\"name\":\"Day\"}]"), s_error);
    TEST_ASSERT_TRUE(!file_exists("themes/Night.json") && file_exists("themes/Day.json"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", EMBED_NULL), s_error);
    TEST_ASSERT_FALSE(file_exists("themes/Day.json"));
}

void test_a_save_with_no_cell_changes_no_file(void)
{
    static const char *const s_changes[][2] = {{"editor.size", "2"},
                                               {"zoom", "2"},
                                               {"panes", "{}"},
                                               {"themes", "[]"},
                                               {"backup.D:/tree\nsrc/a.rs", "later text"}};
    entries_saved();
    (void)state_read();
    static char s_before[1u << 16u];
    TEST_ASSERT_TRUE(cellul.len(&(CatenaFinitaCfg){.src = s_read, .cap = sizeof(s_read)}) < sizeof(s_before));
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_before, .src = s_read, .cap = sizeof(s_before)});
    for (unsigned int at = 0u; at < (sizeof(s_changes) / sizeof(s_changes[0])); at += 1u)
    {
        cli_unity_pool_filled(g_state_owner);
        const int saved = value_saved(s_changes[at][0], s_changes[at][1]);
        cli_unity_pool_emptied();
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, saved, s_changes[at][0]);
        (void)state_read();
        TEST_ASSERT_EQUAL_STRING_MESSAGE(s_before, s_read, s_changes[at][0]);
    }
}

void test_a_file_that_does_not_read_whole_is_not_written_over(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(state_table.is_synced, StateCfg, .key = "editor.size"));
    // a file with a fault in it keeps its entries, and the save says why
    cli_unity_file(s_folder, "settings.json", "{\"auto_report\": true, \"zoom\": ");
    TEST_ASSERT_EQUAL_INT(0, value_saved("editor.size", "2"));
    CLI_TEST_ASSERT_CONTAINS("settings.json", s_error);
    char path[PATH_MAX_LEN];
    char held[64];
    unsigned long long size = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "settings.json", .joined = path);
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(path, held, sizeof(held), &size));
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH("{\"auto_report\": true, \"zoom\": "), size);
    // a file of zeros alone has no entry, as a loss of power leaves it, and the save goes over it
    static const char s_zeros[32] = {0};
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, s_zeros, sizeof(s_zeros)));
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("editor.size", "2"), s_error);
}

void test_a_save_says_which_file_it_cannot_write(void)
{
    // the changes are no object, or the folder of the state is a file
    VerbaLinea err_msg = mmgr_line_over(s_error, sizeof(s_error));
    TEST_ASSERT_EQUAL_INT(
        0, state_save(&(StateFolderCfg){.folder = s_folder, .changes = "[]", .length = 2ULL, .err_msg = &err_msg}));
    char file[PATH_MAX_LEN];
    cli_unity_file(s_folder, "file", "text");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "file", .joined = file);
    static const char *const s_keys[] = {"editor.size", "zoom", "themes", "backup.one"};
    for (unsigned int at = 0u; at < (sizeof(s_keys) / sizeof(s_keys[0])); at += 1u)
    {
        err_msg = mmgr_line_over(s_error, sizeof(s_error));
        TEST_ASSERT_EQUAL_INT_MESSAGE(
            0,
            state_value_save(&(StateValueCfg){
                .folder = file, .key = s_keys[at], .value = "[{\"name\":\"Night\"}]", .err_msg = &err_msg}),
            s_keys[at]);
        TEST_ASSERT_TRUE_MESSAGE(mmgr_line_finish(&err_msg) != 0u, s_keys[at]);
    }
}
