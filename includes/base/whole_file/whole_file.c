// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// whole_file.c: a whole file in one write, as whole_file.h specifies. It goes through the file calls of the platform,
// which make each file durable and put it in its place
#include "whole_file.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// `path` with `suffix` after it into `out`, which has room for WHOLE_FILE_PATH_MAX_LEN: 1, or 0 where it does not fit
static int whole_file_named(const char *path, const char *suffix, char *out)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word more = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = suffix, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((length + more) >= WHOLE_FILE_PATH_MAX_LEN)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = path, .bytes = length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + length, .src = suffix, .bytes = more + 1u);
    return 1;
}

#if WHOLE_FILE_SEALS
_Static_assert(WHOLE_FILE_PATH_MAX_LEN <= KSG_PATH_MAX_LEN, "a path of the writer fits a seal");

int whole_file_type_sealed(const char *path)
{
    return ksg_type_sealed(path);
}

// each leaf written after those before it in the seal that the call writes
static int whole_file_leaf(void *context, const unsigned char *leaf, unsigned long long line)
{
    (void)line;
    const WholeFile *const writing = context;
    return platform_file_put(writing->seal, leaf, KSG_SIGNUM_BYTES);
}

// the places of the seal of the file `path`: 1, or 0 where one does not fit
static int whole_file_seal_named(WholeFile *writing, const char *path, const char *beside)
{
    return whole_file_named(path, KSG_SUFFIX, writing->seal_path) &&
           whole_file_named(writing->seal_path, beside, writing->seal_part);
}

// the seal begun beside its place: 1, or 0 where its make failed
static int whole_file_seal_begun(WholeFile *writing)
{
    unsigned char head[KREP_HEAD_BYTES];
    ksg_head(head);
    writing->seal = platform_file_made(writing->seal_part);
    return (writing->seal >= 0) && platform_file_put(writing->seal, head, EMBED_SIZEOF(head)) &&
           ksg_seal_begun(&writing->sealing, whole_file_leaf, writing);
}

static int whole_file_seal_put(WholeFile *writing, const char *bytes, unsigned long long size)
{
    return ksg_seal_bytes(&writing->sealing, bytes, size);
}

// the seal ended with its root and its trailer, and closed. An end with `ok` 0 closes it alone. The result is 1 where
// each byte of it went
static int whole_file_seal_ended(WholeFile *writing, int ok)
{
    unsigned char trailer[KSG_TRAILER_BYTES];
    const int whole = ok && ksg_seal_ended(&writing->sealing, writing->root, trailer) &&
                      platform_file_put(writing->seal, trailer, EMBED_SIZEOF(trailer));
    return platform_file_closed(writing->seal) && whole;
}

static void whole_file_seal_removed(const WholeFile *writing)
{
    (void)platform_file_removed(writing->seal_part);
}

static int whole_file_seal_placed(const WholeFile *writing)
{
    return platform_file_placed(writing->seal_part, writing->seal_path);
}
#else
// A program with no ksg seals no type. The handle of a seal thus stays at -1, and no call below runs
int whole_file_type_sealed(const char *path)
{
    (void)path;
    return 0;
}

static int whole_file_seal_named(const WholeFile *writing, const char *path, const char *beside)
{
    (void)writing;
    (void)path;
    (void)beside;
    return 0;
}

static int whole_file_seal_begun(const WholeFile *writing)
{
    (void)writing;
    return 0;
}

static int whole_file_seal_put(const WholeFile *writing, const char *bytes, unsigned long long size)
{
    (void)writing;
    (void)bytes;
    (void)size;
    return 0;
}

static int whole_file_seal_ended(const WholeFile *writing, int ok)
{
    (void)writing;
    (void)ok;
    return 0;
}

static void whole_file_seal_removed(const WholeFile *writing)
{
    (void)writing;
}

static int whole_file_seal_placed(const WholeFile *writing)
{
    (void)writing;
    return 0;
}
#endif

int whole_file_begun(WholeFile *writing, const char *path, const char *beside)
{
    writing->file = -1;
    writing->seal = -1;
    writing->whole = 0;
    const int sealed = whole_file_type_sealed(path);
    if (!whole_file_named(path, "", writing->path) || !whole_file_named(path, beside, writing->part) ||
        (sealed && !whole_file_seal_named(writing, path, beside)))
    {
        return 0;
    }
    writing->file = platform_file_made(writing->part);
    if (writing->file < 0)
    {
        return 0;
    }
    writing->whole = !sealed || whole_file_seal_begun(writing);
    return writing->whole;
}

int whole_file_put(void *context, const char *bytes, unsigned long long size)
{
    WholeFile *const writing = context;
    writing->whole = writing->whole && platform_file_put(writing->file, (const unsigned char *)bytes, size) &&
                     ((writing->seal < 0) || whole_file_seal_put(writing, bytes, size));
    return writing->whole;
}

int whole_file_ended(WholeFile *writing, int whole)
{
    int ok = whole && writing->whole;
    const int sealed = writing->seal >= 0;
    if (sealed)
    {
        ok = whole_file_seal_ended(writing, ok);
    }
    if (writing->file >= 0)
    {
        ok = platform_file_closed(writing->file) && ok;
    }
    // the lines before closed both files, and a second end closes neither again
    writing->file = -1;
    writing->seal = -1;
    if (!ok)
    {
        (void)platform_file_removed(writing->part);
        if (sealed)
        {
            whole_file_seal_removed(writing);
        }
        return 0;
    }
    // the file goes first: a write cut between the two leaves the new file beside a seal of the old, which fails
    ok = platform_file_placed(writing->part, writing->path);
    if (sealed && !ok)
    {
        whole_file_seal_removed(writing);
    }
    return ok && (!sealed || whole_file_seal_placed(writing));
}

// the most bytes of the name that a file has beside its place as whole_file_written writes it: a dot, this process's id
// and `.writing`
#define WHOLE_FILE_BESIDE_MAX_LEN 48u

WholeFile *whole_file_opened(const char *path)
{
    char beside[WHOLE_FILE_BESIDE_MAX_LEN];
    VerbaLinea named = {beside, EMBED_SIZEOF(beside), 0u, EMBED_NULL, EMBED_NULL, 0u};
    mmgr_line_ch(&named, '.');
    mmgr_line_decimal(&named, platform_process_id(), 1u);
    mmgr_line_put(&named, ".writing");
    // The writer holds its paths, too large for a thread's stack, and so it takes a cell. A make that failed then
    // leaves no handle to close, because the cell starts at zeros
    WholeFile *const writing = (WholeFile *)platform_cell_cleared(
        1u, EMBED_SIZEOF(WholeFile), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (writing == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    writing->file = -1;
    writing->seal = -1;
    if ((mmgr_line_finish(&named) != 0u) && whole_file_begun(writing, path, beside))
    {
        return writing;
    }
    // a begin that made the file and then failed leaves it open beside its place, and the end takes it away
    if (writing->file >= 0)
    {
        (void)whole_file_ended(writing, 0);
    }
    platform_cell_released(writing, platform_place_g_program_owner);
    return EMBED_NULL;
}

int whole_file_closed(WholeFile *writing, int whole)
{
    if (writing == EMBED_NULL)
    {
        return 0;
    }
    const int ok = whole_file_ended(writing, whole);
    platform_cell_released(writing, platform_place_g_program_owner);
    return ok;
}

int whole_file_written(const char *path, const void *bytes, unsigned long long size)
{
    WholeFile *const writing = whole_file_opened(path);
    const int put = (writing != EMBED_NULL) && whole_file_put(writing, (const char *)bytes, size);
    return whole_file_closed(writing, put) && put;
}
