// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_messages.c: the cases of the catalog of the messages (includes/text/messages/messages.c). The process reads its
// catalogs once. Thus the cases run in their order, and the first of them puts its files beside the program before any
// read
#include "platform/owners.h"
#include "text/messages/messages.h"
#include "text/text.h"
#include "utils/test/support/suite.h"

static char s_beside[PATH_MAX_LEN];
static char s_why[512];

// the files that the suite puts in the folder messages beside its program
static const char *const s_files[][2] = {
    {"en.json", "{\"messages\": {\"settings.file-not-found\": \"{file}: changed\"}}"},
    {"xx.json",
     "{\"messages\": {\"settings.file-not-found\": \"xx {file} {count} {none} {open\", \"none.of.these\": \"x\", "
     "\"settings.file-not-object\": 5}}"},
    {"XY-ab.json", "{\"messages\": {\"settings.file-not-found\": \"xy\"}}"},
    {"yy.json", "{\"messages\": "},
    {"zz.json", "{\"texts\": {}}"},
    {"a-tag-past-its-bound.json", "{}"},
    {".json", "{}"},
    {"notes.txt", "{}"},
};
#define FILES (sizeof(s_files) / sizeof(s_files[0]))

static void beside_found(void)
{
    char program[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(platform_program_path(program, sizeof(program)) != 0u);
    const unsigned long long folder = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = program,
                                                 .at = CLI_UNITY_LENGTH(program), .set = "/\\");
    VerbaLinea line = mmgr_line_over(s_beside, sizeof(s_beside));
    mmgr_line_put_n(&line, program, (embed_word)folder);
    mmgr_line_put(&line, "messages");
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
}

static void path_beside(const char *name, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_beside);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
}

// the locale `tag` taken: 1, or 0 with the reason in s_why
static int taken(const char *tag)
{
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    const int read = messages_locale(&(MessageCfg){.tag = tag, .err_msg = &why});
    (void)mmgr_line_finish(&why);
    return read;
}

static int why_has(const char *part)
{
    return cellul.find(&(CatenaFinitaCfg){.src = s_why, .cap = sizeof(s_why), .other = part, .other_cap = 64u}) !=
           EMBED_NULL;
}

void setUp(void)
{
}

void tearDown(void)
{
}

#if defined(__linux__)
// a locale with a file beside the program read for the first time. Each read shows a text, its English one or its ID
static int swept_run(void)
{
    const int read = taken("xx");
    const char *const text = command_line_message("settings.file-unreadable");
    const int english = cellul.eq(&(CatenaFinitaCfg){.src = text, .other = "{file}: cannot read the file", .cap = 64u});
    const int shown =
        english || cellul.eq(&(CatenaFinitaCfg){.src = text, .other = "settings.file-unreadable", .cap = 64u});
    return !shown ? 1 : ((read && !english) ? 2 : ((!read && (s_why[0] == '\0')) ? 3 : 0));
}
#endif

#if defined(__linux__)
// the files of a folder with more catalogs than the table has places for, each with one text
#define CATALOGS_MANY 300u

// one of the many: its tag has more bytes than a word, so that its lower case takes two
static void many_named(unsigned int at, char *name, unsigned long long capacity)
{
    VerbaLinea line = mmgr_line_over(name, capacity);
    mmgr_line_put(&line, "Mm-Variant");
    mmgr_line_decimal(&line, at, 2u);
    mmgr_line_put(&line, ".json");
    (void)mmgr_line_finish(&line);
}

// The first read of a folder of many catalogs. One of them has no object of texts, and a folder has a name that ends as
// the name of a catalog does. Each locale of the folder gives its own text or English, and never another text
static int child_many_catalogs(void)
{
    unsigned int own = 0u;
    for (unsigned int at = 0u; at < CATALOGS_MANY; at += 1u)
    {
        char tag[32];
        many_named(at, tag, sizeof(tag));
        // the tag is the name with no end, in the other case
        tag[CLI_UNITY_LENGTH(tag) - 5u] = '\0';
        tag[0] = 'm';
        tag[1] = 'M';
        if (!taken(tag))
        {
            return 1;
        }
        const char *const text = command_line_message("settings.file-not-found");
        const int is_own = cellul.eq(&(CatenaFinitaCfg){.src = text, .other = "many", .cap = 32u});
        const int english = cellul.eq(&(CatenaFinitaCfg){.src = messages_tag(), .other = "en", .cap = 8u});
        if (!is_own && !english)
        {
            return 2;
        }
        own += is_own ? 1u : 0u;
    }
    // a folder of 200 catalogs has a place for each of them
    if ((own < 200u) || (own == CATALOGS_MANY))
    {
        return 3;
    }
    // a catalog whose texts are a number has none of its own
    (void)taken("nn");
    return cellul.eq(&(CatenaFinitaCfg){.src = command_line_message("settings.file-unreadable"),
                                        .other = "{file}: cannot read the file",
                                        .cap = 64u})
               ? 0
               : 4;
}
#endif

