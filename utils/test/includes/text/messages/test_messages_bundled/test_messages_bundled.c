// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_messages_bundled.c: the cases of the catalogs that come with a program (includes/text/messages/messages.c). The
// suite includes the source, and gives it catalogs, a path of the program and a locale of the system of its own. Thus
// the names of its calls take other names here. Each case starts with a catalog that no call read yet
#include "platform/platform.h"
#include "platform/platform_pool.h"

static embed_word program_path_given(char *path, embed_word room);
static unsigned long long system_locale_given(char *tag, unsigned long long room);

#define command_line_message bundled_message
#define command_line_message_put bundled_message_put
#define messages_locale bundled_locale
#define messages_tag bundled_tag
#define bundled_messages bundled_catalogs
#define bundled_messages_count bundled_catalogs_count
#define platform_program_path program_path_given
#define platform_locale system_locale_given
#include "text/messages/messages.c"
#undef command_line_message
#undef command_line_message_put
#undef messages_locale
#undef messages_tag
#undef bundled_messages
#undef bundled_messages_count
#undef platform_program_path
#undef platform_locale
#include "utils/test/support/suite.h"

static char s_folder[PATH_MAX_LEN];
static char s_program[PATH_MAX_LEN];
static char s_why[512];
static const char *s_system;

// one catalog of the program, with its text and the bytes of it
#define CATALOG(tag_, text_)                                                                                           \
    {                                                                                                                  \
        (tag_), (const unsigned char *)(text_), sizeof(text_) - 1u                                                     \
    }
static const MessagesBundled s_catalogs[4] = {
    CATALOG("de", "{\"messages\": {\"a\": \"eins\"}}"),
    CATALOG("en", "{\"messages\": {\"a\": \"one\", \"b\": \"two\", \"c\": \"three\"}}"),
    CATALOG("fr", "{\"messages\": {\"a\": "),
    CATALOG("pt", "{\"messages\": {\"a\": \"um\"}}"),
};
static unsigned int s_count;

const MessagesBundled *bundled_catalogs(void)
{
    return s_catalogs;
}

unsigned int bundled_catalogs_count(void)
{
    return s_count;
}

static embed_word program_path_given(char *path, embed_word room)
{
    const embed_word length = CLI_UNITY_LENGTH(s_program);
    TEST_ASSERT_TRUE(length < room);
    memor.cpy(&(MemoriaCfg){.dst = path, .src = s_program, .bytes = length + 1u});
    return length;
}

static unsigned long long system_locale_given(char *tag, unsigned long long room)
{
    const unsigned long long length = CLI_UNITY_LENGTH(s_system);
    TEST_ASSERT_TRUE(length < room);
    memor.cpy(&(MemoriaCfg){.dst = tag, .src = s_system, .bytes = (embed_word)length + 1u});
    return length;
}

// the file `name` of the folder of catalogs beside the program, with `text`
static void file_beside(const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, "messages/");
    mmgr_line_put(&line, name);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    cli_unity_file(s_folder, path, text);
}

// the locale `tag` taken: 1, or 0 with the reason in s_why
static int taken(const char *tag)
{
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    s_why[0] = '\0';
    const int read = bundled_locale(&(MessageCfg){.tag = tag, .err_msg = &why});
    (void)mmgr_line_finish(&why);
    return read;
}

// the texts of the three messages are these
static void texts_are(const char *first, const char *second, const char *third)
{
    TEST_ASSERT_EQUAL_STRING(first, bundled_message("a"));
    TEST_ASSERT_EQUAL_STRING(second, bundled_message("b"));
    TEST_ASSERT_EQUAL_STRING(third, bundled_message("c"));
}

void setUp(void)
{
    char messages[PATH_MAX_LEN];
    cli_unity_begun();
    cli_unity_folder("messages_bundled", s_folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "messages", .joined = messages);
    TEST_ASSERT_TRUE(platform_folder_made(messages));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "program", .joined = s_program);
    s_system = "";
    s_count = 4u;
    // no call read a catalog yet
    memor.set(&(MemoriaCfg){.dst = &s_messages, .val = 0, .bytes = EMBED_SIZEOF(s_messages)});
    s_messages.english = MESSAGES_NONE;
    EMBED_ATOMIC_STORE(&s_messages.taken, MESSAGES_NONE);
}

void tearDown(void)
{
}

void test_a_program_with_no_english_says_so_and_shows_each_id(void)
{
    s_count = 1u;
    TEST_ASSERT_EQUAL_INT(0, taken("de"));
    CLI_TEST_ASSERT_CONTAINS("no message catalog en.json", s_why);
    texts_are("a", "b", "c");
    TEST_ASSERT_EQUAL_STRING("en", bundled_tag());
}

void test_a_file_beside_the_program_adds_to_the_catalog_of_its_locale(void)
{
    file_beside("DE.json", "{\"messages\": {\"b\": \"zwei\"}}");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("de"), s_why);
    texts_are("eins", "zwei", "three");
    TEST_ASSERT_EQUAL_STRING("DE", bundled_tag());
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("en"), s_why);
    texts_are("one", "two", "three");
}

void test_a_catalog_of_the_program_that_finds_no_memory_reads_at_the_next_take(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("en"), s_why);
    cli_unity_pool_filled(g_checks_owner);
    const int read = taken("de");
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(0, read);
    CLI_TEST_ASSERT_CONTAINS("Not enough memory", s_why);
    texts_are("one", "two", "three");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("de"), s_why);
    texts_are("eins", "two", "three");
}

void test_a_catalog_of_the_program_with_a_fault_says_so_at_each_take(void)
{
    // the file beside the program waits for the catalog that comes before it
    file_beside("fr.json", "{\"messages\": {\"b\": \"deux\"}}");
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, taken("fr"));
        CLI_TEST_ASSERT_CONTAINS("not valid JSON", s_why);
        texts_are("one", "two", "three");
    }
}

void test_a_file_with_a_fault_leaves_the_texts_of_the_program_until_it_reads(void)
{
    file_beside("pt.json", "{\"messages\": ");
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, taken("pt-BR"));
        CLI_TEST_ASSERT_CONTAINS("not valid JSON", s_why);
        texts_are("um", "two", "three");
    }
    file_beside("pt.json", "{\"messages\": {\"b\": \"dois\"}}");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("pt-BR"), s_why);
    texts_are("um", "dois", "three");
}

void test_a_program_that_finds_no_folder_has_its_own_catalogs(void)
{
    static const char *const s_paths[2] = {"", "program"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        // a program with no path, and one whose path names no folder. The file is in the folder that neither knows
        setUp();
        file_beside("de.json", "{\"messages\": {\"b\": \"zwei\"}}");
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_program, .src = s_paths[at], .cap = sizeof(s_program)});
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("de"), s_why);
        texts_are("eins", "two", "three");
    }
    // a path with no room for the name of the folder
    setUp();
    memor.set(&(MemoriaCfg){.dst = s_program, .val = 'p', .bytes = sizeof(s_program) - 2u});
    s_program[sizeof(s_program) - 2u] = '\0';
    s_program[sizeof(s_program) - 4u] = '/';
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("de"), s_why);
    texts_are("eins", "two", "three");
}

void test_the_locale_of_the_system_is_english_where_the_system_gives_none(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken("system"), s_why);
    TEST_ASSERT_EQUAL_STRING("en", bundled_tag());
    s_system = "de-AT";
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, taken(EMBED_NULL), s_why);
    TEST_ASSERT_EQUAL_STRING("de", bundled_tag());
    texts_are("eins", "two", "three");
}
