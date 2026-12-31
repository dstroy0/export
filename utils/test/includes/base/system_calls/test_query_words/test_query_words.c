// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_words.c: the cases of the words of a program that a query runs (includes/base/system_calls/query_words.c). A
// word that does not go in must say so, as a program with a word less does another thing
#include "base/system_calls/query_calls.h"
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

void test_a_text_past_its_room_does_not_go_in(void)
{
    memor.set(&(MemoriaCfg){.dst = s_text, .val = 't', .bytes = QUERY_WORD_TEXT_MAX - 1u});
    TEST_ASSERT_EQUAL_INT(1, copied(s_text));
    TEST_ASSERT_EQUAL_STRING(s_text, s_words.word_text[0]);
    s_text[QUERY_WORD_TEXT_MAX - 1u] = 't';
    TEST_ASSERT_EQUAL_INT(0, copied(s_text));
    TEST_ASSERT_EQUAL_UINT(1u, s_words.count);
    TEST_ASSERT_NULL(s_words.word_text[1]);
}

void test_a_word_past_the_most_does_not_go_in(void)
{
    for (unsigned int at = 0u; at < QUERY_WORDS_MAX; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, added("w"));
    }
    TEST_ASSERT_EQUAL_INT(0, added("past"));
    TEST_ASSERT_EQUAL_INT(0, copied("past"));
    TEST_ASSERT_EQUAL_UINT(QUERY_WORDS_MAX, s_words.count);
    TEST_ASSERT_NULL(s_words.word_text[QUERY_WORDS_MAX]);
}

void test_the_link_of_an_engine_says_where_a_word_is_not_there(void)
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
}
