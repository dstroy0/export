// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_settings_in_force.c: the cases of the settings in force and of the parts of a settings file
// (includes/program/machine/settings_layers.c, settings_parts.c). The files of the reader and of a tree set the same keys, and
// the part that goes over the others gives the value. A name in a value reads another setting
#include "text/text.h"
#include "platform/owners.h"
#include "program/machine/settings.h"
#include "program/machine/settings_internal.h"
#include "utils/test/support/suite.h"

#define FILE_ROOM (1u << 18u)

static char s_root[PATH_MAX_LEN];
static MachineChain s_reader;
static MachineChain s_tree;
static Layers s_layers;
static char s_text[FILE_ROOM];

// The file `name` with `text`, where each @ is the name of this system, and each # is the name of another one
static void file_put(const char *name, const char *text)
{
    const char *const other = cellul.eq(&(CatenaFinitaCfg){.src = settings_system(), .other = "linux", .cap = 16u}) ? "macos" : "linux";
    VerbaLinea line = mmgr_line_over(s_text, sizeof(s_text));
    const char *from = text;
    for (unsigned int length = CLI_UNITY_LENGTH(from); length != 0u; length = CLI_UNITY_LENGTH(from))
    {
        const embed_word plain = cellul.span_not(&(CatenaFinitaCfg){.src = from, .cap = length, .other = "@#"});
        mmgr_line_put_n(&line, from, plain);
        from += plain;
        if (from[0] != '\0')
        {
            mmgr_line_put(&line, (from[0] == '@') ? settings_system() : other);
            from += 1;
        }
    }
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    cli_unity_file(s_root, name, s_text);
}

static void chain_released(MachineChain *chain)
{
    g_platform_guard->buf_release(chain->json.node, mmgr_owner_of_buf(platform_pool_series(), chain->json.node));
    memor.set(&(MemoriaCfg){.dst = chain, .val = 0, .bytes = sizeof(*chain)});
}

static void chain_read(const char *name, MachineChain *chain)
{
    char path[PATH_MAX_LEN];
    chain_released(chain);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = path);
    settings_chain(&(SettingsPathCfg){.path = path, .root = s_root, .chain = chain});
}

// the settings in force from the file of the reader and the one of the tree
static void layers_read(void)
{
    platform_text_ended(&s_layers.grown);
    chain_read("reader.json", &s_reader);
    chain_read("tree.json", &s_tree);
    settings_layers(&(SettingsRootCfg){.root = s_root, .reader = &s_reader, .tree = &s_tree, .layers = &s_layers});
}

static int is_at(unsigned int place, const char *text)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = s_layers.text + place, .other = text, .cap = POOL_BYTES}) ? 1 : 0;
}

// the text of `key` among the `count` texts at `texts`, EMBED_NULL where it is not there
static const char *text_of(const LayerText *texts, unsigned int count, const char *key)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (is_at(texts[at].key, key))
        {
            return s_layers.text + texts[at].text;
        }
    }
    return EMBED_NULL;
}

static const char *over(const char *key)
{
    return text_of(s_layers.over, s_layers.overs, key);
}

static const char *under(const char *key)
{
    return text_of(s_layers.under, s_layers.unders, key);
}

// 1 where the reader's own file sets `key` through a name
static int own(const char *key)
{
    int found = 0;
    for (unsigned int at = 0u; at < s_layers.owner; at += 1u)
    {
        found = found || is_at(s_layers.own[at], key);
    }
    return found;
}

// the first problem that has `part` in it, EMBED_NULL where none has
static const char *problem_with(const char *part)
{
    for (unsigned int at = 0u; at < s_layers.problems; at += 1u)
    {
        const char *const problem = s_layers.text + s_layers.problem[at];
        if (cellul.find(&(CatenaFinitaCfg){.src = problem, .cap = POOL_BYTES, .other = part, .other_cap = POOL_BYTES}) != EMBED_NULL)
        {
            return problem;
        }
    }
    return EMBED_NULL;
}

