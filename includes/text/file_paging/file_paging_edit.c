// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_edit.c: the puts of a paged file, each written to its shadow and put over its pieces. Also the write of
// a text a line at a time, for a file with two kinds of line ends (file_paging_write.c has the others)
#include "file_paging_internal.h"

// The pieces that a put keeps as it builds them, after the file's pieces in one cell. The cell has room for the most
// that the edits can make. That is two more for each edit, and one for each FILE_PAGE_SPAN bytes of their text
typedef struct
{
    const FilePagePiece *old;
    FilePagePiece *piece;
    unsigned int count;
} FilePagePieces;

// The cuts of one written piece. The first cut inside it reads its bytes of the shadow. The line and the byte are where
// the last cut came to, and a later cut goes on from there
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    unsigned long long line;
    unsigned long long at;
} FilePageCuts;

typedef struct
{
    FilePaged *paged;
    const FilePagePiece *piece_read;
    FilePagePiece piece;
    FilePagePieces *pieces;
    FilePageCuts *cuts;
    unsigned long long first;
    unsigned long long last;
    const FilePageEdit *edit;
    unsigned long long count;
    unsigned long long line;
    unsigned long long *byte_out;
    const char *text;
    unsigned long long size;
    unsigned long long shadow_from;
    const char *path;
    VerbaLinea *stage;
} FilePagingEditCtx;

// The byte of the shadow that line `line` of the written piece `piece_read` starts at, into `byte_out`. The lines of
// the calls for one piece never go down. The return is 1, or 0 where the shadow does not read
EMBED_INLINE int cut_byte(const FilePagingEditCtx *args)
{
    const FilePagePiece *const piece = args->piece_read;
    FilePageCuts *const cuts = args->cuts;
    if ((args->line == 0ULL) || (args->line >= piece->lines))
    {
        *args->byte_out = (args->line == 0ULL) ? piece->from : piece->to;
        return 1;
    }
    const unsigned long long whole = piece->to - piece->from;
    if (cuts->bytes == EMBED_NULL)
    {
        cuts->bytes = EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = args->paged->shadow,
                                 .from = piece->from, .count = whole, .size = &cuts->size, .owner = args->paged->owner);
        cuts->line = 0ULL;
        cuts->at = 0ULL;
    }
    int found = (cuts->bytes != EMBED_NULL) && (cuts->size == whole);
    while (found && (cuts->line < args->line))
    {
        const unsigned char *const newline =
            memor.chr(&(MemoriaCfg){.src = cuts->bytes + cuts->at, .val = '\n', .bytes = whole - cuts->at});
        found = newline != EMBED_NULL;
        // a newline found lies in the piece, at or past the last cut
        cuts->at = found ? ((unsigned long long)(newline - cuts->bytes) + 1ULL) : cuts->at;
        cuts->line += 1ULL;
    }
    *args->byte_out = piece->from + cuts->at;
    return found;
}

// `piece` put after the kept pieces. A written piece of no lines stays out
EMBED_INLINE void piece_append(const FilePagingEditCtx *args)
{
    if (!args->piece.written || (args->piece.lines != 0ULL))
    {
        args->pieces->piece[args->pieces->count] = args->piece;
        args->pieces->count += 1u;
    }
}

