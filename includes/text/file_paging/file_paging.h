// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging.h: a file that the code reads and writes a window at a time. The code never holds the file whole.
//
// An index records the byte that each 1024th line starts at. A read of lines starts at the nearest start that the
// index records before them. The code splits the lines at each "\n", and takes off a "\r" before it. A file that ends
// in "\n" has an empty line last.
//
// The text is a list of pieces. Each piece is a run of the file's lines or a run of lines in the shadow. The shadow is
// a file that the caller names, and an edit writes its lines there. An edit takes the lines that it reaches out of
// their pieces, and puts a piece of its own lines in their place. The code never writes the file itself. A write puts
// every piece in turn into a file that the caller names (file_paging_index.c, file_paging_lines.c,
// file_paging_edit.c)
#ifndef FILE_PAGING_H
#define FILE_PAGING_H
#include "../../platform/platform.h"
#include "embed_atomic.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct FilePagingOpenCfg FilePagingOpenCfg;
typedef struct FilePagingCfg FilePagingCfg;
typedef struct FilePagingLinesCfg FilePagingLinesCfg;
typedef struct FilePagingReadCfg FilePagingReadCfg;
typedef struct FilePagingRangesCfg FilePagingRangesCfg;
typedef struct FilePagingBlockCfg FilePagingBlockCfg;
typedef struct FilePagingLineCfg FilePagingLineCfg;
typedef struct FilePagingPutCfg FilePagingPutCfg;
typedef struct FilePagingPutEachCfg FilePagingPutEachCfg;
typedef struct FilePagingPieceCfg FilePagingPieceCfg;
typedef struct FilePagingCopyCfg FilePagingCopyCfg;
typedef struct FilePagingShadowCfg FilePagingShadowCfg;
typedef struct FilePagingTableCfg FilePagingTableCfg;
typedef struct FilePagingSpanCfg FilePagingSpanCfg;
typedef struct FilePagingNameCfg FilePagingNameCfg;
typedef struct FilePagingPartCfg FilePagingPartCfg;

// How many lines apart the index records a start, and how many bytes apart at max. Thus a read of long lines starts
// near them. A long put makes pieces of about that many bytes too, as a read of a line of it reads a whole piece.
//
// Also the max starts that the index records, and the lines that a write reads at a time. Also the max lines and bytes
// that one read gives
#define FILE_PAGE_STEP 1024ULL
#define FILE_PAGE_SPAN (64ULL * 1024ULL)
#define FILE_PAGE_STARTS (1u << 18u)
#define FILE_PAGE_BLOCK 16384ULL
#define FILE_PAGE_READ_LINES (1u << 15u)
#define FILE_PAGE_READ_TEXT (1u << 24u)

// the bytes that the index reads at a time, and how many of the file's first bytes set its end of line
#define FILE_PAGE_CHUNK (1ULL << 20u)
#define FILE_PAGE_HEAD (64ULL * 1024ULL)

// The last bytes that the index read, which it keeps. A file that grew has them at the same place. Where a line before
// them came or went, other bytes are there
#define FILE_PAGE_TAIL 512u

// the max bytes of the lines of one edit, and the bytes that a write stages before each write to its file
#define FILE_PAGE_PUT (1u << 25u)
#define FILE_PAGE_WRITE_STAGE (1ULL << 20u)

// The answer of a call. FILE_PAGE_DONE is success, and each other value names the refusal. The file did not read,
// the index has no start yet, or the pool did not meet a cell. The shadow did not read or did not take a write.
//
// A line is longer than one read holds, and its number goes into the call's `line`. A put reaches past the text, or its
// edits do not go up. An edit of it holds more than FILE_PAGE_PUT bytes. The index did not read the whole file before a
// write. The write's file did not take the text. The file is not the one that the text read (file_saving.c)
typedef enum
{
    FILE_PAGE_DONE = 0,
    FILE_PAGE_UNREAD,
    FILE_PAGE_UNINDEXED,
    FILE_PAGE_NO_ROOM,
    FILE_PAGE_SHADOW_UNREAD,
    FILE_PAGE_SHADOW_UNWRITTEN,
    FILE_PAGE_LINE_LONGER,
    FILE_PAGE_PAST_TEXT,
    FILE_PAGE_PUT_LARGER,
    FILE_PAGE_INDEX_OPEN,
    FILE_PAGE_UNWRITTEN,
    FILE_PAGE_CHANGED
} FilePageAnswer;

