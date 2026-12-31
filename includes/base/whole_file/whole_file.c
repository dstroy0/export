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

// Whether the file `path` gets a seal, with the places of the seal where it does: 1, or 0 where a place does not fit. A
// write whose caller asks for no seal still keeps the place of one, as an old seal can be there. That place is empty for
// a type that takes no seal. It is also empty where it does not fit, as no writer can put a seal there
static int whole_file_seal_named(WholeFile *writing, const char *path, const char *beside, int seal)
{
    const int typed = whole_file_type_sealed(path);
    const int placed = typed && whole_file_named(path, KSG_SUFFIX, writing->seal_path);
    writing->sealed = typed && (seal != WHOLE_FILE_SEAL_NONE);
    if (!placed)
    {
        writing->seal_path[0] = '\0';
    }
    return !writing->sealed || (placed && whole_file_named(writing->seal_path, beside, writing->seal_part));
}

// the seal of a file that gets one begun beside its place: 1, or 0 where its make failed
static int whole_file_seal_begun(WholeFile *writing)
{
    if (!writing->sealed)
    {
        return 1;
    }
    unsigned char head[KREP_HEAD_BYTES];
    ksg_head(head);
    writing->seal = platform_file_made(writing->seal_part);
    return (writing->seal >= 0) && platform_file_put(writing->seal, head, EMBED_SIZEOF(head)) &&
           ksg_seal_begun(&writing->sealing, whole_file_leaf, writing);
}

static int whole_file_seal_put(WholeFile *writing, const char *bytes, unsigned long long size)
{
    return !writing->sealed || ksg_seal_bytes(&writing->sealing, bytes, size);
}

// The seal ended with its root and its trailer, and closed. An end with `ok` 0 closes it alone. The result is `ok`, or 0
// where a byte of the seal did not go
static int whole_file_seal_ended(WholeFile *writing, int ok)
{
    if (writing->seal < 0)
    {
        return ok;
    }
    unsigned char trailer[KSG_TRAILER_BYTES];
    const int whole = ok && ksg_seal_ended(&writing->sealing, writing->root, trailer) &&
                      platform_file_put(writing->seal, trailer, EMBED_SIZEOF(trailer));
    return platform_file_closed(writing->seal) && whole;
}

// The old seal at the place of a file that gets none, taken away. A file that gets a seal keeps the old one until the new
// one takes its place. The result is 1, or 0 where the old seal had to go and stays
static int whole_file_old_seal_removed(const WholeFile *writing)
{
    unsigned long long size = 0ULL;
    return writing->sealed || (writing->seal_path[0] == '\0') || platform_file_removed(writing->seal_path) ||
           !platform_file_size(writing->seal_path, &size);
}

// the closed seal put in its place where `ok` is 1, and else taken away. The result is `ok`, or 0 where it did not go
static int whole_file_seal_settled(WholeFile *writing, int ok)
{
    if (writing->seal < 0)
    {
        return ok;
    }
    writing->seal = -1;
    if (ok)
    {
        return platform_file_placed(writing->seal_part, writing->seal_path);
    }
    (void)platform_file_removed(writing->seal_part);
    return 0;
}
#else
// A program with no ksg seals no type. Each call below then leaves the write as it is
int whole_file_type_sealed(const char *path)
{
    (void)path;
    return 0;
}

static int whole_file_seal_named(const WholeFile *writing, const char *path, const char *beside, int seal)
{
    (void)writing;
    (void)path;
    (void)beside;
    (void)seal;
    return 1;
}

static int whole_file_seal_begun(const WholeFile *writing)
{
    (void)writing;
    return 1;
}

static int whole_file_seal_put(const WholeFile *writing, const char *bytes, unsigned long long size)
{
    (void)writing;
    (void)bytes;
    (void)size;
    return 1;
}

static int whole_file_seal_ended(const WholeFile *writing, int ok)
{
    (void)writing;
    return ok;
}

static int whole_file_old_seal_removed(const WholeFile *writing)
{
    (void)writing;
    return 1;
}