void setUp(void)
{
    cli_unity_begun();
    char folder[PATH_MAX_LEN];
    cli_unity_folder("settings_layers", folder);
    // the root of a chain has forward slashes, as settings_tree gives it
    VerbaLinea line = mmgr_line_over(s_root, sizeof(s_root));
    (void)command_line_text_from.append_swap(&(TextFromCfg){.out = &line, .text = folder, .from = '\\', .to = '/'});
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    file_put("reader.json", "{}");
    file_put("tree.json", "{}");
}

void tearDown(void)
{
    platform_text_ended(&s_layers.grown);
    memor.set(&(MemoriaCfg){.dst = &s_layers, .val = 0, .bytes = sizeof(s_layers)});
    chain_released(&s_reader);
    chain_released(&s_tree);
}

#if defined(__linux__)
// the settings of a tree read, where one of its keys runs a program of the user. The tree never sets it
static int child_tree_read(void)
{
    layers_read();
    return ((over("editor.runner") == EMBED_NULL) && (over("keys.save") == EMBED_NULL)) ? 0 : 1;
}
#endif

// The first case, as the process reads the list of the settings once and keeps it
void test_a_tree_sets_no_setting_of_the_user_where_the_list_has_no_room(void)
{
#if defined(__linux__)
    file_put("reader.json", "{}");
    file_put("tree.json", "{\"editor.runner\": \"a\", \"@\": {\"keys.save\": \"b\"}}");
    cli_unity_takes_swept_apart(child_tree_read);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_a_tree_sets_no_setting_of_the_user(void)
{
    file_put("tree.json", "{\"editor.runner\": \"a\", \"size\": 3, \"@\": {\"keys.save\": \"b\", \"deep\": 4}}");
    file_put("reader.json", "{}");
    layers_read();
    TEST_ASSERT_NULL(over("editor.runner"));
    TEST_ASSERT_NULL(over("keys.save"));
    TEST_ASSERT_EQUAL_STRING("3", over("size"));
    TEST_ASSERT_EQUAL_STRING("4", over("deep"));
    TEST_ASSERT_EQUAL_UINT(2u, s_layers.problems);
    TEST_ASSERT_NOT_NULL(problem_with("editor.runner"));
    TEST_ASSERT_NOT_NULL(problem_with("keys.save"));
    // the file of the user sets the same keys, outside a part and in one
    file_put("tree.json", "{}");
    file_put("reader.json", "{\"editor.runner\": \"${system}\", \"@\": {\"keys.save\": \"${system}\"}}");
    layers_read();
    TEST_ASSERT_EQUAL_UINT(0u, s_layers.problems);
    TEST_ASSERT_EQUAL_STRING(settings_system(), over("editor.runner"));
}

void test_the_part_that_goes_over_the_others_gives_the_value(void)
{
    file_put("base.json", "{\"all\": \"base\", \"low\": 5, \"@\": {\"low\": 6, \"deep\": [1, null]}, \"machine\": {\"no\": 1}}");
    file_put("reader.json", "{\"takes\": \"base.json\", \"all\": \"own\", \"plain\": 1, \"both\": 1,"
                            " \"@\": {\"all\": \"system\", \"both\": 2, \"part\": true},"
                            " \"#\": {\"other\": 1}, \"machine\": {\"both\": 3, \"here\": \"x\", \"takes\": \"y\"}}");
    file_put("tree.json", "{\"all\": \"tree\", \"@\": {\"mine\": \"t\"}}");
    layers_read();
    TEST_ASSERT_EQUAL_UINT(0u, s_layers.problems);
    TEST_ASSERT_EQUAL_STRING("tree", over("all"));
    TEST_ASSERT_EQUAL_STRING("t", over("mine"));
    TEST_ASSERT_EQUAL_STRING("3", over("both"));
    TEST_ASSERT_EQUAL_STRING("x", over("here"));
    TEST_ASSERT_EQUAL_STRING("true", over("part"));
    // the page has the values of the reader's own file, and thus they are in neither list
    TEST_ASSERT_NULL(over("plain"));
    TEST_ASSERT_NULL(under("plain"));
    TEST_ASSERT_EQUAL_STRING("6", under("low"));
    TEST_ASSERT_EQUAL_STRING("[1,null]", under("deep"));
    TEST_ASSERT_NULL(under("all"));
    // another system's part, a key of the file itself, and the machine part of a file that another one takes
    TEST_ASSERT_NULL(over("other"));
    TEST_ASSERT_NULL(over("takes"));
    TEST_ASSERT_NULL(over("no"));
    TEST_ASSERT_NULL(under("no"));
    TEST_ASSERT_EQUAL_UINT(3u, s_layers.files);
    TEST_ASSERT_TRUE(is_at(s_layers.file[0], "base.json"));
    TEST_ASSERT_TRUE(is_at(s_layers.file[1], "reader.json"));
    TEST_ASSERT_TRUE(is_at(s_layers.file[2], "tree.json"));
    TEST_ASSERT_EQUAL_INT(1, s_layers.has_own_file);
    TEST_ASSERT_EQUAL_STRING("reader.json", s_layers.own_file);
}

void test_each_part_that_sets_a_key_is_a_source_the_one_in_force_first(void)
{
    file_put("reader.json", "{\"a\": 1, \"@\": {\"a\": 2}, \"machine\": {\"a\": 3}}");
    file_put("tree.json", "{\"a\": 4}");
    layers_read();
    TEST_ASSERT_EQUAL_UINT(4u, s_layers.froms);
    static const char *const s_texts[] = {"4", "3", "2", "1"};
    static const char *const s_files[] = {"tree.json", "reader.json", "reader.json", "reader.json"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const LayerSource *const from = &s_layers.from[at];
        TEST_ASSERT_TRUE(is_at(from->key, "a"));
        TEST_ASSERT_TRUE(is_at(from->text, s_texts[at]));
        TEST_ASSERT_TRUE(is_at(from->file, s_files[at]));
        TEST_ASSERT_EQUAL_INT(((at == 1u) || (at == 2u)) ? 1 : 0, from->has_part);
    }
    TEST_ASSERT_TRUE(is_at(s_layers.from[1].part, "machine"));
    TEST_ASSERT_TRUE(is_at(s_layers.from[2].part, settings_system()));
}

void test_a_name_in_a_value_reads_what_it_names(void)
{
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("SETTINGS_LAYERS_TEST", "from outside"));
    file_put("reader.json", "{\"font\": \"Mono\", \"size\": 12, \"list\": [\"${setting:font}\", {\"k\\\"\": \"${system}\"}, 1, null],"
                            " \"title\": \"${setting:font} at ${setting:size}\", \"deep\": \"<${setting:title}>\","
                            " \"env\": \"${env:SETTINGS_LAYERS_TEST}\", \"home\": \"${home}\", \"tree\": \"${tree}\","
                            " \"whole\": \"${setting:list}\", \"plain\": \"$ {x} $\"}");
    file_put("tree.json", "{\"font\": \"Serif\"}");
    layers_read();
    TEST_ASSERT_EQUAL_UINT(0u, s_layers.problems);
    TEST_ASSERT_EQUAL_STRING("Serif at 12", over("title"));
    TEST_ASSERT_EQUAL_STRING("<Serif at 12>", over("deep"));
    TEST_ASSERT_EQUAL_STRING("from outside", over("env"));
    TEST_ASSERT_EQUAL_STRING(s_root, over("tree"));
    char home[PATH_MAX_LEN];
    settings_home(&(MachineSettingsCtx){.out = home});
    TEST_ASSERT_EQUAL_STRING(home, over("home"));
    char want[128];
    VerbaLinea line = mmgr_line_over(want, sizeof(want));
    mmgr_line_put(&line, "[\"Serif\",{\"k\\\"\":\"");
    mmgr_line_put(&line, settings_system());
    mmgr_line_put(&line, "\"},1,null]");
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    TEST_ASSERT_EQUAL_STRING(want, over("list"));
    TEST_ASSERT_EQUAL_STRING(want, over("whole"));
    // a value of the reader's own file goes over where it has a name, and it is then one of the reader's own
    TEST_ASSERT_TRUE(own("title"));
    TEST_ASSERT_TRUE(own("list"));
    TEST_ASSERT_FALSE(own("size"));
    TEST_ASSERT_FALSE(own("plain"));
    TEST_ASSERT_NULL(over("plain"));
}

