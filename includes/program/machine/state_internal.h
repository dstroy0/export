// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// state_internal.h: what state.c and state_save.c share: where the call stores an entry, and a file of them read. Also
// the JSON files of a folder
#ifndef STATE_INTERNAL_H
#define STATE_INTERNAL_H
#include "../../base/pool/pool.h"
#include "embed_dispatch_layout.h"
#include "state.h"

typedef struct StateJsonCtx StateJsonCtx;
typedef struct StateFolderCtx StateFolderCtx;
typedef struct MachineStateCtx MachineStateCtx;

// where the call stores an entry
enum
{
    STATE_SETTINGS,
    STATE_FILE,
    STATE_THEMES,
    STATE_BACKUP
};

// the max bytes of a file of entries read, and so of one written, and the max JSON files of a folder
#define STATE_BYTES (1u << 22u)

#define STATE_FILES 4096u

// The JSON files of a folder, by name, in order, in a cell of their count
typedef struct
{
    char (*name)[ENTRY_NAME_MAX_LEN];
    unsigned int count;
} JsonFiles;

// where the call stores the entry `key` (state.c)
unsigned int state_position(const MachineStateCtx *args);
// the object that the file at `path` contains, read as JSON with comments and commas at the end, into `json`. That is a
// tree of its own sized to the file's tokens and bytes, with `nodes_more` nodes and `text_more` bytes over to begin
// with. It is an empty one where the file is not there or does not read. Its root, JSON_NONE where the pool refuses
// the tree's cell. The call releases the tree through buf_release either way
unsigned int state_map_read(const StateJsonCtx *args);
// The JSON files of `folder` into `files`, by name, in order, with the cell that holds them given back. 1 where the
// list has each of them, as one of a folder that is not there, and 0 where it can lack one
int state_json_files(const StateFolderCtx *args);
// the hash of `text`, the same for the same text
unsigned long long state_text_hash(const char *text);
// 1 where the theme in the file at `path`, of the folder `folder` of themes, was not in the last read of the entries.
// The window does not know that theme, and its list is no reason to take the file out (state.c)
int state_theme_unread(const char *folder, const char *path);

// The theme in the file at `path` read into `json`, a tree of its own: its node. JSON_NONE where the file passes
// STATE_BYTES, where it does not read as JSON, and where the pool has no cell. The caller gives the tree back (state.c)
unsigned int state_theme_read(Json *json, const char *path);

// one entry of the file `name` in `folder`: its key, and its value as the text of JSON
typedef struct
{
    const char *folder;
    const char *name;
    const char *key;
    const char *value;
    VerbaLinea *err_msg;
} StateFileEntryCfg;

// The entry saved in its file, which keeps each other entry. The call makes a file that is not there. 1, or 0 with why
// given where the code cannot read the file whole or cannot write it. The file then stays as it was (state_save.c)
int state_file_entry_saved(const StateFileEntryCfg *args);

struct StateJsonCtx
{
    Json *json;
    const char *path;
    unsigned int nodes_more;
    unsigned long long text_more;
};

struct StateFolderCtx
{
    const char *folder;
    JsonFiles *files;
};

struct MachineStateCtx
{
    const char *key;
};

typedef struct
{
    unsigned int (*place)(const MachineStateCtx *args);
} StateNsTable;
EMBED_TABLE_LAYOUT(StateNsTable, place);
EMBED_TABLE_STORAGE StateNsTable state_internal EMBED_UNUSED = {
    .place = state_position,
};

typedef struct
{
    unsigned int (*map_read)(const StateJsonCtx *args);
} StateJsonNsTable;
EMBED_TABLE_LAYOUT(StateJsonNsTable, map_read);
EMBED_TABLE_STORAGE StateJsonNsTable state_json_internal EMBED_UNUSED = {
    .map_read = state_map_read,
};

typedef struct
{
    int (*json_files)(const StateFolderCtx *args);
} StateFolderNsTable;
EMBED_TABLE_LAYOUT(StateFolderNsTable, json_files);
EMBED_TABLE_STORAGE StateFolderNsTable state_folder_internal EMBED_UNUSED = {
    .json_files = state_json_files,
};

#endif
