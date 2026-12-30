// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef DEFLATE_H
#define DEFLATE_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    unsigned long long deflate_raw_bound(unsigned long long in_bytes);

    // The levels of deflate_raw_encode. A level from 1 to 9 is the work of the matcher, as in zlib. A higher one gives
    // fewer bytes and takes longer. A level of 0 is the work of level 6, and the last one puts the input with no code
#define DEFLATE_LEVEL_NONE 0u
#define DEFLATE_LEVEL_MOST 9u
#define DEFLATE_LEVEL_STORED 10u

    // An input that the caller makes a span at a time. `filled` puts the `bytes` bytes of the input from `from` on into
    // `to`. It runs on the threads of the encoder, many at once. `room` is `room_bytes` bytes that it alone uses for
    // the length of the call [BORROWS]. A span can start a window before its part, and `filled` gives those bytes again
    typedef struct
    {
        void (*filled)(void *context, void *room, unsigned long long from, unsigned long long bytes, unsigned char *to);
        void *context;
        unsigned long long room_bytes;
        unsigned long long in_bytes;
        unsigned char *out;
        unsigned long long out_capacity;
        unsigned int *adler_out;
        unsigned int level;
    } DeflateRequest;

    // The raw deflate stream of the input, and the Adler-32 of the input into `adler_out`. The output has room for
    // deflate_raw_bound bytes, and the stream takes that many at most. The answer is its count of bytes. It is
    // ENGINE_BYTES_ERROR where the output has less room, where the pool has no cell, or where the input passes 2^32 - 2
    // bytes.
    //
    // The input goes in parts of one size, each on a thread. Thus the stream is the same at each count of threads. No
    // cell holds the whole input
    long long deflate_raw_encode(const DeflateRequest *request);

    // The strategies of zlib's deflateInit2, by zlib's own numbers
#define DEFLATE_ZLIB_DEFAULT 0u
#define DEFLATE_ZLIB_FILTERED 1u
#define DEFLATE_ZLIB_HUFFMAN_ONLY 2u
#define DEFLATE_ZLIB_RLE 3u
#define DEFLATE_ZLIB_FIXED 4u

    // the result of deflate_zlib_encode where the stream it writes is not the one it must match
#define DEFLATE_ZLIB_DIFFERS (-2LL)

    // The settings zlib takes in deflateInit2: a level from 1 to 9, a memLevel from 1 to 9, the window's bits from 8
    // to 15, and a strategy. A file's zlib stream comes back byte for byte only from the settings that wrote it
    typedef struct
    {
        unsigned int level;
        unsigned int memory_level;
        unsigned int window_bits;
        unsigned int strategy;
    } DeflateZlibRecipe;

    // The bytes `in` as a zlib stream (RFC 1950) into `out`, as zlib 1.3.1 writes them under `recipe` with the input
    // whole. `against`, where not EMBED_NULL, holds the stream the writer must give, and bytes past it may follow. The
    // writer then stops at the first byte that differs, and `out` may be EMBED_NULL
    typedef struct
    {
        const unsigned char *in;
        unsigned long long in_bytes;
        unsigned char *out;
        unsigned long long out_capacity;
        const unsigned char *against;
        unsigned long long against_bytes;
        DeflateZlibRecipe recipe;
    } DeflateZlibRequest;

    // The bytes of the stream, or DEFLATE_ZLIB_DIFFERS where it is not the start of `against`. ENGINE_BYTES_ERROR
    // marks a request out of range, no memory, or a stream past `out_capacity`
    long long deflate_zlib_encode(const DeflateZlibRequest *request);

    // The raw Deflate stream (RFC 1951) of the same request, with no zlib header and no Adler-32. zlib writes it under
    // a window below 0 in deflateInit2, as gzip, zip and the raw streams of HDF5 carry it. A window of 8 bits is out
    // of range, as zlib refuses it. The answers are those of deflate_zlib_encode
    long long deflate_zlib_raw_encode(const DeflateZlibRequest *request);

    // 1 where zlib 1.3.1 writes the raw stream `raw` from `in` under some settings, which `recipe` then takes. The
    // search tries zlib's defaults first, and stops at the first byte that differs in each try. 0 where no setting
    // writes the stream. A file's stream comes back byte for byte only from the settings that wrote it
    int deflate_zlib_raw_found(const unsigned char *in, unsigned long long in_bytes, const unsigned char *raw,
                               unsigned long long raw_bytes, DeflateZlibRecipe *recipe);

    // The same search for the zlib stream `stream` (RFC 1950). The window and the flags of its header limit the
    // settings tried. 1 where zlib 1.3.1 writes the stream from `in`, with the settings in `recipe`, or 0
    int deflate_zlib_found(const unsigned char *in, unsigned long long in_bytes, const unsigned char *stream,
                           unsigned long long stream_bytes, DeflateZlibRecipe *recipe);

    // The releases of libdeflate that deflate_libdeflate_encode follows. Releases 1.0 to 1.8 share one compressor.
    // From 1.7 on, an input below 56 less 4 times the level goes stored. Before 1.7, an input below 16 bytes does