void test_a_name_that_nothing_gives_stays_and_is_a_problem(void)
{
    file_put("tree.json", "{\"a\": \"<${nothing}> <${env:SETTINGS_LAYERS_NONE}> <${setting:none}> ${open\", \"b\": [\"${nothing}\"]}");
    layers_read();
    TEST_ASSERT_EQUAL_STRING("<${nothing}> <${env:SETTINGS_LAYERS_NONE}> <${setting:none}> ${open", over("a"));
    TEST_ASSERT_EQUAL_STRING("[\"${nothing}\"]", over("b"));
    TEST_ASSERT_EQUAL_UINT(4u, s_layers.problems);
    TEST_ASSERT_NOT_NULL(problem_with("tree.json"));
    TEST_ASSERT_NOT_NULL(problem_with("env:SETTINGS_LAYERS_NONE"));
    TEST_ASSERT_NOT_NULL(problem_with("setting:none"));
}

void test_names_that_go_round_have_an_end(void)
{
    file_put("tree.json", "{\"a\": \"a${setting:b}\", \"b\": \"b${setting:a}\"}");
    layers_read();
    TEST_ASSERT_EQUAL_STRING("ababababa${setting:b}", over("a"));
    TEST_ASSERT_TRUE(s_layers.problems > 0u);
}

