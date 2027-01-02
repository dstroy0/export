// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_words.c: the cases of the words of a program that a query runs (includes/base/system_calls/query_words.c). A
// word that does not go in breaks its list, and no program starts from a broken list
#include "base/system_calls/command_line_base.h"
#include "base/system_calls/query_calls.h"
#include "platform/platform_internal.h"
#include "utils/test/support/suite.h"

static QueryWords s_words;
static char s_text[QUERY_WORD_TEXT_MAX + 1u];

static int added(const char *word)
{
    return query_words_add(&(QueryLoopsWordsWordsCfg){.words_words_pointer = &s_words, .word_text = word});
}

static int copied(const char *text)
{
    return query_words_text(&(QueryLoopsWordsWordsTextCfg){.words_words_pointer = &s_words, .text = text});
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
    memor.set(&(MemoriaCfg){.dst = s_text, .val = 0, .bytes = sizeof(s_text)});
}

void tearDown(void)
{
}

void test_a_copy_stays_as_its_text_changes(void)
{
    char text[] = "-one";
    TEST_ASSERT_EQUAL_INT(1, added("program"));
    TEST_ASSERT_EQUAL_INT(1, copied(text));
    text[1] = 'X';
    TEST_ASSERT_EQUAL_INT(1, copied(text));
    TEST_ASSERT_EQUAL_UINT(3u, s_words.count);
    TEST_ASSERT_EQUAL_STRING("program", s_words.word_text[0]);
    TEST_ASSERT_EQUAL_STRING("-one", s_words.word_text[1]);
    TEST_ASSERT_EQUAL_STRING("-Xne", s_words.word_text[2]);
    TEST_ASSERT_NULL(s_words.word_text[3]);
}

// the list is broken: it takes no more words, and its words name no program
static void broken_is(unsigned int count)
{
    TEST_ASSERT_EQUAL_INT(1, s_words.broken);
    TEST_ASSERT_EQUAL_INT(0, added("more"));
    TEST_ASSERT_EQUAL_INT(0, copied("more"));
    TEST_ASSERT_EQUAL_UINT(count, s_words.count);
    TEST_ASSERT_EQUAL_STRING("", s_words.word_text[0]);
    TEST_ASSERT_NULL(s_words.word_text[count]);
}

void test_a_text_past_its_room_breaks_the_list(void)
{
    memor.set(&(MemoriaCfg){.dst = s_text, .val = 't', .bytes = QUERY_WORD_TEXT_MAX - 1u});
    TEST_ASSERT_EQUAL_INT(1, copied(s_text));
    TEST_ASSERT_EQUAL_STRING(s_text, s_words.word_text[0]);
    TEST_ASSERT_EQUAL_INT(0, s_words.broken);
    s_text[QUERY_WORD_TEXT_MAX - 1u] = 't';
    TEST_ASSERT_EQUAL_INT(0, copied(s_text));
    broken_is(1u);
    // the first word of a list can be the one that does not go in
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
    TEST_ASSERT_EQUAL_INT(0, copied(s_text));
    broken_is(1u);
    // a list that starts again takes words again
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
    TEST_ASSERT_EQUAL_INT(1, added("program"));
    TEST_ASSERT_EQUAL_INT(0, s_words.broken);
}

void test_a_word_past_the_most_breaks_the_list(void)
{
    for (unsigned int at = 0u; at < QUERY_WORDS_MAX; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, added("w"));
    }
    TEST_ASSERT_EQUAL_INT(0, s_words.broken);
    TEST_ASSERT_EQUAL_INT(0, added("past"));
    broken_is(QUERY_WORDS_MAX);
}

void test_the_link_of_an_engine_breaks_a_list_with_no_room_for_it(void)
{
    static const char *s_objects[] = {"one.obj", "two.obj"};
    const QueryNvccCtx link = {.words = &s_words, .engine = "engine", .objects = s_objects, .count = 2u};
    TEST_ASSERT_EQUAL_INT(1, query_engine_link(&link));
    TEST_ASSERT_TRUE(s_words.count >= 2u);
    while (s_words.count < QUERY_WORDS_MAX - 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, added("w"));
    }
    TEST_ASSERT_EQUAL_INT(0, query_engine_link(&link));
    TEST_ASSERT_EQUAL_INT(1, s_words.broken);
}

