// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef ZSTD_H
#define ZSTD_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long long zstd_decode(const EngineBytesRequest *request);

    // The bytes of a frame's file from `at` into `into`, `count` of them at most. The answer is the count it gave, or
    // -1 for an error
    typedef long long (*ZstdStreamFetch)(void *context, unsigned long long at, unsigned char *into,
                                         unsigned long long count);

    // A decode of one zstd frame a block at a time. It holds the frame's window, the coded bytes of one block, and the
    // decoder's state alone, and never the frame or its content whole. `fetch` gives the frame's bytes. The content
    // goes out in order: `given` counts the bytes that it gave, and `shift` the bytes that left the window
    typedef struct
    {
        void *state;
        unsigned char *window;
        unsigned long long capacity;
        unsigned char *coded;
        unsigned long long coded_held;
        unsigned long long coded_used;
        ZstdStreamFetch fetch;
        void *context;
        unsigned long long fetched;
        unsigned long long window_bytes;
        unsigned long long given;
        unsigned long long shift;
        int last;
    } ZstdStream;

    // The stream begun on the frame that `fetch` gives from its first byte. A frame with a checksum, a dictionary or
    // a skippable frame has no stream. A frame whose window passes 2^62 bytes has none too. 0, or -1 where the frame
    // has none or the pool has no room
    long zstd_stream_begun(ZstdStream *stream, ZstdStreamFetch fetch, void *context);

    // The next `count` bytes of the content into `out`, or past them where `out` is EMBED_NULL. The answer is the
    // count, or -1 where the frame ends first or a block is not valid
    long long zstd_stream_read(ZstdStream *stream, unsigned char *out, unsigned long long count);

    // The cells of the stream back to the pool
    void zstd_stream_released(ZstdStream *stream);

    // The most bytes that the frame of `in_bytes` bytes takes, where each block of it goes raw
    unsigned long long zstd_encode_bound(unsigned long long in_bytes);

    // The bytes of `in` as one frame into `out`, its count the answer. ENGINE_BYTES_ERROR where `out` is too small or
    // the pool cannot meet the cells of the search (zstd_encode.c)
    long long zstd_encode(const EngineBytesRequest *request);

    // The bytes of the cells that a decode stream takes for a frame of the window `window_bytes`. A window that
    // has no stream gives the largest number
    unsigned long long zstd_stream_held(unsigned long long window_bytes);

#ifdef __cplusplus
}
#endif

#endif
