// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_index.c: a file open paged, its index read a chunk at a time, and its cells given back as it closes
#include "file_paging_internal.h"

typedef struct
{
    FilePaged *paged;
    unsigned long long size;
    const char *path;
    char *into;
} FilePagingIndexCtx;

unsigned char *file_paging_window_alloc(const FilePagingWindowCfg *args)
{
    unsigned long long *size = args->size;
    *size = 0ULL;
    // a cell of no bytes is no cell, and a read of no bytes takes one
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc((args->count != 0ULL) ? args->count : 1ULL, args->owner);
    if (cell == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    if (!platform_file_read_at(args->path, args->from, cell, args->count, size) && (args->count != 0ULL))
    {
        g_platform_guard->buf_release(cell, args->owner);
        *size = 0ULL;
        return EMBED_NULL;
    }
    return cell;
}

// the index's two lists and the one piece that a file opens with, each in a movable cell of its size. The return
// is 1, or 0 with every cell given back. A file of `size` bytes has no more than size + 1 lines. The index records no
// more than size / FILE_PAGE_STEP starts by their lines, size / FILE_PAGE_SPAN by their bytes, and the first
EMBED_INLINE int index_cells_alloc(const FilePagingIndexCtx *args)
{
    FilePaged *const paged = args->paged;
    const unsigned long long starts = (args->size / FILE_PAGE_STEP) + (args->size / FILE_PAGE_SPAN) + 2ULL;
    paged->index.starts_max = (starts < FILE_PAGE_STARTS) ? starts : FILE_PAGE_STARTS;
    paged->index.start = g_platform_guard->movable_buf_alloc(
        (embed_word)paged->index.starts_max * EMBED_SIZEOF(unsigned long long), paged->owner);
    paged->index.line = g_platform_guard->movable_buf_alloc(
        (embed_word)paged->index.starts_max * EMBED_SIZEOF(unsigned long long), paged->owner);
    paged->piece = g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(FilePagePiece), paged->owner);
    const int reserved =
        (paged->index.start != EMBED_NULL) && (paged->index.line != EMBED_NULL) && (paged->piece != EMBED_NULL);
    if (!reserved)
    {
        (void)g_platform_guard->movable_buf_release(paged->piece, paged->owner);
        (void)g_platform_guard->movable_buf_release(paged->index.start, paged->owner);
        (void)g_platform_guard->movable_buf_release(paged->index.line, paged->owner);
        paged->piece = EMBED_NULL;
        paged->index.start = EMBED_NULL;
        paged->index.line = EMBED_NULL;
    }
    return reserved;
}

// the text `path` copied into `into` of PLATFORM_PATH_BYTES: 1, or 0 where it does not fit
EMBED_INLINE int index_path_copied(const FilePagingIndexCtx *args)
{
    VerbaLinea line = mmgr_line_over(args->into, PLATFORM_PATH_BYTES);
    mmgr_line_put(&line, args->path);
    return mmgr_line_finish(&line) != 0ULL;
}

// The end of line that the file's first line ends with: "\r\n" where it does, and "\n" otherwise. EMBED_NULL where the
// bytes do not read, as a write with the wrong end changes each line of the file
EMBED_INLINE const char *index_eol(const FilePagingIndexCtx *args)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = args->paged->path, .from = 0ULL,
                   .count = FILE_PAGE_HEAD, .size = &size, .owner = args->paged->owner);
    if (bytes == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const unsigned char *const newline = memor.chr(&(MemoriaCfg){.src = bytes, .val = '\n', .bytes = size});
    const int crlf = (newline != EMBED_NULL) && (newline > bytes) && (newline[-1] == '\r');
    g_platform_guard->buf_release((void *)(embed_word)bytes, args->paged->owner);
    return crlf ? "\r\n" : "\n";
}

// The `size` bytes at `bytes`, which the index read last, kept as its tail with the bytes before them
static void index_tail_kept(FilePageIndex *index, const unsigned char *bytes, unsigned long long size)
{
    if (size == 0ULL)
    {
        return;
    }
    const unsigned int more = (size < FILE_PAGE_TAIL) ? (unsigned int)size : FILE_PAGE_TAIL;
    const unsigned int room = FILE_PAGE_TAIL - more;
    const unsigned int stays = (index->tail_size < room) ? index->tail_size : room;
    memor.move_down(&(MemoriaCfg){.dst = index->tail, .src = index->tail + (index->tail_size - stays), .bytes = stays});
    memor.cpy(&(MemoriaCfg){.dst = index->tail + stays, .src = bytes + (size - more), .bytes = more});
    index->tail_size = stays + more;
}