// The index of a file's lines as far as the code read it. That is the byte that a line starts at, recorded
// FILE_PAGE_STEP lines or FILE_PAGE_SPAN bytes after the one before, whichever comes first. Also the line that each
// is, in order. Each list is a movable cell of `starts_max`, sized to the file, at most FILE_PAGE_STARTS. Also how
// many lines there are, whether the index is whole, whether its read goes on, and whether the read must stop.
//
// `mixed` is 1 where a line of the file has another end than its first line. It counts once the index is whole
typedef struct
{
    const CarcerMovableEntry *start;
    const CarcerMovableEntry *line;
    unsigned long long starts_max;
    // the atomic words lie between `starts` and `mixed`, and file_paging_copy counts on that (file_paging_edit.c)
    embed_atomic_u64 starts;
    embed_atomic_u64 lines;
    embed_atomic_u32 done;
    embed_atomic_u32 read_state;
    embed_atomic_u32 cancel;
    int mixed;
    unsigned long long read_to;
    unsigned int tail_size;
    unsigned char tail[FILE_PAGE_TAIL];
} FilePageIndex;

// `size` bytes that a write took from the file at its byte `from`, and put at the byte `to` of the new file
typedef struct
{
    unsigned long long from;
    unsigned long long to;
    unsigned long long size;
} FilePageSpan;

// a range that a write took, for the call of the caller of the write, with the context of that caller
typedef struct
{
    FilePageSpan span;
    void *context;
} FilePageTakenCfg;

// the starts that FilePageStarts has room for at first. It doubles where it is full
#define FILE_PAGE_STARTS_FIRST 512ULL

// The index of a file as its write made it, for the open of that file. The first `count` numbers of the cell `at` are
// the bytes of the starts, and those of the cell `line` are their lines. The list grows from one call to the next. Thus
// each is a movable cell, with room for `capacity` numbers. `last_at` and `last_line` are the last start.
//
// Then the lines and the bytes of the file. `mixed` is as in FilePageIndex, and `crlf` is 1 where the lines end in
// "\r\n". `known` is 0 where the write made no index, and the open then reads the file for it.
//
// `spanned` is 1 where the write went by ranges, and it gave each of them to `taken`. `last` is the last byte that
// file_paging_starts_read took
typedef struct
{
    const CarcerMovableEntry *at;
    const CarcerMovableEntry *line;
    unsigned long long last_at;
    unsigned long long last_line;
    unsigned long long count;
    unsigned long long capacity;
    unsigned long long lines;
    unsigned long long size;
    int mixed;
    int crlf;
    int known;
    int spanned;
    unsigned char last;
    const CellOwner *owner;
} FilePageStarts;

// A run of lines. Of the file, it is from a line to before another, with `open` for up to the file's end, however many
// lines the index finds. Else it is `lines` lines in the shadow, from its byte `from` to before its byte `to`, each
// ended by "\n".
//
// `first` is the lines of the text before the piece, with none counted for the open piece. A put sets it
typedef struct
{
    int written;
    unsigned long long from;
    unsigned long long to;
    int open;
    unsigned long long lines;
    unsigned long long first;
} FilePagePiece;

// The place of a text whose lines are in many places of the shadow. Its table alone has them
#define FILE_PAGE_SCATTERED (~0ULL)

// The table of a text in the shadow, as its bytes come. `at` is the byte that the text starts at, which the caller
// gives, and `size` is the bytes that came. The byte past the first line end follows, then the open piece: its start,
// the last line end and its lines. These four count from `at`.
//
// `opened` is 1 past the first line end. Then come the whole pieces, their count and the room for them. They are in the
// movable cell `cell`, as they grow from one call to the next, or at `run`, where the caller has room for every piece.
// `lost` is 1 where the pool had no room for one.
//
// The table of a scattered text begins with `at` as FILE_PAGE_SCATTERED and `opened` as 1. The caller put its first
// line at `opening_at`, with `opening` bytes, and `size` begins as those. Its last line is at `tail_at`, with `tail`
// bytes
typedef struct
{
    unsigned long long at;
    unsigned long long size;
    unsigned long long opening;
    unsigned long long start;
    unsigned long long ended;
    unsigned long long lines;
    int opened;
    int lost;
    const CarcerMovableEntry *cell;
    FilePagePiece *run;
    unsigned long long runs;
    unsigned long long capacity;
    unsigned long long opening_at;
    unsigned long long tail_at;
    unsigned long long tail;
} FilePageTable;

