// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_write.c: the write of a paged text into a file, a piece at a time.
//
// The pieces are ranges of the file and of the shadow. A range of the file goes over byte for byte, with no look at
// its lines. The index has the byte of a line near each end of the range, and the write counts the few lines from
// there. The starts that the index has inside the range move by one offset, and they are the index of the new file.
// Thus no second read of the new file finds them.
//
// This holds where each line of the file has the same end. A file with two kinds of line ends goes over a line at a
// time. Each line then gets the end of the first one
#include "file_paging_internal.h"

// the bytes that one read of the shadow gives, and one of the file about the end of a range
#define WRITE_WINDOW (1ULL << 18u)

// a part of the file at `path`: `size` bytes from its byte `from`
typedef struct
{
    const char *path;
    unsigned char *bytes;
    unsigned long long from;
    unsigned long long size;
} WriteWindow;

// The write that goes on: `used` bytes wait in the stage, after `written` bytes in the file. `last` is the byte that
// went in last. `lines` is the lines before the one that goes on.
//
// `line` and `at` are a line of the file and its first byte, where the last count of lines came to. `noted` is the
// last start of the new index
typedef struct
{
    const FilePaged *paged;
    const char *path;
    unsigned char *stage;
    unsigned long long used;
    unsigned long long written;
    unsigned char last;
    unsigned long long lines;
    unsigned long long eol_size;
    WriteWindow file;
    WriteWindow shadow;
    unsigned long long line;
    unsigned long long at;
    FilePageStarts *starts;
    void (*taken)(const FilePageTakenCfg *args);
    void *context;
    FilePageAnswer answer;
} WriteGoing;

// the bytes of the window from the byte `at` of its file on, their count into `count`. The window moves there where it
// does not have them. A read that gives none is the end of the file, or a refusal
static const unsigned char *window_at(WriteWindow *window, unsigned long long at, unsigned long long *count)
{
    if ((at < window->from) || (at >= (window->from + window->size)))
    {
        window->from = at;
        window->size = 0ULL;
        if (!platform_file_read_at(window->path, at, window->bytes, WRITE_WINDOW, &window->size))
        {
            window->size = 0ULL;
        }
    }
    *count = (window->from + window->size) - at;
    return window->bytes + (at - window->from);
}

// the stage put after the new file, and emptied
static void stage_put(WriteGoing *going)
{
    if ((going->used != 0ULL) && !platform_file_appended(going->path, going->stage, going->used))
    {
        going->answer = FILE_PAGE_UNWRITTEN;
    }
    going->written += going->used;
    going->used = 0ULL;
}

// `size` bytes put into the stage, which goes to the file each time that it is full
static void bytes_put(WriteGoing *going, const unsigned char *bytes, unsigned long long size)
{
    for (unsigned long long at = 0ULL; (at < size) && (going->answer == FILE_PAGE_DONE);)
    {
        const unsigned long long room = FILE_PAGE_WRITE_STAGE - going->used;
        const unsigned long long part = ((size - at) < room) ? (size - at) : room;
        memor.cpy(&(MemoriaCfg){.dst = going->stage + going->used, .src = bytes + at, .bytes = (embed_word)part});
        going->used += part;
        going->last = bytes[at + part - 1ULL];
        at += part;
        if (going->used == FILE_PAGE_WRITE_STAGE)
        {
            stage_put(going);
        }
    }
}

// The two cells of `starts` taken with room for `capacity` starts, with those so far copied into them, and the old
// cells given back. 1, or 0 where the pool has no room, and `starts` then stays as it was
static int starts_roomed(FilePageStarts *starts, unsigned long long capacity)
{
    const embed_word room = (embed_word)capacity * EMBED_SIZEOF(unsigned long long);
    const CarcerMovableEntry *const at = g_platform_guard->movable_buf_alloc(room, starts->owner);
    const CarcerMovableEntry *const line =
        (at != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(room, starts->owner) : EMBED_NULL;
    if (line == EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(at, starts->owner);
        return 0;
    }
    if (starts->count != 0ULL)
    {
        const unsigned long long held = starts->count * EMBED_SIZEOF(unsigned long long);
        platform_movable_copied(starts->at, at, held);
        platform_movable_copied(starts->line, line, held);
        (void)g_platform_guard->movable_buf_release(starts->at, starts->owner);
        (void)g_platform_guard->movable_buf_release(starts->line, starts->owner);
    }
    starts->at = at;
    starts->line = line;
    starts->capacity = capacity;
    return 1;
}

// the start of the line `line` at the byte `at` put after the last one of `starts`, which has room for it
static void start_put(FilePageStarts *starts, unsigned long long at, unsigned long long line)
{
    const embed_word place = (embed_word)starts->count * EMBED_SIZEOF(unsigned long long);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = starts->at, .offset = place, .src = &at, .bytes = EMBED_SIZEOF(at)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = starts->line, .offset = place, .src = &line, .bytes = EMBED_SIZEOF(line)});
    starts->last_at = at;
    starts->last_line = line;
    starts->count += 1ULL;
}

