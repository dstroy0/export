// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_internal.h: the calls that the platforms give the query beyond query_calls.h (query_calls.c, windows_query.c,
// posix_query.c), and the tables that reach them. Each table names a function of export alone
#ifndef QUERY_INTERNAL_H
#define QUERY_INTERNAL_H
#include "../callback_cfg/callback_cfg.h"
#include "../pool/pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "memoria_operor/memoria_operor.h"
#include "query_calls.h"

// where a started process's output and errors go: nowhere, or piped back to this process. Also where this process's own
// go, or its output alone piped back and its errors nowhere
#define QUERY_OUTPUT_NONE 0

#define QUERY_OUTPUT_PIPED 1

// One listing of a folder in a removal. It holds the folder and whether each entry that is no folder went. It also
// holds the path of the first folder in it, which the removal goes into next
typedef struct
{
    const char *folder;
    int whole;
    int has_folder;
    char *child;
} QueryRemoval;

// A folder to remove with all that is in it: its path, and the separator of the system. `entry_removed` takes one entry
// of a listing, whose context is a QueryRemoval, and `folder_removed` an empty folder
typedef struct
{
    const char *path;
    char separator;
    void (*entry_removed)(const EachNameIsFolderCfg *args);
    int (*folder_removed)(const char *path);
} QueryTreeCfg;

// the folder of `args` removed whole: 1, or 0 where an entry of it stays (query_calls.c)
int query_tree_removed(const QueryTreeCfg *args);

typedef struct
{
    int (*environment_set)(const QueryNameCtx *args);
} QueryNameNsTable;
EMBED_TABLE_LAYOUT(QueryNameNsTable, environment_set);
EMBED_TABLE_STORAGE QueryNameNsTable query_name_internal EMBED_UNUSED = {
    .environment_set = query_environment_set,
};

typedef struct
{
    int (*environment_write)(const QueryNameOutCtx *args);
} QueryNameOutNs;
EMBED_TABLE_LAYOUT(QueryNameOutNs, environment_write);
EMBED_TABLE_STORAGE QueryNameOutNs query_name_out_internal EMBED_UNUSED = {
    .environment_write = query_environment_write,
};

typedef struct
{
    int (*modified_set)(const QueryPathSecondsTypeCtx *args);
} QueryPathSecondsTypeNs;
EMBED_TABLE_LAYOUT(QueryPathSecondsTypeNs, modified_set);
EMBED_TABLE_STORAGE QueryPathSecondsTypeNs query_path_seconds_type_internal EMBED_UNUSED = {
    .modified_set = query_modified_set,
};

typedef struct
{
    int (*path_full)(const QueryCapacityPathCtx *args);
} QueryCapacityPathNs;
EMBED_TABLE_LAYOUT(QueryCapacityPathNs, path_full);
EMBED_TABLE_STORAGE QueryCapacityPathNs query_capacity_path_internal EMBED_UNUSED = {
    .path_full = query_path_full,
};

typedef struct
{
    unsigned long long (*terminal_line_read)(const QueryCapacityLineCtx *args);
} QueryCapacityLineNs;
EMBED_TABLE_LAYOUT(QueryCapacityLineNs, terminal_line_read);
EMBED_TABLE_STORAGE QueryCapacityLineNs query_capacity_line_internal EMBED_UNUSED = {
    .terminal_line_read = query_terminal_line_read,
};

#endif