void test_a_folder_with_more_catalogs_than_places_gives_those_that_fit(void)
{
#if defined(__linux__)
    char path[PATH_MAX_LEN];
    char name[32];
    static const char s_many[] = "{\"messages\": {\"settings.file-not-found\": \"many\"}}";
    beside_found();
    (void)platform_folder_made(s_beside);
    for (unsigned int at = 0u; at < CATALOGS_MANY; at += 1u)
    {
        many_named(at, name, sizeof(name));
        path_beside(name, path);
        TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, s_many, sizeof(s_many) - 1u));
    }
    char folder[PATH_MAX_LEN];
    char number[PATH_MAX_LEN];
    path_beside("ff.json", folder);
    path_beside("nn.json", number);
    TEST_ASSERT_TRUE(platform_folder_made(folder));
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(number, "{\"messages\": 5}", 15ULL));
    const int answer = cli_unity_refused(EMBED_NULL, 0u, child_many_catalogs);
    // the files go before the judge, as the other cases have their own
    for (unsigned int at = 0u; at < CATALOGS_MANY; at += 1u)
    {
        many_named(at, name, sizeof(name));
        path_beside(name, path);
        TEST_ASSERT_EQUAL_INT(1, platform_file_removed(path));
    }
    TEST_ASSERT_EQUAL_INT(1, platform_file_removed(number));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = folder));
    TEST_ASSERT_EQUAL_INT(0, answer);
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

#if defined(__linux__)
// 1 where the program shows `wanted` for the message `id`
static int shows(const char *id, const char *wanted)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = command_line_message(id), .other = wanted, .cap = 64u});
}

// a locale taken with no memory, and then again with memory
static int child_taken_again(void)
{
    if (!taken("en"))
    {
        return 1;
    }
    cli_unity_pool_filled(g_checks_owner);
    const int read = taken("xx");
    cli_unity_pool_emptied();
    if (read || !why_has("Not enough memory") || !shows("settings.file-not-found", "{file}: file not found"))
    {
        return 2;
    }
    if (!taken("xx") || !shows("settings.file-not-found", "xx {file} {count} {none} {open"))
    {
        return 3;
    }
    // a locale that is whole takes no memory
    cli_unity_pool_filled(g_checks_owner);
    const int again = taken("en") && taken("xx");
    cli_unity_pool_emptied();
    return again ? 0 : 4;
}

// an English file with a fault, which another program then corrects
static int child_english_corrected(void)
{
    char path[PATH_MAX_LEN];
    path_beside("en.json", path);
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        if (taken("en") || !why_has("not valid JSON") || !shows("settings.file-not-found", "{file}: file not found"))
        {
            return 1;
        }
    }
    if (!platform_file_written(path, s_files[0][1], CLI_UNITY_LENGTH(s_files[0][1])) || !taken("en"))
    {
        return 2;
    }
    return shows("settings.file-not-found", "{file}: changed") ? 0 : 3;
}
#endif

void test_a_catalog_that_did_not_read_reads_at_the_next_take(void)
{
#if defined(__linux__)
    char path[PATH_MAX_LEN];
    cli_unity_begun();
    beside_found();
    (void)platform_folder_made(s_beside);
    path_beside(s_files[1][0], path);
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, s_files[1][1], CLI_UNITY_LENGTH(s_files[1][1])));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_taken_again));
    path_beside("en.json", path);
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, "{\"messages\": ", 13ULL));
    const int corrected = cli_unity_refused(EMBED_NULL, 0u, child_english_corrected);
    TEST_ASSERT_EQUAL_INT(1, platform_file_removed(path));
    TEST_ASSERT_EQUAL_INT(0, corrected);
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

void test_a_first_read_that_the_pool_refuses_says_why(void)
{
#if defined(__linux__)
    cli_unity_begun();
    beside_found();
    (void)platform_folder_made(s_beside);
    char path[PATH_MAX_LEN];
    path_beside(s_files[1][0], path);
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, s_files[1][1], CLI_UNITY_LENGTH(s_files[1][1])));
    cli_unity_takes_swept_apart(swept_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_a_read_with_no_memory_says_so_and_a_later_one_reads(void)
{
    beside_found();
    (void)platform_folder_made(s_beside);
    for (unsigned int at = 0u; at < FILES; at += 1u)
    {
        char path[PATH_MAX_LEN];
        path_beside(s_files[at][0], path);
        TEST_ASSERT_EQUAL_INT(1, platform_file_written(path, s_files[at][1], CLI_UNITY_LENGTH(s_files[at][1])));
    }
    // a catalog that goes away after the program listed it
    char gone[PATH_MAX_LEN];
    path_beside("ww.json", gone);
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(gone, "{}", 2ULL));
    cli_unity_pool_filled(g_checks_owner);
    const int read = taken("en");
    const char *const text = command_line_message("settings.file-not-found");
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(0, read);
    TEST_ASSERT_TRUE_MESSAGE(why_has("Not enough memory"), s_why);
    // a text that no catalog has yet shows its ID
    TEST_ASSERT_EQUAL_STRING("settings.file-not-found", text);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("en"), s_why);
    TEST_ASSERT_EQUAL_INT(1, platform_file_removed(gone));
}

