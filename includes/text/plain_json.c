// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plain_json.c: the walk that takes the comments and the last commas out of a JSON text (plain_json.h)
#include "plain_json.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "text.h"

// where the comment that starts at `at` ends, or `at` where none starts there. A comment that does not close takes the
// rest of the text
static unsigned long long plain_comment_end(const TextPlainJsonCfg *args, unsigned long long at)
{
    if (((args->size - at) < 2ULL) || (args->text[at] != '/'))
    {
        return at;
    }
    if (args->text[at + 1ULL] == '/')
    {
        return EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text, .at = at,
                          .size = args->size, .set = "\n");
    }
    if (args->text[at + 1ULL] != '*')
    {
        return at;
    }
    const unsigned long long closed = EMBED_CALL(text_at_size_first.to_pair, TextAtSizeFirstCfg, .text = args->text,
                                                 .at = at + 2ULL, .size = args->size, .first = '*', .second = '/');
    return (closed < args->size) ? (closed + 2ULL) : args->size;
}

// whether the comma at `at` is a last one: a `]` or a `}` comes after it, past white space and comments
static int plain_comma_last(const TextPlainJsonCfg *args, unsigned long long at)
{
    unsigned long long next = at + 1ULL;
    unsigned long long from = at;
    while (next != from)
    {
        from = next;
        next = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = args->text, .at = next,
                          .size = args->size, .set = TEXT_WHITE);
        next = plain_comment_end(args, next);
    }
    return (next < args->size) && ((args->text[next] == ']') || (args->text[next] == '}'));
}

void text_plain_json(const TextPlainJsonCfg *args)
{
    unsigned long long at = 0ULL;
    int in_string = 0;
    while (at < args->size)
    {
        const char character = args->text[at];
        const unsigned long long comment = in_string ? at : plain_comment_end(args, at);
        if (comment != at)
        {
            at = comment;
            continue;
        }
        if (in_string && (character == '\\') && ((at + 1ULL) < args->size))
        {
            // the character after a backslash ends no string
            mmgr_line_ch(args->plain, character);
            mmgr_line_ch(args->plain, args->text[at + 1ULL]);
            at += 2ULL;
            continue;
        }
        if (in_string || (character != ',') || !plain_comma_last(args, at))
        {
            mmgr_line_ch(args->plain, character);
        }
        in_string = (character == '"') ? !in_string : in_string;
        at += 1ULL;
    }
}
