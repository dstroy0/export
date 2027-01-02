// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_library_bundle.c: the cases of the program that bundles files into a C source (includes/program/bundle/bundle.c,
// library_bundle.c). The suite is a program with messages and commands of its own. Thus the names of the bundler that a
// program has one of take other names here
#define bundled_messages bundler_messages
#define bundled_messages_count bundler_messages_count
#define bundled_commands_json bundler_commands_json
#define bundled_commands_json_size bundler_commands_json_size
#define program_main bundler_main
#include "program/bundle/bundle.c"
#include "program/bundle/library_bundle.c"
#undef bundled_messages
#undef bundled_messages_count
#undef bundled_commands_json
#undef bundled_commands_json_size
#undef program_main
#include "platform/platform.h"
#include "utils/test/support/suite.h"

static char s_folder[PATH_MAX_LEN];
static char s_paths[12][PATH_MAX_LEN];
static char *s_words[16];
static int s_count;

// the word `word` added to the words of the bundler, a path in the folder of the suite where `path` is 1
static void word_added(const char *word, int path)
{
    VerbaLinea line = mmgr_line_over(s_paths[s_count], PATH_MAX_LEN);
    mmgr_line_put(&line, path ? s_folder : "");
    mmgr_line_put(&line, path ? "/" : "");
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
    s_words[s_count] = s_paths[s_count];
    s_count += 1;
}

// the three files that each bundle starts with, as words
static void words_begun(const char *toolchains)
{
    s_count = 0;
    word_added("library_bundle", 0);
    word_added(toolchains, toolchains[0] != '\0');
    word_added("commands.json", 1);
    word_added("notes.md", 1);
}

static int bundled(void)
{
    return bundler_main(s_count, s_words);
}

// the text of the file that the bundler wrote, which the caller gives back
static char *written(void)
{
    unsigned long long size = 0ULL;
    char *const text = (char *)EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_words[s_count - 1],
                                          .size_pointer = &size, .owner = g_platform_owner);
    TEST_ASSERT_NOT_NULL(text);
    return text;
}

static void folder_made(const char *name)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("library_bundle", s_folder);
    folder_made("first");
    folder_made("second");
    folder_made("rules");
    folder_made("rules/folder.rrs");
    folder_made("first/folder.json");
    cli_unity_file(s_folder, "toolchains.json", "{}");
    cli_unity_file(s_folder, "commands.json", "[1]");
    cli_unity_file(s_folder, "notes.md", "12345678901234567890123456789");
    cli_unity_file(s_folder, "first/en.json", "{\"locale\": \"en\", \"messages\": {\"a\": \"one\"}}");
    cli_unity_file(s_folder, "first/de.json", "{\"locale\": \"de\", \"messages\": {\"a\": \"eins\"}}");
    cli_unity_file(s_folder, "first/readme.txt", "no catalog");
    cli_unity_file(s_folder, "second/en.json", "{\"messages\": {\"b\": \"two\"}}");
    cli_unity_file(s_folder, "rules/b.rrs", "bb");
    cli_unity_file(s_folder, "rules/a.rrs", "a");
    cli_unity_file(s_folder, "rules/.rrs", "no name");
    cli_unity_file(s_folder, "rules/a.txt", "another end");
}

void tearDown(void)
{
}

void test_a_bundler_has_no_messages_and_no_commands(void)
{
    TEST_ASSERT_NOT_NULL(bundler_messages());
    TEST_ASSERT_EQUAL_UINT(0u, bundler_messages_count());
    TEST_ASSERT_NOT_NULL(bundler_commands_json());
    TEST_ASSERT_EQUAL_UINT64(0ULL, bundler_commands_json_size());
}