void test_names_of_many_names_have_an_end(void)
{
    // each of seven settings names the next one 40 times, and the last one is empty. That is 40 to the power of 7 names
    char text[8192];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "{\"s7\": \"\"");
    for (unsigned int level = 0u; level < 7u; level += 1u)
    {
        mmgr_line_put(&line, ", \"s");
        mmgr_line_decimal(&line, level, 1u);
        mmgr_line_put(&line, "\": \"");
        for (unsigned int each = 0u; each < 40u; each += 1u)
        {
            mmgr_line_put(&line, "${setting:s");
            mmgr_line_decimal(&line, level + 1u, 1u);
            mmgr_line_ch(&line, '}');
        }
        mmgr_line_ch(&line, '"');
    }
    mmgr_line_ch(&line, '}');
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    file_put("tree.json", text);
    layers_read();
    TEST_ASSERT_NOT_NULL(over("s0"));
    TEST_ASSERT_NOT_NULL(problem_with("setting:s"));
}

void test_a_type_of_file_sets_its_theme_alone(void)
{
    file_put("reader.json", "{\"font\": \"Mono\", \"[c]\": {\"theme.dark\": \"${setting:font}\", \"theme.light\": \"day\", \"size\": 3},"
                            " \"[d]\": 4, \"@\": {\"[c]\": {}, \"takes\": \"x\"}}");
    file_put("tree.json", "{\"[c]\": {\"theme.dark\": \"tree\"}, \"@\": 7}");
    layers_read();
    TEST_ASSERT_EQUAL_UINT(2u, s_layers.types);
    TEST_ASSERT_TRUE(is_at(s_layers.type[0].type, "c"));
    TEST_ASSERT_TRUE(is_at(s_layers.type[0].key, "theme.dark"));
    TEST_ASSERT_TRUE(is_at(s_layers.type[0].text, "tree"));
    TEST_ASSERT_TRUE(is_at(s_layers.type[1].key, "theme.light"));
    TEST_ASSERT_TRUE(is_at(s_layers.type[1].text, "day"));
    // the source of a type has its key before the key of the setting
    unsigned int named = 0u;
    for (unsigned int at = 0u; at < s_layers.froms; at += 1u)
    {
        named += is_at(s_layers.from[at].key, "[c] theme.dark") ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(2u, named);
    // the size, the type with no object, two keys of a file inside a part, and the part of the tree with no object
    TEST_ASSERT_EQUAL_UINT(5u, s_layers.problems);
    TEST_ASSERT_NOT_NULL(problem_with("size"));
    TEST_ASSERT_NOT_NULL(problem_with("[d]"));
    TEST_ASSERT_NOT_NULL(problem_with("takes"));
    TEST_ASSERT_NOT_NULL(problem_with("tree.json"));
}

void test_the_problems_of_the_chains_come_too_each_one_time(void)
{
    file_put("reader.json", "{\"takes\": \"none.json\"}");
    file_put("tree.json", "{\"takes\": \"none.json\"}");
    layers_read();
    TEST_ASSERT_EQUAL_UINT(1u, s_reader.problems);
    TEST_ASSERT_EQUAL_UINT(1u, s_tree.problems);
    TEST_ASSERT_EQUAL_UINT(1u, s_layers.problems);
    TEST_ASSERT_NOT_NULL(problem_with("none.json"));
}

// The file of the reader, where `c` is a text of 3000000 bytes and `d` a list of one text of 100000, all from names
static void long_values_put(void)
{
    static char s_long[FILE_ROOM];
    VerbaLinea line = mmgr_line_over(s_long, sizeof(s_long));
    mmgr_line_put(&line, "{\"a\": \"");
    for (unsigned int at = 0u; at < 100u; at += 1u)
    {
        mmgr_line_put(&line, "0123456789");
    }
    mmgr_line_put(&line, "\", \"b\": \"");
    for (unsigned int at = 0u; at < 100u; at += 1u)
    {
        mmgr_line_put(&line, "${setting:a}");
    }
    mmgr_line_put(&line, "\", \"c\": \"");
    for (unsigned int at = 0u; at < 30u; at += 1u)
    {
        mmgr_line_put(&line, "${setting:b}");
    }
    mmgr_line_put(&line, "\", \"d\": [\"${setting:b}\"], \"e\": \"${system}\"}");
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    file_put("reader.json", s_long);
}

void test_a_value_has_the_room_that_its_names_ask_for(void)
{
    long_values_put();
    layers_read();
    TEST_ASSERT_EQUAL_UINT(0u, s_layers.problems);
    const char *const value = over("c");
    const char *const list = over("d");
    TEST_ASSERT_NOT_NULL(value);
    TEST_ASSERT_NOT_NULL(list);
    TEST_ASSERT_EQUAL_UINT64(3000000u, cellul.len(&(CatenaFinitaCfg){.src = value, .cap = POOL_BYTES}));
    TEST_ASSERT_EQUAL_MEMORY("0123456789", value + 2999990u, 10u);
    TEST_ASSERT_EQUAL_UINT64(100004u, cellul.len(&(CatenaFinitaCfg){.src = list, .cap = POOL_BYTES}));
    TEST_ASSERT_EQUAL_MEMORY("9\"]", list + 100001u, 4u);
    TEST_ASSERT_EQUAL_STRING(settings_system(), over("e"));
}

void test_a_value_with_no_room_left_is_a_problem_of_its_file(void)
{
    long_values_put();
    chain_read("reader.json", &s_reader);
    chain_read("tree.json", &s_tree);
    // the room left on each tier is less than the long value takes, and more than the others take
    void *const room = g_platform_guard->temporary_buf_alloc(2ULL << 20u, g_settings_owner);
    void *const kept = g_platform_guard->persistent_buf_alloc(1ULL << 20u, g_settings_owner);
    cli_unity_pool_filled(g_settings_owner);
    g_platform_guard->buf_release(room, g_settings_owner);
    g_platform_guard->buf_release(kept, g_settings_owner);
    settings_layers(&(SettingsRootCfg){.root = s_root, .reader = &s_reader, .tree = &s_tree, .layers = &s_layers});
    const char *const problem = problem_with("memory");
    const int named = (problem != EMBED_NULL) && (problem_with("reader.json") == problem);
    const int absent = over("c") == EMBED_NULL;
    const char *const last = over("e");
    const int others =
        (last != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = last, .other = settings_system(), .cap = 16u});
    platform_text_ended(&s_layers.grown);
    cli_unity_pool_emptied();
    TEST_ASSERT_NOT_NULL(room);
    TEST_ASSERT_NOT_NULL(kept);
    TEST_ASSERT_TRUE(named);
    TEST_ASSERT_TRUE(absent);
    TEST_ASSERT_TRUE(others);
}