// A file open paged. That is its path and its shadow's, the shadow's bytes, the file's size and the end of line that
// its first line ends with. Also its index, and its pieces in a movable cell sized to them. Also the count of the puts
// that changed it since it opened, and the owner of every cell that the code takes for it.
//
// At most one piece is open. `open_at` is its place among the pieces, or their count where none is, and `open_from` is
// its first line of the file. `lines_closed` is the lines of all the others. A count of the lines reads no piece.
//
// `temporary` is the handle of a shadow that the system removes, and 0 where the shadow is at its path
typedef struct
{
    char path[PLATFORM_PATH_BYTES];
    char shadow[PLATFORM_PATH_BYTES];
    unsigned long long temporary;
    unsigned long long shadow_used;
    unsigned long long size;
    const char *eol;
    FilePageIndex index;
    const CarcerMovableEntry *piece;
    unsigned int pieces;
    unsigned int open_at;
    unsigned long long open_from;
    unsigned long long lines_closed;
    unsigned long long edits;
    const CellOwner *owner;
} FilePaged;

// An edit: the `size` bytes at `text`, lines each ended by "\n", in place of the lines from `from` to before `to`.
// Where `run` is there, the lines are in the shadow already, as file_paging_shadow_lines put them. The edit then has
// the `runs` pieces at `run`, and no text. A put writes no byte of them, and thus their size has no bound
typedef struct
{
    unsigned long long from;
    unsigned long long to;
    const char *text;
    unsigned long long size;
    const FilePagePiece *run;
    unsigned long long runs;
} FilePageEdit;

// The lines of a text from `from` to before `to`
typedef struct
{
    unsigned long long from;
    unsigned long long to;
} FilePageRange;

// Lines that a read gives, each with where it starts in the text and its bytes as the file holds them. One cell holds
// the starts, the lengths and the text, sized to the lines requested and the bytes they take. That is up to
// FILE_PAGE_READ_LINES lines and FILE_PAGE_READ_TEXT bytes, past which the read is full
typedef struct
{
    unsigned char *cell;
    unsigned long long *start;
    unsigned long long *length;
    unsigned long long lines_max;
    unsigned long long count;
    char *text;
    unsigned long long text_max;
    unsigned long long used;
    int full;
    const CellOwner *owner;
} FilePageLines;