// The text of `edit`, whose bytes start at `shadow_from` of the shadow, put after the kept pieces. Each piece of it
// ends at the first line end past FILE_PAGE_SPAN bytes. A read of a line reads its whole piece, and thus it stays short
EMBED_INLINE void edit_append(const FilePagingEditCtx *args)
{
    const FilePageEdit *const edit = args->edit;
    for (unsigned long long at = 0ULL; (edit->run != EMBED_NULL) && (at < edit->runs); at += 1ULL)
    {
        EMBED_CALL(piece_append, FilePagingEditCtx, .pieces = args->pieces, .piece = edit->run[at]);
    }
    unsigned long long start = 0ULL;
    unsigned long long lines = 0ULL;
    for (unsigned long long at = 0ULL; at < edit->size;)
    {
        const char *const newline =
            memor.chr(&(MemoriaCfg){.src = edit->text + at, .val = '\n', .bytes = edit->size - at});
        // a newline found lies in the text, at or past `at`
        at = (newline != EMBED_NULL) ? ((unsigned long long)(newline - edit->text) + 1ULL) : edit->size;
        lines += (newline != EMBED_NULL) ? 1ULL : 0ULL;
        if (((at - start) >= FILE_PAGE_SPAN) || (at == edit->size))
        {
            EMBED_CALL(piece_append, FilePagingEditCtx, .pieces = args->pieces,
                       .piece = (FilePagePiece){1, args->shadow_from + start, args->shadow_from + at, 0, lines, 0ULL});
            start = at;
            lines = 0ULL;
        }
    }
}

// The part of the piece `piece_read` of `count` lines from its line `first` to before its line `last`, put after the
// kept pieces. The return is 1, or 0 where the shadow does not read
EMBED_INLINE int piece_cut(const FilePagingEditCtx *args)
{
    const FilePagePiece *const piece = args->piece_read;
    const int whole = (args->first == 0ULL) && (args->last == args->count);
    FilePagePiece part = *piece;
    if (!whole && piece->written)
    {
        part.lines = args->last - args->first;
        if (!EMBED_CALL(cut_byte, FilePagingEditCtx, .paged = args->paged, .piece_read = piece, .cuts = args->cuts,
                        .line = args->first, .byte_out = &part.from) ||
            !EMBED_CALL(cut_byte, FilePagingEditCtx, .paged = args->paged, .piece_read = piece, .cuts = args->cuts,
                        .line = args->last, .byte_out = &part.to))
        {
            return 0;
        }
    }
    else if (!whole)
    {
        part.open = (args->last == args->count) && piece->open;
        part.to = part.open ? 0ULL : (piece->from + args->last);
        part.from = piece->from + args->first;
    }
    EMBED_CALL(piece_append, FilePagingEditCtx, .pieces = args->pieces, .piece = part);
    return 1;
}

// the lines past any that a text has, which end a piece that the index still reads
#define EDIT_LINES_OPEN (~0ULL >> 1u)

// The pieces of the text with the edits in place, built after `old` in one walk. The bytes of the edits lie one after
// the other in the shadow from `shadow_from`. While the index still reads the file, its last piece has no known end.
// Lines that the index did not read thus stay in the text
EMBED_INLINE FilePageAnswer pieces_built(const FilePagingEditCtx *args)
{
    FilePaged *const paged = args->paged;
    FilePagePieces *const pieces = args->pieces;
    // the state of the index first, because a count of lines read after a whole index is whole
    const int whole = (int)EMBED_ATOMIC_LOAD(&paged->index.done);
    const unsigned long long indexed = EMBED_ATOMIC_LOAD(&paged->index.lines);
    unsigned long long shadow_at = args->shadow_from;
    unsigned long long next = 0ULL;
    unsigned long long at = 0ULL;
    int placed = 0;
    int read = 1;
    for (unsigned int index = 0u; read && (index <= paged->pieces); index += 1u)
    {
        // the edits at the end of the text go past the last piece
        const int past = index == paged->pieces;
        const FilePagePiece piece = past ? (FilePagePiece){0} : pieces->old[index];
        const unsigned long long known =
            past ? 0ULL : EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
        const unsigned long long count = (piece.open && !whole) ? EDIT_LINES_OPEN : known;
        const unsigned long long end = at + count;
        unsigned long long done = at;
        FilePageCuts cuts = {0};
        while (read && (next < args->count) && (past || (args->edit[next].from < end)))
        {
            const FilePageEdit *const edit = &args->edit[next];
            if (!past && (edit->from > done))
            {
                read = EMBED_CALL(piece_cut, FilePagingEditCtx, .paged = paged, .pieces = pieces, .piece_read = &piece,
                                  .cuts = &cuts, .first = done - at, .last = edit->from - at, .count = count);
                done = edit->from;
            }
            if (!placed)
            {
                EMBED_CALL(edit_append, FilePagingEditCtx, .pieces = pieces, .edit = edit, .shadow_from = shadow_at);
                shadow_at += edit->size;
            }
            // an edit that goes on past the piece takes lines of the next one too
            placed = !past && (edit->to > end);
            const unsigned long long taken = placed ? end : edit->to;
            done = (taken > done) ? taken : done;
            if (placed)
            {
                break;
            }
            next += 1ULL;
        }
        if (read && (done < end))
        {
            read = EMBED_CALL(piece_cut, FilePagingEditCtx, .paged = paged, .pieces = pieces, .piece_read = &piece,
                              .cuts = &cuts, .first = done - at, .last = count, .count = count);
        }
        g_platform_guard->buf_release((void *)(embed_word)cuts.bytes, paged->owner);
        at += count;
    }
    return read ? FILE_PAGE_DONE : FILE_PAGE_SHADOW_UNREAD;
}

