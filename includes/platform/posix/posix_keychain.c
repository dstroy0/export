// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_keychain.c: a secret stored in the keychain of a POSIX system. It goes under the name of the program and its
// service, such as "base database", and its account. The program that keeps the secrets is the system's
// (linux/linux_keychain.c, macos/macos_keychain.c). A program with a second name reads and forgets a secret under that
// name too
#include "base/pool/pool.h"
#include "base/system_calls/system_calls.h"
#include "platform/platform_services.h"
#include "program/program_names.h"
#include "text/json_tree/json_tree_calls.h"
#include "text/messages/messages.h"
#include "text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/posix/posix_systems.h"
#include "platform/posix/posix_desktop.h"

#if !defined(_WIN32) && POSIX_HAS_DESKTOP

typedef struct
{
    const RunResult *run_result;
    VerbaLinea *err_msg;
    const char *front;
    const char *service;
    char *name;
} PosixKeychainCtx;

// what the program wrote to its errors, trimmed, into `err_msg`
EMBED_INLINE void keychain_errors(const PosixKeychainCtx *args)
{
    unsigned long long start = 0ULL;
    unsigned long long end = args->run_result->err_size;
    while ((start < end) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = args->run_result->err[start]}) != EMBED_NULL))
    {
        start += 1ULL;
    }
    while ((end > start) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = args->run_result->err[end - 1u]}) != EMBED_NULL))
    {
        end -= 1ULL;
    }
    EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = args->err_msg,
               .text_bytes = (const unsigned char *)args->run_result->err + start, .length = end - start);
}

// the names that a secret can have: the name of the program, then its second name where it has one
static const char *const s_keychain_fronts[] = {
    PROGRAM_NAME,
#if defined(PROGRAM_NAME_ALSO)
    PROGRAM_NAME_ALSO,
#endif
};

#define KEYCHAIN_FRONTS (EMBED_SIZEOF(s_keychain_fronts) / EMBED_SIZEOF(s_keychain_fronts[0]))

// the keychain's name for `service`, `front` and it, into `name`, sized for NAME_MAX_LEN
EMBED_INLINE void keychain_service(const PosixKeychainCtx *args)
{
    VerbaLinea line = {args->name, NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->front);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, args->service);
    mmgr_line_finish(&line);
}

int command_line_keychain_store(const ErrMsgServiceCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_buf = {why, EMBED_SIZEOF(why), 0ULL};
    char named[NAME_MAX_LEN];
    EMBED_CALL(keychain_service, PosixKeychainCtx, .front = PROGRAM_NAME, .service = args->service, .name = named);
    RunResult *const run_result = run_result_alloc();
    const int started = keychain_store_started(named, args, run_result, &err_buf);
    if (!started)
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        mmgr_line_put(args->err_msg, command_line_message(keychain_program()));
        mmgr_line_put(args->err_msg, ": ");
        mmgr_line_put_n(args->err_msg, err_buf.out, err_buf.at);
        return 0;
    }
    const int stored = (run_result->code == 0LL);
    if (!stored)
    {
        EMBED_CALL(keychain_errors, PosixKeychainCtx, .run_result = run_result, .err_msg = args->err_msg);
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return stored;
}

// the secret of `args` under `front`: 1, or 0 where that name has none
static int keychain_front_read(const char *front, const ServiceCtx *args)
{
    char *out = args->out;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_buf = {why, EMBED_SIZEOF(why), 0ULL};
    char named[NAME_MAX_LEN];
    EMBED_CALL(keychain_service, PosixKeychainCtx, .front = front, .service = args->service, .name = named);
    const char *words[KEYCHAIN_WORDS];
    keychain_lookup_words(words, named, args->account);
    RunResult *const run_result = run_result_alloc();
    const int found = EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = EMBED_NULL,
                                 .settings = EMBED_NULL, .count = 0u, .run_result = run_result, .err_msg = &err_buf) &&
                      (run_result->code == 0LL);
    if (found)
    {
        unsigned long long end = run_result->out_size;
        end = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = run_result->out, .at = end,
                         .set = "\n");
        VerbaLinea line = {out, args->capacity, 0ULL};
        EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = &line,
                   .text_bytes = (const unsigned char *)run_result->out, .length = end);
        mmgr_line_finish(&line);
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return found;
}

int command_line_keychain_read(const ServiceCtx *args)
{
    int found = 0;
    for (unsigned int at = 0u; !found && (at < KEYCHAIN_FRONTS); at += 1u)
    {
        found = keychain_front_read(s_keychain_fronts[at], args);
    }
    return found;
}

// the secret of `args` forgotten under `front`: 1, or 0 with why where the program of the keychain does not run
static int keychain_front_forget(const char *front, const ErrMsgServiceCtx *args)
{
    char named[NAME_MAX_LEN];
    EMBED_CALL(keychain_service, PosixKeychainCtx, .front = front, .service = args->service, .name = named);
    const char *words[KEYCHAIN_WORDS];
    keychain_clear_words(words, named, args->account);
    RunResult *const run_result = run_result_alloc();
    const int run_result_well =
        EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = EMBED_NULL, .settings = EMBED_NULL,
                   .count = 0u, .run_result = run_result, .err_msg = args->err_msg);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return run_result_well;
}

int command_line_keychain_forget(const ErrMsgServiceCtx *args)
{
    int well = 1;
    for (unsigned int at = 0u; well && (at < KEYCHAIN_FRONTS); at += 1u)
    {
        well = keychain_front_forget(s_keychain_fronts[at], args);
    }
    return well;
}
#endif
