// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_table.c: the pieces of a text that the shadow of a paged file has. A walk of the text finds them, and a
// table after the text keeps them
#include "file_paging_internal.h"

// the pieces that the cell of a table has room for at first. It doubles as it is full
#define TABLE_RUNS_FIRST 64ULL
// the pieces that one put of the table into the shadow has at most
#define TABLE_STAGE_RUNS 32ULL

// The head of a table in the shadow, with its pieces after it. A read compares the place and the
// bytes of its text, as a table of another text would give wrong lines
typedef struct
{
    unsigned long long at;
    unsigned long long size;
    unsigned long long opening;
    unsigned long long closing;
    unsigned long long opening_at;
    unsigned long long closing_at;
    unsigned long long runs;
} FilePageTableHead;

// Room for one piece more: 1, or 0 where the pool has no cell for it. The room of a caller has every piece, and it
// never grows
static int table_room(FilePageTable *table, const CellOwner *owner)
{
    if (table->runs < table->capacity)
    {
        return 1;
    }
    const unsigned long long capacity = (table->capacity == 0ULL) ? TABLE_RUNS_FIRST : (2ULL * table->capacity);
    const CarcerMovableEntry *const grown =
        g_platform_guard->movable_buf_alloc(capacity * EMBED_SIZEOF(FilePagePiece), owner);
    if (grown == EMBED_NULL)
    {
        return 0;
    }
    if (table->cell != EMBED_NULL)
    {
        platform_movable_copied(table->cell, grown, table->runs * EMBED_SIZEOF(FilePagePiece));
        (void)g_platform_guard->movable_buf_release(table->cell, owner);
    }
    table->cell = grown;
    table->capacity = capacity;
    return 1;
}

// the lines of the shadow from its byte `from` to before its byte `to` put after the pieces, `lines` of them
static void table_run(FilePageTable *table, const CellOwner *owner, unsigned long long from, unsigned long long to,
                      unsigned long long lines)
{
    if ((lines == 0ULL) || table->lost || !table_room(table, owner))
    {
        table->lost = table->lost || (lines != 0ULL);
        return;
    }
    FilePagePiece piece;
    // the bytes between the members go to the shadow too, and they are zeros there
    memor.set(&(MemoriaCfg){.dst = &piece, .val = 0, .bytes = EMBED_SIZEOF(piece)});
    piece.written = 1;
    piece.from = from;
    piece.to = to;
    piece.lines = lines;
    if (table->run != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = &table->run[table->runs], .src = &piece, .bytes = EMBED_SIZEOF(piece)});
    }
    else
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = table->cell,
                                .offset = (embed_word)table->runs * EMBED_SIZEOF(piece),
                                .src = &piece,
                                .bytes = EMBED_SIZEOF(piece)});
    }
    table->runs += 1ULL;
}

// the open piece put after the pieces, where it has a line. The next piece starts after it
static void table_piece(FilePageTable *table, const CellOwner *owner)
{
    table_run(table, owner, table->at + table->start, table->at + table->ended, table->lines);
    table->start = table->ended;
    table->lines = 0ULL;
}

void file_paging_table_text(const FilePagingTableCfg *args)
{
    FilePageTable *const table = args->table;
    for (unsigned long long at = 0ULL; !table->lost && (at < args->size);)
    {
        const char *const newline =
            memor.chr(&(MemoriaCfg){.src = args->text + at, .val = '\n', .bytes = args->size - at});
        if (newline == EMBED_NULL)
        {
            break;
        }
        // the line end is inside the text, at or past `at`
        at = (unsigned long long)(newline - args->text) + 1ULL;
        table->ended = table->size + at;
        table->lines += table->opened ? 1ULL : 0ULL;
        if (!table->opened)
        {
            table->opened = 1;
            table->start = table->ended;
            table->opening = table->ended;
        }
        if ((table->ended - table->start) >= FILE_PAGE_SPAN)
        {
            table_piece(table, args->owner);
        }
    }
    table->size += args->size;
}

// `size` bytes of whole lines at `text`, which the shadow has from its byte `at`, put after the pieces of the table
static void table_part(FilePageTable *table, const CellOwner *owner, const char *text, unsigned long long size,
                       unsigned long long at)
{
    unsigned long long start = 0ULL;
    unsigned long long lines = 0ULL;
    for (unsigned long long next = 0ULL; next < size;)
    {
        const char *const newline = memor.chr(&(MemoriaCfg){.src = text + next, .val = '\n', .bytes = size - next});
        // a line end found is inside the text, at or past `next`
        next = (newline != EMBED_NULL) ? ((unsigned long long)(newline - text) + 1ULL) : size;
        lines += 1ULL;
        if (((next - start) >= FILE_PAGE_SPAN) || (next == size))
        {
            table_run(table, owner, at + start, at + next, lines);
            start = next;
            lines = 0ULL;
        }
    }
    table->size += size;
}

