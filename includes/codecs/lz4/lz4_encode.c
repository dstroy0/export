// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lz4_encode.c: a block of LZ4 packed into the fewest bytes that this search finds, in three passes.
//
// - The first pass goes up the input. It finds the longest match at each place, and of the longest the nearest. A match
//   can go back 65535 bytes. Each place links to the last one with the same four bytes.
// - The second pass goes down from the end. For each place it knows the cost of all that follows, and it picks a
//   literal or a match of the length that costs least.
// - The third pass goes up again and writes what the second one picked.
//
// A sequence costs a little more than its bytes, as the unpack takes time for each one. Of two ways with the same
// bytes, the one with fewer sequences thus wins
#include "../../platform/platform.h"
#include "embed_lane.h"
#include "endian/endian.h"
#include "lz4_block.h"
#include "lz4_internal.h"
#include "memoria_operor/memoria_operor.h"

// the bits of the key of four bytes, and its multiplier: 2^32 over the golden ratio, odd
#define LZ4_KEY_BITS 15u
#define LZ4_KEY_MULTIPLIER 2654435761ULL
// The places of a key that a search tries at most. After a match of LZ4_MATCH_LONG bytes, the next place takes the same
// match one byte shorter, with no search
#define LZ4_PLACES 1024u
#define LZ4_MATCH_LONG 128u
// the lengths below the longest that the second pass tries for a match
#define LZ4_LENGTHS 64u
// The costs of a byte and of a sequence, its token and its offset, in quarters of a byte
#define LZ4_COST_BYTE 4u
#define LZ4_COST_SEQUENCE ((3u * LZ4_COST_BYTE) + 1u)

// A pack: the input and its cell. `heads` is the last place of each key plus 1, or 0. `links` is that of the place
// before each place, and the second pass then has the literals from each place on in it.
//
// `lengths` is the longest match at each place, 0 for none, and then the match that the pack takes. `offsets` is how
// far back it is, and `costs` is the cost from each place to the end
typedef struct
{
    const unsigned char *in;
    unsigned int in_bytes;
    unsigned int *heads;
    unsigned int *links;
    unsigned int *lengths;
    unsigned int *costs;
    unsigned short *offsets;
} Lz4Packer;

unsigned long long lz4_bound(unsigned long long in_bytes)
{
    // the token, the literals, and a byte for each 255 of them
    return in_bytes + (in_bytes / LZ4_LENGTH_FULL) + 2ULL;
}

// the four bytes at `at`, which the input holds
EMBED_INLINE unsigned int lz4_word(const Lz4Packer *packer, unsigned int at)
{
    // the read gives 32 bits
    return (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = packer->in + at, .width = MMGR_ENDIAN_32);
}

// the first of the bytes at `one` and at `other` that differ, or EMBED_LANE_BYTES. Both have a whole lane
EMBED_INLINE unsigned int lz4_lane_agree(const unsigned char *one, const unsigned char *other)
{
    const embed_lane first = EMBED_CALL(embed_lane_load, EmbedLaneLoadCfg, one);
    const embed_lane second = EMBED_CALL(embed_lane_load, EmbedLaneLoadCfg, other);
    const embed_lane_mask differ =
        EMBED_CALL(embed_lane_bytes_differ, EmbedLaneBytesDifferCfg, .one = first, .other = second);
    return (differ != 0u) ? EMBED_CALL(embed_lane_mask_first, EmbedLaneMaskFirstCfg, .mask = differ) : EMBED_LANE_BYTES;
}

// The count of the bytes at `earlier` and at `at` that agree, `limit` at most, a lane at a time. The last ones, where
// the input has no whole lane, compare from two copies with zeros after them
static unsigned int lz4_agree(const Lz4Packer *packer, unsigned int earlier, unsigned int at, unsigned int limit)
{
    unsigned int agreed = 0u;
    unsigned int step = EMBED_LANE_BYTES;
    while ((step == EMBED_LANE_BYTES) && (agreed < limit) && ((packer->in_bytes - at - agreed) >= EMBED_LANE_BYTES))
    {
        step = lz4_lane_agree(packer->in + earlier + agreed, packer->in + at + agreed);
        agreed += step;
    }
    if ((step == EMBED_LANE_BYTES) && (agreed < limit))
    {
        unsigned char ends[2][EMBED_LANE_BYTES] = {{0u}};
        const unsigned int left = limit - agreed;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ends[0], .src = packer->in + earlier + agreed, .bytes = left);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ends[1], .src = packer->in + at + agreed, .bytes = left);
        agreed += lz4_lane_agree(ends[0], ends[1]);
    }
    return (agreed < limit) ? agreed : limit;
}