// The `count` pieces at `piece` given the lines before each, and the counts of `counted` made from them
EMBED_INLINE void pieces_counted(FilePagePiece *piece, unsigned int count, FilePaged *counted)
{
    counted->open_at = count;
    counted->open_from = 0ULL;
    counted->lines_closed = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        piece[at].first = counted->lines_closed;
        if (piece[at].open)
        {
            counted->open_at = at;
            counted->open_from = piece[at].from;
        }
        else
        {
            counted->lines_closed += EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece[at]);
        }
    }
}

// The edits put over the pieces. The old pieces and the new ones share a cell of the temporary tier, sized to the most
// that there can be. The new ones then go into a movable cell of their count, and the cell before goes back
EMBED_INLINE FilePageAnswer pieces_replaced(const FilePagingEditCtx *args)
{
    FilePaged *const paged = args->paged;
    unsigned long long max = (unsigned long long)paged->pieces + (2ULL * args->count);
    for (unsigned long long at = 0ULL; at < args->count; at += 1ULL)
    {
        max += (args->edit[at].size / FILE_PAGE_SPAN) + args->edit[at].runs;
    }
    // the count of the pieces is an unsigned int
    FilePagePiece *const cell =
        (max <= (unsigned long long)~0u)
            ? g_platform_guard->temporary_buf_alloc((paged->pieces + max) * EMBED_SIZEOF(FilePagePiece), paged->owner)
            : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        return FILE_PAGE_NO_ROOM;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = paged->piece,
                            .offset = 0u,
                            .dst = cell,
                            .bytes = (embed_word)paged->pieces * EMBED_SIZEOF(FilePagePiece)});
    FilePagePieces pieces = {cell, cell + paged->pieces, 0u};
    FilePageAnswer answer = EMBED_CALL(pieces_built, FilePagingEditCtx, .paged = paged, .pieces = &pieces,
                                       .edit = args->edit, .count = args->count, .shadow_from = args->shadow_from);
    const embed_word bytes = (embed_word)pieces.count * EMBED_SIZEOF(FilePagePiece);
    const CarcerMovableEntry *const kept =
        (answer == FILE_PAGE_DONE) ? g_platform_guard->movable_buf_alloc(bytes, paged->owner) : EMBED_NULL;
    if (kept != EMBED_NULL)
    {
        pieces_counted(pieces.piece, pieces.count, paged);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = kept, .src = pieces.piece, .bytes = bytes});
        (void)g_platform_guard->movable_buf_release(paged->piece, paged->owner);
        paged->piece = kept;
        paged->pieces = pieces.count;
    }
    answer = ((answer == FILE_PAGE_DONE) && (kept == EMBED_NULL)) ? FILE_PAGE_NO_ROOM : answer;
    g_platform_guard->buf_release(cell, paged->owner);
    return answer;
}