// the `size` bytes at `text`, whole lines, put into the shadow by the call of the caller, and then into the table
static FilePageAnswer span_put(const FilePagingSpanCfg *args, const char *text, unsigned long long size)
{
    unsigned long long at = 0ULL;
    const FilePageAnswer written =
        (size != 0ULL)
            ? args->put(&(FilePagingPartCfg){.text = text, .size = size, .at_out = &at, .context = args->context})
            : FILE_PAGE_DONE;
    if (written == FILE_PAGE_DONE)
    {
        table_part(args->table, args->owner, text, size, at);
    }
    return written;
}

// one line with its line end put on the stage, which goes to the shadow first where the line does not fit. A line past
// the whole stage goes through a cell of its own, as a piece has whole lines
static FilePageAnswer span_line(const FilePagingSpanCfg *args, VerbaLinea *stage, const char *line,
                                unsigned long long length)
{
    FilePageAnswer answer = FILE_PAGE_DONE;
    if ((stage->at + length + 1ULL) >= stage->capacity)
    {
        answer = span_put(args, stage->out, stage->at);
        stage->at = 0ULL;
    }
    if ((length + 1ULL) < stage->capacity)
    {
        mmgr_line_put_n(stage, line, length);
        mmgr_line_ch(stage, '\n');
        return answer;
    }
    char *const cell = g_platform_guard->temporary_buf_alloc(length + 1ULL, args->owner);
    if (cell == EMBED_NULL)
    {
        return FILE_PAGE_NO_ROOM;
    }
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = line, .bytes = length});
    cell[length] = '\n';
    answer = (answer == FILE_PAGE_DONE) ? span_put(args, cell, length + 1ULL) : answer;
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

// The line `line` of the copy put into the shadow after the lines of the stage. Another edit can put bytes there
// between two parts, and a piece has whole lines. Thus the line goes as one part, from a cell of its size
static FilePageAnswer span_long_line(const FilePagingSpanCfg *args, VerbaLinea *stage, unsigned long long line)
{
    FilePageLinePlace place = {0};
    FilePageAnswer answer = span_put(args, stage->out, stage->at);
    stage->at = 0ULL;
    answer = (answer == FILE_PAGE_DONE) ? file_paging_line_found(args->copy, line, &place) : answer;
    if (answer != FILE_PAGE_DONE)
    {
        return answer;
    }
    char *const cell = g_platform_guard->temporary_buf_alloc((embed_word)(place.size + 1ULL), args->owner);
    if (cell == EMBED_NULL)
    {
        return FILE_PAGE_NO_ROOM;
    }
    answer = file_paging_line_part(args->copy, &place, 0ULL, cell, place.size);
    cell[place.size] = '\n';
    answer = (answer == FILE_PAGE_DONE) ? span_put(args, cell, place.size + 1ULL) : answer;
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

// the lines of the copy from `from` to before `to` read, and put into the shadow through the stage
static FilePageAnswer span_copied(const FilePagingSpanCfg *args, VerbaLinea *stage, unsigned long long from,
                                  unsigned long long to)
{
    FilePageLines lines = {.owner = args->owner};
    unsigned long long block_max = FILE_PAGE_BLOCK;
    unsigned long long line_longer = 0ULL;
    FilePageAnswer answer = FILE_PAGE_DONE;
    while ((answer == FILE_PAGE_DONE) && (from < to))
    {
        unsigned long long next = from;
        answer = EMBED_CALL(file_paging_block_read, FilePagingBlockCfg, .paged = args->copy, .from = from, .total = to,
                            .block_max = &block_max, .to = &next, .line = &line_longer, .lines = &lines);
        if (answer == FILE_PAGE_LINE_LONGER)
        {
            answer = span_long_line(args, stage, from);
            from += 1ULL;
            continue;
        }
        // a read with fewer lines than asked for would lose the others
        answer = ((answer == FILE_PAGE_DONE) && (lines.count != (next - from))) ? FILE_PAGE_UNREAD : answer;
        for (unsigned long long at = 0ULL; (answer == FILE_PAGE_DONE) && (at < lines.count); at += 1ULL)
        {
            answer = span_line(args, stage, lines.text + lines.start[at], lines.length[at]);
        }
        from = next;
    }
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    answer = (answer == FILE_PAGE_DONE) ? span_put(args, stage->out, stage->at) : answer;
    stage->at = 0ULL;
    return answer;
}

FilePageAnswer file_paging_table_lines(const FilePagingSpanCfg *args)
{
    const FilePaged *const copy = args->copy;
    const unsigned long long indexed = EMBED_ATOMIC_LOAD(&copy->index.lines);
    char *const cell = g_platform_guard->temporary_buf_alloc(FILE_PAGE_WRITE_STAGE, args->owner);
    if (cell == EMBED_NULL)
    {
        return FILE_PAGE_NO_ROOM;
    }
    VerbaLinea stage = mmgr_line_over(cell, FILE_PAGE_WRITE_STAGE);
    unsigned long long start = 0ULL;
    unsigned long long from = args->from;
    FilePageAnswer answer = FILE_PAGE_DONE;
    for (unsigned int index = (from < args->to) ? file_paging_piece_found(copy, indexed, from, &start) : copy->pieces;
         (answer == FILE_PAGE_DONE) && (from < args->to) && (index < copy->pieces); index += 1u)
    {
        FilePagePiece piece = {0};
        file_paging_piece_read(copy, index, &piece);
        const unsigned long long end =
            start + EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
        const unsigned long long to = (end < args->to) ? end : args->to;
        if (piece.written && (from == start) && (to == end))
        {
            table_run(args->table, args->owner, piece.from, piece.to, piece.lines);
            args->table->size += piece.to - piece.from;
        }
        else if (from < to)
        {
            answer = span_copied(args, &stage, from, to);
        }
        from = (to > from) ? to : from;
        start = end;
    }
    g_platform_guard->buf_release(cell, args->owner);
    answer = ((answer == FILE_PAGE_DONE) && args->table->lost) ? FILE_PAGE_NO_ROOM : answer;
    return ((answer == FILE_PAGE_DONE) && (from < args->to)) ? FILE_PAGE_PAST_TEXT : answer;
}

// the last piece put, and the head of the table made
static FilePageTableHead table_ended(FilePageTable *table, const CellOwner *owner)
{
    const int scattered = table->at == FILE_PAGE_SCATTERED;
    table_piece(table, owner);
    FilePageTableHead head = {.at = table->at,
                              .size = table->size + table->tail,
                              .opening = table->opened ? table->opening : table->size,
                              .closing = (table->opened && !scattered) ? table->ended : table->size,
                              .runs = table->runs};
    head.opening_at = scattered ? table->opening_at : table->at;
    head.closing_at = scattered ? table->tail_at : (table->at + head.closing);
    return head;
}

void file_paging_table_free(const FilePagingTableCfg *args)
{
    if (args->table->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->table->cell, args->owner);
    }
    *args->table = (FilePageTable){0};
}

