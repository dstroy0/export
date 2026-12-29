// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lz4_decode.c: a block of LZ4 unpacked. A block is its sequences. Each one is a token, a run of literals, and a match
// that copies bytes from before. The last one has literals alone, and the block ends with them.
//
// Most runs are shorter than a lane, and most matches start more than a lane back. Those copy whole lanes, where both
// rooms hold a lane past the end of the copy. The bytes past the end then come from the next sequence. Each other copy
// goes to its last byte alone
#include "embed_lane.h"
#include "lz4_block.h"
#include "lz4_internal.h"
#include "memoria_operor/memoria_operor.h"

// the block with the place of the read, and the output with the bytes that it has
typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned long long at;
    unsigned char *out;
    unsigned long long room;
    unsigned long long written;
} Lz4Reader;

// `count` bytes from `from` to `to` in whole lanes. Both have room for a lane past the last byte. `to` is a lane or
// more past `from`, or in another room
EMBED_INLINE void lz4_lanes_copied(unsigned char *to, const unsigned char *from, unsigned long long count)
{
    unsigned long long copied = 0ULL;
    do
    {
        EMBED_CALL(embed_lane_put, EmbedLanePutCfg, .destination = to + copied,
                   .lane = EMBED_CALL(embed_lane_load, EmbedLaneLoadCfg, from + copied));
        copied += EMBED_LANE_BYTES;
    } while (copied < count);
}

// The rest of a length whose four bits are full: a run of bytes of 255, and the byte after it. 1, or 0 where the block
// ends first. The sum is below 256 times the bytes of the block, which 64 bits hold
static int lz4_length_read(Lz4Reader *reader, unsigned long long *length)
{
    const unsigned long long left = reader->in_bytes - reader->at;
    // the block is in memory, and thus its bytes fit a size
    const unsigned long long full = EMBED_CALL(memor.run, MemoriaCfg, .src = reader->in + reader->at,
                                               .bytes = (embed_word)left, .val = (embed_u8)LZ4_LENGTH_FULL);
    if (full >= left)
    {
        return 0;
    }
    *length += (full * LZ4_LENGTH_FULL) + reader->in[reader->at + full];
    reader->at += full + 1ULL;
    return 1;
}

// `length` literals of the block put on the output. 1, or 0 where the block or the room ends first
EMBED_INLINE int lz4_literals_put(Lz4Reader *reader, unsigned long long length)
{
    const unsigned long long left = reader->in_bytes - reader->at;
    const unsigned long long room = reader->room - reader->written;
    if ((length > left) || (length > room))
    {
        return 0;
    }
    if ((left >= (length + EMBED_LANE_BYTES)) && (room >= (length + EMBED_LANE_BYTES)))
    {
        lz4_lanes_copied(reader->out + reader->written, reader->in + reader->at, length);
    }
    else
    {
        // both runs are in memory, and thus the count fits a size
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = reader->out + reader->written, .src = reader->in + reader->at,
                   .bytes = (embed_word)length);
    }
    reader->at += length;
    reader->written += length;
    return 1;
}

// A match of `length` bytes from `offset` bytes back put on the output. 1, or 0 for an offset of 0, one that goes back
// past the first byte, and a match past the room.
//
// A match longer than its offset repeats the bytes that it puts. The repeat grows from the same start, and it doubles
// with each copy
EMBED_INLINE int lz4_match_put(Lz4Reader *reader, unsigned long long offset, unsigned long long length)
{
    const unsigned long long room = reader->room - reader->written;
    if ((offset == 0ULL) || (offset > reader->written) || (length > room))
    {
        return 0;
    }
    unsigned char *const to = reader->out + reader->written;
    const unsigned char *const from = to - offset;
    if ((offset >= EMBED_LANE_BYTES) && (room >= (length + EMBED_LANE_BYTES)))
    {
        lz4_lanes_copied(to, from, length);
    }
    else
    {
        unsigned long long span = offset;
        for (unsigned long long copied = 0ULL; copied < length;)
        {
            const unsigned long long count = (span < (length - copied)) ? span : (length - copied);
            // the match is inside the output, and thus the count fits a size
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to + copied, .src = from, .bytes = (embed_word)count);
            copied += count;
            span += count;
        }
    }
    reader->written += length;
    return 1;
}

long long lz4_decode(const EngineBytesRequest *request)
{
    Lz4Reader reader = {request->in, request->in_bytes, 0ULL, request->out, request->out_capacity, 0ULL};
    while (reader.at < reader.in_bytes)
    {
        const unsigned int token = reader.in[reader.at];
        reader.at += 1ULL;
        unsigned long long literals = token >> LZ4_TOKEN_BITS;
        if (((literals == LZ4_TOKEN_FULL) && !lz4_length_read(&reader, &literals)) ||
            !lz4_literals_put(&reader, literals))
        {
            return ENGINE_BYTES_ERROR;
        }
        if (reader.at == reader.in_bytes)
        {
            // the room of the output is in memory, far below what a long long counts
            return (long long)reader.written;
        }
        if ((reader.in_bytes - reader.at) < LZ4_OFFSET_BYTES)
        {
            return ENGINE_BYTES_ERROR;
        }
        // the low byte comes first, and each byte widens before its shift
        const unsigned long long offset =
            reader.in[reader.at] | ((unsigned long long)reader.in[reader.at + 1ULL] << 8u);
        reader.at += LZ4_OFFSET_BYTES;
        unsigned long long match = token & LZ4_TOKEN_FULL;
        if (((match == LZ4_TOKEN_FULL) && !lz4_length_read(&reader, &match)) ||
            !lz4_match_put(&reader, offset, match + LZ4_MATCH_FLOOR))
        {
            return ENGINE_BYTES_ERROR;
        }
    }
    // a block ends with the literals of its last sequence, and a block of no bytes has none
    return ENGINE_BYTES_ERROR;
}