// the bytes of the stage put after the file at `path`, and the stage emptied: 1, or 0 where the write failed
EMBED_INLINE int stage_written(const FilePagingEditCtx *args)
{
    VerbaLinea *const stage = args->stage;
    const int written =
        mmgr_line_ok(stage) && ((stage->at == 0ULL) || platform_file_appended(args->path, stage->out, stage->at));
    stage->at = 0ULL;
    return written;
}

// The `size` bytes of the edits put after the shadow, one edit after the other. They go through a stage, so that a list
// of small edits makes few writes. One edit goes as it lies. The shadow starts new where it holds none
EMBED_INLINE FilePageAnswer edits_written(const FilePagingEditCtx *args)
{
    const FilePaged *const paged = args->paged;
    if (args->size == 0ULL)
    {
        return FILE_PAGE_DONE;
    }
    const int staged = args->count > 1ULL;
    // a line reserves the last byte of its cell for its end
    const unsigned long long room = ((args->size < FILE_PAGE_WRITE_STAGE) ? args->size : FILE_PAGE_WRITE_STAGE) + 1ULL;
    char *const cell = staged ? g_platform_guard->temporary_buf_alloc(room, paged->owner) : EMBED_NULL;
    if (staged && (cell == EMBED_NULL))
    {
        return FILE_PAGE_NO_ROOM;
    }
    VerbaLinea stage = mmgr_line_over(cell, staged ? room : 0ULL);
    int written = (paged->shadow_used != 0ULL) || platform_file_written(paged->shadow, "", 0ULL);
    for (unsigned long long at = 0ULL; written && (at < args->count); at += 1ULL)
    {
        const FilePageEdit *const edit = &args->edit[at];
        if (staged && ((stage.at + edit->size) >= room))
        {
            written = EMBED_CALL(stage_written, FilePagingEditCtx, .path = paged->shadow, .stage = &stage);
        }
        if (!staged || (edit->size >= room))
        {
            written =
                written && ((edit->size == 0ULL) || platform_file_appended(paged->shadow, edit->text, edit->size));
        }
        else
        {
            mmgr_line_put_n(&stage, edit->text, edit->size);
        }
    }
    written =
        written && (!staged || EMBED_CALL(stage_written, FilePagingEditCtx, .path = paged->shadow, .stage = &stage));
    g_platform_guard->buf_release(cell, paged->owner);
    return written ? FILE_PAGE_DONE : FILE_PAGE_SHADOW_UNWRITTEN;
}

FilePageAnswer file_paging_shadow_put(const FilePagingShadowCfg *args)
{
    FilePaged *const paged = args->paged;
    const unsigned long long from = paged->shadow_used;
    if (paged->temporary != 0ULL)
    {
        // a write cut short leaves the count as it is, and the next put goes over its bytes
        if (!file_paging_temporary_put(
                &(FilePagingShadowCfg){.paged = paged, .text = args->text, .size = args->size, .at = from}))
        {
            return FILE_PAGE_SHADOW_UNWRITTEN;
        }
        paged->shadow_used = from + args->size;
        *args->at_out = from;
        return FILE_PAGE_DONE;
    }
    if (paged->shadow[0] == '\0')
    {
        return FILE_PAGE_SHADOW_UNWRITTEN;
    }
    const FilePageEdit edit = {.text = args->text, .size = args->size};
    const FilePageAnswer written =
        EMBED_CALL(edits_written, FilePagingEditCtx, .paged = paged, .edit = &edit, .count = 1ULL, .size = args->size);
    if (written != FILE_PAGE_DONE)
    {
        // a write cut short leaves the shadow its bytes, and the next put goes after them
        (void)platform_file_size(paged->shadow, &paged->shadow_used);
        return written;
    }
    paged->shadow_used = from + args->size;
    *args->at_out = from;
    return FILE_PAGE_DONE;
}