// The start of the line `line` at the byte `at` of the file of `starts`, noted where it lies as far after the last one
// as file_paging_index_read asks
static void start_noted(FilePageStarts *starts, unsigned long long at, unsigned long long line)
{
    if (!starts->known)
    {
        return;
    }
    if (((line - starts->last_line) < FILE_PAGE_STEP) && ((at - starts->last_at) < FILE_PAGE_SPAN))
    {
        return;
    }
    if (starts->count == FILE_PAGE_STARTS)
    {
        // an index has no room for more, and the open reads the file for one with wider steps
        starts->known = 0;
        return;
    }
    if ((starts->count == starts->capacity) && !starts_roomed(starts, 2ULL * starts->capacity))
    {
        starts->known = 0;
        return;
    }
    start_put(starts, at, line);
}

// The end of the line that goes on put, and the start of the next one noted. A carriage return that the line ends in
// makes another end of line with "\n", and the new file then has two kinds
static void line_ended(WriteGoing *going)
{
    going->starts->mixed = going->starts->mixed || ((going->eol_size == 1ULL) && (going->last == '\r'));
    // Explicit cast reads the end of line as bytes
    bytes_put(going, (const unsigned char *)going->paged->eol, going->eol_size);
    going->lines += 1ULL;
    start_noted(going->starts, going->written + going->used, going->lines);
}

// The first byte of the line `line` of the file. The count of the lines goes on from the last one, or from the start
// that the index has before the line, whichever is nearer
static unsigned long long line_byte(WriteGoing *going, unsigned long long line)
{
    FilePageRecord record = {0};
    file_paging_record_before(going->paged, line, &record);
    if ((going->line > line) || (going->line < record.line))
    {
        going->line = record.line;
        going->at = record.at;
    }
    while ((going->line < line) && (going->answer == FILE_PAGE_DONE))
    {
        unsigned long long count = 0ULL;
        const unsigned char *const bytes = window_at(&going->file, going->at, &count);
        const unsigned char *const newline =
            (count != 0ULL) ? memor.chr(&(MemoriaCfg){.src = bytes, .val = '\n', .bytes = count}) : EMBED_NULL;
        going->answer = (count == 0ULL) ? FILE_PAGE_UNREAD : going->answer;
        going->line += (newline != EMBED_NULL) ? 1ULL : 0ULL;
        going->at += (newline != EMBED_NULL) ? ((unsigned long long)(newline - bytes) + 1ULL) : count;
    }
    return going->at;
}

// the bytes of the file from `from` to before `to` put as they are
static void range_put(WriteGoing *going, unsigned long long from, unsigned long long to)
{
    const WriteWindow *const window = &going->file;
    for (unsigned long long at = from; (at < to) && (going->answer == FILE_PAGE_DONE);)
    {
        const unsigned long long end = window->from + window->size;
        if ((at >= window->from) && (at < end))
        {
            const unsigned long long part = ((to < end) ? to : end) - at;
            bytes_put(going, window->bytes + (at - window->from), part);
            at += part;
            continue;
        }
        // the read goes into the stage itself, and no copy follows it
        const unsigned long long room = FILE_PAGE_WRITE_STAGE - going->used;
        const unsigned long long part = ((to - at) < room) ? (to - at) : room;
        unsigned long long got = 0ULL;
        if (!platform_file_read_at(window->path, at, going->stage + going->used, part, &got) || (got != part))
        {
            going->answer = FILE_PAGE_UNREAD;
            return;
        }
        going->used += part;
        going->last = going->stage[going->used - 1ULL];
        at += part;
        if (going->used == FILE_PAGE_WRITE_STAGE)
        {
            stage_put(going);
        }
    }
}

// the starts that the index of the file has past the line `from` and before the line `to`, noted at their new places
static void starts_moved(WriteGoing *going, unsigned long long from, unsigned long long to, unsigned long long byte)
{
    const unsigned long long place = going->written + going->used;
    FilePageRecord record = {0};
    file_paging_record_before(going->paged, from, &record);
    for (record.at_index += 1ULL;
         going->starts->known && file_paging_record_at(going->paged, &record) && (record.line < to);
         record.at_index += 1ULL)
    {
        start_noted(going->starts, place + (record.at - byte), going->lines + (record.line - from));
    }
}

