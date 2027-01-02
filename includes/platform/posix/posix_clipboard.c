// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_clipboard.c: the clipboard of the system on the POSIX systems. The pages of the UTF-16 units that a copy
// takes and a paste opens. After them, the text as UTF-8 that the clipboard of the system takes. The clipboard itself
// is the system's (linux/linux_clipboard.c, macos/macos_clipboard.c)
#include "base/callback_cfg/callback_cfg.h"
#include "base/system_calls/system_calls.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/clipboard_units.h"
#include "platform/platform_services.h"
#include "platform/posix/posix_desktop.h"
#include "platform/posix/posix_systems.h"
#include "text/text.h"

#if !defined(_WIN32) && POSIX_HAS_DESKTOP

// The pages that units_take takes from the system, EMBED_NULL where none are out. They hold the UTF-16 units read into
// them, how many they hold and how many a write put in. After the units comes the same text as UTF-8, the form the
// system's clipboard takes, EMBED_NULL until units_put makes it, and its bytes. The pages that units_open takes for a
// text the clipboard holds: the text as UTF-8 and after it as UTF-16 units. One thread at a time uses each
static unsigned char *s_units_pages;
static unsigned long long s_units_pages_size;
static unsigned short *s_units;
static unsigned long long s_units_capacity;
static unsigned long long s_units_at;
static char *s_units_text;
static unsigned long long s_units_text_size;
static unsigned char *s_held_pages;
static unsigned long long s_held_pages_size;
// the max bytes of a text the clipboard holds that a paste reads; the system commits only the pages the text fills
#define CLIPBOARD_PASTE_BYTES (64ULL * 1024ULL * 1024ULL)

// the pages units_take took given back to the system; on X11 the clipboard lets go of the text it served from them
void clipboard_units_pages_free(void)
{
    clipboard_units_released();
    if (s_units_pages != EMBED_NULL)
    {
        platform_pages_released(s_units_pages, s_units_pages_size);
    }
    s_units_pages = EMBED_NULL;
    s_units_pages_size = 0ULL;
    s_units = EMBED_NULL;
    s_units_capacity = 0ULL;
    s_units_at = 0ULL;
    s_units_text = EMBED_NULL;
    s_units_text_size = 0ULL;
}

const char *clipboard_units_text(unsigned long long *size_out)
{
    if (size_out != EMBED_NULL)
    {
        *size_out = s_units_text_size;
    }
    return s_units_text;
}

void clipboard_units_text_clear(void)
{
    s_units_text = EMBED_NULL;
}

int clipboard_units_take(const ClipboardUnitsCtx *args)
{
    clipboard_units_pages_free();
    s_units_capacity = args->count + args->breaks;
    // a UTF-16 unit makes at most 3 bytes of UTF-8, and the UTF-8 text follows the units in the same pages
    s_units_pages_size = (s_units_capacity * EMBED_SIZEOF(*s_units)) + (3ULL * s_units_capacity) + 1ULL;
    s_units_pages = platform_pages_mapped(s_units_pages_size);
    // the system's pages start on a page's boundary, which holds a unit
    s_units = (unsigned short *)(void *)s_units_pages;
    if (s_units_pages == EMBED_NULL)
    {
        s_units_pages_size = 0ULL;
        s_units_capacity = 0ULL;
    }
    return s_units_pages != EMBED_NULL;
}

int clipboard_units_append(const CarcerMovableCfg *args)
{
    return clipboard_units_read(args, s_units, s_units_capacity, &s_units_at);
}

int clipboard_units_append_text(const SizeTextCtx *args)
{
    if (s_units == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        unsigned long long length = 0ULL;
        const unsigned int character =
            platform_text_character(&(TextAtCfg){.text = args->text, .at = at, .size = args->size, .length = &length});
        at += (length != 0ULL) ? length : 1ULL;
        const unsigned long long units = (character >= 0x10000u) ? 2ULL : 1ULL;
        if (units > (s_units_capacity - s_units_at))
        {
            return 0;
        }
        if (character >= 0x10000u)
        {
            s_units[s_units_at] = (unsigned short)(0xd800u + ((character - 0x10000u) >> 10u));
            s_units[s_units_at + 1ULL] = (unsigned short)(0xdc00u + ((character - 0x10000u) & 0x3ffu));
        }
        else
        {
            // a character below the second plane is one unit
            s_units[s_units_at] = (unsigned short)character;
        }
        s_units_at += units;
    }
    return 1;
}

