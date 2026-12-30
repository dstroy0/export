// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document.h: the texts open in the editors of the window, each a list of lines of UTF-16 units. A text splits at each
// "\n", with a "\r" before it taken off. A view writes each change to a text into the store as it makes it, as the
// edits of its document (view.c). A text stored here goes once its holder lets it go.
//
// Find runs here, for every search of the find bar of a view. For text sought as it is, with case, or without case
// where it is ASCII, the sift reads the lines of the text joined. It reads in one pass, a block of units at a time, and
// each line ends with "\n", which no line or query holds. For a pattern, and for text sought without case outside
// ASCII, the call matches a line at a time. So it does for whole words beside a character outside ASCII. It uses the
// regular expressions that the colorer reads.
//
// The calls of document.c and diff.c are base's. The calls of the store and of the walk are tabvla's
#ifndef DOCUMENT_H
#define DOCUMENT_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/system_calls/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct DocumentKeyCfg DocumentKeyCfg;
typedef struct DocumentErrMsgCfg DocumentErrMsgCfg;
typedef struct DocumentLinesCfg DocumentLinesCfg;
typedef struct DocumentOutCfg DocumentOutCfg;
typedef struct DocumentOutNeedleCfg DocumentOutNeedleCfg;
typedef struct DocumentLinesOutCfg DocumentLinesOutCfg;
typedef struct DocumentOutKeyHeadInputCfg DocumentOutKeyHeadInputCfg;
typedef struct DocumentKeyLineCfg DocumentKeyLineCfg;
typedef struct DocumentTextCfg DocumentTextCfg;
typedef struct DocumentLineUnitsCfg DocumentLineUnitsCfg;
typedef struct DocumentUnitsCfg DocumentUnitsCfg;
typedef struct DocumentOutThenCfg DocumentOutThenCfg;
typedef struct DocumentKeyLowCfg DocumentKeyLowCfg;
typedef struct DocumentKeyFromCfg DocumentKeyFromCfg;
typedef struct DocumentKeyGrammarCfg DocumentKeyGrammarCfg;
typedef struct DocumentContextCfg DocumentContextCfg;
typedef struct DocumentTextSizeCfg DocumentTextSizeCfg;
typedef struct DocumentUnitsCountCfg DocumentUnitsCountCfg;
typedef struct DocumentCfg DocumentCfg;
typedef struct DocumentColoredCfg DocumentColoredCfg;
typedef struct DocumentKeyColumnsCfg DocumentKeyColumnsCfg;
typedef struct DocumentOutGrammarCfg DocumentOutGrammarCfg;

// A place in a text: its line and its col, both from 0, the col in UTF-16 units
typedef struct
{
    unsigned long long line;
    unsigned long long col;
} Position;

// One change between an older text and a newer, passed to a caller with its `context`. The lines of the newer text from
// `now_from` to before `now_to` are in place of those of the older from `then_from` to before `then_to`, lines counted
// from 0. A change that only takes lines out has `now_to` at `now_from`. One that only puts lines in has `then_to` at
// `then_from`.
typedef struct
{
    void *context;
    unsigned int now_from;
    unsigned int now_to;
    unsigned int then_from;
    unsigned int then_to;
} EachHunkCfg;

// A text that the shadow of a paged text has already: the byte that it starts at, and the line ends in it. Then the
// byte of its table there, or 0 for none (file_paging.h). An edit with one has no `text`, and its `length` bytes are in
// the shadow. Only an edit of a paged text can have one
typedef struct
{
    unsigned long long at;
    unsigned long long lines;
    unsigned long long table;
} EditKept;

// One edit of a change, as the document of a view writes it: the span that it removes, and what it writes, `length`
// bytes
typedef struct
{
    Position from;
    Position to;
    const char *text;
    unsigned long long length;
    const EditKept *kept;
} Edit;

// How many lines a text holds, and how many units in all
typedef struct
{
    unsigned long long lines;
    unsigned long long units;
} EditorShape;

// What find seeks and how, as the find bar of a view sets it:
//
// - `query`: the query
// - `regex`: a pattern or not
// - `match_case`: with case or not
// - `word_text`: whole words or not
typedef struct
{
    const char *query;
    int regex;
    int match_case;
    int word_text;
} DocNeedle;