// a program that ends with the code 3, in a list with `more` words that it does not read
static void program_put(unsigned int more)
{
#if defined(_WIN32)
    static const char *const s_program[] = {"cmd.exe", "/c", "exit 3", "&rem"};
#else
    static const char *const s_program[] = {"/bin/sh", "-c", "exit 3", "sh"};
#endif
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
    for (unsigned int at = 0u; at < (sizeof(s_program) / sizeof(s_program[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, added(s_program[at]));
    }
    for (unsigned int at = 0u; at < more; at += 1u)
    {
        (void)added("w");
    }
}

// the start of `words` through each call that starts a program: each one refuses, and says why where it can
static void no_start(const char *const *words)
{
    char why[256];
    PlatformProgram program;
    VerbaLinea line = mmgr_line_over(why, sizeof(why));
    TEST_ASSERT_EQUAL_INT(0, query_process_start(&(QueryStartedCtx){.started = &program, .words = words, .err_msg = &line}));
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(PLATFORM_WORDS_BROKEN, why);
    TEST_ASSERT_EQUAL_INT64(-1LL, query_process_wait(&(QueryProcessCtx){.process_out = &program}));
    // a caller that takes no reason gets the same answer
    TEST_ASSERT_EQUAL_INT(0, query_process_start(&(QueryStartedCtx){.started = &program, .words = words}));
    long long code = 77LL;
    line = mmgr_line_over(why, sizeof(why));
    TEST_ASSERT_EQUAL_INT(0, platform_program_shared(&(PlatformStart){.words = words, .err_msg = &line}, &code));
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(PLATFORM_WORDS_BROKEN, why);
    TEST_ASSERT_EQUAL_INT64(77LL, code);
#if defined(_WIN32)
    TEST_ASSERT_EQUAL_INT(-1, (int)platform_program_run(words, "NUL"));
#else
    TEST_ASSERT_EQUAL_INT(-1, (int)platform_program_run(words, "/dev/null"));
#endif
}

void test_a_list_with_one_word_too_many_starts_no_program_and_says_why(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    // the list with each place in use starts
    PlatformProgram program;
    program_put(QUERY_WORDS_MAX - 4u);
    TEST_ASSERT_EQUAL_UINT(QUERY_WORDS_MAX, s_words.count);
    TEST_ASSERT_EQUAL_INT(1, query_process_start(&(QueryStartedCtx){.started = &program, .words = s_words.word_text}));
    TEST_ASSERT_EQUAL_INT64(3LL, query_process_wait(&(QueryProcessCtx){.process_out = &program}));
    // one word more, and the list starts nothing. A copy of its words starts nothing too
    program_put(QUERY_WORDS_MAX - 3u);
    no_start(s_words.word_text);
    const char *copy[QUERY_WORDS_MAX + 1u];
    memor.cpy(&(MemoriaCfg){.dst = copy, .src = s_words.word_text, .bytes = (s_words.count + 1u) * sizeof(copy[0])});
    no_start(copy);
}

void test_a_list_with_no_word_starts_no_program(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    no_start(s_words.word_text);
}

void test_the_words_of_a_command_go_in_until_one_does_not_fit(void)
{
    static Words s_command;
    memor.set(&(MemoriaCfg){.dst = &s_command, .val = 0, .bytes = sizeof(s_command)});
    WordsWordsCtx word = {.words_words_pointer = &s_command, .word_text = "program"};
    command_line_words_append(&word);
    word.word_text = "";
    command_line_words_append(&word);
    TEST_ASSERT_EQUAL_UINT(2u, s_command.count);
    TEST_ASSERT_EQUAL_STRING("program", s_command.word_text[0]);
    TEST_ASSERT_EQUAL_STRING("", s_command.word_text[1]);
    TEST_ASSERT_NULL(s_command.word_text[2]);
    // the list takes its most words, and none after them
    word.word_text = "w";
    for (unsigned int at = 2u; at < WORDS_MAX; at += 1u)
    {
        command_line_words_append(&word);
    }
    TEST_ASSERT_EQUAL_UINT(WORDS_MAX, s_command.count);
    TEST_ASSERT_FALSE(s_command.full);
    command_line_words_append(&word);
    TEST_ASSERT_TRUE(s_command.full);
    TEST_ASSERT_EQUAL_UINT(WORDS_MAX, s_command.count);
    TEST_ASSERT_NULL(s_command.word_text[WORDS_MAX]);
    // a word that fills the text to its last byte goes in, and a byte more does not
    static char s_long[WORDS_TEXT + 1u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'x', .bytes = WORDS_TEXT});
    for (unsigned int longer = 0u; longer < 2u; longer += 1u)
    {
        memor.set(&(MemoriaCfg){.dst = &s_command, .val = 0, .bytes = sizeof(s_command)});
        word.word_text = "one";
        command_line_words_append(&word);
        // the first word takes 4 bytes, and the long one has a 0 after it
        s_long[WORDS_TEXT - 5u] = (longer != 0u) ? 'x' : '\0';
        s_long[WORDS_TEXT - 4u] = '\0';
        word.word_text = s_long;
        command_line_words_append(&word);
        TEST_ASSERT_EQUAL_INT((int)longer, s_command.full);
        TEST_ASSERT_EQUAL_UINT(2u - longer, s_command.count);
    }
}

void test_the_time_of_a_query_is_that_of_the_system(void)
{
    const unsigned long long before = platform_epoch_microseconds() / 1000000ULL;
    const unsigned long long now = query_now();
    TEST_ASSERT_TRUE((now >= before) && (now <= ((platform_epoch_microseconds() / 1000000ULL))));
}