// the file at `path` open as `paged`, its shadow at `shadow`, every cell taken for `owner`. Its index has its first
// start and has not read. The caller reads it through file_paging_index_read. An empty `shadow` opens the file for
// reads alone, and each put gives FILE_PAGE_SHADOW_UNWRITTEN. An empty `path` opens the shadow alone, with no text. Its
// bytes come and go through file_paging_shadow_put and file_paging_shadow_read, and it takes no cell.
//
// With `temporary` 1, the system removes a shadow with no text at the close, or as the process ends however it ends. It
// is at `shadow` in the time between, and on a system other than Windows it has no name there. The open gives
// FILE_PAGE_SHADOW_UNWRITTEN where the system refuses the file, and where `path` names a text.
//
// With `starts` of the write that made the file, the index is whole at once where they fit it. The caller then has
// no index to read (file_paging_index.c)
FilePageAnswer file_paging_open(const FilePagingOpenCfg *args);
// The index of `paged` read a chunk at a time to the file's end, or until its `cancel` is 1. The read holds a pass
// of the pool between chunks. It ends where the pool refuses a pass or a cell, and where the file does not read. The
// index is whole only where the read came to the end. The next call goes on from there (file_paging_index.c)
void file_paging_index_read(const FilePagingCfg *args);
// Whether the file of `paged` has more bytes now, after the ones that the index read. The index is then open again, and
// file_paging_index_read reads the new bytes alone. The lines before them stay as they are.
//
// 0 where the index is not whole, the text has an edit, or the file is another one. Its last bytes tell that
// (file_paging_index.c)
int file_paging_grown(const FilePagingCfg *args);
// the cells of `paged` given back, and its shadow removed where it has one. Its index read must be over
// (file_paging_index.c)
void file_paging_close(const FilePagingCfg *args);
// how many lines the index of `paged` read so far (file_paging_index.c)
unsigned long long file_paging_indexed(const FilePagingCfg *args);
// the lines of `paged` in all as far as the index read them, and whether the index is whole, into `done`
// (file_paging_index.c)
unsigned long long file_paging_total(const FilePagingCfg *args);
// how many lines `piece` holds when the index read `indexed` lines (file_paging_index.c)
unsigned long long file_paging_piece_lines(const FilePagingPieceCfg *args);
// the bytes that the lines of `paged` from `from` to before `to` read, as the code knows them (file_paging_lines.c)
unsigned long long file_paging_reach(const FilePagingReadCfg *args);
// the lines of `paged` from `from` to before `to`, as far as it holds them, into `lines`. The call takes a larger cell
// for them where theirs is too small. A read cut short marks the lines full (file_paging_lines.c)
FilePageAnswer file_paging_lines_get(const FilePagingReadCfg *args);
// The lines of the `count` ranges at `range`, one range after the other in `lines`. The ranges go up, and two can
// touch. A list that does not go up gives FILE_PAGE_PAST_TEXT. A read past the bounds of `lines` marks them full. The
// lines that it gives are then the first of the list with none left out, and the caller goes on after them
// (file_paging_lines.c)
FilePageAnswer file_paging_ranges_get(const FilePagingRangesCfg *args);
// The lines of `paged` from `from`, up to `*block_max` of them and none past `total`, read whole into `lines`. A read
// that is full gives the lines that it has, and the line after the last goes into `to`. Where the line `from` alone
// fills the read, the answer is FILE_PAGE_LINE_LONGER, and its number from 1 goes into `line`.
// file_paging_line_read then reads it by offset. Lines of a file with fewer bytes than its index read give
// FILE_PAGE_UNREAD (file_paging_lines.c)
FilePageAnswer file_paging_block_read(const FilePagingBlockCfg *args);
// Up to `size` bytes of the line `line` of `paged` from its byte `offset`, read into `bytes`. Their count goes into
// `got`, and the bytes of the whole line into `length`. A line has no bound here, and its line end is no part of it.
// An offset at the end of the line or past it reads 0 bytes. A line past the text gives FILE_PAGE_PAST_TEXT
// (file_paging_line.c)
FilePageAnswer file_paging_line_read(const FilePagingLineCfg *args);

// the lines stored in a cell of `lines_first` lines and `text_first` bytes (file_paging_lines.c)
FilePageAnswer file_paging_lines_reserve(const FilePagingLinesCfg *args);
// the lines emptied, with their cell kept (file_paging_lines.c)
void file_paging_lines_clear(const FilePagingLinesCfg *args);
// whether `lines_more` lines and `text_more` bytes fit: 1, or 0 with the lines full (file_paging_lines.c)
int file_paging_lines_capacity(const FilePagingLinesCfg *args);
// a line of `size` bytes at `bytes` put after the lines, with the lines full where it does not fit
// (file_paging_lines.c)
void file_paging_lines_append(const FilePagingLinesCfg *args);
// the cell of the lines given back (file_paging_lines.c)
void file_paging_lines_free(const FilePagingLinesCfg *args);

// the `size` bytes at `text`, lines each ended by "\n", put in place of the lines of `paged` from `from` to before
// `to`. The bytes go after the shadow's, and a piece of them takes the place of those lines (file_paging_edit.c)
FilePageAnswer file_paging_put(const FilePagingPutCfg *args);
// The `count` edits at `edit` put as one put, in one walk over the pieces. The lines of each edit are the lines of the
// text before the call. No edit starts before the end of the edit before it. Every edit goes in, or the text stays as
// it is with the refusal given. A text whose last line has no "\n" gives FILE_PAGE_PAST_TEXT (file_paging_edit.c)
FilePageAnswer file_paging_put_each(const FilePagingPutEachCfg *args);
// every line of `paged` written to the file at `path`, which the call makes or replaces. The lines end in the end of
// line of the file's first line. The index must be whole.
//
// The write gives each range that it takes from the file to `taken`, in the order of both files, and it keeps none.
// The index of the new file goes into `starts` where the caller has one, and the caller frees it
// (file_paging_write.c)
FilePageAnswer file_paging_write(const FilePagingOpenCfg *args);
// `starts` made as the index of a file with no byte yet, in cells of `owner`. 1, or 0 where the pool has no room
// (file_paging_write.c)
int file_paging_starts_begun(FilePageStarts *starts, const CellOwner *owner);
// The next `size` bytes of the file of `starts` put in it. A caller that reads a file for its own use makes the index
// with it. The open of that file then reads none of it (file_paging_write.c)
void file_paging_starts_read(FilePageStarts *starts, const unsigned char *bytes, unsigned long long size);
// The index of `paged` copied into `starts`, for the next open of its file. 1, or 0 where it is not whole, the text has
// an edit or the pool has no room (file_paging_write.c)
int file_paging_starts_of(const FilePaged *paged, FilePageStarts *starts);
// the cells of `starts` given back (file_paging_write.c)
void file_paging_starts_free(FilePageStarts *starts);
// The text of `paged_read` as it is now, into `copy`, whose index must be whole. The copy has its own pieces, and it
// reads the file, the shadow and the index of `paged_read`. Thus a write of the copy gives this text while edits change
// `paged_read`, which must stay open. The free gives back the pieces of the copy, and no other cell
// (file_paging_edit.c)
FilePageAnswer file_paging_copy(const FilePagingCopyCfg *args);
void file_paging_copy_free(const FilePagingCopyCfg *args);