// The index of `paged` taken from `starts`, and whole. Where they are not of this file, the index stays with its first
// start for the read of the file
static void index_given(FilePaged *paged, const FilePageStarts *starts)
{
    FilePageIndex *const index = &paged->index;
    if ((starts == EMBED_NULL) || !starts->known || (starts->size != paged->size) ||
        (starts->crlf != (paged->eol[0] == '\r')) || (starts->count > index->starts_max))
    {
        return;
    }
    const unsigned long long held = starts->count * EMBED_SIZEOF(unsigned long long);
    platform_movable_copied(starts->at, index->start, held);
    platform_movable_copied(starts->line, index->line, held);
    index->mixed = starts->mixed;
    index->read_to = starts->size;
    const unsigned long long tail = (starts->size < FILE_PAGE_TAIL) ? starts->size : FILE_PAGE_TAIL;
    unsigned long long got = 0ULL;
    const int read = platform_file_read_at(paged->path, starts->size - tail, index->tail, tail, &got);
    index->tail_size = (read && (got == tail)) ? (unsigned int)tail : 0u;
    EMBED_ATOMIC_STORE(&index->starts, starts->count);
    EMBED_ATOMIC_STORE(&index->lines, starts->lines);
    EMBED_ATOMIC_STORE(&index->done, 1u);
    EMBED_ATOMIC_STORE(&index->read_state, 0u);
}

FilePageAnswer file_paging_open(const FilePagingOpenCfg *args)
{
    FilePaged *const paged = args->paged;
    unsigned long long size = 0ULL;
    memor.set(&(MemoriaCfg){.dst = paged, .val = 0, .bytes = EMBED_SIZEOF(*paged)});
    paged->owner = args->owner;
    if (args->temporary)
    {
        return ((args->path[0] == '\0') && file_paging_temporary_made(paged, args->shadow))
                   ? FILE_PAGE_DONE
                   : FILE_PAGE_SHADOW_UNWRITTEN;
    }
    if (args->path[0] == '\0')
    {
        const int named = (args->shadow[0] != '\0') && EMBED_CALL(index_path_copied, FilePagingIndexCtx,
                                                                  .path = args->shadow, .into = paged->shadow);
        return named ? FILE_PAGE_DONE : FILE_PAGE_UNREAD;
    }
    // an empty shadow opens the file for reads alone (file_paging_put)
    if (!platform_file_size(args->path, &size) ||
        !EMBED_CALL(index_path_copied, FilePagingIndexCtx, .path = args->path, .into = paged->path) ||
        ((args->shadow[0] != '\0') &&
         !EMBED_CALL(index_path_copied, FilePagingIndexCtx, .path = args->shadow, .into = paged->shadow)))
    {
        return FILE_PAGE_UNREAD;
    }
    if (!EMBED_CALL(index_cells_alloc, FilePagingIndexCtx, .paged = paged, .size = size))
    {
        return FILE_PAGE_NO_ROOM;
    }
    const unsigned long long first = 0ULL;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = paged->index.start, .offset = 0u, .src = &first, .bytes = EMBED_SIZEOF(first)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = paged->index.line, .offset = 0u, .src = &first, .bytes = EMBED_SIZEOF(first)});
    EMBED_ATOMIC_STORE(&paged->index.starts, 1ULL);
    EMBED_ATOMIC_STORE(&paged->index.lines, 1ULL);
    EMBED_ATOMIC_STORE(&paged->index.read_state, 1u);
    paged->size = size;
    // a file with no byte has no end of line to read
    paged->eol = (size != 0ULL) ? EMBED_CALL(index_eol, FilePagingIndexCtx, .paged = paged) : "\n";
    if (paged->eol == EMBED_NULL)
    {
        EMBED_CALL(file_paging_close, FilePagingCfg, .paged = paged);
        return FILE_PAGE_UNREAD;
    }
    index_given(paged, args->starts);
    const FilePagePiece whole = {0, 0ULL, 0ULL, 1, 0ULL, 0ULL};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = paged->piece, .src = &whole, .bytes = EMBED_SIZEOF(whole)});
    paged->pieces = 1u;
    paged->open_at = 0u;
    paged->open_from = 0ULL;
    paged->lines_closed = 0ULL;
    return FILE_PAGE_DONE;
}