FilePageAnswer file_paging_shadow_lines(const FilePagingShadowCfg *args)
{
    unsigned long long from = 0ULL;
    if ((args->size != 0ULL) && (args->text[args->size - 1ULL] != '\n'))
    {
        return FILE_PAGE_PAST_TEXT;
    }
    const FilePageAnswer written = EMBED_CALL(file_paging_shadow_put, FilePagingShadowCfg, .paged = args->paged,
                                              .text = args->text, .size = args->size, .at_out = &from);
    if (written == FILE_PAGE_DONE)
    {
        const FilePageEdit edit = {.text = args->text, .size = args->size};
        FilePagePieces pieces = {EMBED_NULL, args->run + *args->runs, 0u};
        EMBED_CALL(edit_append, FilePagingEditCtx, .pieces = &pieces, .edit = &edit, .shadow_from = from);
        *args->runs += pieces.count;
    }
    return written;
}

FilePageAnswer file_paging_shadow_read(const FilePagingShadowCfg *args)
{
    unsigned long long read = 0ULL;
    if (args->paged->temporary != 0ULL)
    {
        return file_paging_temporary_read(args) ? FILE_PAGE_DONE : FILE_PAGE_SHADOW_UNREAD;
    }
    const int whole =
        (args->size == 0ULL) ||
        (platform_file_read_at(args->paged->shadow, args->at, args->bytes, args->size, &read) && (read == args->size));
    return whole ? FILE_PAGE_DONE : FILE_PAGE_SHADOW_UNREAD;
}

FilePageAnswer file_paging_put_each(const FilePagingPutEachCfg *args)
{
    FilePaged *const paged = args->paged;
    int done = 0;
    const unsigned long long total = EMBED_CALL(file_paging_total, FilePagingCfg, .paged = paged, .done = &done);
    unsigned long long size = 0ULL;
    unsigned long long before = 0ULL;
    for (unsigned long long at = 0ULL; at < args->count; at += 1ULL)
    {
        const FilePageEdit *const edit = &args->edit[at];
        if ((edit->from < before) || (edit->from > edit->to) || (edit->to > total))
        {
            return FILE_PAGE_PAST_TEXT;
        }
        for (unsigned long long run = 0ULL; run < edit->runs; run += 1ULL)
        {
            // a run past the bytes of the shadow would read as lines that no put wrote
            if (!edit->run[run].written || (edit->run[run].from > edit->run[run].to) ||
                (edit->run[run].to > paged->shadow_used))
            {
                return FILE_PAGE_SHADOW_UNREAD;
            }
        }
        if (edit->size > FILE_PAGE_PUT)
        {
            return FILE_PAGE_PUT_LARGER;
        }
        // bytes past the last line end are in no line, and a put that took them would lose them
        if ((edit->size != 0ULL) && (edit->text[edit->size - 1ULL] != '\n'))
        {
            return FILE_PAGE_PAST_TEXT;
        }
        before = edit->to;
        size += edit->size;
    }
    if (args->count == 0ULL)
    {
        return FILE_PAGE_DONE;
    }
    // a file opened with no shadow is for reads alone, and no put changes it
    if (paged->shadow[0] == '\0')
    {
        return FILE_PAGE_SHADOW_UNWRITTEN;
    }
    const unsigned long long from = paged->shadow_used;
    const FilePageAnswer written = EMBED_CALL(edits_written, FilePagingEditCtx, .paged = paged, .edit = args->edit,
                                              .count = args->count, .size = size);
    if (written != FILE_PAGE_DONE)
    {
        // a write cut short leaves the shadow its bytes, and the next put goes after them
        (void)platform_file_size(paged->shadow, &paged->shadow_used);
        return written;
    }
    paged->shadow_used = from + size;
    const FilePageAnswer replaced = EMBED_CALL(pieces_replaced, FilePagingEditCtx, .paged = paged, .edit = args->edit,
                                               .count = args->count, .shadow_from = from);
    paged->edits += (replaced == FILE_PAGE_DONE) ? 1ULL : 0ULL;
    return replaced;
}

FilePageAnswer file_paging_put(const FilePagingPutCfg *args)
{
    const FilePageEdit edit = {.from = args->from, .to = args->to, .text = args->text, .size = args->size};
    return EMBED_CALL(file_paging_put_each, FilePagingPutEachCfg, .paged = args->paged, .edit = &edit, .count = 1ULL);
}

