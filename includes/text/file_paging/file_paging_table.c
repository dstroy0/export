// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_table.c: the pieces of a text that the shadow of a paged file has. A walk of the text finds them, and a
// table after the text keeps them
#include "file_paging_internal.h"

// the pieces that the cell of a table has room for at first. It doubles as it is full
#define TABLE_RUNS_FIRST 64ULL

// The head of a table in the shadow, with its pieces after it. A read compares the place and the
// bytes of its text, as a table of another text would give wrong lines
typedef struct
{
    unsigned long long at;
    unsigned long long size;
    unsigned long long opening;
    unsigned long long closing;
    unsigned long long runs;
} FilePageTableHead;

// room for one piece more: 1, or 0 where the pool has no cell for it
static int table_room(FilePageTable *table, const CellOwner *owner)
{
    if (table->runs < table->capacity)
    {
        return 1;
    }
    const unsigned long long capacity = (table->capacity == 0ULL) ? TABLE_RUNS_FIRST : (2ULL * table->capacity);
    FilePagePiece *const grown = g_platform_guard->temporary_buf_alloc(capacity * EMBED_SIZEOF(*grown), owner);
    if (grown == EMBED_NULL)
    {
        return 0;
    }
    if (table->run != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = grown, .src = table->run, .bytes = table->runs * EMBED_SIZEOF(*grown)});
    }
    g_platform_guard->buf_release(table->run, owner);
    table->run = grown;
    table->capacity = capacity;
    return 1;
}

// the open piece put after the pieces, where it has a line. The next piece starts after it
static void table_piece(FilePageTable *table, const CellOwner *owner)
{
    if ((table->lines != 0ULL) && table_room(table, owner))
    {
        FilePagePiece *const piece = &table->run[table->runs];
        // the bytes between the members go to the shadow too, and they are zeros there
        memor.set(&(MemoriaCfg){.dst = piece, .val = 0, .bytes = EMBED_SIZEOF(*piece)});
        piece->written = 1;
        piece->from = table->at + table->start;
        piece->to = table->at + table->ended;
        piece->lines = table->lines;
        table->runs += 1ULL;
        table->start = table->ended;
        table->lines = 0ULL;
    }
    // a piece with no room leaves its lines, and the table has no use then
    table->lost = table->lost || (table->lines != 0ULL);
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

// the last piece put, and the head of the table made
static FilePageTableHead table_ended(FilePageTable *table, const CellOwner *owner)
{
    table_piece(table, owner);
    return (FilePageTableHead){.at = table->at,
                               .size = table->size,
                               .opening = table->opened ? table->opening : table->size,
                               .closing = table->opened ? table->ended : table->size,
                               .runs = table->runs};
}

void file_paging_table_free(const FilePagingTableCfg *args)
{
    g_platform_guard->buf_release(args->table->run, args->owner);
    *args->table = (FilePageTable){0};
}

unsigned long long file_paging_table_put(const FilePagingTableCfg *args)
{
    FilePaged *const paged = args->paged;
    const FilePageTableHead head = table_ended(args->table, args->owner);
    unsigned long long at = 0ULL;
    unsigned long long after = 0ULL;
    // Explicit casts read the records as the bytes that the shadow takes
    const int put = !args->table->lost &&
                    (file_paging_shadow_put(&(FilePagingShadowCfg){
                         .paged = paged, .text = (const char *)&head, .size = EMBED_SIZEOF(head), .at_out = &at}) ==
                     FILE_PAGE_DONE) &&
                    (file_paging_shadow_put(&(FilePagingShadowCfg){.paged = paged,
                                                                   .text = (const char *)args->table->run,
                                                                   .size = head.runs * EMBED_SIZEOF(FilePagePiece),
                                                                   .at_out = &after}) == FILE_PAGE_DONE);
    file_paging_table_free(args);
    return put ? at : 0ULL;
}

// The pieces of the text read from its table: 1, or 0 where the table is not whole or is not the one of that text. The
// pieces must follow one another from the first line end to the last, as a piece out of place would lose lines
static int table_read(const FilePagingShadowCfg *args)
{
    FilePageTableHead head = {0};
    // Explicit casts read the bytes of the shadow into the records
    const int known =
        (file_paging_shadow_read(&(FilePagingShadowCfg){
             .paged = args->paged, .at = args->table, .bytes = (char *)&head, .size = EMBED_SIZEOF(head)}) ==
         FILE_PAGE_DONE) &&
        (head.at == args->at) && (head.size == args->size) && (head.opening <= head.closing) &&
        (head.closing <= head.size) && (head.runs <= ((head.size / FILE_PAGE_SPAN) + 1ULL)) &&
        (file_paging_shadow_read(&(FilePagingShadowCfg){.paged = args->paged,
                                                        .at = args->table + EMBED_SIZEOF(head),
                                                        .bytes = (char *)args->run,
                                                        .size = head.runs * EMBED_SIZEOF(FilePagePiece)}) ==
         FILE_PAGE_DONE);
    unsigned long long next = head.at + head.opening;
    int whole = known;
    for (unsigned long long at = 0ULL; whole && (at < head.runs); at += 1ULL)
    {
        const FilePagePiece *const piece = &args->run[at];
        whole = (piece->written == 1) && !piece->open && (piece->from == next) && (piece->to > next) &&
                (piece->lines != 0ULL) && (piece->lines <= (piece->to - piece->from));
        next = piece->to;
    }
    whole = whole && (next == (head.at + head.closing));
    if (whole)
    {
        *args->opening = head.opening;
        *args->closing = head.closing;
        *args->runs = head.runs;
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
    *args->opening = head.opening;
    *args->closing = head.closing;
    *args->runs = head.runs;
    return FILE_PAGE_DONE;
}