static int whole_file_seal_settled(const WholeFile *writing, int ok)
{
    (void)writing;
    return ok;
}
#endif

// the most bytes of the name that a file has beside its place as whole_file_written writes it: a dot, this process's id
// and `.writing`
#define WHOLE_FILE_BESIDE_MAX_LEN 48u

int whole_file_begun(WholeFile *writing, const char *path, const char *beside)
{
    return whole_file_begun_as(writing, path, beside, WHOLE_FILE_SEAL_BY_TYPE);
}

int whole_file_begun_as(WholeFile *writing, const char *path, const char *beside, int seal)
{
    writing->file = -1;
    writing->seal = -1;
    writing->whole = 0;
    char named[WHOLE_FILE_BESIDE_MAX_LEN];
    if (beside == EMBED_NULL)
    {
        // the room holds the largest number of a process, and thus the line always fits
        VerbaLinea line = mmgr_line_over(named, EMBED_SIZEOF(named));
        mmgr_line_ch(&line, '.');
        mmgr_line_decimal(&line, platform_process_id(), 1u);
        mmgr_line_put(&line, ".writing");
        (void)mmgr_line_finish(&line);
        beside = named;
    }
    if (!whole_file_named(path, "", writing->path) || !whole_file_named(path, beside, writing->part) ||
        !whole_file_seal_named(writing, path, beside, seal))
    {
        return 0;
    }
    writing->file = platform_file_made(writing->part);
    if (writing->file < 0)
    {
        return 0;
    }
    writing->whole = whole_file_seal_begun(writing);
    return writing->whole;
}

int whole_file_put(void *context, const char *bytes, unsigned long long size)
{
    WholeFile *const writing = context;
    writing->whole = writing->whole && platform_file_put(writing->file, (const unsigned char *)bytes, size) &&
                     whole_file_seal_put(writing, bytes, size);
    return writing->whole;
}

int whole_file_ended(WholeFile *writing, int whole)
{
    int ok = whole_file_seal_ended(writing, whole && writing->whole);
    if (writing->file < 0)
    {
        // a begin that made no file has none to take away, and a second end has nothing to end
        return whole_file_seal_settled(writing, 0);
    }
    ok = platform_file_closed(writing->file) && ok;
    writing->file = -1;
    writing->whole = 0;
    // A file with no seal goes after the old seal does. A cut at each point then leaves a file with its own seal or with
    // none. A file with a seal goes before it: a cut between the two leaves it beside a seal of the old, which fails
    ok = ok && whole_file_old_seal_removed(writing);
    if (ok)
    {
        ok = platform_file_placed(writing->part, writing->path);
    }
    else
    {
        (void)platform_file_removed(writing->part);
    }
    return whole_file_seal_settled(writing, ok);
}

WholeFile *whole_file_opened(const char *path)
{
    return whole_file_opened_as(path, WHOLE_FILE_SEAL_BY_TYPE);
}

WholeFile *whole_file_opened_as(const char *path, int seal)
{
    // The writer holds its paths, too large for a thread's stack, and so it takes a cell. A make that failed then
    // leaves no handle to close, because the cell starts at zeros
    WholeFile *const writing = (WholeFile *)platform_cell_cleared(
        1u, EMBED_SIZEOF(WholeFile), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (writing == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    if (whole_file_begun_as(writing, path, EMBED_NULL, seal))
    {
        return writing;
    }
    // a begin that made the file and then failed leaves it open beside its place, and the end takes it away
    (void)whole_file_ended(writing, 0);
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
    return whole_file_written_as(path, bytes, size, WHOLE_FILE_SEAL_BY_TYPE);
}

int whole_file_written_as(const char *path, const void *bytes, unsigned long long size, int seal)
{
    WholeFile *const writing = whole_file_opened_as(path, seal);
    const int put = (writing != EMBED_NULL) && whole_file_put(writing, (const char *)bytes, size);
    return whole_file_closed(writing, put) && put;
}