// The `runs` pieces of the table put into the shadow after its head, a stage at a time, as their cell can move. 1, or 0
// where the shadow took less than all of them
static int table_runs_put(const FilePagingTableCfg *args, unsigned long long runs)
{
    FilePagePiece stage[TABLE_STAGE_RUNS];
    int put = 1;
    for (unsigned long long at = 0ULL; put && (at < runs); at += TABLE_STAGE_RUNS)
    {
        const unsigned long long most = runs - at;
        const unsigned long long size =
            ((most < TABLE_STAGE_RUNS) ? most : TABLE_STAGE_RUNS) * EMBED_SIZEOF(FilePagePiece);
        unsigned long long placed = 0ULL;
        // Explicit cast reads the records as the bytes that the shadow takes
        put = g_platform_guard->movable_buf_read(
                  &(CarcerMovableCfg){.cell = args->table->cell,
                                      .offset = (embed_word)(at * EMBED_SIZEOF(FilePagePiece)),
                                      .dst = stage,
                                      .bytes = (embed_word)size}) &&
              (file_paging_shadow_put(&(FilePagingShadowCfg){
                   .paged = args->paged, .text = (const char *)stage, .size = size, .at_out = &placed}) ==
               FILE_PAGE_DONE);
    }
    return put;
}

unsigned long long file_paging_table_put(const FilePagingTableCfg *args)
{
    FilePaged *const paged = args->paged;
    const FilePageTableHead head = table_ended(args->table, args->owner);
    unsigned long long at = 0ULL;
    // Explicit cast reads the record as the bytes that the shadow takes
    const int put = !args->table->lost &&
                    (file_paging_shadow_put(&(FilePagingShadowCfg){
                         .paged = paged, .text = (const char *)&head, .size = EMBED_SIZEOF(head), .at_out = &at}) ==
                     FILE_PAGE_DONE) &&
                    table_runs_put(args, head.runs);
    file_paging_table_free(args);
    return put ? at : 0ULL;
}

