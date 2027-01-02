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
#if defined(__linux__)
#include "platform/posix/posix_kernel.h"
#endif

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

void test_a_theme_file_with_a_fault_stays(void)
{
    static const char s_fault[] = "{\"name\": \"Mine\", \"colors\": {";
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[{\"name\":\"Night\"},{\"name\":\"Day\"}]"), s_error);
    cli_unity_file(s_folder, "themes/Mine.json", s_fault);
    // the list that the page reads does not have that theme, and the page saves its list again
    CLI_TEST_ASSERT_NOT_CONTAINS("Mine", (state_read(), s_read));
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[{\"name\":\"Night\"}]"), s_error);
    TEST_ASSERT_TRUE(file_exists("themes/Mine.json"));
    TEST_ASSERT_TRUE(file_exists("themes/Night.json"));
    TEST_ASSERT_FALSE(file_exists("themes/Day.json"));
}

#if defined(__linux__)
static char s_swept_folder[PATH_MAX_LEN];

// Whether the file `name` of the swept folder has `part`. A file that does not read at this moment does not tell, and
// the answer is then 1
static int swept_has(const char *name, const char *part)
{
    static char s_there[1u << 16u];
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_swept_folder, .relative = name, .joined = path);
    if (!platform_file_read(path, s_there, sizeof(s_there) - 1u, &size))
    {
        return platform_file_size(path, &size);
    }
    s_there[size] = '\0';
    return cellul.find(&(CatenaFinitaCfg){
               .src = s_there, .cap = sizeof(s_there), .other = part, .other_cap = sizeof(s_there)}) != EMBED_NULL;
}

static int swept_written(const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_swept_folder, .relative = name, .joined = path);
    return platform_file_written(path, text, CLI_UNITY_LENGTH(text));
}

// The entries of each kind saved over entries that are there, and all of them read. An entry that no change names stays
// whatever the save says, and a save that succeeds has each change
static int swept_run(void)
{
    static const char s_changes[] = "{\"editor.size\":\"3\",\"macro.two\":\"more\",\"gone\":null,"
                                    "\"themes\":\"[{\\\"name\\\":\\\"Night\\\"},{\\\"name\\\":\\\"Day\\\"}]\","
                                    "\"backup.x\":\"later\",\"backup.y\":null}";
    char themes[PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_swept_folder, .relative = "themes", .joined = themes);
    if (!platform_folder_made(themes) ||
        !swept_written("settings.json", "{\"editor.size\": 2, \"auto_report\": true}") ||
        !swept_written("state.json", "{\"macro.one\": \"keys\", \"gone\": 1}") ||
        !swept_written("themes/Night.json", "{\"name\": \"Night\", \"base\": \"dark\"}"))
    {
        return 0;
    }
    const int saved = state_save(&(StateFolderCfg){
        .folder = s_swept_folder, .changes = s_changes, .length = sizeof(s_changes) - 1u, .err_msg = &err_msg});
    int wrong = swept_has("settings.json", "\"auto_report\": true") ? 0 : 1;
    wrong = swept_has("state.json", "macro.one") ? wrong : 2;
    wrong = swept_has("themes/Night.json", "Night") ? wrong : 3;
    if (saved)
    {
        wrong = swept_has("settings.json", "\"editor.size\": 3") ? wrong : 4;
        wrong = swept_has("state.json", "macro.two") ? wrong : 5;
        wrong = swept_has("themes/Day.json", "Day") ? wrong : 6;
    }
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_swept_folder, .owner = g_state_owner});
    char value[64];
    if ((entries.cell != EMBED_NULL) &&
        (state_entry_value(&(StateEntryCfg){
             .entries = &entries, .key = "macro.one", .out = value, .capacity = sizeof(value)}) != EMBED_NULL))
    {
        wrong = cellul.eq(&(CatenaFinitaCfg){.src = value, .other = "keys", .cap = sizeof(value)}) ? wrong : 7;
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries, .owner = g_state_owner});
    return wrong;
}
#endif