void test_the_file_beside_the_program_changes_the_english_texts(void)
{
    TEST_ASSERT_EQUAL_STRING("en", messages_tag());
    TEST_ASSERT_EQUAL_STRING("{file}: changed", command_line_message("settings.file-not-found"));
    TEST_ASSERT_EQUAL_STRING("{file}: cannot read the file", command_line_message("settings.file-unreadable"));
    TEST_ASSERT_EQUAL_STRING("none.of.these", command_line_message("none.of.these"));
}

void test_a_locale_takes_its_texts_and_english_for_the_rest(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("xx"), s_why);
    TEST_ASSERT_EQUAL_STRING("xx", messages_tag());
    TEST_ASSERT_EQUAL_STRING("xx {file} {count} {none} {open", command_line_message("settings.file-not-found"));
    TEST_ASSERT_EQUAL_STRING("{file}: cannot read the file", command_line_message("settings.file-unreadable"));
    TEST_ASSERT_EQUAL_STRING("none.of.these", command_line_message("none.of.these"));
    // the tag in another case, and with a region that no catalog has
    TEST_ASSERT_EQUAL_INT(1, taken("en"));
    TEST_ASSERT_EQUAL_INT(1, taken("XX-de"));
    TEST_ASSERT_EQUAL_STRING("xx", messages_tag());
    TEST_ASSERT_EQUAL_INT(1, taken("xy-AB"));
    TEST_ASSERT_EQUAL_STRING("XY-ab", messages_tag());
    TEST_ASSERT_EQUAL_STRING("xy", command_line_message("settings.file-not-found"));
}

void test_a_tag_with_no_catalog_is_english_and_the_system_gives_one(void)
{
    TEST_ASSERT_EQUAL_INT(1, taken("qq"));
    TEST_ASSERT_EQUAL_STRING("en", messages_tag());
    TEST_ASSERT_EQUAL_INT(1, taken("a-tag-past-its-bound"));
    TEST_ASSERT_EQUAL_STRING("en", messages_tag());
    TEST_ASSERT_EQUAL_INT(1, taken("system"));
    TEST_ASSERT_EQUAL_INT(1, taken(EMBED_NULL));
    TEST_ASSERT_TRUE(messages_tag()[0] != '\0');
}

void test_a_catalog_that_does_not_read_says_why_and_leaves_english(void)
{
    TEST_ASSERT_EQUAL_INT(0, taken("yy"));
    TEST_ASSERT_TRUE_MESSAGE(why_has("not valid JSON"), s_why);
    TEST_ASSERT_EQUAL_STRING("{file}: cannot read the file", command_line_message("settings.file-unreadable"));
    // the catalog that went away
    TEST_ASSERT_EQUAL_INT(0, taken("ww"));
    TEST_ASSERT_TRUE_MESSAGE(why_has("ww.json"), s_why);
    TEST_ASSERT_EQUAL_STRING("{file}: cannot read the file", command_line_message("settings.file-unreadable"));
    // a file with no messages has no text of its own
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("zz"), s_why);
    TEST_ASSERT_EQUAL_STRING("{file}: cannot read the file", command_line_message("settings.file-unreadable"));
}

void test_each_name_in_braces_takes_its_value_and_others_stay(void)
{
    static const char *const s_names[] = {"other", "file"};
    static const char *const s_values[] = {"o", "a/file"};
    static const unsigned long long s_sizes[] = {MESSAGE_WHOLE, 1ULL};
    static const char *const s_number_names[] = {"count"};
    static const unsigned long long s_numbers[] = {42ULL};
    char text[128];
    TEST_ASSERT_EQUAL_INT(1, taken("xx"));
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    MessageCfg put = {.id = "settings.file-not-found",
                      .out = &line,
                      .names = s_names,
                      .values = s_values,
                      .count = 2u,
                      .number_names = s_number_names,
                      .numbers = s_numbers,
                      .number_count = 1u};
    command_line_message_put(&put);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING("xx a/file 42 {none} {open", text);
    line = mmgr_line_over(text, sizeof(text));
    put.sizes = s_sizes;
    command_line_message_put(&put);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING("xx a 42 {none} {open", text);
    // a text with no brace in it, and one that ends with its value
    line = mmgr_line_over(text, sizeof(text));
    TEST_ASSERT_EQUAL_INT(1, taken("xy-ab"));
    command_line_message_put(&put);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING("xy", text);
    // the files go, as another suite has its program in this folder too
    for (unsigned int at = 0u; at < FILES; at += 1u)
    {
        char path[PATH_MAX_LEN];
        path_beside(s_files[at][0], path);
        TEST_ASSERT_EQUAL_INT(1, platform_file_removed(path));
    }
}