// The line `line` of `paged` put after the file at `path` with `ending` bytes of a line end before it. It goes by
// offset through the stage, and thus its length has no bound
static FilePageAnswer long_line_written(FilePaged *paged, unsigned long long line, const char *path, VerbaLinea *stage,
                                        unsigned long long ending)
{
    FilePageLinePlace place = {0};
    FilePageAnswer answer = file_paging_line_found(paged, line, &place);
    int written = EMBED_CALL(stage_written, FilePagingEditCtx, .path = path, .stage = stage);
    mmgr_line_put_n(stage, paged->eol, ending);
    for (unsigned long long offset = 0ULL; written && (answer == FILE_PAGE_DONE) && (offset < place.size);)
    {
        const unsigned long long left = place.size - offset;
        // the stage keeps its last byte for the end of its text
        const unsigned long long room = stage->capacity - stage->at - 1ULL;
        const unsigned long long size = (left < room) ? left : room;
        answer = file_paging_line_part(paged, &place, offset, stage->out + stage->at, size);
        // the part has `size` bytes, which the room of the stage holds
        stage->at += (embed_word)size;
        offset += size;
        written =
            (answer != FILE_PAGE_DONE) || EMBED_CALL(stage_written, FilePagingEditCtx, .path = path, .stage = stage);
    }
    return ((answer == FILE_PAGE_DONE) && !written) ? FILE_PAGE_UNWRITTEN : answer;
}

FilePageAnswer file_paging_lines_write(const FilePagingOpenCfg *args)
{
    FilePaged *const paged = args->paged;
    int done = 0;
    const unsigned long long total = EMBED_CALL(file_paging_total, FilePagingCfg, .paged = paged, .done = &done);
    if (!done)
    {
        return FILE_PAGE_INDEX_OPEN;
    }
    // The lines go to the file through a stage of FILE_PAGE_WRITE_STAGE bytes. The code writes the stage whenever the
    // next line does not fit. It writes a line wider than the stage as it lies in the read
    char *const cell = g_platform_guard->temporary_buf_alloc(FILE_PAGE_WRITE_STAGE, paged->owner);
    if (cell == EMBED_NULL)
    {
        return FILE_PAGE_NO_ROOM;
    }
    if (!platform_file_written(args->path, "", 0ULL))
    {
        g_platform_guard->buf_release(cell, paged->owner);
        return FILE_PAGE_UNWRITTEN;
    }
    VerbaLinea stage = mmgr_line_over(cell, FILE_PAGE_WRITE_STAGE);
    FilePageLines lines = {0};
    lines.owner = paged->owner;
    const unsigned long long eol_size = cellul.len(&(CatenaFinitaCfg){.src = paged->eol, .cap = 3u});
    unsigned long long block_max = FILE_PAGE_BLOCK;
    unsigned long long line_longer = 0ULL;
    FilePageAnswer answer = FILE_PAGE_DONE;
    int written = 1;
    for (unsigned long long from = 0ULL; written && (answer == FILE_PAGE_DONE) && (from < total);)
    {
        unsigned long long to = from;
        answer = EMBED_CALL(file_paging_block_read, FilePagingBlockCfg, .paged = paged, .from = from, .total = total,
                            .block_max = &block_max, .to = &to, .line = &line_longer, .lines = &lines);
        if (answer == FILE_PAGE_LINE_LONGER)
        {
            answer = long_line_written(paged, from, args->path, &stage, (from > 0ULL) ? eol_size : 0ULL);
            to = from + 1ULL;
        }
        for (unsigned long long at = 0ULL; written && (answer == FILE_PAGE_DONE) && (at < lines.count); at += 1ULL)
        {
            const unsigned long long ending = ((from + at) > 0ULL) ? eol_size : 0ULL;
            const char *const line = lines.text + lines.start[at];
            if ((stage.at + ending + lines.length[at]) >= stage.capacity)
            {
                written = EMBED_CALL(stage_written, FilePagingEditCtx, .path = args->path, .stage = &stage);
            }
            if ((ending + lines.length[at]) >= stage.capacity)
            {
                written = written && platform_file_appended(args->path, paged->eol, ending) &&
                          platform_file_appended(args->path, line, lines.length[at]);
            }
            else
            {
                mmgr_line_put_n(&stage, paged->eol, ending);
                mmgr_line_put_n(&stage, line, lines.length[at]);
            }
        }
        from = to;
    }
    written = written && EMBED_CALL(stage_written, FilePagingEditCtx, .path = args->path, .stage = &stage);
    g_platform_guard->buf_release(cell, paged->owner);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    if ((answer != FILE_PAGE_DONE) || !written)
    {
        (void)platform_file_removed(args->path);
    }
    return (answer != FILE_PAGE_DONE) ? answer : (written ? FILE_PAGE_DONE : FILE_PAGE_UNWRITTEN);
}