int clipboard_units_break(const ClipboardUnitsCtx *args)
{
    (void)args;
    if ((s_units == EMBED_NULL) || (s_units_at >= s_units_capacity))
    {
        return 0;
    }
    s_units[s_units_at] = (unsigned short)'\n';
    s_units_at += 1ULL;
    return 1;
}

// the units written made UTF-8 after them in the same pages, a pair of units one character: 1, or 0 where a write put
// none in
int clipboard_units_text_made(void)
{
    if (s_units == EMBED_NULL)
    {
        return 0;
    }
    // the UTF-8 text starts past the units the pages hold
    s_units_text = (char *)(void *)(s_units + s_units_capacity);
    VerbaLinea text = {s_units_text, (3ULL * s_units_capacity) + 1ULL, 0ULL};
    unsigned long long at = 0ULL;
    while (at < s_units_at)
    {
        unsigned int character = s_units[at];
        at += 1ULL;
        const int paired = (character >= 0xd800u) && (character <= 0xdbffu) && (at < s_units_at) &&
                           (s_units[at] >= 0xdc00u) && (s_units[at] <= 0xdfffu);
        if (paired)
        {
            character = 0x10000u + ((character - 0xd800u) << 10u) + ((unsigned int)s_units[at] - 0xdc00u);
            at += 1ULL;
        }
        platform_utf8_append(&(LineLetterCtx){.line = &text, .character = character});
    }
    s_units_text_size = text.at;
    return mmgr_line_ok(&text);
}

// The bytes of the stage that a paste of any size goes through, and the most that a character cut at its end keeps back
#define CLIPBOARD_STAGE (1ULL << 20u)
#define CLIPBOARD_CUT 3ULL

// The stage of one paste: its cell, the bytes in it, and the call that takes the pieces
typedef struct
{
    char *cell;
    unsigned long long at;
    const ClipboardEachCtx *to;
} ClipboardStage;

// where the last whole character of the stage ends. A character that the end cuts has its lead byte and two bytes
// after it at most, and it waits for the rest
static unsigned long long stage_whole(const ClipboardStage *stage)
{
    for (unsigned long long back = 1ULL; (back <= CLIPBOARD_CUT) && (back <= stage->at); back += 1ULL)
    {
        // Explicit cast reads the char as its byte
        const unsigned int byte = (unsigned char)stage->cell[stage->at - back];
        if ((byte & 0xc0u) != 0x80u)
        {
            const unsigned long long needed = (byte >= 0xf0u)   ? 4ULL
                                              : (byte >= 0xe0u) ? 3ULL
                                              : (byte >= 0xc0u) ? 2ULL
                                                                : 1ULL;
            return (needed > back) ? (stage->at - back) : stage->at;
        }
    }
    return stage->at;
}