// the head of the table of the text, into `head`: 1, or 0 where the table is not the one of that text
static int table_head_read(const FilePagingShadowCfg *args, FilePageTableHead *head)
{
    // Explicit cast reads the bytes of the shadow into the record
    return (file_paging_shadow_read(&(FilePagingShadowCfg){
                .paged = args->paged, .at = args->table, .bytes = (char *)head, .size = EMBED_SIZEOF(*head)}) ==
            FILE_PAGE_DONE) &&
           (head->at == args->at) && (head->size == args->size) && (head->opening <= head->closing) &&
           (head->closing <= head->size);
}

unsigned long long file_paging_shadow_runs_max(const FilePagingShadowCfg *args)
{
    FilePageTableHead head = {0};
    const unsigned long long walked = (args->size / FILE_PAGE_SPAN) + 1ULL;
    const int tabled = (args->at == FILE_PAGE_SCATTERED) && table_head_read(args, &head);
    // a piece of a table has a line, and a line has a byte
    return (tabled && (head.runs > walked) && (head.runs <= head.size)) ? head.runs : walked;
}

// the places and the counts of `head` given to the caller
static void runs_given(const FilePagingShadowCfg *args, const FilePageTableHead *head)
{
    *args->opening = head->opening;
    *args->closing = head->closing;
    *args->runs = head->runs;
    if (args->opening_at != EMBED_NULL)
    {
        *args->opening_at = head->opening_at;
    }
    if (args->closing_at != EMBED_NULL)
    {
        *args->closing_at = head->closing_at;
    }
}

// The pieces of the text read from its table: 1, or 0 where the table is not whole or is not the one of that text. The
// pieces must have every byte between the first line and the last. Those of a text in one place must also follow one
// another, as a piece out of place would lose lines
static int table_read(const FilePagingShadowCfg *args)
{
    FilePageTableHead head = {0};
    const int scattered = args->at == FILE_PAGE_SCATTERED;
    const unsigned long long most = scattered ? args->run_max : ((args->size / FILE_PAGE_SPAN) + 1ULL);
    // Explicit cast reads the bytes of the shadow into the pieces
    int whole = table_head_read(args, &head) && (head.runs <= most) &&
                (file_paging_shadow_read(&(FilePagingShadowCfg){.paged = args->paged,
                                                                .at = args->table + EMBED_SIZEOF(head),
                                                                .bytes = (char *)args->run,
                                                                .size = head.runs * EMBED_SIZEOF(FilePagePiece)}) ==
                 FILE_PAGE_DONE);
    unsigned long long next = head.at + head.opening;
    unsigned long long bytes = head.opening;
    for (unsigned long long at = 0ULL; whole && (at < head.runs); at += 1ULL)
    {
        const FilePagePiece *const piece = &args->run[at];
        whole = (piece->written == 1) && !piece->open && (scattered || (piece->from == next)) &&
                (piece->to > piece->from) && (piece->lines != 0ULL) && (piece->lines <= (piece->to - piece->from));
        next = piece->to;
        bytes += piece->to - piece->from;
    }
    whole = whole && (bytes == head.closing) &&
            (scattered || ((head.opening_at == head.at) && (head.closing_at == (head.at + head.closing))));
    if (whole)
    {
        runs_given(args, &head);
    }
    return whole;
}

FilePageAnswer file_paging_shadow_runs(const FilePagingShadowCfg *args)
{
    // a text comes before its table, and no table is thus at the byte 0
    if ((args->table != 0ULL) && table_read(args))
    {
        return FILE_PAGE_DONE;
    }
    if (args->at == FILE_PAGE_SCATTERED)
    {
        return FILE_PAGE_SHADOW_UNREAD;
    }
    // the cell of the caller has room for every piece, and the walk makes none
    FilePageTable table = {.at = args->at, .run = args->run, .capacity = (args->size / FILE_PAGE_SPAN) + 1ULL};
    while (table.size < args->size)
    {
        const unsigned long long rest = args->size - table.size;
        const unsigned long long count = (rest < FILE_PAGE_CHUNK) ? rest : FILE_PAGE_CHUNK;
        unsigned long long size = 0ULL;
        unsigned char *const bytes =
            EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = args->paged->shadow,
                       .from = args->at + table.size, .count = count, .size = &size, .owner = args->paged->owner);
        const int read = (bytes != EMBED_NULL) && (size == count);
        if (read)
        {
            // Explicit cast reads the bytes of the shadow as the text that they are
            file_paging_table_text(&(FilePagingTableCfg){
                .table = &table, .text = (const char *)bytes, .size = count, .owner = args->paged->owner});
        }
        g_platform_guard->buf_release(bytes, args->paged->owner);
        if (!read)
        {
            return FILE_PAGE_SHADOW_UNREAD;
        }
    }
    const FilePageTableHead head = table_ended(&table, args->paged->owner);
    runs_given(args, &head);
    return FILE_PAGE_DONE;
}