void test_a_bundle_has_each_file_with_its_size(void)
{
    words_begun("toolchains.json");
    word_added("--files", 0);
    word_added("rules", 0);
    word_added(".rrs", 0);
    word_added("rules", 1);
    word_added("first", 1);
    word_added("out.c", 1);
    TEST_ASSERT_EQUAL_INT(0, bundled());
    char *const text = written();
    CLI_TEST_ASSERT_CONTAINS("#include \"develop/toolchains/toolchains.h\"\n", text);
    CLI_TEST_ASSERT_CONTAINS("static const unsigned char s_bundled_toolchains_json[] = {\n    0x7b, 0x7d,\n    0x00};",
                             text);
    CLI_TEST_ASSERT_CONTAINS("unsigned long long bundled_commands_json_size(void)\n{\n    return 3ull;\n}", text);
    CLI_TEST_ASSERT_CONTAINS("unsigned long long bundled_release_notes_size(void)\n{\n    return 29ull;\n}", text);
    // the files of a table go in the order of their names, and a file with no name before its end is none of them
    CLI_TEST_ASSERT_CONTAINS("{\n    {\"a\", s_bundled_rules_0, 1ull},\n    {\"b\", s_bundled_rules_1, 2ull},\n};",
                             text);
    CLI_TEST_ASSERT_CONTAINS("bundled_rules_count(void)\n{\n    return 2u;\n}", text);
    CLI_TEST_ASSERT_CONTAINS("    {\"de\", s_messages_text_0, 43ull},\n    {\"en\", s_messages_text_1, 42ull},\n",
                             text);
    CLI_TEST_ASSERT_CONTAINS("bundled_messages_count(void)\n{\n    return 2u;\n}", text);
    g_platform_guard->buf_release(text, g_platform_owner);
}

// the words of a bundle of the messages alone, from the folder `first` and then `second` where it is a name
static void messages_bundled(const char *first, const char *second)
{
    words_begun("");
    word_added(first, 1);
    if (second[0] != '\0')
    {
        word_added(second, 1);
    }
    word_added("out.c", 1);
}

// the words of a bundle with the table `rules` of the files of `folder` that end in `end`
static void table_bundled(const char *folder, const char *end)
{
    words_begun("");
    word_added("--files", 0);
    word_added("rules", 0);
    word_added(end, 0);
    word_added(folder, 1);
    word_added("first", 1);
    word_added("out.c", 1);
}

void test_a_program_with_no_toolchains_has_no_list_of_them(void)
{
    messages_bundled("first", "");
    TEST_ASSERT_EQUAL_INT(0, bundled());
    char *const text = written();
    CLI_TEST_ASSERT_NOT_CONTAINS("toolchains.h", text);
    CLI_TEST_ASSERT_NOT_CONTAINS("bundled_toolchains_json", text);
    g_platform_guard->buf_release(text, g_platform_owner);
}

void test_a_later_folder_joins_its_members(void)
{
    messages_bundled("first", "second");
    TEST_ASSERT_EQUAL_INT(0, bundled());
    char *const text = written();
    // {"messages": {"a": "eins"}} and {"messages": {"a": "one","b": "two"}}
    CLI_TEST_ASSERT_CONTAINS("{\"de\", s_messages_text_0, 27ull},\n    {\"en\", s_messages_text_1, 37ull},", text);
    g_platform_guard->buf_release(text, g_platform_owner);
}

void test_a_catalog_with_no_member_adds_nothing(void)
{
    cli_unity_file(s_folder, "second/en.json", "{\"messages\": { }}");
    messages_bundled("first", "second");
    TEST_ASSERT_EQUAL_INT(0, bundled());
    char *const text = written();
    CLI_TEST_ASSERT_CONTAINS("{\"en\", s_messages_text_1, 26ull},", text);
    g_platform_guard->buf_release(text, g_platform_owner);
}

void test_a_catalog_with_no_messages_stops_the_build(void)
{
    static const char *const s_catalogs[5] = {"{}", "{\"messages\"", "{\"messages\": {", "{\"messages\": {}",
                                              "no braces \"messages\""};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        cli_unity_file(s_folder, "first/en.json", s_catalogs[at]);
        messages_bundled("first", "");
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, bundled(), s_catalogs[at]);
    }
}

void test_messages_with_no_english_stop_the_build(void)
{
    messages_bundled("rules", "");
    TEST_ASSERT_EQUAL_INT(1, bundled());
}

