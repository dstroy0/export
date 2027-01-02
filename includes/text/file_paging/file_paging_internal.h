// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_internal.h: what the sources of file_paging share. That is the read of a window of a file into a cell of
// the temporary tier
#ifndef FILE_PAGING_INTERNAL_H
#define FILE_PAGING_INTERNAL_H
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "file_paging.h"
#include "memoria_operor/memoria_operor.h"

typedef struct FilePagingWindowCfg FilePagingWindowCfg;

// a start of the index of a file: its place in the index, its line, and the byte that the line starts at
typedef struct
{
    unsigned long long at_index;
    unsigned long long line;
    unsigned long long at;
} FilePageRecord;

// `count` bytes of the file at `path` from its byte `from`, read into a cell of the temporary tier that `owner` holds.
// Their count goes into `size`, fewer where the file ends. The caller gives the cell back before it returns. EMBED_NULL
// where the pool does not meet the cell or the file does not open (file_paging_index.c)
unsigned char *file_paging_window_alloc(const FilePagingWindowCfg *args);

// the lines of the open piece of `paged` where the index has `indexed` lines, or 0 where no piece is open
EMBED_INLINE unsigned long long file_paging_open_lines(const FilePaged *paged, unsigned long long indexed)
{
    return ((paged->open_at < paged->pieces) && (indexed > paged->open_from)) ? (indexed - paged->open_from) : 0ULL;
}

// The piece that has the line `line` of the text, or the last piece for a line past the text. Its first line goes into
// `start_line`. The index has `indexed` lines (file_paging_lines.c)
unsigned int file_paging_piece_found(const FilePaged *paged, unsigned long long indexed, unsigned long long line,
                                     unsigned long long *start_line);
// the piece `at` of `paged`, into `piece` (file_paging_lines.c)
void file_paging_piece_read(const FilePaged *paged, unsigned int at, FilePagePiece *piece);
// the last start of the index of `paged` at the line `line` or before it, into `record` (file_paging_lines.c)
void file_paging_record_before(const FilePaged *paged, unsigned long long line, FilePageRecord *record);
// the start at the place `record->at_index`: 1, or 0 where the index has none there (file_paging_lines.c)
int file_paging_record_at(const FilePaged *paged, FilePageRecord *record);
// A line where it lies: the file that has it, its first byte there, and its bytes with no line end
typedef struct
{
    const char *path;
    unsigned long long at;
    unsigned long long size;
} FilePageLinePlace;

// the place of the line `line` of `paged`, into `place`. FILE_PAGE_PAST_TEXT where the text has no such line
// (file_paging_line.c)
FilePageAnswer file_paging_line_found(const FilePaged *paged, unsigned long long line, FilePageLinePlace *place);
// `size` bytes of the line at `place` from its byte `offset`, all of them in the line, into `bytes`
// (file_paging_line.c)
FilePageAnswer file_paging_line_part(const FilePaged *paged, const FilePageLinePlace *place, unsigned long long offset,
                                     char *bytes, unsigned long long size);
// The shadow that the system removes, made at `path` for `paged`: 1, or 0 where the system refuses the file. Then
// `size` bytes of `text` written at its byte `at`, and `size` bytes from its byte `at` read. Each is 1 where all of
// them went. Last, the file let go, which removes it (file_paging_shadow.c)
int file_paging_temporary_made(FilePaged *paged, const char *path);
int file_paging_temporary_put(const FilePagingShadowCfg *args);
int file_paging_temporary_read(const FilePagingShadowCfg *args);
void file_paging_temporary_left(FilePaged *paged);
// the write of file_paging_write a line at a time, each with the end of the first line (file_paging_edit.c)
FilePageAnswer file_paging_lines_write(const FilePagingOpenCfg *args);

struct FilePagingWindowCfg
{
    const char *path;
    unsigned long long from;
    unsigned long long count;
    unsigned long long *size;
    const CellOwner *owner;
};

#endif