// The `size` bytes at `text` put after the bytes of the shadow, and the byte that they start at into `at_out`. No line
// of the text reads them. A step of undo keeps a long text there, and it takes no room of the pool. The bytes stay
// until the close of the text (file_paging_edit.c)
FilePageAnswer file_paging_shadow_put(const FilePagingShadowCfg *args);
// `size` bytes of the shadow from its byte `at`, read into `bytes`. A put of the text has its bytes there too, from the
// `shadow_used` before it. FILE_PAGE_SHADOW_UNREAD is the answer where the shadow has fewer (file_paging_edit.c)
FilePageAnswer file_paging_shadow_read(const FilePagingShadowCfg *args);
// The shadow of `paged` mapped whole, for a read where it lies, with its size in `*size`. A put after the call changes
// no byte of the map, and a later map has its bytes too. The caller lets each map go through platform_file_unmapped
// before the close of `paged`. EMBED_NULL where the system cannot map it (file_paging_shadow.c)
const unsigned char *file_paging_shadow_mapped(const FilePaged *paged, unsigned long long *size);

// The path of the shadow with the number `number` of this process into `path`, PATH_MAX_LEN bytes. The shadows of a
// program have the folder `name` in its own folder, and the call makes it. 1, or 0 where the system has no place for
// it (file_paging_shadow.c)
int file_paging_shadow_named(const FilePagingNameCfg *args);
// each shadow of the folder `name` whose process runs no more, removed (file_paging_shadow.c)
void file_paging_shadows_swept(const FilePagingNameCfg *args);

// The `size` bytes at `text`, whole lines each ended by "\n", put after the bytes of the shadow. Their pieces go into
// `run`, after the `*runs` there, and `*runs` counts them too. No line of the text reads them until an edit has them.
// `run` has room for one piece and one more for each FILE_PAGE_SPAN bytes. A long text thus comes in a part at a time,
// and an edit puts it in as a whole (file_paging_edit.c)
FilePageAnswer file_paging_shadow_lines(const FilePagingShadowCfg *args);
// The pieces of a text that the shadow has already, the `size` bytes from its byte `at`. The text can start and end
// inside a line. The bytes to its first line end, that one with them, go into `opening`. The byte of the text that its
// last line starts at goes into `closing`. The lines between the two get pieces as file_paging_shadow_lines gives them.
// Both are `size` for a text with no line end.
//
// `table` is the byte of the table of that text, or 0 for a text with none. With the table, the call reads no byte of
// the text. Else it reads all of them, FILE_PAGE_CHUNK bytes at a time. It does so too where the table is not whole.
//
// A scattered text has `at` as FILE_PAGE_SCATTERED, and its table must be whole. `run` then has room for `run_max`
// pieces (file_paging_shadow_runs_max). The bytes of the first line and of the last line start at `opening_at` and at
// `closing_at`, where the caller asks for them (file_paging_table.c)
FilePageAnswer file_paging_shadow_runs(const FilePagingShadowCfg *args);
// the most pieces that file_paging_shadow_runs gives for the text of `at`, `size` and `table` (file_paging_table.c)
unsigned long long file_paging_shadow_runs_max(const FilePagingShadowCfg *args);