#define DEFLATE_LIBDEFLATE_RELEASE_1_7 0u
#define DEFLATE_LIBDEFLATE_RELEASE_1_0 1u
    // Releases 1.19 to 1.26 share another compressor. Its level 1 is the fastest parse, 2 to 4 are greedy, 5 to 7
    // lazy, 8 and 9 lazy2, and 10 to 12 near-optimal. A block of 10 to 12 can take the path of the static codes
#define DEFLATE_LIBDEFLATE_RELEASE_1_19 2u
    // At levels 1 to 9, releases 1.9 to 1.18 differ from 1.19 in two rules. A code of no symbol keeps lengths of 0.
    // A block of less than 512 bytes takes its least match length from its literals, as a longer block does. At
    // levels 10 to 12, this number names 1.9 to 1.15: a fixed count of passes, with no test of literals alone
#define DEFLATE_LIBDEFLATE_RELEASE_1_9 3u
    // Release 1.16 at levels 10 to 12: each pass must lower the true cost of the block, and literals alone can win.
    // The literals then keep the frequencies of the last path
#define DEFLATE_LIBDEFLATE_RELEASE_1_16 4u
    // Releases 1.17 and 1.18 at levels 10 to 12: as 1.16, but literals alone take their own frequencies
#define DEFLATE_LIBDEFLATE_RELEASE_1_17 5u
#define DEFLATE_LIBDEFLATE_RELEASES 6u

    // The levels of libdeflate_alloc_compressor that the writer follows: 1 to 4 are greedy, 5 to 7 lazy, and 8 to 12
    // near-optimal
#define DEFLATE_LIBDEFLATE_LEVEL_LEAST 1u
#define DEFLATE_LIBDEFLATE_LEVEL_MOST 12u

    // The settings of a stream of libdeflate: the level of its compressor, and the release that wrote it
    typedef struct
    {
        unsigned int level;
        unsigned int release;
    } DeflateLibdeflateRecipe;

    // The bytes `in` as a zlib stream into `out`, as libdeflate_zlib_compress writes them under `recipe`. The other
    // members are those of DeflateZlibRequest
    typedef struct
    {
        const unsigned char *in;
        unsigned long long in_bytes;
        unsigned char *out;
        unsigned long long out_capacity;
        const unsigned char *against;
        unsigned long long against_bytes;
        DeflateLibdeflateRecipe recipe;
    } DeflateLibdeflateRequest;

    // The bytes of the zlib stream, or DEFLATE_ZLIB_DIFFERS where it is not the start of `against`.
    // ENGINE_BYTES_ERROR marks a request out of range, no memory, or a stream past `out_capacity`. A request of
    // release 1.16 or 1.17 at levels 1 to 9 is out of range, since 1.9 writes those levels
    long long deflate_libdeflate_encode(const DeflateLibdeflateRequest *request);

    // The raw Deflate stream of the same request, as libdeflate_deflate_compress writes it. The answers are those of
    // deflate_libdeflate_encode
    long long deflate_libdeflate_raw_encode(const DeflateLibdeflateRequest *request);

    // 1 where libdeflate writes the zlib stream `stream` from `in` at some level and release, which `recipe` then
    // takes. The flags of the stream's header limit the levels. The search tries level 7 first, the level that libtiff
    // gives libdeflate at zlib's default. At each level, 1.0 to 1.8 go before 1.19, 1.19 before 1.9, and 1.9 before
    // 1.16 and 1.17. 0 where none writes the stream
    int deflate_libdeflate_found(const unsigned char *in, unsigned long long in_bytes, const unsigned char *stream,
                                 unsigned long long stream_bytes, DeflateLibdeflateRecipe *recipe);

#ifdef __cplusplus
}
#endif

#endif