// the state of a line where the walk did not color it, and the place of its runs where it saves none
#define DOC_UNCOLORED 0xffffffffu
#define DOC_NO_RUNS 0xffffffffu

// The lines of a text, of UTF-16 units, in storage that the holder gives:
//
// - `unit`, `units_max` and `used`: the units
// - `start` and `length`: where each line starts in the units, and how many it holds
// - `lines_max`, `lines` and `full`: the lines
// - `crlf`: whether the read found the lines ending in a carriage return and a newline
//
// For a text that the walk colors, and EMBED_NULL for a text that it does not:
//
// - `begun` and `ended`: the state that the walk colored each line from, and the state that it ends in,
//   DOC_UNCOLORED for a line not colored
// - `regions`: the regions that the roles of its grammar open and close on it, as the walk colored it
//   (document_internal.h)
// - `runs`: the place of the runs that the walk found on it, among the saved runs of the text, DOC_NO_RUNS where
//   it saves none
typedef struct
{
    unsigned short *unit;
    unsigned long long units_max;
    unsigned long long used;
    unsigned long long *start;
    unsigned long long *length;
    unsigned int lines_max;
    unsigned int lines;
    int full;
    int crlf;
    unsigned int *begun;
    unsigned int *ended;
    unsigned int *regions;
    unsigned int *runs;
} Lines;

// a call that takes one match of find: its line, from col and to col
typedef void (*Found3)(const Found3Cfg *args);

// The marks of a stored text: its lines, and whether it is a paged text. Then the serial of its lines and states, the
// count of its states, and the count of its colors
typedef struct
{
    unsigned long long lines;
    int paged;
    unsigned long long serial;
    unsigned int states;
    unsigned int colors;
} DocumentMarks;

// the most lines above a run of lines with no colors that the walk colors with the run, from root. It does so where the
// line above the run ends in no known state
#define DOC_PREFIX 300u

// what the walk calls on its thread after a step that passes on the colors or folds of lines that a view reads. The
// call takes no argument: the runs of the lines are in the branch for the reader.
typedef void (*DocColored)(void);
// A read of the names that the tokens of the text under `key` take. That is the names table of its grammar, which the
// grammar store owns (highlight.h). The empty name is first, and the name of a run is a place among them. `name` is a
// place, `text` a name to find, and `out` the line that a name goes after. `serial` takes the serial of the table at
// its build
typedef struct
{
    const char *key;
    unsigned int name;
    const char *text;
    VerbaLinea *out;
    unsigned int *serial;
} DocumentNamesCfg;

typedef struct
{
    const char *key;
    const unsigned long long *number;
    unsigned long long count;
    int mirrored;
} DocumentRunsCfg;
// A read of the runs the document saves for the line `line` of the text under `key`. Where `mirrored` is 1, the line's
// runs end at the columns its mirrored view shows. `run` is a run of the line, `column` takes its first column, and
// `name` takes its name's place among the names the text's tokens take
typedef struct
{
    const char *key;
    unsigned long long line;
    int mirrored;
    unsigned int run;
    unsigned int *column;
    unsigned int *name;
} DocumentLineRunCfg;
// One bar of the minimap, a run the grammar names: its first cell, its width in cells and its name
typedef struct
{
    unsigned int start;
    unsigned int width;
    unsigned int name;
} DocumentMapBar;
// The head of a movable cell of the minimap's lines: the first line and how many, and the bars of them all. The bars'
// first places follow the head, one for each line and one more, then the bars. The bars of a line go from its place to
// the next line's place
typedef struct
{
    unsigned long long from;
    unsigned int count;
    unsigned int bars;
} DocumentMapHead;
// the offset in a map's cell of the place of line `at_`'s first bar, and of bar `bar_` of a map of `count_` lines
#define DOCUMENT_MAP_LINE_AT(at_)                                                                                      \
    (EMBED_SIZEOF(DocumentMapHead) + ((unsigned long long)(at_) * EMBED_SIZEOF(unsigned int)))