void test_no_file_and_a_full_pool_give_empty_layers(void)
{
    static const MachineChain s_none;
    settings_layers(&(SettingsRootCfg){.root = "", .reader = &s_none, .tree = &s_none, .layers = &s_layers});
    TEST_ASSERT_EQUAL_UINT(0u, s_layers.files);
    TEST_ASSERT_EQUAL_INT(0, s_layers.has_own_file);
    platform_text_ended(&s_layers.grown);
    file_put("reader.json", "{\"takes\": \"none.json\"}");
    file_put("tree.json", "{\"a\": 1}");
    chain_read("reader.json", &s_reader);
    chain_read("tree.json", &s_tree);
    cli_unity_pool_filled(g_settings_owner);
    settings_layers(&(SettingsRootCfg){.root = s_root, .reader = &s_reader, .tree = &s_tree, .layers = &s_layers});
    const unsigned int overs = s_layers.overs;
    const char *const text = s_layers.text;
    const int empty = (text != EMBED_NULL) && (text[0] == '\0');
    // the problem needs no cell, and it names the file of the user
    const int told = (problem_with("not enough memory") != EMBED_NULL) && (problem_with("reader.json") != EMBED_NULL);
    const unsigned int problems = s_layers.problems;
    settings_layers(&(SettingsRootCfg){.root = "", .reader = &s_none, .tree = &s_none, .layers = &s_layers});
    const unsigned int problems_of_none = s_layers.problems;
    platform_text_ended(&s_layers.grown);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_UINT(0u, overs);
    TEST_ASSERT_TRUE(empty);
    TEST_ASSERT_TRUE(told);
    TEST_ASSERT_EQUAL_UINT(1u, problems);
    TEST_ASSERT_EQUAL_UINT(0u, problems_of_none);
}