// `size` bytes of the stage given as one piece. A byte that is in no character goes as the character of its value, as
// units_open reads it. Such a stage goes through a cell of its own, where each byte takes two at most
static int stage_given(const ClipboardStage *stage, unsigned long long size)
{
    if (size == 0ULL)
    {
        return 1;
    }
    // Explicit cast reads the text as its bytes
    if (text_utf8_valid(&(TextSizeTypeCfg){.text_bytes = (const unsigned char *)stage->cell, .size = size}))
    {
        return stage->to->each(&(ClipboardPiece){.bytes = stage->cell, .size = size, .context = stage->to->context});
    }
    const unsigned long long capacity = (2ULL * size) + 1ULL;
    char *const cell = g_platform_guard->temporary_buf_alloc(capacity, g_platform_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea line = {cell, capacity, 0ULL};
    for (unsigned long long at = 0ULL; at < size;)
    {
        unsigned long long length = 0ULL;
        const unsigned int character =
            platform_text_character(&(TextAtCfg){.text = stage->cell, .at = at, .size = size, .length = &length});
        platform_utf8_append(&(LineLetterCtx){.line = &line, .character = character});
        at += (length != 0ULL) ? length : 1ULL;
    }
    const int given = mmgr_line_ok(&line) &&
                      stage->to->each(&(ClipboardPiece){.bytes = cell, .size = line.at, .context = stage->to->context});
    g_platform_guard->buf_release(cell, g_platform_owner);
    return given;
}

// the bytes of the clipboard put on the stage, which gives its whole characters each time that it is full
static int stage_put(const ClipboardPiece *piece)
{
    // Explicit cast reads the context as the stage that clipboard_text_each gave
    ClipboardStage *const stage = (ClipboardStage *)piece->context;
    for (unsigned long long from = 0ULL; from < piece->size;)
    {
        const unsigned long long room = CLIPBOARD_STAGE - stage->at;
        const unsigned long long count = ((piece->size - from) < room) ? (piece->size - from) : room;
        memor.cpy(&(MemoriaCfg){.dst = stage->cell + stage->at, .src = piece->bytes + from, .bytes = count});
        stage->at += count;
        from += count;
        if (stage->at == CLIPBOARD_STAGE)
        {
            const unsigned long long whole = stage_whole(stage);
            if (!stage_given(stage, whole))
            {
                return 0;
            }
            memor.move_down(&(MemoriaCfg){.dst = stage->cell, .src = stage->cell + whole, .bytes = stage->at - whole});
            stage->at -= whole;
        }
    }
    return 1;
}

int clipboard_text_each(const ClipboardEachCtx *args)
{
    ClipboardStage stage = {g_platform_guard->temporary_buf_alloc(CLIPBOARD_STAGE, g_platform_owner), 0ULL, args};
    if (stage.cell == EMBED_NULL)
    {
        return 0;
    }
    const int read = clipboard_bytes_each(&(ClipboardEachCtx){.each = stage_put, .context = &stage}) &&
                     stage_given(&stage, stage.at);
    g_platform_guard->buf_release(stage.cell, g_platform_owner);
    return read;
}

const unsigned short *clipboard_units_open(const ClipboardUnitsCtx *args)
{
    *args->count_out = 0ULL;
    clipboard_units_close(args);
    // the text as UTF-8 at the pages' start, and after it as UTF-16 units, no more units than it has bytes
    s_held_pages_size = (CLIPBOARD_PASTE_BYTES * (1ULL + EMBED_SIZEOF(unsigned short))) + EMBED_SIZEOF(unsigned short);
    s_held_pages = platform_pages_mapped(s_held_pages_size);
    if (s_held_pages == EMBED_NULL)
    {
        s_held_pages_size = 0ULL;
        return EMBED_NULL;
    }
    VerbaLinea text = {(char *)s_held_pages, CLIPBOARD_PASTE_BYTES, 0ULL};
    if (!command_line_clipboard_text_read(&(Ctx){.text_verba_linea_pointer = &text}) || !mmgr_line_ok(&text))
    {
        clipboard_units_close(args);
        return EMBED_NULL;
    }
    // the units start past the text's bytes, at a boundary of a unit
    unsigned short *const units =
        (unsigned short *)(void *)(s_held_pages + CLIPBOARD_PASTE_BYTES + EMBED_SIZEOF(unsigned short));
    unsigned long long count = 0ULL;
    for (unsigned long long at = 0ULL; at < text.at;)
    {
        unsigned long long length = 0ULL;
        const unsigned int character = platform_text_character(
            &(TextAtCfg){.text = (const char *)s_held_pages, .at = at, .size = text.at, .length = &length});
        at += (length != 0ULL) ? length : 1ULL;
        if (character >= 0x10000u)
        {
            units[count] = (unsigned short)(0xd800u + ((character - 0x10000u) >> 10u));
            units[count + 1ULL] = (unsigned short)(0xdc00u + ((character - 0x10000u) & 0x3ffu));
            count += 2ULL;
        }
        else
        {
            units[count] = (unsigned short)character;
            count += 1ULL;
        }
    }
    *args->count_out = count;
    return units;
}

void clipboard_units_close(const ClipboardUnitsCtx *args)
{
    (void)args;
    if (s_held_pages != EMBED_NULL)
    {
        platform_pages_released(s_held_pages, s_held_pages_size);
    }
    s_held_pages = EMBED_NULL;
    s_held_pages_size = 0ULL;
}
#endif