// The next `size` bytes at `text` of the text of `table`, which starts as zeros and its `at`. The call reads no paged
// text, and any thread can make the table while edits go on (file_paging_table.c)
void file_paging_table_text(const FilePagingTableCfg *args);
// The whole lines of `copy` from `from` to before `to`, put after the lines of the scattered text of `table`. A piece
// that the shadow has already goes into the table as it is. The lines of the file go through `put`, about
// FILE_PAGE_WRITE_STAGE bytes at a time. Each part is whole lines, and `put` gives the byte of the shadow that the part
// starts at.
//
// `copy` is a copy of a paged text (file_paging_copy), and any thread can make the table while edits go on. An answer
// of `put` other than FILE_PAGE_DONE ends the call with that answer (file_paging_table.c)
FilePageAnswer file_paging_table_lines(const FilePagingSpanCfg *args);
// The table put after the bytes of the shadow, and its cell given back. The return is the byte that it starts at. It is
// 0 where the pool or the shadow had no room, and the text then has no table (file_paging_table.c)
unsigned long long file_paging_table_put(const FilePagingTableCfg *args);
// the cell of a table given back, and the table made empty (file_paging_table.c)
void file_paging_table_free(const FilePagingTableCfg *args);

struct FilePagingOpenCfg
{
    FilePaged *paged;
    const char *path;
    const char *shadow;
    int temporary;
    FilePageStarts *starts;
    void (*taken)(const FilePageTakenCfg *args);
    void *context;
    const CellOwner *owner;
};

struct FilePagingNameCfg
{
    const char *name;
    unsigned long long number;
    char *path;
};

struct FilePagingCopyCfg
{
    const FilePaged *paged_read;
    FilePaged *copy;
};

struct FilePagingShadowCfg
{
    FilePaged *paged;
    const char *text;
    char *bytes;
    unsigned long long size;
    unsigned long long at;
    unsigned long long *at_out;
    FilePagePiece *run;
    unsigned long long *runs;
    unsigned long long *opening;
    unsigned long long *closing;
    unsigned long long table;
    unsigned long long run_max;
    unsigned long long *opening_at;
    unsigned long long *closing_at;
};

// a part of a scattered text for the shadow, and where its byte there goes
struct FilePagingPartCfg
{
    const char *text;
    unsigned long long size;
    unsigned long long *at_out;
    void *context;
};

struct FilePagingSpanCfg
{
    FilePageTable *table;
    FilePaged *copy;
    unsigned long long from;
    unsigned long long to;
    FilePageAnswer (*put)(const FilePagingPartCfg *part);
    void *context;
    const CellOwner *owner;
};

struct FilePagingTableCfg
{
    FilePageTable *table;
    FilePaged *paged;
    const char *text;
    unsigned long long size;
    const CellOwner *owner;
};

struct FilePagingCfg
{
    FilePaged *paged;
    int *done;
};

struct FilePagingLinesCfg
{
    FilePageLines *lines;
    unsigned long long lines_first;
    unsigned long long text_first;
    unsigned long long lines_more;
    unsigned long long text_more;
    const char *bytes;
    unsigned long long size;
    const CellOwner *owner;
};

struct FilePagingReadCfg
{
    FilePaged *paged;
    unsigned long long from;
    unsigned long long to;
    FilePageLines *lines;
};

struct FilePagingRangesCfg
{
    FilePaged *paged;
    const FilePageRange *range;
    unsigned long long count;
    FilePageLines *lines;
};

struct FilePagingBlockCfg
{
    FilePaged *paged;
    unsigned long long from;
    unsigned long long total;
    unsigned long long *block_max;
    unsigned long long *to;
    unsigned long long *line;
    FilePageLines *lines;
};

struct FilePagingLineCfg
{
    FilePaged *paged;
    unsigned long long line;
    unsigned long long offset;
    char *bytes;
    unsigned long long size;
    unsigned long long *got;
    unsigned long long *length;
};

struct FilePagingPutCfg
{
    FilePaged *paged;
    unsigned long long from;
    unsigned long long to;
    const char *text;
    unsigned long long size;
};

struct FilePagingPutEachCfg
{
    FilePaged *paged;
    const FilePageEdit *edit;
    unsigned long long count;
};

struct FilePagingPieceCfg
{
    const FilePagePiece *piece;
    unsigned long long indexed;
};

#endif