#define DOCUMENT_MAP_BAR_AT(count_, bar_)                                                                              \
    (DOCUMENT_MAP_LINE_AT((unsigned long long)(count_) + 1ULL) +                                                       \
     ((unsigned long long)(bar_) * EMBED_SIZEOF(DocumentMapBar)))
typedef struct
{
    const char *key;
    unsigned long long first;
    unsigned long long last;
    unsigned int tab;
    const CellOwner *owner;
    const CarcerMovableEntry *map;
    unsigned long long *capacity;
    unsigned long long bytes;
} DocumentMapCfg;

typedef struct
{
    const char *key;
    unsigned long long first;
    unsigned long long last;
    Position cursor;
    void (*each)(const EachTextLengthCfg *args);
    void *context;
} DocumentWordsCfg;

typedef void (*FoldEach)(const FoldEachCfg *args);

struct DocumentKeyCfg
{
    const char *key;
    unsigned long long first;
    unsigned long long last;
    unsigned long long *size_pointer;
    char *state;
    unsigned long long capacity;
    const CellOwner *owner;
    VerbaLinea *out;
    void (*each)(const EachTextLengthCfg *args);
    void *context;
};

struct DocumentErrMsgCfg
{
    VerbaLinea *err_msg;
    const char *key;
    EditorShape *shape;
    const Edit *const *changes;
    const unsigned int *edits;
    unsigned int count_u32;
};

struct DocumentLinesCfg
{
    const Lines *lines;
    const DocNeedle *needle;
    unsigned long long max;
    VerbaLinea *err_msg;
    Found3 each;
    void *context;
};

struct DocumentOutCfg
{
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *key;
    const Edit *const *changes;
    const unsigned int *edits;
    unsigned int count_u32;
    // for one edit of a paged text, the byte of the shadow that its text starts at. EMBED_NULL for a call without it
    unsigned long long *put_at;
};

struct DocumentOutNeedleCfg
{
    VerbaLinea *out;
    const DocNeedle *needle;
    unsigned long long max;
    VerbaLinea *err_msg;
    const char *key;
};

struct DocumentLinesOutCfg
{
    const Lines *lines;
    VerbaLinea *out;
    const DocNeedle *needle;
    unsigned long long max;
    VerbaLinea *err_msg;
};

struct DocumentOutKeyHeadInputCfg
{
    const char *key;
    int head_given;
    const char *head;
    unsigned long long head_size;
    void (*each)(const EachHunkCfg *args);
    void *context;
};

struct DocumentKeyLineCfg
{
    const char *key;
    unsigned int line;
    unsigned long long col;
    unsigned int *opener;
    unsigned int max_u32;
};

struct DocumentTextCfg
{
    const char *text;
    unsigned long long size;
    const char *key;
    EditorShape *shape;
};

struct DocumentLineUnitsCfg
{
    const char *key;
    unsigned long long line;
    unsigned long long *count;
    unsigned short *dst;
    unsigned long long capacity;
    unsigned long long from;
};

struct DocumentUnitsCfg
{
    const unsigned short *units;
    unsigned long long count;
    unsigned long long at;
    unsigned long long *consumed;
};

struct DocumentOutThenCfg
{
    const Lines *then;
    const Lines *now;
    void (*each)(const EachHunkCfg *args);
    void *context;
};

struct DocumentKeyLowCfg
{
    const char *key;
    unsigned long long *low;
    unsigned long long *high;
};

struct DocumentKeyFromCfg
{
    const char *key;
    unsigned long long from;
    unsigned long long to;
};

struct DocumentKeyGrammarCfg
{
    const char *key;
    const char *grammar;
};

struct DocumentContextCfg
{
    void *context;
    const char *key;
    FoldEach each_fold_each;
};

struct DocumentTextSizeCfg
{
    const char *text;
    unsigned long long size;
    Lines *lines_out;
};

struct DocumentUnitsCountCfg
{
    const unsigned short *units;
    unsigned long long count;
    VerbaLinea *out;
};

struct DocumentCfg
{
    const char *key;
};

struct DocumentColoredCfg
{
    DocColored colored;
    int threaded;
};

struct DocumentKeyColumnsCfg
{
    const char *key;
    unsigned long long columns;
};

struct DocumentOutGrammarCfg
{
    VerbaLinea *out;
    const char *grammar;
};

#endif