void test_a_locale_past_its_bound_stops_the_build(void)
{
    char name[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < BUNDLE_LOCALES; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(name, sizeof(name));
        mmgr_line_put(&line, "first/l");
        mmgr_line_decimal(&line, at, 2u);
        mmgr_line_put(&line, ".json");
        TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
        cli_unity_file(s_folder, name, "{\"messages\": {}}");
    }
    messages_bundled("first", "");
    TEST_ASSERT_EQUAL_INT(1, bundled());
}

void test_a_tag_past_its_room_stops_the_build(void)
{
    char name[MESSAGES_TAG + 16];
    VerbaLinea line = mmgr_line_over(name, sizeof(name));
    mmgr_line_put(&line, "first/");
    for (unsigned int at = 0u; at < MESSAGES_TAG; at += 1u)
    {
        mmgr_line_ch(&line, 't');
    }
    mmgr_line_put(&line, ".json");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    cli_unity_file(s_folder, name, "{\"messages\": {}}");
    messages_bundled("first", "");
    TEST_ASSERT_EQUAL_INT(1, bundled());
}

void test_a_table_with_no_file_stops_the_build(void)
{
    table_bundled("rules", ".none");
    TEST_ASSERT_EQUAL_INT(1, bundled());
}

void test_a_name_past_its_room_stops_the_build(void)
{
    char name[BUNDLE_FILE_NAME + 16];
    VerbaLinea line = mmgr_line_over(name, sizeof(name));
    mmgr_line_put(&line, "rules/");
    for (unsigned int at = 0u; at < BUNDLE_FILE_NAME; at += 1u)
    {
        mmgr_line_ch(&line, 'n');
    }
    mmgr_line_put(&line, ".rrs");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    cli_unity_file(s_folder, name, "x");
    table_bundled("rules", ".rrs");
    TEST_ASSERT_EQUAL_INT(1, bundled());
}

void test_a_file_past_the_table_stops_the_build(void)
{
    char name[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < BUNDLE_FILES; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(name, sizeof(name));
        mmgr_line_put(&line, "rules/f");
        mmgr_line_decimal(&line, at, 2u);
        mmgr_line_put(&line, ".rrs");
        TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
        cli_unity_file(s_folder, name, "x");
    }
    table_bundled("rules", ".rrs");
    TEST_ASSERT_EQUAL_INT(1, bundled());
}

void test_words_of_another_count_are_refused(void)
{
    words_begun("");
    TEST_ASSERT_EQUAL_INT(2, bundled());
    word_added("out.c", 1);
    TEST_ASSERT_EQUAL_INT(2, bundled());
    for (unsigned int at = 0u; at <= BUNDLE_FOLDERS; at += 1u)
    {
        word_added("first", 1);
    }
    TEST_ASSERT_EQUAL_INT(2, bundled());
}

void test_a_file_that_is_not_there_stops_the_build(void)
{
    messages_bundled("first", "");
    for (int word = 2; word < 4; word += 1)
    {
        char *const kept = s_words[word];
        char none[] = "/no/such/file";
        s_words[word] = none;
        TEST_ASSERT_EQUAL_INT(1, bundled());
        s_words[word] = kept;
    }
    TEST_ASSERT_EQUAL_INT(0, bundled());
    // an output in a folder that is not there takes no byte
    words_begun("toolchains.json");
    word_added("first", 1);
    word_added("none/out.c", 1);
    TEST_ASSERT_EQUAL_INT(1, bundled());
}

void test_a_bundle_with_no_cell_stops_the_build(void)
{
    cli_unity_pool_filled(g_bundle_owner);
    const int bytes =
        bundle_bytes(&(BundleCfg){.bytes = (const unsigned char *)"x", .size = 1u, .name = "x", .written = s_folder});
    const int file = bundle_file(&(BundleCfg){.path_read = s_folder, .name = "x", .written = s_folder});
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(0, bytes);
    TEST_ASSERT_EQUAL_INT(0, file);
}