void test_a_cell_that_the_pool_refuses_loses_no_entry(void)
{
#if defined(__linux__)
    cli_unity_folder("state_swept", s_swept_folder);
    (void)swept_run();
    cli_unity_takes_swept(g_state_owner, swept_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_a_call_that_the_kernel_refuses_loses_no_entry(void)
{
#if CLI_UNITY_CALLS_SWEPT
    cli_unity_folder("state_swept", s_swept_folder);
    cli_unity_calls_swept(KERNEL_EIO, swept_run);
    cli_unity_calls_swept(KERNEL_EINTR, swept_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one call on Linux on x86-64 alone");
#endif
}

void test_the_entries_of_no_folder_have_nothing(void)
{
    char out[8];
    StateEntries none = {EMBED_NULL, g_state_owner, 0u};
    const StateEntryCfg no_entries = {.key = "zoom", .out = out, .capacity = sizeof(out)};
    const StateEntryCfg no_cell = {.entries = &none, .key = "zoom", .out = out, .capacity = sizeof(out)};
    TEST_ASSERT_NULL(state_entry_value(&no_entries));
    TEST_ASSERT_NULL(state_entry_value(&no_cell));
    TEST_ASSERT_NULL(state_entry_key(&no_entries));
    TEST_ASSERT_NULL(state_entry_key(&no_cell));
    TEST_ASSERT_NULL(state_entry_text(&no_entries));
    TEST_ASSERT_NULL(state_entry_text(&no_cell));
    TEST_ASSERT_EQUAL_UINT64(STATE_NONE, state_entry_size(&no_entries));
    TEST_ASSERT_EQUAL_UINT64(STATE_NONE, state_entry_size(&no_cell));
    state_entries_release(&(StateEntriesCfg){.entries = &none, .owner = g_state_owner});
    // a place past the entries, and a room too small for a text
    entries_saved();
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_folder, .owner = g_state_owner});
    TEST_ASSERT_NOT_NULL(entries.cell);
    const StateEntryCfg past = {.entries = &entries, .at = entries.count, .out = out, .capacity = sizeof(out)};
    const StateEntryCfg small = {.entries = &entries, .key = "scheme", .out = out, .capacity = 4ULL};
    TEST_ASSERT_NULL(state_entry_key(&past));
    TEST_ASSERT_NULL(state_entry_text(&past));
    TEST_ASSERT_NULL(state_entry_value(&small));
    state_entries_release(&(StateEntriesCfg){.entries = &entries, .owner = g_state_owner});
}

void test_themes_with_no_state_beside_them_stay_at_a_save(void)
{
    char themes[PATH_MAX_LEN];
    VerbaLinea read = {s_read, EMBED_SIZEOF(s_read), 0ULL};
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "themes", .joined = themes);
    TEST_ASSERT_TRUE(platform_folder_made(themes));
    cli_unity_file(s_folder, "themes/Night.json", "{\"name\": \"Night\"}");
    TEST_ASSERT_FALSE(file_exists("state.json"));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(machine_state_out.read, StateOutCfg, .folder = s_folder, .out = &read));
    // the window has no theme, and it makes one and then takes it away
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[{\"name\":\"New\"}]"), s_error);
    TEST_ASSERT_TRUE(file_exists("themes/Night.json") && file_exists("themes/New.json"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[]"), s_error);
    TEST_ASSERT_TRUE(file_exists("themes/Night.json"));
    TEST_ASSERT_FALSE(file_exists("themes/New.json"));
    // a read that gives the theme lets the window take it away
    cli_unity_file(s_folder, "state.json", "{}");
    CLI_TEST_ASSERT_CONTAINS("Night", (state_read(), s_read));
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[]"), s_error);
    TEST_ASSERT_FALSE(file_exists("themes/Night.json"));
}

void test_more_unread_themes_than_a_read_notes_all_stay(void)
{
    char themes[PATH_MAX_LEN];
    char name[NAME_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "themes", .joined = themes);
    TEST_ASSERT_TRUE(platform_folder_made(themes));
    cli_unity_file(s_folder, "state.json", "{}");
    for (unsigned int at = 0u; at < 70u; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(name, sizeof(name));
        mmgr_line_put(&line, "themes/fault");
        mmgr_line_decimal(&line, at, 2u);
        mmgr_line_put(&line, ".json");
        TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
        cli_unity_file(s_folder, name, "{\"name\": ");
    }
    (void)state_read();
    // the last of them reads now, and the window does not know it
    cli_unity_file(s_folder, name, "{\"name\": \"Late\"}");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[]"), s_error);
    TEST_ASSERT_TRUE(file_exists(name));
}

#if defined(__linux__)
// 1 where the list of themes `list` has no theme `name`, and no file of it is there
static int swept_lost(const char *list, const char *name)
{
    char path[PATH_MAX_LEN];
    char relative[NAME_MAX_LEN];
    unsigned long long size = 0ULL;
    VerbaLinea line = mmgr_line_over(relative, sizeof(relative));
    mmgr_line_put(&line, "themes/");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, ".json");
    (void)mmgr_line_finish(&line);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_swept_folder, .relative = relative, .joined = path);
    const int known =
        (list != EMBED_NULL) &&
        (cellul.find(&(CatenaFinitaCfg){.src = list, .cap = 256u, .other = name, .other_cap = NAME_MAX_LEN}) !=
         EMBED_NULL);
    return !known && !platform_file_size(path, &size);
}

