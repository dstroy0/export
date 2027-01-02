// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mount_write_check.c: a tree of two files in memory, served as a folder on Linux (platform_mount.h). The first word is the
// folder. With a second word, "write", the program takes writes. mount_write_check.py works on the folder from outside. The
// program prints the count of its syncs as the mount ends.
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform_mount.h"

#define CHECK_FILES 2u
#define CHECK_ROOM (1u << 23u)

static unsigned char s_bytes[CHECK_FILES][CHECK_ROOM];
static unsigned long long s_size[CHECK_FILES] = {100000ULL, 0ULL};
static unsigned long long s_synced;

// the time that a file takes before it is ready, and which files are
#define CHECK_READY_MS 400ULL
static PlatformMount s_mount;
static PlatformWorker s_worker[CHECK_FILES];
static int s_started[CHECK_FILES];
static embed_atomic_u32 s_ready[CHECK_FILES];

static void check_readied(void *context)
{
    platform_paused(CHECK_READY_MS);
    const EmbedAtomicU32StoreCfg ready = {(embed_atomic_u32 *)context, 1u};
    embed_atomic_u32_store(&ready);
    platform_mount_woken(&s_mount);
}

// a program that takes writes has each file ready some time after its first open
static int check_opened(void *context, unsigned long long index)
{
    (void)context;
    if (s_mount.written == EMBED_NULL)
    {
        return 1;
    }
    if (s_started[index] == 0)
    {
        s_started[index] = platform_worker_started(&s_worker[index], check_readied, &s_ready[index]);
        return s_started[index] ? (int)PLATFORM_MOUNT_LATER : 0;
    }
    const EmbedAtomicU32LoadCfg ready = {&s_ready[index]};
    return (embed_atomic_u32_load(&ready) != 0u) ? 1 : (int)PLATFORM_MOUNT_LATER;
}

static long long check_read(void *context, unsigned long long index, unsigned long long at, unsigned char *out,
                            unsigned long long count)
{
    (void)context;
    if ((at + count) > s_size[index])
    {
        return -1LL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = &s_bytes[index][at], .bytes = (embed_word)count);
    return (long long)count;
}

static int check_written(void *context, unsigned long long index, unsigned long long at, const unsigned char *bytes,
                         unsigned long long count)
{
    (void)context;
    if ((at > CHECK_ROOM) || (count > (CHECK_ROOM - at)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_bytes[index][at], .src = bytes, .bytes = (embed_word)count);
    s_size[index] = ((at + count) > s_size[index]) ? (at + count) : s_size[index];
    return 1;
}

static int check_resized(void *context, unsigned long long index, unsigned long long bytes)
{
    (void)context;
    if (bytes > CHECK_ROOM)
    {
        return 0;
    }
    if (bytes < s_size[index])
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_bytes[index][bytes], .bytes = (embed_word)(s_size[index] - bytes),
                   .val = 0);
    }
    s_size[index] = bytes;
    return 1;
}

static int check_synced(void *context, unsigned long long index)
{
    (void)context;
    (void)index;
    s_synced += 1ULL;
    return 1;
}

int program_main(int argc, char **argv)
{
    if (argc < 2)
    {
        return 2;
    }
    for (unsigned long long at = 0ULL; at < s_size[0]; at += 1ULL)
    {
        s_bytes[0][at] = (unsigned char)((at * 7ULL) + (at >> 8u));
    }
    static const PlatformMountFile files[CHECK_FILES] = {{"first.bin", 100000ULL}, {"inner/second.bin", 0ULL}};
    s_mount.files = files;
    s_mount.file_count = CHECK_FILES;
    s_mount.opened = check_opened;
    s_mount.read = check_read;
    if (argc > 2)
    {
        s_mount.written = check_written;
        s_mount.resized = check_resized;
        s_mount.synced = check_synced;
    }
    char why[512];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    const int served = platform_mount_served(&s_mount, argv[1], &err_msg);
    (void)mmgr_line_finish(&err_msg);
    for (unsigned int file = 0u; file < CHECK_FILES; file += 1u)
    {
        if (s_started[file] != 0)
        {
            platform_worker_joined(&s_worker[file]);
        }
    }
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, served ? "synced " : "failed: ");
    if (served)
    {
        mmgr_line_decimal(out, s_synced, 1u);
    }
    else
    {
        mmgr_line_put(out, why);
    }
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
    return served ? 0 : 1;
}
