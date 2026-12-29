// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lz4_block.h: one block of LZ4, as its block format gives it. A block holds its sequences alone. The
// caller keeps the bytes of the block and the bytes that it unpacks to (lz4_encode.c, lz4_decode.c)
#ifndef LZ4_BLOCK_H
#define LZ4_BLOCK_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the most bytes of an input. The format asks each reader to take a block of this size
#define LZ4_INPUT_CEILING (1ULL << 22u)

    // the most bytes that the block of `in_bytes` bytes takes, where no byte of it repeats
    unsigned long long lz4_bound(unsigned long long in_bytes);

    // The bytes of `in` packed as one block into `out`, its count the answer. It searches for the fewest bytes and
    // takes its time, and the unpack is fast. ENGINE_BYTES_ERROR where the input passes LZ4_INPUT_CEILING, where `out`
    // is too small, or where the pool has no cell
    long long lz4_encode(const EngineBytesRequest *request);

    // The bytes that the block `in` unpacks to, into `out`, their count the answer. ENGINE_BYTES_ERROR where the block
    // is not whole, reads bytes before its first, or passes the room of `out`. No read and no write leaves the two
    // rooms. A block that is not valid can leave some bytes in `out`
    long long lz4_decode(const EngineBytesRequest *request);

#ifdef __cplusplus
}
#endif

#endif