void test_an_array_goes_on_the_end_of_its_file_a_stage_at_a_time(void)
{
    static unsigned char s_bytes[20000];
    memor.set(&(MemoriaCfg){.dst = s_bytes, .val = 0xAB, .bytes = sizeof(s_bytes)});
    messages_bundled("first", "");
    TEST_ASSERT_EQUAL_INT(0, bundled());
    TEST_ASSERT_EQUAL_INT(1, bundle_array_appended(&(BundleCfg){.prefix = "s_array_",
                                                                .at = 7u,
                                                                .bytes = s_bytes,
                                                                .size = sizeof(s_bytes),
                                                                .written = s_words[s_count - 1]}));
    char *const text = written();
    CLI_TEST_ASSERT_CONTAINS("static const unsigned char s_array_7[] = {\n    0xab, 0xab,", text);
    CLI_TEST_ASSERT_CONTAINS(" 0xab,\n    0x00};\n\n", text);
    TEST_ASSERT_TRUE(CLI_UNITY_LENGTH(text) > (sizeof(s_bytes) * 6u));
    g_platform_guard->buf_release(text, g_platform_owner);
    TEST_ASSERT_EQUAL_INT(
        0, bundle_array_appended(&(BundleCfg){.prefix = "s_", .bytes = s_bytes, .size = 1u, .written = s_folder}));
}

// the folder `name` by a path of the same folder that has no room for the name of a file, into `out`
static void folder_deep(const char *name, char *out)
{
    const unsigned long long before = CLI_UNITY_LENGTH(s_folder) + 1ULL;
    VerbaLinea line = mmgr_line_over(out, PATH_MAX_LEN);
    mmgr_line_put(&line, name);
    while ((before + line.at + 4ULL) < PATH_MAX_LEN)
    {
        mmgr_line_put(&line, "/.");
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
}

void test_a_path_or_a_name_past_its_room_stops_the_build(void)
{
    static char s_deep[PATH_MAX_LEN];
    static char s_name[NAME_MAX_LEN];
    folder_deep("rules", s_deep);
    table_bundled(s_deep, ".rrs");
    TEST_ASSERT_EQUAL_INT(1, bundled());
    folder_deep("first", s_deep);
    messages_bundled(s_deep, "");
    TEST_ASSERT_EQUAL_INT(1, bundled());
    folder_deep("second", s_deep);
    messages_bundled("first", s_deep);
    TEST_ASSERT_EQUAL_INT(1, bundled());
    // a name of a table that has no room for the number of its array
    memor.set(&(MemoriaCfg){.dst = s_name, .val = 'n', .bytes = sizeof(s_name) - 1u});
    words_begun("");
    word_added("--files", 0);
    word_added(s_name, 0);
    word_added(".rrs", 0);
    word_added("rules", 1);
    word_added("first", 1);
    word_added("out.c", 1);
    TEST_ASSERT_EQUAL_INT(1, bundled());
}

#if defined(__linux__)
// a build that ends well has the members of both folders, and each other build stops
static int joined_run(void)
{
    static char s_text[64u * 1024u];
    if (bundled() != 0)
    {
        return 0;
    }
    const unsigned long long size =
        platform_file_sized_read(s_words[s_count - 1], (unsigned char *)s_text, sizeof(s_text) - 1u);
    if (size == PLATFORM_UNREAD)
    {
        return 1;
    }
    s_text[size] = '\0';
    return (cellul.find(&(CatenaFinitaCfg){.src = s_text,
                                           .cap = size,
                                           .other = "{\"en\", s_messages_text_1, 37ull}",
                                           .other_len = sizeof("{\"en\", s_messages_text_1, 37ull}") - 1u}) !=
            EMBED_NULL)
               ? 0
               : 2;
}
#endif

void test_each_cell_of_a_build_that_the_pool_refuses(void)
{
#if defined(__linux__)
    messages_bundled("first", "second");
    TEST_ASSERT_EQUAL_INT(0, bundled());
    TEST_ASSERT_EQUAL_INT(0, joined_run());
    cli_unity_takes_swept(g_bundle_owner, joined_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}