// The longest match at `at`, `limit` bytes at most, into its place of `lengths` and `offsets`. `candidate` is the last
// place with its key plus 1. A longer match has the same four bytes up to the byte past the best one, and thus one
// compare leaves out most places
static void lz4_match_found(Lz4Packer *packer, unsigned int at, unsigned int candidate, unsigned int limit)
{
    // the match of the place before goes on here, one byte shorter
    const unsigned int before = (at != 0u) ? packer->lengths[at - 1u] : 0u;
    const int goes_on = before > (unsigned int)LZ4_MATCH_FLOOR;
    unsigned int best = goes_on ? (before - 1u) : ((unsigned int)LZ4_MATCH_FLOOR - 1u);
    unsigned int offset = goes_on ? packer->offsets[at - 1u] : 0u;
    unsigned int left = (best < LZ4_MATCH_LONG) ? LZ4_PLACES : 0u;
    while ((left != 0u) && (candidate != 0u) && (best < limit))
    {
        const unsigned int earlier = candidate - 1u;
        if ((at - earlier) > LZ4_OFFSET_CEILING)
        {
            break;
        }
        const unsigned int tail = best + 1u - (unsigned int)LZ4_MATCH_FLOOR;
        if (lz4_word(packer, earlier + tail) == lz4_word(packer, at + tail))
        {
            const unsigned int length = lz4_agree(packer, earlier, at, limit);
            offset = (length > best) ? (at - earlier) : offset;
            best = (length > best) ? length : best;
        }
        candidate = packer->links[earlier];
        left -= 1u;
    }
    const int found = best >= (unsigned int)LZ4_MATCH_FLOOR;
    packer->lengths[at] = found ? best : 0u;
    // an offset is at most LZ4_OFFSET_CEILING, which 16 bits hold
    packer->offsets[at] = (unsigned short)(found ? offset : 0u);
}

// the first pass: the longest match of each place, and none for the places past the last one that a match can have
static void lz4_matches_found(Lz4Packer *packer)
{
    const unsigned int count = packer->in_bytes;
    // the input has LZ4_MATCH_LAST bytes or more, as the caller checked
    const unsigned int last = count - (unsigned int)LZ4_MATCH_LAST;
    for (unsigned int at = 0u; at <= last; at += 1u)
    {
        const unsigned long long spread = (lz4_word(packer, at) * LZ4_KEY_MULTIPLIER) & 0xFFFFFFFFULL;
        unsigned int *const head = &packer->heads[spread >> (32u - LZ4_KEY_BITS)];
        lz4_match_found(packer, at, *head, count - (unsigned int)LZ4_LITERALS_LAST - at);
        packer->links[at] = *head;
        *head = at + 1u;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = packer->lengths + last + 1u, .val = 0u,
               .bytes = (LZ4_MATCH_LAST - 1ULL) * EMBED_SIZEOF(unsigned int));
}

// the bytes past the token that a length of `length` takes, from the value `full` of its four bits on
EMBED_INLINE unsigned int lz4_length_bytes(unsigned int length, unsigned int full)
{
    return (length < full) ? 0u : (1u + ((length - full) / LZ4_LENGTH_FULL));
}

// The second pass, from the last place down. `lengths` has the match that the pack takes at each place, 0 for a
// literal
static void lz4_costs_found(Lz4Packer *packer)
{
    const unsigned int full = (unsigned int)LZ4_MATCH_FLOOR + LZ4_TOKEN_FULL;
    unsigned int *const costs = packer->costs;
    // the literals from each place on take the room of the links, which the first pass needs no more
    unsigned int *const runs = packer->links;
    unsigned int run = 0u;
    costs[packer->in_bytes] = 0u;
    for (unsigned int at = packer->in_bytes; at > 0u; at -= 1u)
    {
        const unsigned int place = at - 1u;
        const unsigned int longest = packer->lengths[place];
        const unsigned int more = lz4_length_bytes(run + 1u, LZ4_TOKEN_FULL) - lz4_length_bytes(run, LZ4_TOKEN_FULL);
        unsigned int cost = costs[at] + ((1u + more) * LZ4_COST_BYTE);
        unsigned int taken = 0u;
        const unsigned int least = (longest > ((unsigned int)LZ4_MATCH_FLOOR + LZ4_LENGTHS))
                                       ? (longest - LZ4_LENGTHS)
                                       : (unsigned int)LZ4_MATCH_FLOOR;
        for (unsigned int length = least; length <= longest; length += 1u)
        {
            const unsigned int whole =
                costs[place + length] + LZ4_COST_SEQUENCE + (lz4_length_bytes(length, full) * LZ4_COST_BYTE);
            taken = (whole <= cost) ? length : taken;
            cost = (whole <= cost) ? whole : cost;
        }
        packer->lengths[place] = taken;
        costs[place] = cost;
        run = (taken != 0u) ? 0u : (run + 1u);
        runs[place] = run;
    }
}