// The entries read, and then a list of themes with none of those that are there. Each theme that the read did not give
// has its file after the save. 0, or the number of the step that is wrong
static int unread_run(void)
{
    static const char s_changes[] = "{\"themes\":\"[{\\\"name\\\":\\\"New\\\"}]\"}";
    char themes[PATH_MAX_LEN];
    char why[1024];
    char value[256];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_swept_folder, .relative = "themes", .joined = themes);
    if (!platform_folder_made(themes) || !swept_written("state.json", "{\"macro.one\": \"keys\"}") ||
        !swept_written("themes/Night.json", "{\"name\": \"Night\"}") ||
        !swept_written("themes/Day.json", "{\"name\": \"Day\"}"))
    {
        return 0;
    }
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_swept_folder, .owner = g_state_owner});
    const char *const list = (entries.cell != EMBED_NULL)
                                 ? state_entry_value(&(StateEntryCfg){
                                       .entries = &entries, .key = "themes", .out = value, .capacity = sizeof(value)})
                                 : EMBED_NULL;
    (void)state_save(&(StateFolderCfg){
        .folder = s_swept_folder, .changes = s_changes, .length = sizeof(s_changes) - 1u, .err_msg = &err_msg});
    int wrong = swept_lost(list, "Night") ? 1 : 0;
    wrong = swept_lost(list, "Day") ? 2 : wrong;
    state_entries_release(&(StateEntriesCfg){.entries = &entries, .owner = g_state_owner});
    return wrong;
}
#endif

void test_a_theme_that_a_read_did_not_give_stays_at_the_save_after_it(void)
{
#if defined(__linux__)
    cli_unity_folder("state_unread", s_swept_folder);
    TEST_ASSERT_EQUAL_INT(0, unread_run());
    // with each cell, the window knows both, and its list takes them out
    TEST_ASSERT_TRUE(swept_lost(EMBED_NULL, "Night") && swept_lost(EMBED_NULL, "Day"));
    cli_unity_takes_swept(g_state_owner, unread_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

// a file of `bytes` bytes in the folder: `head`, then `fill` again and again, then `tail`
static char s_filled[(4u << 20u) + 4096u];

static void file_filled(const char *name, const char *head, char fill, const char *tail, unsigned long long bytes)
{
    char path[PATH_MAX_LEN];
    const unsigned long long before = CLI_UNITY_LENGTH(head);
    const unsigned long long after = CLI_UNITY_LENGTH(tail);
    TEST_ASSERT_TRUE((bytes <= sizeof(s_filled)) && ((before + after) <= bytes));
    memor.set(&(MemoriaCfg){.dst = s_filled, .val = fill, .bytes = (embed_word)bytes});
    memor.cpy(&(MemoriaCfg){.dst = s_filled, .src = head, .bytes = (embed_word)before});
    memor.cpy(&(MemoriaCfg){.dst = s_filled + (bytes - after), .src = tail, .bytes = (embed_word)after});
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = path);
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, s_filled, bytes));
}

static void folder_within(const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = path);
    TEST_ASSERT_TRUE(platform_folder_made(path));
}

