// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_words.c: the words of a program that a query runs, one put after another (query_calls.h)
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "query_internal.h"
#include "query_calls.h"

void query_words_add(const QueryLoopsWordsWordsCfg *args)
{
    if (args->words_words_pointer->count < QUERY_WORDS_MAX)
    {
        args->words_words_pointer->word_text[args->words_words_pointer->count] = args->word_text;
        args->words_words_pointer->count += 1u;
    }
    args->words_words_pointer->word_text[args->words_words_pointer->count] = EMBED_NULL;
}

void query_words_text(const QueryLoopsWordsWordsTextCfg *args)
{
    static char (*s_texts)[QUERY_WORD_TEXT_MAX];
    static unsigned int s_next;
    if (s_texts == EMBED_NULL)
    {
        // The process takes the texts once and keeps them to its end: the persistent tier
        s_texts = g_platform_guard->persistent_buf_alloc((unsigned long long)QUERY_WORD_TEXTS * QUERY_WORD_TEXT_MAX,
                                                         g_query_owner);
    }
    if (s_texts == EMBED_NULL)
    {
        return;
    }
    char *const text = s_texts[s_next % QUERY_WORD_TEXTS];
    s_next += 1u;
    memor.cpy(&(MemoriaCfg){.dst = text,
                            .src = args->text,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1u});
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg,
               .words_words_pointer = args->words_words_pointer, .word_text = text);
}