// a start of the index: the byte that it has, and its line
typedef struct
{
    unsigned long long at;
    unsigned long long line;
} FilePageStart;

// the last start that the index records
static FilePageStart index_start_last(const FilePageIndex *index)
{
    const embed_word last = (embed_word)(EMBED_ATOMIC_LOAD(&index->starts) - 1ULL);
    FilePageStart start = {0ULL, 0ULL};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = index->start,
                                                                 .offset = last * EMBED_SIZEOF(start.at),
                                                                 .dst = &start.at,
                                                                 .bytes = EMBED_SIZEOF(start.at)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = index->line,
                                                                 .offset = last * EMBED_SIZEOF(start.line),
                                                                 .dst = &start.line,
                                                                 .bytes = EMBED_SIZEOF(start.line)});
    return start;
}

// The start `next` put in the index where the index has room. Its line must lie FILE_PAGE_STEP lines or FILE_PAGE_SPAN
// bytes after `last`, the last start that the index records. The start put is then the last one. The caller keeps
// `last`, as a read of it from its cell for each line of a long file takes seconds
EMBED_INLINE void index_start_put(FilePageIndex *index, FilePageStart *last, FilePageStart next)
{
    const int far = ((next.line - last->line) >= FILE_PAGE_STEP) || ((next.at - last->at) >= FILE_PAGE_SPAN);
    if (far && (EMBED_ATOMIC_LOAD(&index->starts) < index->starts_max))
    {
        const embed_word place = (embed_word)EMBED_ATOMIC_LOAD(&index->starts) * EMBED_SIZEOF(next.at);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = index->start, .offset = place, .src = &next.at, .bytes = EMBED_SIZEOF(next.at)});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = index->line, .offset = place, .src = &next.line, .bytes = EMBED_SIZEOF(next.line)});
        (void)EMBED_ATOMIC_ADD_64(&index->starts, 1ULL);
        *last = next;
    }
}

void file_paging_index_read(const FilePagingCfg *args)
{
    FilePaged *const paged = args->paged;
    FilePageIndex *const index = &paged->index;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        EMBED_ATOMIC_STORE(&index->read_state, 0u);
        return;
    }
    unsigned long long size = 0ULL;
    const int sized = platform_file_size(paged->path, &size);
    unsigned long long lines = EMBED_ATOMIC_LOAD(&index->lines);
    FilePageStart last = index_start_last(index);
    int stop = 0;
    // the last byte of the chunk before, and whether a line ends in another way than the first one
    unsigned char before = (index->tail_size != 0u) ? index->tail[index->tail_size - 1u] : 0u;
    const int crlf = paged->eol[0] == '\r';
    int mixed = index->mixed;
    // a chunk at a time in a cell, with its newlines found where they lie. A line that runs over a chunk's end counts
    // at its newline in the next chunk
    while (sized && !stop && (index->read_to < size))
    {
        const unsigned long long offset = index->read_to;
        unsigned long long len = 0ULL;
        const unsigned char *const chunk =
            EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = paged->path, .from = offset,
                       .count = FILE_PAGE_CHUNK, .size = &len, .owner = paged->owner);
        const unsigned long long end = offset + len;
        const unsigned char *newline =
            (chunk != EMBED_NULL) ? memor.chr(&(MemoriaCfg){.src = chunk, .val = '\n', .bytes = len}) : EMBED_NULL;
        while (newline != EMBED_NULL)
        {
            // a newline found lies in the chunk
            const unsigned long long at = offset + (unsigned long long)(newline - chunk) + 1ULL;
            mixed = mixed || ((((newline != chunk) ? newline[-1] : before) == '\r') != crlf);
            index_start_put(index, &last, (FilePageStart){at, lines});
            lines += 1ULL;
            newline = (at < end)
                          ? memor.chr(&(MemoriaCfg){.src = chunk + (at - offset), .val = '\n', .bytes = end - at})
                          : EMBED_NULL;
        }
        before = (len != 0ULL) ? chunk[len - 1ULL] : before;
        index_tail_kept(index, chunk, len);
        index->read_to = end;
        EMBED_ATOMIC_STORE(&index->lines, lines);
        stop = EMBED_ATOMIC_LOAD(&index->cancel) || (chunk == EMBED_NULL) || (len == 0ULL);
        g_platform_guard->buf_release((void *)(embed_word)chunk, paged->owner);
        platform_pool_pass_left(&pass);
        if (!platform_pool_pass_entered(&pass))
        {
            EMBED_ATOMIC_STORE(&index->read_state, 0u);
            return;
        }
    }
    index->mixed = mixed;
    EMBED_ATOMIC_STORE(&index->lines, lines);
    // A read that stops before the end of the file leaves the index open. An index that lacks lines is not whole. It
    // puts an edit in the wrong place, and a write by lines then loses the rest of the file
    if (sized && (index->read_to >= size))
    {
        EMBED_ATOMIC_STORE(&index->done, 1u);
    }
    EMBED_ATOMIC_STORE(&index->read_state, 0u);
    platform_pool_pass_left(&pass);
}

