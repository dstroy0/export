// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// whole_file.h: a whole file in one write. The writer puts the file beside its place, under a name of its own, and
// makes it durable. Then it moves the file into place. A write that fails thus leaves the old file as it was.
//
// A program that has ksg on its include path seals the types that ksg seals. The seal goes beside the file in the same
// write. The file goes into its place first and then its seal. A cut between the two leaves a file that its old seal
// does not match. A program with no ksg writes each file with no seal (whole_file.c)
#ifndef WHOLE_FILE_H
#define WHOLE_FILE_H

#if __has_include("file_defs/ksg/ksg.h")
#include "file_defs/ksg/ksg.h"
#define WHOLE_FILE_SEALS 1
#else
#define WHOLE_FILE_SEALS 0
#endif

#ifdef __cplusplus
extern "C"
{
#endif

// the most bytes of a path that the writer takes, with its end
#define WHOLE_FILE_PATH_MAX_LEN 4096u

    // A file in its write:
    //   - its handle, and the handle of its seal, -1 where it has no seal.
    //   - the place of the file and the place of its write.
    //   - whether each write went.
    //   - where the program seals: the seal in its make, its place, the place of its write, and its root once it is
    //   whole.
    typedef struct
    {
        long long file;
        long long seal;
        char path[WHOLE_FILE_PATH_MAX_LEN];
        char part[WHOLE_FILE_PATH_MAX_LEN];
        int whole;
#if WHOLE_FILE_SEALS
        KsgSeal sealing;
        char seal_path[WHOLE_FILE_PATH_MAX_LEN];
        char seal_part[WHOLE_FILE_PATH_MAX_LEN];
        unsigned char root[KSG_SIGNUM_BYTES];
#endif
    } WholeFile;

    // whether the writer puts a seal beside the file at `path`: 1, or 0
    int whole_file_type_sealed(const char *path);

    // the file `path` begun, with its write at its path with `beside` after it. Where the file takes a seal, its seal
    // begins the same way. The result is 1, or 0 where a make failed
    int whole_file_begun(WholeFile *writing, const char *path, const char *beside);
    // `size` bytes written after those before, and sealed where the file is, the shape of a line's flush: 1, or 0
    // where they did not go
    int whole_file_put(void *context, const char *bytes, unsigned long long size);
    // the file and its seal made durable and put in their places, where `whole` is 1 and each write went. Else the call
    // takes them away. The result is 1 where they went into their places, else 0
    int whole_file_ended(WholeFile *writing, int whole);

    // The `size` bytes at `bytes` written whole as the file `path`, with its seal where it takes one. Both go beside
    // their places under a name of this process's own, then into their places. Two writes of one path at once in one
    // process are the caller's fault. The result is 1, or 0 where the file did not go
    int whole_file_written(const char *path, const void *bytes, unsigned long long size);

    // The file `path` begun as whole_file_written begins it, in a cell that holds its writer until whole_file_closed.
    // whole_file_put then writes it in pieces. The result is the writer, or EMBED_NULL where the begin failed, which
    // leaves no file beside the place
    WholeFile *whole_file_opened(const char *path);

    // The writer of whole_file_opened ended as whole_file_ended ends it, and its cell given back. The result is 1
    // where the file and its seal went into their places, else 0. An EMBED_NULL writer gives 0
    int whole_file_closed(WholeFile *writing, int whole);

#ifdef __cplusplus
}
#endif

#endif