// `count` keys in the file `name`, each with the value `value`
static void keys_put(const char *name, unsigned int count, const char *value)
{
    static char s_keys[FILE_ROOM];
    VerbaLinea line = mmgr_line_over(s_keys, sizeof(s_keys));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&line, (at == 0u) ? "{\"k" : ", \"k");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, "\": ");
        mmgr_line_put(&line, value);
    }
    mmgr_line_ch(&line, '}');
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    file_put(name, s_keys);
}

void test_more_settings_than_a_list_has_room_for_are_a_problem_of_their_file(void)
{
    // as many as the list of the settings has room for, each from a name, are no problem
    file_put("tree.json", "{}");
    keys_put("reader.json", LAYERS_KEYS, "\"${system}\"");
    layers_read();
    TEST_ASSERT_EQUAL_UINT(0u, s_layers.problems);
    TEST_ASSERT_EQUAL_UINT(LAYERS_KEYS, s_layers.overs);
    // one more has no room, and the read says so
    keys_put("reader.json", LAYERS_KEYS + 1u, "\"${system}\"");
    layers_read();
    TEST_ASSERT_EQUAL_UINT(LAYERS_KEYS, s_layers.overs);
    TEST_ASSERT_EQUAL_UINT(1u, s_layers.problems);
    TEST_ASSERT_NOT_NULL(problem_with("reader.json"));
    // two files that set more keys together than the list of the parts has room for
    keys_put("reader.json", LAYERS_KEYS + 1u, "1");
    keys_put("tree.json", LAYERS_KEYS + 1u, "2");
    layers_read();
    TEST_ASSERT_EQUAL_UINT(LAYERS_SOURCES, s_layers.froms);
    TEST_ASSERT_TRUE(s_layers.problems != 0u);
    TEST_ASSERT_NOT_NULL(problem_with("memory"));
}