int file_paging_grown(const FilePagingCfg *args)
{
    FilePaged *const paged = args->paged;
    FilePageIndex *const index = &paged->index;
    unsigned long long size = 0ULL;
    // one piece, the file itself, is a text with no edit. A file with one line does not tell its end of line yet
    if (!EMBED_ATOMIC_LOAD(&index->done) || EMBED_ATOMIC_LOAD(&index->read_state) ||
        EMBED_ATOMIC_LOAD(&index->cancel) || (paged->edits != 0ULL) || (paged->pieces != 1u) ||
        (paged->open_at != 0u) || (index->tail_size == 0u) || (EMBED_ATOMIC_LOAD(&index->lines) < 2ULL) ||
        !platform_file_size(paged->path, &size) || (size <= index->read_to))
    {
        return 0;
    }
    const unsigned long long more = size - index->read_to;
    const unsigned long long starts = (more / FILE_PAGE_STEP) + (more / FILE_PAGE_SPAN) + 1ULL;
    unsigned char there[FILE_PAGE_TAIL];
    unsigned long long got = 0ULL;
    // a cell with no room for the new starts is one that a new open makes larger
    if (((index->starts_max != FILE_PAGE_STARTS) &&
         (starts > (index->starts_max - EMBED_ATOMIC_LOAD(&index->starts)))) ||
        !platform_file_read_at(paged->path, index->read_to - index->tail_size, there, index->tail_size, &got) ||
        (got != index->tail_size) ||
        (memor.cmp(&(MemoriaCfg){.src = there, .other = index->tail, .bytes = index->tail_size}) != 0))
    {
        return 0;
    }
    paged->size = size;
    EMBED_ATOMIC_STORE(&index->read_state, 1u);
    EMBED_ATOMIC_STORE(&index->done, 0u);
    return 1;
}

void file_paging_close(const FilePagingCfg *args)
{
    FilePaged *const paged = args->paged;
    (void)g_platform_guard->movable_buf_release(paged->piece, paged->owner);
    (void)g_platform_guard->movable_buf_release(paged->index.start, paged->owner);
    (void)g_platform_guard->movable_buf_release(paged->index.line, paged->owner);
    paged->piece = EMBED_NULL;
    paged->index.start = EMBED_NULL;
    paged->index.line = EMBED_NULL;
    paged->pieces = 0u;
    if (paged->temporary != 0ULL)
    {
        file_paging_temporary_left(paged);
    }
    else if (paged->shadow_used > 0ULL)
    {
        (void)platform_file_removed(paged->shadow);
    }
    paged->shadow_used = 0ULL;
}

unsigned long long file_paging_indexed(const FilePagingCfg *args)
{
    return EMBED_ATOMIC_LOAD(&args->paged->index.lines);
}

unsigned long long file_paging_piece_lines(const FilePagingPieceCfg *args)
{
    if (args->piece->written)
    {
        return args->piece->lines;
    }
    const unsigned long long to = args->piece->open ? args->indexed : args->piece->to;
    return (to > args->piece->from) ? (to - args->piece->from) : 0ULL;
}

unsigned long long file_paging_total(const FilePagingCfg *args)
{
    const FilePaged *const paged = args->paged;
    const unsigned long long indexed = EMBED_ATOMIC_LOAD(&paged->index.lines);
    *args->done = (int)EMBED_ATOMIC_LOAD(&paged->index.done);
    return paged->lines_closed + file_paging_open_lines(paged, indexed);
}
