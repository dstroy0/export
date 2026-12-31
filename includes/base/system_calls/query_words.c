// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_words.c: the words of a program that a query runs, one put after another (query_calls.h)
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "query_internal.h"
#include "query_calls.h"

// The list marked as broken, with its first word empty and a list of one word at least: 0
static int query_words_broken(QueryWords *words)
{
    words->broken = 1;
    words->count = (words->count != 0u) ? words->count : 1u;
    words->word_text[0] = "";
    words->word_text[words->count] = EMBED_NULL;
    return 0;
}

int query_words_add(const QueryLoopsWordsWordsCfg *args)
{
    QueryWords *const words = args->words_words_pointer;
    if ((words->broken != 0) || (words->count >= QUERY_WORDS_MAX))
    {
        return query_words_broken(words);
    }
    words->word_text[words->count] = args->word_text;
    words->count += 1u;
    words->word_text[words->count] = EMBED_NULL;
    return 1;
}

int query_words_text(const QueryLoopsWordsWordsTextCfg *args)
{
    static char (*s_texts)[QUERY_WORD_TEXT_MAX];
    static unsigned int s_next;
    if (s_texts == EMBED_NULL)
    {
        // The process takes the texts once and keeps them to its end: the persistent tier
        s_texts = g_platform_guard->persistent_buf_alloc((unsigned long long)QUERY_WORD_TEXTS * QUERY_WORD_TEXT_MAX,
                                                         g_query_owner);
    }
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = QUERY_WORD_TEXT_MAX});
    if ((s_texts == EMBED_NULL) || (length >= QUERY_WORD_TEXT_MAX))
    {
        return query_words_broken(args->words_words_pointer);
    }
    char *const text = s_texts[s_next % QUERY_WORD_TEXTS];
    s_next += 1u;
    memor.cpy(&(MemoriaCfg){.dst = text,
                            .src = args->text,
                            .bytes = length + 1u});
    return EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg,
                      .words_words_pointer = args->words_words_pointer, .word_text = text);
}