// The record of `paged`, whose index is whole, into `copy`. Two words of the index can still change then: the thread that
// read the index clears `read_state` last, and a caller sets `cancel` at any time. A copy of all the bytes at once would
// race with them. Each atomic word thus goes by a load and a store. No thread reads an index for the copy, and its
// `read_state` is 0. The words lie one after another in the record, and the plain fields lie before and after them
static void paged_record_copied(FilePaged *copy, const FilePaged *paged)
{
    const embed_word words = EMBED_OFFSETOF(FilePaged, index) + EMBED_OFFSETOF(FilePageIndex, starts);
    const embed_word rest = EMBED_OFFSETOF(FilePaged, index) + EMBED_OFFSETOF(FilePageIndex, mixed);
    // Explicit casts take the two records as their bytes
    memor.cpy(&(MemoriaCfg){.dst = copy, .src = paged, .bytes = words});
    memor.cpy(&(MemoriaCfg){.dst = (unsigned char *)copy + rest,
                            .src = (const unsigned char *)paged + rest,
                            .bytes = EMBED_SIZEOF(*paged) - rest});
    EMBED_ATOMIC_STORE(&copy->index.starts, EMBED_ATOMIC_LOAD(&paged->index.starts));
    EMBED_ATOMIC_STORE(&copy->index.lines, EMBED_ATOMIC_LOAD(&paged->index.lines));
    EMBED_ATOMIC_STORE(&copy->index.done, 1u);
    EMBED_ATOMIC_STORE(&copy->index.read_state, 0u);
    EMBED_ATOMIC_STORE(&copy->index.cancel, EMBED_ATOMIC_LOAD(&paged->index.cancel));
}

FilePageAnswer file_paging_copy(const FilePagingCopyCfg *args)
{
    const FilePaged *const paged = args->paged_read;
    const embed_word bytes = (embed_word)paged->pieces * EMBED_SIZEOF(FilePagePiece);
    if (!EMBED_ATOMIC_LOAD(&paged->index.done))
    {
        return FILE_PAGE_INDEX_OPEN;
    }
    FilePagePiece *const pieces = g_platform_guard->temporary_buf_alloc(bytes, paged->owner);
    const CarcerMovableEntry *const kept =
        (pieces != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(bytes, paged->owner) : EMBED_NULL;
    if (kept == EMBED_NULL)
    {
        g_platform_guard->buf_release(pieces, paged->owner);
        return FILE_PAGE_NO_ROOM;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = paged->piece, .offset = 0u, .dst = pieces, .bytes = bytes});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = kept, .src = pieces, .bytes = bytes});
    g_platform_guard->buf_release(pieces, paged->owner);
    paged_record_copied(args->copy, paged);
    args->copy->piece = kept;
    return FILE_PAGE_DONE;
}

void file_paging_copy_free(const FilePagingCopyCfg *args)
{
    (void)g_platform_guard->movable_buf_release(args->copy->piece, args->copy->owner);
    memor.set(&(MemoriaCfg){.dst = args->copy, .val = 0, .bytes = EMBED_SIZEOF(*args->copy)});
}
