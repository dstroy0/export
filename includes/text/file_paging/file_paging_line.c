// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_line.c: a line of a paged file read by offset. The index and the pieces give the place of the line, and a
// read takes its bytes from there. Thus a line has no bound, and the caller sets the memory of a read
#include "file_paging_internal.h"

// `*at` moved past the next `count` line ends of the file at `path`, none of them at or past `to`. FILE_PAGE_PAST_TEXT
// where there are fewer, and `*at` is then `to`
static FilePageAnswer line_ends_passed(const FilePaged *paged, const char *path, unsigned long long *at,
                                       unsigned long long to, unsigned long long count)
{
    unsigned long long left = count;
    while ((left != 0ULL) && (*at < to))
    {
        const unsigned long long most = to - *at;
        unsigned long long size = 0ULL;
        unsigned char *const bytes =
            EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = path, .from = *at,
                       .count = (most < FILE_PAGE_SPAN) ? most : FILE_PAGE_SPAN, .size = &size, .owner = paged->owner);
        unsigned long long next = 0ULL;
        while ((left != 0ULL) && (next < size))
        {
            const unsigned char *const newline =
                memor.chr(&(MemoriaCfg){.src = bytes + next, .val = '\n', .bytes = size - next});
            // a line end found lies in the window, at or past `next`
            next = (newline != EMBED_NULL) ? ((unsigned long long)(newline - bytes) + 1ULL) : size;
            left -= (newline != EMBED_NULL) ? 1ULL : 0ULL;
        }
        g_platform_guard->buf_release(bytes, paged->owner);
        if (size == 0ULL)
        {
            return FILE_PAGE_UNREAD;
        }
        *at += next;
    }
    return (left == 0ULL) ? FILE_PAGE_DONE : FILE_PAGE_PAST_TEXT;
}

// The bytes of the line from `at` to before `to` of the file at `path` with no line end, into `size`. A "\r" before the
// "\n" is a part of the line end where `carriage` is 1
static int line_end_cut(const char *path, unsigned long long at, unsigned long long to, int carriage,
                        unsigned long long *size)
{
    char last[2] = {'\0', '\0'};
    const unsigned long long whole = to - at;
    const unsigned long long count = (whole < 2ULL) ? whole : 2ULL;
    unsigned long long got = 0ULL;
    // the last bytes go to the end of `last`
    if ((count != 0ULL) &&
        (!platform_file_read_at(path, to - count, &last[2ULL - count], count, &got) || (got != count)))
    {
        return 0;
    }
    const unsigned long long ends = (last[1] == '\n') ? 1ULL : 0ULL;
    *size = whole - ends - ((carriage && (ends != 0ULL) && (last[0] == '\r')) ? 1ULL : 0ULL);
    return 1;
}

// the place of the line `line` of the file of `paged`
static FilePageAnswer file_line_found(const FilePaged *paged, unsigned long long line, FilePageLinePlace *place)
{
    unsigned long long whole = 0ULL;
    FilePageRecord record = {0};
    file_paging_record_before(paged, line, &record);
    place->path = paged->path;
    place->at = record.at;
    if (!platform_file_size(paged->path, &whole) ||
        (line_ends_passed(paged, paged->path, &place->at, whole, line - record.line) != FILE_PAGE_DONE))
    {
        return FILE_PAGE_UNREAD;
    }
    // a long line has a start of the index after it. The read of another one passes its line end
    unsigned long long to = place->at;
    FilePageRecord after = {.at_index = record.at_index + 1ULL};
    FilePageAnswer ended = FILE_PAGE_DONE;
    if (file_paging_record_at(paged, &after) && (after.line == (line + 1ULL)))
    {
        to = after.at;
    }
    else
    {
        ended = line_ends_passed(paged, paged->path, &to, whole, 1ULL);
    }
    // the last line of a file has no line end. Another program can cut the file short, and its lines are then not there
    const int cut = EMBED_ATOMIC_LOAD(&paged->index.done) && (whole < paged->index.read_to);
    return ((ended != FILE_PAGE_UNREAD) && ((ended == FILE_PAGE_DONE) || !cut) && (to <= whole) &&
            line_end_cut(paged->path, place->at, to, 1, &place->size))
               ? FILE_PAGE_DONE
               : FILE_PAGE_UNREAD;
}

FilePageAnswer file_paging_line_found(const FilePaged *paged, unsigned long long line, FilePageLinePlace *place)
{
    const unsigned long long indexed = EMBED_ATOMIC_LOAD(&paged->index.lines);
    unsigned long long start_line = 0ULL;
    FilePagePiece piece = {0};
    if (paged->pieces == 0u)
    {
        return FILE_PAGE_PAST_TEXT;
    }
    file_paging_piece_read(paged, file_paging_piece_found(paged, indexed, line, &start_line), &piece);
    const unsigned long long lines =
        EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
    const unsigned long long part = line - start_line;
    if (part >= lines)
    {
        return FILE_PAGE_PAST_TEXT;
    }
    if (!piece.written)
    {
        return file_line_found(paged, piece.from + part, place);
    }
    place->path = paged->shadow;
    place->at = piece.from;
    FilePageAnswer answer = line_ends_passed(paged, paged->shadow, &place->at, piece.to, part);
    // the last line of a piece ends where the piece ends
    unsigned long long to = ((part + 1ULL) == lines) ? piece.to : place->at;
    answer = ((answer == FILE_PAGE_DONE) && (to != piece.to))
                 ? line_ends_passed(paged, paged->shadow, &to, piece.to, 1ULL)
                 : answer;
    return ((answer == FILE_PAGE_DONE) && line_end_cut(paged->shadow, place->at, to, 0, &place->size))
               ? FILE_PAGE_DONE
               : FILE_PAGE_SHADOW_UNREAD;
}

FilePageAnswer file_paging_line_part(const FilePaged *paged, const FilePageLinePlace *place, unsigned long long offset,
                                     char *bytes, unsigned long long size)
{
    unsigned long long got = 0ULL;
    const int whole = (size == 0ULL) ||
                      (platform_file_read_at(place->path, place->at + offset, bytes, size, &got) && (got == size));
    return whole ? FILE_PAGE_DONE : ((place->path == paged->shadow) ? FILE_PAGE_SHADOW_UNREAD : FILE_PAGE_UNREAD);
}

FilePageAnswer file_paging_line_read(const FilePagingLineCfg *args)
{
    FilePageLinePlace place = {0};
    *args->got = 0ULL;
    *args->length = 0ULL;
    FilePageAnswer answer = file_paging_line_found(args->paged, args->line, &place);
    if (answer == FILE_PAGE_DONE)
    {
        const unsigned long long left = (args->offset < place.size) ? (place.size - args->offset) : 0ULL;
        const unsigned long long size = (left < args->size) ? left : args->size;
        answer = file_paging_line_part(args->paged, &place, args->offset, args->bytes, size);
        *args->length = place.size;
        *args->got = (answer == FILE_PAGE_DONE) ? size : 0ULL;
    }
    return answer;
}