// a range of the file put, and given to the caller of the write
static void span_put(WriteGoing *going, unsigned long long from, unsigned long long to)
{
    if ((to > from) && (going->taken != EMBED_NULL))
    {
        going->taken(&(FilePageTakenCfg){{from, going->written + going->used, to - from}, going->context});
    }
    range_put(going, from, to);
}

// a piece of the file put: its lines from `piece->from` on, `lines` of them
static void file_piece_put(WriteGoing *going, const FilePagePiece *piece, unsigned long long lines)
{
    const unsigned long long to = piece->from + lines;
    const unsigned long long from_byte = line_byte(going, piece->from);
    // the last line of the file has no end, and the end of any other last line comes with the next piece
    const int whole = to == EMBED_ATOMIC_LOAD(&going->paged->index.lines);
    starts_moved(going, piece->from, to, from_byte);
    if (whole)
    {
        span_put(going, from_byte, going->paged->size);
    }
    else
    {
        // the count to the end can move the window, and the range then reads the file again
        const unsigned long long to_byte = line_byte(going, to);
        if (going->answer == FILE_PAGE_DONE)
        {
            span_put(going, from_byte, to_byte - going->eol_size);
        }
    }
    going->lines += lines - 1ULL;
}

// a piece of the shadow put, each of its lines but the last with the end of line of the text
static void shadow_piece_put(WriteGoing *going, const FilePagePiece *piece)
{
    // the piece ends in the "\n" of its last line
    const unsigned long long to = piece->to - 1ULL;
    for (unsigned long long at = piece->from; (at < to) && (going->answer == FILE_PAGE_DONE);)
    {
        unsigned long long count = 0ULL;
        const unsigned char *const bytes = window_at(&going->shadow, at, &count);
        const unsigned long long part = ((to - at) < count) ? (to - at) : count;
        const unsigned char *const newline =
            (part != 0ULL) ? memor.chr(&(MemoriaCfg){.src = bytes, .val = '\n', .bytes = part}) : EMBED_NULL;
        const unsigned long long size = (newline != EMBED_NULL) ? (unsigned long long)(newline - bytes) : part;
        going->answer = (part == 0ULL) ? FILE_PAGE_SHADOW_UNREAD : going->answer;
        bytes_put(going, bytes, size);
        at += size;
        if (newline != EMBED_NULL)
        {
            // an empty line has no last byte of its own
            going->last = (size != 0ULL) ? going->last : 0u;
            line_ended(going);
            at += 1ULL;
        }
    }
}

// every piece put into the new file
static void pieces_put(WriteGoing *going)
{
    const unsigned long long indexed = EMBED_ATOMIC_LOAD(&going->paged->index.lines);
    int begun = 0;
    for (unsigned int at = 0u; (at < going->paged->pieces) && (going->answer == FILE_PAGE_DONE); at += 1u)
    {
        FilePagePiece piece = {0};
        file_paging_piece_read(going->paged, at, &piece);
        const unsigned long long lines =
            EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
        if (lines == 0ULL)
        {
            continue;
        }
        if (begun)
        {
            line_ended(going);
        }
        begun = 1;
        going->last = 0u;
        if (piece.written)
        {
            shadow_piece_put(going, &piece);
        }
        else
        {
            file_piece_put(going, &piece, lines);
        }
    }
    going->starts->known = going->starts->known && begun;
}

void file_paging_starts_free(FilePageStarts *starts)
{
    if (starts->at != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(starts->at, starts->owner);
        (void)g_platform_guard->movable_buf_release(starts->line, starts->owner);
    }
    memor.set(&(MemoriaCfg){.dst = starts, .val = 0, .bytes = EMBED_SIZEOF(*starts)});
}

int file_paging_starts_begun(FilePageStarts *starts, const CellOwner *owner)
{
    memor.set(&(MemoriaCfg){.dst = starts, .val = 0, .bytes = EMBED_SIZEOF(*starts)});
    starts->owner = owner;
    if (!starts_roomed(starts, FILE_PAGE_STARTS_FIRST))
    {
        return 0;
    }
    start_put(starts, 0ULL, 0ULL);
    starts->lines = 1ULL;
    starts->known = 1;
    return 1;
}