void test_the_entries_load_with_unsaved_texts_of_many_megabytes(void)
{
    static const char *const s_names[3] = {"backups/0.json", "backups/1.json", "backups/2.json"};
    static const char *const s_heads[3] = {"{\"key\": \"backup.0\", \"text\": \"",
                                           "{\"key\": \"backup.1\", \"text\": \"",
                                           "{\"key\": \"backup.2\", \"text\": \""};
    static const char *const s_keys[3] = {"backup.0", "backup.1", "backup.2"};
    const unsigned long long bytes = 3ULL << 20u;
    folder_within("backups");
    cli_unity_file(s_folder, "state.json", "{\"macro.one\": \"keys\", \"a\":1,\"b\":2,\"c\":3}");
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        file_filled(s_names[at], s_heads[at], 'a', "\"}", bytes);
    }
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_folder, .owner = g_state_owner});
    TEST_ASSERT_NOT_NULL(entries.cell);
    // the setting, the four of the state and the three texts
    TEST_ASSERT_EQUAL_UINT(8u, entries.count);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT64(bytes - CLI_UNITY_LENGTH(s_heads[at]) - 2ULL,
                                 state_entry_size(&(StateEntryCfg){.entries = &entries, .key = s_keys[at]}));
    }
    char value[16];
    TEST_ASSERT_NOT_NULL(state_entry_value(
        &(StateEntryCfg){.entries = &entries, .key = "macro.one", .out = value, .capacity = sizeof(value)}));
    TEST_ASSERT_EQUAL_STRING("keys", value);
    state_entries_release(&(StateEntriesCfg){.entries = &entries, .owner = g_state_owner});
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_state_owner));
}

void test_a_file_past_the_bound_of_a_read_is_in_no_entry_and_stays(void)
{
    const unsigned long long past = (4ULL << 20u) + 1ULL;
    folder_within("themes");
    cli_unity_file(s_folder, "state.json", "{\"macro.one\": \"keys\"}");
    file_filled("settings.json", "{\"auto_report\": true", ' ', "}", past);
    file_filled("themes/Large.json", "{\"name\": \"Large\"", ' ', "}", past);
    cli_unity_file(s_folder, "themes/Night.json", "{\"name\": \"Night\"}");
    (void)state_read();
    CLI_TEST_ASSERT_CONTAINS("macro.one", s_read);
    CLI_TEST_ASSERT_CONTAINS("Night", s_read);
    CLI_TEST_ASSERT_NOT_CONTAINS("Large", s_read);
    CLI_TEST_ASSERT_NOT_CONTAINS("auto_report", s_read);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[]"), s_error);
    TEST_ASSERT_TRUE(file_exists("themes/Large.json"));
    TEST_ASSERT_FALSE(file_exists("themes/Night.json"));
}

void test_what_the_settings_say_of_their_own_file_is_no_entry(void)
{
    cli_unity_file(s_folder, "state.json", "{\"macro.one\": \"keys\"}");
    cli_unity_file(s_folder, "settings.json",
                   "{\"takes\": \"other.json\", \"[c]\": {\"theme.dark\": \"day\"}, \"auto_report\": true}");
    (void)state_read();
    CLI_TEST_ASSERT_CONTAINS("auto_report", s_read);
    CLI_TEST_ASSERT_CONTAINS("macro.one", s_read);
    CLI_TEST_ASSERT_NOT_CONTAINS("other.json", s_read);
    CLI_TEST_ASSERT_NOT_CONTAINS("[c]", s_read);
}

void test_themes_stay_where_no_cell_had_the_entries(void)
{
    folder_within("themes");
    cli_unity_file(s_folder, "state.json", "{}");
    cli_unity_file(s_folder, "themes/Night.json", "{\"name\": \"Night\"}");
    cli_unity_pool_filled(g_state_owner);
    const StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_folder, .owner = g_state_owner});
    cli_unity_pool_emptied();
    TEST_ASSERT_NULL(entries.cell);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[]"), s_error);
    TEST_ASSERT_TRUE(file_exists("themes/Night.json"));
    // a read that has each theme lets the next save take it out
    (void)state_read();
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, value_saved("themes", "[]"), s_error);
    TEST_ASSERT_FALSE(file_exists("themes/Night.json"));
}
