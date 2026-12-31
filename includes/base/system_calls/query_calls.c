// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_calls.c: the query's calls of the system that the platform makes, each under the query's own argument records
// (platform.h). The calls into the system are the platform's, and none of them is here
#include "../../platform/platform.h"
#include "../../program/program_names.h"
#include "query_internal.h"

// The removal walks the tree with one path, and thus it holds the same stack at any depth. It goes into a folder's first
// folder until it reaches one with no folder in it. It removes that one and goes back up to its parent, which it lists
// again. It ends at the first entry that does not go, as the folder that holds it cannot go
int query_tree_removed(const QueryTreeCfg *args)
{
    char at[QUERY_PATH_MAX_LEN];
    char child[QUERY_PATH_MAX_LEN];
    const unsigned long long top = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = EMBED_SIZEOF(at)});
    if (top == EMBED_SIZEOF(at))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = at, .src = args->path, .bytes = top + 1u});
    unsigned long long length = top;
    for (;;)
    {
        QueryRemoval removal = {at, 1, 0, child};
        const int listed = EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = at,
                                      .each = args->entry_removed, .context_bytess = &removal);
        if (!listed || !removal.whole)
        {
            return 0;
        }
        if (removal.has_folder)
        {
            length = cellul.len(&(CatenaFinitaCfg){.src = child, .cap = EMBED_SIZEOF(child)});
            memor.cpy(&(MemoriaCfg){.dst = at, .src = child, .bytes = length + 1u});
            continue;
        }
        if (!args->folder_removed(at))
        {
            return 0;
        }
        if (length == top)
        {
            return 1;
        }
        // the parent: the path before the separator that the walk put before the folder's name
        while (at[length - 1u] != args->separator)
        {
            length -= 1u;
        }
        length -= 1u;
        at[length] = '\0';
    }
}

void query_pause(const QueryMillisecondsCtx *args)
{
    platform_paused(args->milliseconds);
}

// the platform's output modes, in the order of the query's: none, piped, own, piped alone
static const unsigned int s_query_outputs[4] = {PLATFORM_OUTPUT_NONE, PLATFORM_OUTPUT_JOINED, PLATFORM_OUTPUT_OWN,
                                                PLATFORM_OUTPUT_ALONE};

int query_process_start(const QueryStartedCtx *args)
{
    // a mode that the query does not name sends the output and the errors to nothing
    const unsigned int mode = ((args->output >= 0) && (args->output < 4)) ? (unsigned int)args->output : 0u;
    char why[QUERY_PATH_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    const PlatformStart start = {.words = args->words,
                                 .folder = args->folder,
                                 .output = s_query_outputs[mode],
                                 .windowless = 1,
                                 .err_msg = &err_msg};
    const int started = platform_program_started(&start, args->started);
    (void)mmgr_line_finish(&err_msg);
    if (!started && (args->err_msg != EMBED_NULL))
    {
        mmgr_line_put(args->err_msg, why);
    }
    return started;
}

unsigned long long query_process_read(const QueryProcessPieceCtx *args)
{
    return platform_program_read(args->process->out, args->piece, args->capacity_u64);
}

long long query_process_wait(const QueryProcessCtx *args)
{
    PlatformProgram *const process = args->process_out;
    if (process->process == 0ULL)
    {
        return -1LL;
    }
    const long long code = platform_program_waited(process);
    platform_program_closed(process);
    return code;
}

unsigned long long query_now(void)
{
    return platform_epoch_seconds();
}

int query_is_folder(const QueryPathSecondsCtx *args)
{
    return platform_folder_is(args->path);
}

// what one walk of a folder hands to the platform: the query's own call of each entry and its context
typedef struct
{
    void (*each)(const EachNameIsFolderCfg *args);
    void *context;
} QueryCallsEach;

// one entry of the folder, which the platform heard, passed on to the query's own call
static void query_calls_entry(void *walk, const char *name, int folder)
{
    // Explicit cast takes the context that query_folder_each gave as the walk that it holds
    const QueryCallsEach *const each = (const QueryCallsEach *)walk;
    EMBED_CALL(each->each, EachNameIsFolderCfg, .context = each->context, .name = name, .is_folder = folder);
}

int query_folder_each(const QueryFolderEachCtx *args)
{
    QueryCallsEach each = {args->each, args->context_bytess};
    return platform_folder_listed(args->folder, query_calls_entry, &each);
}

int query_folder_init(const QueryFolderContextCtx *args)
{
    // a folder of the query is the reader's to change, and the reader's group's to read and to search
    return platform_folders_made(args->folder, 0750u);
}

int query_environment_set(const QueryNameCtx *args)
{
    return platform_environment_set(args->name, args->value);
}

int query_environment_read(const QueryNameValueCtx *args)
{
    if (platform_environment(args->name, args->value_out, args->capacity) != 0ULL)
    {
        return 1;
    }
#if defined(PROGRAM_SETTING_ALSO)
    // a setting of the program with no value reads under the second front of its settings
    if (cellul.starts(&(CatenaFinitaCfg){.src = args->name, .other = PROGRAM_SETTING "_", .cap = NAME_MAX_LEN}))
    {
        char also[NAME_MAX_LEN];
        VerbaLinea line = {also, EMBED_SIZEOF(also), 0ULL};
        mmgr_line_put(&line, PROGRAM_SETTING_ALSO);
        mmgr_line_put(&line, args->name + (EMBED_SIZEOF(PROGRAM_SETTING) - 1u));
        return (mmgr_line_finish(&line) != 0ULL) &&
               (platform_environment(also, args->value_out, args->capacity) != 0ULL);
    }
#endif
    return 0;
}

int query_environment_write(const QueryNameOutCtx *args)
{
    char s_value[QUERY_ENVIRONMENT_MAX_LEN];
    const int read = EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = args->name,
                                .value_out = s_value, .capacity = EMBED_SIZEOF(s_value));
    if (read)
    {
        mmgr_line_put(args->out, s_value);
    }
    return read && mmgr_line_ok(args->out);
}

// the sinks of this thread's writes to the terminal, its output and its errors. EMBED_NULL where they go to the
// standard output and its errors
static _Thread_local VerbaLinea *t_query_terminal_sink;
static _Thread_local VerbaLinea *t_query_terminal_errors_sink;

void query_terminal_sink(const QueryErrorsCtx *args)
{
    t_query_terminal_sink = args->sink;
    t_query_terminal_errors_sink = (args->errors_sink != EMBED_NULL) ? args->errors_sink : args->sink;
}

int query_terminal_sinks(void)
{
    return t_query_terminal_sink != EMBED_NULL;
}

int query_terminal_sunk(const QueryErrorsCtx *args)
{
    VerbaLinea *const sink = args->errors ? t_query_terminal_errors_sink : t_query_terminal_sink;
    if (sink == EMBED_NULL)
    {
        return 0;
    }
    // Explicit cast: the write is a piece of text in memory, which an embed_word counts
    (void)mmgr_line_put_n(sink, args->text, (embed_word)args->length);
    // a write that ends a line goes on at once. Thus the reader sees each line as it comes
    if ((args->length != 0ULL) && (args->text[args->length - 1ULL] == '\n'))
    {
        (void)mmgr_line_flush(sink);
    }
    return 1;
}