void test_more_types_of_files_than_the_list_has_room_for_are_a_problem(void)
{
    static char s_types[FILE_ROOM];
    file_put("tree.json", "{}");
    for (unsigned int more = 0u; more < 2u; more += 1u)
    {
        VerbaLinea line = mmgr_line_over(s_types, sizeof(s_types));
        for (unsigned int at = 0u; at < (LAYERS_KEYS + more); at += 1u)
        {
            mmgr_line_put(&line, (at == 0u) ? "{\"[t" : ", \"[t");
            mmgr_line_decimal(&line, at, 1u);
            mmgr_line_put(&line, "]\": {\"theme.dark\": \"x\"}");
        }
        mmgr_line_ch(&line, '}');
        TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
        file_put("reader.json", s_types);
        layers_read();
        TEST_ASSERT_EQUAL_UINT(LAYERS_KEYS, s_layers.types);
        // the list is full with no problem, and one type more is a problem of its file
        TEST_ASSERT_EQUAL_UINT(more, s_layers.problems);
        TEST_ASSERT_TRUE((more == 0u) || (problem_with("reader.json") != EMBED_NULL));
    }
}

#if defined(__linux__)
// The settings in force read from the two files. A value that is there is the right one. One that is not there has a
// problem that tells
static int layers_run(void)
{
    layers_read();
    const char *const size = over("size");
    const char *const named = over("named");
    int wrong = ((size != EMBED_NULL) && !cellul.eq(&(CatenaFinitaCfg){.src = size, .other = "3", .cap = 8u})) ? 1 : 0;
    wrong = ((named != EMBED_NULL) && !cellul.eq(&(CatenaFinitaCfg){.src = named, .other = "font Mono", .cap = 16u}))
                ? 2
                : wrong;
    wrong = ((s_layers.problems == 0u) && ((size == EMBED_NULL) || (named == EMBED_NULL))) ? 3 : wrong;
    for (unsigned int at = 0u; at < s_layers.problems; at += 1u)
    {
        wrong = is_at(s_layers.problem[at], "") ? 4 : wrong;
    }
    platform_text_ended(&s_layers.grown);
    memor.set(&(MemoriaCfg){.dst = &s_layers, .val = 0, .bytes = sizeof(s_layers)});
    chain_released(&s_reader);
    chain_released(&s_tree);
    return wrong;
}
#endif

void test_each_cell_of_the_layers_that_the_pool_refuses(void)
{
#if defined(__linux__)
    file_put("reader.json",
             "{\"font\": \"Mono\", \"named\": \"font ${setting:font}\", \"[c]\": {\"theme.dark\": \"day\"}}");
    file_put("tree.json", "{\"size\": 3}");
    TEST_ASSERT_EQUAL_INT(0, layers_run());
    cli_unity_takes_swept(g_settings_owner, layers_run);
    // a pool with one gap, from 1 KiB to 32 MiB: the read finds no more room at each of its stages
    for (unsigned int shift = 10u; shift <= 25u; shift += 1u)
    {
        void *const gap = g_platform_guard->temporary_buf_alloc((embed_word)1u << shift, g_checks_owner);
        TEST_ASSERT_NOT_NULL(gap);
        cli_unity_pool_filled(g_checks_owner);
        g_platform_guard->buf_release(gap, g_checks_owner);
        const int wrong = layers_run();
        cli_unity_pool_emptied();
        TEST_ASSERT_EQUAL_INT(0, wrong);
    }
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_a_name_as_long_as_a_known_one_is_another_name(void)
{
    // each has the length of a name that the settings know, or that name's start with nothing after it
    static const char s_value[] = "<${abcd}> <${abcdef}> <${abcdefg}> <${abcdefghijk}> <${env:}> <${setting:}>";
    char text[256];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "{\"a\": \"");
    mmgr_line_put(&line, s_value);
    mmgr_line_put(&line, "\"}");
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    file_put("tree.json", text);
    layers_read();
    TEST_ASSERT_EQUAL_STRING(s_value, over("a"));
    TEST_ASSERT_EQUAL_UINT(6u, s_layers.problems);
    TEST_ASSERT_NOT_NULL(problem_with("abcdefghijk"));
    TEST_ASSERT_NOT_NULL(problem_with("env:"));
}
