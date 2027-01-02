// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_mount.h: a tree of files that a program gives the system as a folder. A program that takes writes gives the
// calls for them, and the folder of any other program takes reads alone. The program names the
// files and their sizes. The system reads their bytes through the calls of the program, at the place and in the order
// that its readers ask for. A read that the program cannot answer yet waits, and the rest of the tree still answers.
//
// Linux serves the tree through FUSE (posix/linux/linux_mount.c). fusermount3 mounts it. A keeper
// that starts before the mount unmounts the folder as the program ends, by any cause. Windows and macOS refuse the
// mount (windows/windows_mount.c, posix/macos/macos_mount.c)
#ifndef PLATFORM_MOUNT_H
#define PLATFORM_MOUNT_H

#include "platform/platform.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the answer of a read or an open that the program cannot give yet. The mount asks again after the next
// platform_mount_woken
#define PLATFORM_MOUNT_LATER (-2LL)

// the requests that wait at max. A request past them fails with an error of input and output
#define PLATFORM_MOUNT_WAITING 1024u

    // One file of the tree: its path under the folder, its folders split by '/', and its bytes. The tree holds the
    // folders that the paths name. Two files with one path, or a file with the path of a folder, refuse the mount
    typedef struct
    {
        const char *path;         // Its path, no '/' first or last and no empty name in it [BORROWS].
        unsigned long long bytes; // Its size.
    } PlatformMountFile;

    // A tree served. The program fills the files and the calls, then gives it to platform_mount_served. The rest of
    // it is the mount's own.
    //
    // `opened` comes the first time a reader opens a file: the program begins to make its bytes. 1, or 0 where it
    // cannot, and the open fails. PLATFORM_MOUNT_LATER lets the reader wait, and the mount asks again. A program that
    // takes writes thus has a file ready before its first write.
    //
    // `read` asks for `count` bytes of file `index` from `at` into `out`, all within the file. Its answer is the count
    // given, which is `count`. It is PLATFORM_MOUNT_LATER where the program has not made them yet, and -1 where it
    // cannot make them. The mount makes each call from the thread of platform_mount_served
    //
    // `written`, `resized` and `synced` come together, or all three are EMBED_NULL and the folder takes reads alone.
    // `written` puts `count` bytes of `bytes` in file `index` from `at`, which can lie past the end of the file. Every
    // byte between the two then reads as 0. `resized` gives the file `bytes` bytes, and the bytes that it adds read as
    // 0. `synced` returns once the storage device has every write before it. Each answers 1, or 0 where it failed and
    // changed nothing. The mount keeps the sizes, and `files` stays as the program filled it. A reader can write to
    // the files that are there. It makes no file, and it moves and removes none
    typedef struct
    {
        const PlatformMountFile *files; // [BORROWS]
        unsigned long long file_count;
        void *context; // What the calls read [BORROWS].
        int (*opened)(void *context, unsigned long long index);
        long long (*read)(void *context, unsigned long long index, unsigned long long at, unsigned char *out,
                          unsigned long long count);
        int (*written)(void *context, unsigned long long index, unsigned long long at, const unsigned char *bytes,
                       unsigned long long count);
        int (*resized)(void *context, unsigned long long index, unsigned long long bytes);
        int (*synced)(void *context, unsigned long long index);
        unsigned long long device; // The descriptor of the mount's channel to the system.
        unsigned long long wake;   // The descriptor that platform_mount_woken writes.
        int served;                // 1 from the mount to its end.
    } PlatformMount;

    // The tree of `mount` served at the folder `folder`, which must be there and empty. The call returns as an unmount
    // ends the mount: 1, or 0 with the reason in `err_msg` where it could not mount or serve
    int platform_mount_served(PlatformMount *mount, const char *folder, VerbaLinea *err_msg);

    // From any thread: the program made more bytes, and the mount asks again for each read that waits
    void platform_mount_woken(const PlatformMount *mount);

#ifdef __cplusplus
}
#endif

#endif