// the bytes of `length` past the value `full` of its four bits put at `at` of `out`. The answer is the place after them
static unsigned long long lz4_length_put(unsigned char *out, unsigned long long at, unsigned int length,
                                         unsigned int full)
{
    const unsigned int bytes = lz4_length_bytes(length, full);
    if (bytes == 0u)
    {
        return at;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out + at, .val = (embed_u8)LZ4_LENGTH_FULL, .bytes = bytes - 1u);
    // the rest of a division by 255 fits a byte
    out[at + bytes - 1u] = (unsigned char)((length - full) % LZ4_LENGTH_FULL);
    return at + bytes;
}

// The third pass: each sequence put into `out` of `room` bytes. The answer is the bytes of the block, or
// ENGINE_BYTES_ERROR where they pass the room
static long long lz4_sequences_put(const Lz4Packer *packer, unsigned char *out, unsigned long long room)
{
    unsigned long long put = 0ULL;
    unsigned int at = 0u;
    int more = 1;
    while (more)
    {
        const unsigned int literals = (at < packer->in_bytes) ? packer->links[at] : 0u;
        const unsigned int from = at + literals;
        more = from < packer->in_bytes;
        const unsigned int match = more ? (packer->lengths[from] - (unsigned int)LZ4_MATCH_FLOOR) : 0u;
        const unsigned long long bytes = 1ULL + lz4_length_bytes(literals, LZ4_TOKEN_FULL) + literals +
                                         (more ? (LZ4_OFFSET_BYTES + lz4_length_bytes(match, LZ4_TOKEN_FULL)) : 0ULL);
        if (bytes > (room - put))
        {
            return ENGINE_BYTES_ERROR;
        }
        const unsigned int high = (literals < LZ4_TOKEN_FULL) ? literals : LZ4_TOKEN_FULL;
        const unsigned int low = (match < LZ4_TOKEN_FULL) ? match : LZ4_TOKEN_FULL;
        // each half of a token has four bits
        out[put] = (unsigned char)((high << LZ4_TOKEN_BITS) | low);
        put = lz4_length_put(out, put + 1ULL, literals, LZ4_TOKEN_FULL);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + put, .src = packer->in + at, .bytes = literals);
        put += literals;
        if (more)
        {
            const unsigned int offset = packer->offsets[from];
            // the low byte of an offset, then the high one
            out[put] = (unsigned char)(offset & 0xffu);
            out[put + 1ULL] = (unsigned char)(offset >> 8u);
            put = lz4_length_put(out, put + LZ4_OFFSET_BYTES, match, LZ4_TOKEN_FULL);
            at = from + packer->lengths[from];
        }
    }
    // a block of LZ4_INPUT_CEILING bytes at most is far below what a long long counts
    return (long long)put;
}

long long lz4_encode(const EngineBytesRequest *request)
{
    if (request->in_bytes > LZ4_INPUT_CEILING)
    {
        return ENGINE_BYTES_ERROR;
    }
    // one cell holds the keys, then three tables of each place and the costs with one past the last, then the offsets
    const unsigned long long places = request->in_bytes + 1ULL;
    const unsigned long long keys = 1ULL << LZ4_KEY_BITS;
    unsigned int *const cell = (unsigned int *)platform_cell_taken(
        ((keys + (3ULL * places)) * EMBED_SIZEOF(unsigned int)) + (places * EMBED_SIZEOF(unsigned short)),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (cell == EMBED_NULL)
    {
        return ENGINE_BYTES_ERROR;
    }
    Lz4Packer packer = {.in = request->in,
                        // the input is at most LZ4_INPUT_CEILING bytes, as checked
                        .in_bytes = (unsigned int)request->in_bytes,
                        .heads = cell,
                        .links = cell + keys,
                        .lengths = cell + keys + places,
                        .costs = cell + keys + (2ULL * places),
                        .offsets = (unsigned short *)(void *)(cell + keys + (3ULL * places))};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = packer.heads, .val = 0u,
               .bytes = (embed_word)(keys * EMBED_SIZEOF(unsigned int)));
    // an input that no match fits is literals alone
    if (request->in_bytes > LZ4_MATCH_LAST)
    {
        lz4_matches_found(&packer);
    }
    else
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = packer.lengths, .val = 0u,
                   .bytes = (embed_word)(places * EMBED_SIZEOF(unsigned int)));
    }
    lz4_costs_found(&packer);
    const long long answer = lz4_sequences_put(&packer, request->out, request->out_capacity);
    platform_cell_released(cell, platform_place_g_program_owner);
    return answer;
}