void file_paging_starts_read(FilePageStarts *starts, const unsigned char *bytes, unsigned long long size)
{
    for (unsigned long long at = 0ULL; starts->known && (at < size);)
    {
        const unsigned char *const newline =
            memor.chr(&(MemoriaCfg){.src = bytes + at, .val = '\n', .bytes = (embed_word)(size - at)});
        if (newline == EMBED_NULL)
        {
            break;
        }
        const int crlf = ((newline != bytes) ? newline[-1] : starts->last) == '\r';
        // the first line has the kind of line end that the others must have
        starts->crlf = (starts->lines == 1ULL) ? crlf : starts->crlf;
        starts->mixed = starts->mixed || (crlf != starts->crlf);
        at = (unsigned long long)(newline - bytes) + 1ULL;
        start_noted(starts, starts->size + at, starts->lines);
        starts->lines += 1ULL;
    }
    starts->last = (size != 0ULL) ? bytes[size - 1ULL] : starts->last;
    starts->size += size;
}

int file_paging_starts_of(const FilePaged *paged, FilePageStarts *starts)
{
    const FilePageIndex *const index = &paged->index;
    memor.set(&(MemoriaCfg){.dst = starts, .val = 0, .bytes = EMBED_SIZEOF(*starts)});
    // one piece, the file itself, is a text with no edit
    if (!EMBED_ATOMIC_LOAD(&index->done) || EMBED_ATOMIC_LOAD(&index->read_state) ||
        EMBED_ATOMIC_LOAD(&index->cancel) || (index->read_to != paged->size) || (paged->edits != 0ULL) ||
        (paged->pieces != 1u) || (paged->open_at != 0u) || (paged->open_from != 0ULL))
    {
        return 0;
    }
    const unsigned long long count = EMBED_ATOMIC_LOAD(&index->starts);
    const unsigned long long held = count * EMBED_SIZEOF(unsigned long long);
    starts->owner = paged->owner;
    if (!starts_roomed(starts, count))
    {
        return 0;
    }
    platform_movable_copied(index->start, starts->at, held);
    platform_movable_copied(index->line, starts->line, held);
    const embed_word last = (embed_word)(held - EMBED_SIZEOF(unsigned long long));
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = starts->at, .offset = last, .dst = &starts->last_at, .bytes = EMBED_SIZEOF(starts->last_at)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = starts->line, .offset = last, .dst = &starts->last_line, .bytes = EMBED_SIZEOF(starts->last_line)});
    starts->count = count;
    starts->lines = EMBED_ATOMIC_LOAD(&index->lines);
    starts->size = paged->size;
    starts->mixed = index->mixed;
    starts->crlf = paged->eol[0] == '\r';
    starts->known = 1;
    return 1;
}

FilePageAnswer file_paging_write(const FilePagingOpenCfg *args)
{
    const FilePaged *const paged = args->paged;
    const CellOwner *const owner = paged->owner;
    FilePageStarts unasked = {0};
    FilePageStarts *const starts = (args->starts != EMBED_NULL) ? args->starts : &unasked;
    memor.set(&(MemoriaCfg){.dst = starts, .val = 0, .bytes = EMBED_SIZEOF(*starts)});
    starts->owner = owner;
    if (!EMBED_ATOMIC_LOAD(&paged->index.done))
    {
        return FILE_PAGE_INDEX_OPEN;
    }
    if (paged->index.mixed)
    {
        return file_paging_lines_write(args);
    }
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc(FILE_PAGE_WRITE_STAGE + (2ULL * WRITE_WINDOW), owner);
    if (!file_paging_starts_begun(starts, owner) || (cell == EMBED_NULL))
    {
        g_platform_guard->buf_release(cell, owner);
        file_paging_starts_free(starts);
        return FILE_PAGE_NO_ROOM;
    }
    starts->spanned = 1;
    WriteGoing going = {.paged = paged,
                        .path = args->path,
                        .stage = cell,
                        .eol_size = cellul.len(&(CatenaFinitaCfg){.src = paged->eol, .cap = 3u}),
                        .file = {.path = paged->path, .bytes = cell + FILE_PAGE_WRITE_STAGE},
                        .shadow = {.path = paged->shadow, .bytes = cell + FILE_PAGE_WRITE_STAGE + WRITE_WINDOW},
                        .starts = starts,
                        .taken = args->taken,
                        .context = args->context,
                        .answer = platform_file_written(args->path, "", 0ULL) ? FILE_PAGE_DONE : FILE_PAGE_UNWRITTEN};
    const int made = going.answer == FILE_PAGE_DONE;
    if (made)
    {
        pieces_put(&going);
        stage_put(&going);
    }
    g_platform_guard->buf_release(cell, owner);
    starts->lines = going.lines + 1ULL;
    starts->size = going.written;
    starts->crlf = going.eol_size == 2ULL;
    if (made && (going.answer != FILE_PAGE_DONE))
    {
        (void)platform_file_removed(args->path);
    }
    if ((going.answer != FILE_PAGE_DONE) || (args->starts == EMBED_NULL))
    {
        file_paging_starts_free(starts);
    }
    return going.answer;
}
