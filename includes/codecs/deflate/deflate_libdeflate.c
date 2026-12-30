// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deflate_libdeflate.c: a zlib stream written as libdeflate 1.0 to 1.8, or 1.19 to 1.26, writes it, byte for byte
//
// libtiff codes a whole strip or tile through libdeflate where it has libdeflate (tif_zip.c, ZIPEncode). Such a
// stream comes back only from the choices of libdeflate. This writer thus follows the compressor of libdeflate 1.8
// step for step (deflate_compress.c, hc_matchfinder.h, bt_matchfinder.h and matchfinder_common.h, by Eric Biggers,
// MIT license). It keeps the hash chains, the binary trees, the block split, the Huffman codes and their order of ties
// as libdeflate keeps them. Releases 1.0 to 1.6 differ from 1.8 only in the size below which an input goes stored.
//
// Under 1.8, levels 1 to 4 take the greedy parse, 5 to 7 the lazy parse, and 8 to 12 the near-optimal parse. The
// input is whole at the call, as libdeflate takes it.
//
// Under 1.19, the writer follows the compressor of libdeflate 1.26 at levels 2 to 9. Levels 2 to 4 take the greedy
// parse, 5 to 7 the lazy parse, and 8 and 9 the lazy2 parse. Each block takes a least match length from the literals
// that it holds. A block is 5000 bytes at least, and holds 50000 matches at most. A code of one symbol or none takes
// two codewords of 1 bit.
#include "deflate.h"
#include "../../platform/platform.h"
#include "../zip/zip.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "clz/clz.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "verbum_scrutor/verbum_scrutor.h"

// The sizes of Deflate (deflate_constants.h)
#define LIBDEFLATE_WINDOW 32768u
#define LIBDEFLATE_MIN_MATCH 3u
#define LIBDEFLATE_MAX_MATCH 258u
#define LIBDEFLATE_LITLEN_SYMS 288u
#define LIBDEFLATE_OFFSET_SYMS 32u
#define LIBDEFLATE_SYMS (LIBDEFLATE_LITLEN_SYMS + LIBDEFLATE_OFFSET_SYMS)
#define LIBDEFLATE_PRECODE_SYMS 19u
#define LIBDEFLATE_LITERALS 256u
#define LIBDEFLATE_END_OF_BLOCK 256u
#define LIBDEFLATE_MAX_CODEWORD 15u
#define LIBDEFLATE_UNCOMPRESSED 0u
#define LIBDEFLATE_STATIC 1u
#define LIBDEFLATE_DYNAMIC 2u
#define LIBDEFLATE_STORED_MOST 65535u

// The limits of the compressor (deflate_compress.c)
#define LIBDEFLATE_MAX_LITLEN_CODEWORD 14u
#define LIBDEFLATE_MAX_OFFSET_CODEWORD 15u
#define LIBDEFLATE_MAX_PRE_CODEWORD 7u
#define LIBDEFLATE_MIN_BLOCK 10000u
#define LIBDEFLATE_SOFT_MAX_BLOCK 300000u
#define LIBDEFLATE_OBSERVATIONS_PER_CHECK 512u
#define LIBDEFLATE_LITERAL_OBSERVATIONS 8u
#define LIBDEFLATE_OBSERVATIONS 10u
#define LIBDEFLATE_MAX_MATCHES_PER_POS (LIBDEFLATE_MAX_MATCH - LIBDEFLATE_MIN_MATCH + 1u)
#define LIBDEFLATE_CACHE_LENGTH (LIBDEFLATE_SOFT_MAX_BLOCK * 5u)
#define LIBDEFLATE_CACHE_ALL (LIBDEFLATE_CACHE_LENGTH + LIBDEFLATE_MAX_MATCHES_PER_POS + LIBDEFLATE_MAX_MATCH - 1u)
#define LIBDEFLATE_NODES_ALL (LIBDEFLATE_SOFT_MAX_BLOCK - 1u + LIBDEFLATE_MAX_MATCH + 1u)
#define LIBDEFLATE_SEQUENCES_ALL (((LIBDEFLATE_SOFT_MAX_BLOCK + LIBDEFLATE_MIN_MATCH - 1u) / LIBDEFLATE_MIN_MATCH) + 1u)
#define LIBDEFLATE_COST_SHIFT 3u
#define LIBDEFLATE_LITERAL_NOSTAT_BITS 13u
#define LIBDEFLATE_LENGTH_NOSTAT_BITS 13u
#define LIBDEFLATE_OFFSET_NOSTAT_BITS 10u
#define LIBDEFLATE_COST_FAR 0x80000000u
#define LIBDEFLATE_OPTIMUM_OFFSET_SHIFT 9u
#define LIBDEFLATE_OPTIMUM_LEN_MASK ((1u << LIBDEFLATE_OPTIMUM_OFFSET_SHIFT) - 1u)
#define LIBDEFLATE_SYMBOL_BITS 10u
#define LIBDEFLATE_SYMBOL_MASK ((1u << LIBDEFLATE_SYMBOL_BITS) - 1u)
#define LIBDEFLATE_SEQUENCE_LITERALS 0x7FFFFFu
#define LIBDEFLATE_SEQUENCE_LENGTH_SHIFT 23u

// The match finders (hc_matchfinder.h, bt_matchfinder.h, matchfinder_common.h). A place is 16 bits and signed, and
// the empty place is the most negative one
#define LIBDEFLATE_POSITION_EMPTY (-32768)
#define LIBDEFLATE_HASH_MULTIPLIER 0x1E35A7BDu
#define LIBDEFLATE_HC_HASH3_ORDER 15u
#define LIBDEFLATE_HC_HASH4_ORDER 16u
#define LIBDEFLATE_HC_HASH3_AT 0u
#define LIBDEFLATE_HC_HASH4_AT (1u << LIBDEFLATE_HC_HASH3_ORDER)
#define LIBDEFLATE_HC_NEXT_AT (LIBDEFLATE_HC_HASH4_AT + (1u << LIBDEFLATE_HC_HASH4_ORDER))
#define LIBDEFLATE_HC_PLACES (LIBDEFLATE_HC_NEXT_AT + LIBDEFLATE_WINDOW)
#define LIBDEFLATE_BT_HASH3_ORDER 16u
#define LIBDEFLATE_BT_HASH3_WAYS 2u
#define LIBDEFLATE_BT_HASH4_ORDER 16u
#define LIBDEFLATE_BT_HASH3_AT 0u
#define LIBDEFLATE_BT_HASH4_AT ((1u << LIBDEFLATE_BT_HASH3_ORDER) * LIBDEFLATE_BT_HASH3_WAYS)
#define LIBDEFLATE_BT_CHILD_AT (LIBDEFLATE_BT_HASH4_AT + (1u << LIBDEFLATE_BT_HASH4_ORDER))
#define LIBDEFLATE_BT_PLACES (LIBDEFLATE_BT_CHILD_AT + (2u * LIBDEFLATE_WINDOW))
#define LIBDEFLATE_BT_REQUIRED 5u
#define LIBDEFLATE_NEAR_OPTIMAL_LEVEL 8u
#define LIBDEFLATE_LAZY_LEVEL 5u

// The limits of the compressor of 1.19 to 1.26 (deflate_compress.c of 1.26). A block's split, the least match length
// and the end of a block's run of matches
#define LIBDEFLATE_MIN_BLOCK_1_19 5000u
#define LIBDEFLATE_SEQUENCE_STORE 50000u
#define LIBDEFLATE_LAZY2_LEVEL_1_19 8u
#define LIBDEFLATE_LEVEL_MOST_1_19 9u
#define LIBDEFLATE_MIN_LEN_SAMPLE 4096u
#define LIBDEFLATE_MIN_LEN_LEAST_DATA 512u
#define LIBDEFLATE_MIN_LEN_RECOUNT 10000u
#define LIBDEFLATE_SHORT_BLOCK 10000u
#define LIBDEFLATE_SHORT_BLOCK_ITEMS 8192u

// The levels of the zlib header (zlib_compress.c)
#define LIBDEFLATE_ZLIB_HEADER 0x7800u

static const unsigned int libdeflate_length_slot_base[29] = {3u,  4u,  5u,   6u,   7u,   8u,   9u,   10u,  11u,  13u,
                                                             15u, 17u, 19u,  23u,  27u,  31u,  35u,  43u,  51u,  59u,
                                                             67u, 83u, 99u, 115u, 131u, 163u, 195u, 227u, 258u};

static const unsigned char libdeflate_extra_length_bits[29] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u,
                                                               1u, 1u, 2u, 2u, 2u, 2u, 3u, 3u, 3u, 3u,
                                                               4u, 4u, 4u, 4u, 5u, 5u, 5u, 5u, 0u};

static const unsigned int libdeflate_offset_slot_base[30] = {
    1u,    2u,    3u,    4u,    5u,    7u,    9u,    13u,   17u,   25u,   33u,    49u,    65u,    97u,    129u,
    193u,  257u,  385u,  513u,  769u,  1025u, 1537u, 2049u, 3073u, 4097u, 6145u, 8193u, 12289u, 16385u, 24577u};

static const unsigned char libdeflate_extra_offset_bits[30] = {0u, 0u, 0u, 0u, 1u, 1u,  2u,  2u,  3u,  3u,
                                                               4u, 4u, 5u, 5u, 6u, 6u,  7u,  7u,  8u,  8u,
                                                               9u, 9u, 10u, 10u, 11u, 11u, 12u, 12u, 13u, 13u};

static const unsigned char libdeflate_precode_order[LIBDEFLATE_PRECODE_SYMS] = {16u, 17u, 18u, 0u, 8u,  7u, 9u,
                                                                                 6u,  10u, 5u,  11u, 4u, 12u, 3u,
                                                                                 13u, 2u,  14u, 1u,  15u};

static const unsigned char libdeflate_extra_precode_bits[LIBDEFLATE_PRECODE_SYMS] = {0u, 0u, 0u, 0u, 0u, 0u, 0u,
                                                                                      0u, 0u, 0u, 0u, 0u, 0u, 0u,
                                                                                      0u, 0u, 2u, 3u, 7u};

// One row of libdeflate_alloc_compressor: the search depth, the nice length and the passes of the near-optimal parse
typedef struct
{
    unsigned short max_search_depth;
    unsigned short nice_match_length;
    unsigned short optimum_passes;
} DeflateLibdeflateLevel;

static const DeflateLibdeflateLevel libdeflate_levels[DEFLATE_LIBDEFLATE_LEVEL_MOST + 1u] = {
    {0u, 0u, 0u},    {2u, 8u, 0u},    {6u, 10u, 0u},  {12u, 14u, 0u}, {24u, 24u, 0u}, {20u, 30u, 0u}, {40u, 65u, 0u},
    {100u, 130u, 0u}, {12u, 20u, 1u}, {16u, 26u, 2u}, {30u, 50u, 2u}, {60u, 80u, 3u}, {100u, 133u, 4u}};

// The rows of libdeflate_alloc_compressor in 1.19 to 1.26, levels 2 to 9. Levels 0, 1 and 10 to 12 have no row
static const DeflateLibdeflateLevel libdeflate_levels_1_19[LIBDEFLATE_LEVEL_MOST_1_19 + 1u] = {
    {0u, 0u, 0u},   {0u, 0u, 0u},   {6u, 10u, 0u},    {12u, 14u, 0u},   {16u, 30u, 0u},
    {16u, 30u, 0u}, {35u, 65u, 0u}, {100u, 130u, 0u}, {300u, 258u, 0u}, {600u, 258u, 0u}};

// A run of literals and the match after it: libdeflate's struct deflate_sequence
typedef struct
{
    unsigned int literals_and_length;
    unsigned short offset;
    unsigned char offset_symbol;
    unsigned char length_slot;
} DeflateLibdeflateSequence;

// A match of the binary trees, or after the matches of a place, their count and the literal there
typedef struct
{
    unsigned short length;
    unsigned short offset;
} DeflateLibdeflateMatch;

// A place of the near-optimal parse: the least cost to the block's end, and the item that starts that path
typedef struct
{
    unsigned int cost_to_end;
    unsigned int item;
} DeflateLibdeflateNode;

// The codewords and their lengths, the literals and lengths first and the offsets at LIBDEFLATE_LITLEN_SYMS
typedef struct
{
    unsigned int codewords[LIBDEFLATE_SYMS];
    unsigned char lens[LIBDEFLATE_SYMS];
} DeflateLibdeflateCodes;

// The writer's state, libdeflate's struct libdeflate_compressor and its output stream
typedef struct
{
    // the input, and the output with the stream it must match
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned char *out;
    unsigned long long out_capacity;
    const unsigned char *against;
    unsigned long long against_bytes;
    unsigned long long written;
    unsigned int differs;
    unsigned int overflow;
    unsigned long long bit_buffer;
    unsigned int bit_count;
    // the compressor's settings, and the release that the writer follows
    unsigned int level;
    unsigned int release;
    unsigned int max_search_depth;
    unsigned int nice_match_length;
    unsigned int optimum_passes;
    // the block's frequencies and codes, and the static codes
    unsigned int freqs[LIBDEFLATE_SYMS];
    DeflateLibdeflateCodes codes;
    DeflateLibdeflateCodes static_codes;
    // the block split statistics
    unsigned int new_observations[LIBDEFLATE_OBSERVATIONS];
    unsigned int observations[LIBDEFLATE_OBSERVATIONS];
    unsigned int new_observation_count;
    unsigned int observation_count;
    unsigned char offset_slot_fast[LIBDEFLATE_WINDOW + 1u];
    // the header of a dynamic block
    unsigned int precode_freqs[LIBDEFLATE_PRECODE_SYMS];
    unsigned char precode_lens[LIBDEFLATE_PRECODE_SYMS];
    unsigned int precode_codewords[LIBDEFLATE_PRECODE_SYMS];
    unsigned int precode_items[LIBDEFLATE_SYMS];
    unsigned int litlen_syms;
    unsigned int offset_syms;
    unsigned int explicit_lens;
    unsigned int precode_item_count;
    // the costs of the near-optimal parse
    unsigned int literal_costs[LIBDEFLATE_LITERALS];
    unsigned int length_costs[LIBDEFLATE_MAX_MATCH + 1u];
    unsigned int offset_slot_costs[LIBDEFLATE_OFFSET_SYMS];
    // the match finder: its places, where they start in the input, and the hashes of the next place
    short *places;
    unsigned int place_count;
    unsigned long long base;
    unsigned int next_hashes[2];
    // the parse of the block
    DeflateLibdeflateSequence *sequences;
    DeflateLibdeflateMatch *cache;
    DeflateLibdeflateNode *nodes;
    unsigned long long node_count;
} DeflateLibdeflateState;

// A byte of the stream: into the output where there is one, and checked against the stream it must match
static void libdeflate_byte(DeflateLibdeflateState *writer, unsigned int value)
{
    const unsigned char byte = (unsigned char)(value & 0xFFu);
    if ((writer->against != EMBED_NULL) &&
        ((writer->written >= writer->against_bytes) || (writer->against[writer->written] != byte)))
    {
        writer->differs = 1u;
    }
    if (writer->out != EMBED_NULL)
    {
        if (writer->written >= writer->out_capacity)
        {
            writer->overflow = 1u;
        }
        else
        {
            writer->out[writer->written] = byte;
        }
    }
    writer->written += 1ULL;
}

// The bytes at `from` into the stream whole, as a stored block puts them
static void libdeflate_copied(DeflateLibdeflateState *writer, const unsigned char *from, unsigned long long count)
{
    if ((writer->against != EMBED_NULL) &&
        ((count > (writer->against_bytes - ((writer->written < writer->against_bytes) ? writer->written
                                                                                      : writer->against_bytes))) ||
         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = from, .other = &writer->against[writer->written],
                     .bytes = (embed_word)count) != 0)))
    {
        writer->differs = 1u;
    }
    if (writer->out != EMBED_NULL)
    {
        if (count > (writer->out_capacity - ((writer->written < writer->out_capacity) ? writer->written
                                                                                      : writer->out_capacity)))
        {
            writer->overflow = 1u;
        }
        else
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &writer->out[writer->written], .src = from,
                       .bytes = (embed_word)count);
        }
    }
    writer->written += count;
}

// libdeflate's deflate_add_bits and deflate_flush_bits, least bit first. The bytes come out as libdeflate's do
static void libdeflate_bits(DeflateLibdeflateState *writer, unsigned int value, unsigned int count)
{
    writer->bit_buffer |= (unsigned long long)value << writer->bit_count;
    writer->bit_count += count;
    while (writer->bit_count >= 8u)
    {
        libdeflate_byte(writer, (unsigned int)(writer->bit_buffer & 0xFFULL));
        writer->bit_buffer >>= 8u;
        writer->bit_count -= 8u;
    }
}

// libdeflate's deflate_align_bitstream and deflate_flush_output: the bits to a byte, with zero bits after them
static void libdeflate_aligned(DeflateLibdeflateState *writer)
{
    if (writer->bit_count > 0u)
    {
        libdeflate_byte(writer, (unsigned int)(writer->bit_buffer & 0xFFULL));
    }
    writer->bit_buffer = 0ULL;
    writer->bit_count = 0u;
}

// libdeflate's heapify_subtree on `values`, whose index 1 is values[0]
static void libdeflate_heapified(unsigned int *values, unsigned int length, unsigned int subtree)
{
    const unsigned int value = values[subtree - 1u];
    unsigned int parent = subtree;
    unsigned int child = parent * 2u;
    while (child <= length)
    {
        if ((child < length) && (values[child] > values[child - 1u]))
        {
            child += 1u;
        }
        if (value >= values[child - 1u])
        {
            break;
        }
        values[parent - 1u] = values[child - 1u];
        parent = child;
        child = parent * 2u;
    }
    values[parent - 1u] = value;
}

// libdeflate's heap_sort
static void libdeflate_heap_sorted(unsigned int *values, unsigned int length)
{
    for (unsigned int subtree = length / 2u; subtree >= 1u; subtree -= 1u)
    {
        libdeflate_heapified(values, length, subtree);
    }
    unsigned int left = length;
    while (left >= 2u)
    {
        const unsigned int last = values[left - 1u];
        values[left - 1u] = values[0];
        values[0] = last;
        left -= 1u;
        libdeflate_heapified(values, left, 1u);
    }
}

// libdeflate's sort_symbols: the used symbols by frequency, then by value, each with its frequency above its value.
// A symbol of no use takes a length of 0. The answer is the count of used symbols
static unsigned int libdeflate_symbols_sorted(unsigned int symbol_count, const unsigned int *freqs, unsigned char *lens,
                                              unsigned int *sorted)
{
    // the codes of Deflate have 19, 32 or 288 symbols. A count outside 4 to 288 fits no counter table, and uses none
    if ((symbol_count < 4u) || (symbol_count > LIBDEFLATE_LITLEN_SYMS))
    {
        return 0u;
    }
    unsigned int counters[LIBDEFLATE_LITLEN_SYMS];
    // libdeflate's GET_NUM_COUNTERS: its divide by 4 falls to 0, and so it gives the count rounded up to 4
    const unsigned int counter_count = (symbol_count + 3u) & ~3u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = counters, .bytes = counter_count * EMBED_SIZEOF(counters[0]), .val = 0);
    for (unsigned int symbol = 0u; symbol < symbol_count; symbol += 1u)
    {
        const unsigned int freq = freqs[symbol];
        counters[(freq < (counter_count - 1u)) ? freq : (counter_count - 1u)] += 1u;
    }
    unsigned int used = 0u;
    for (unsigned int counter = 1u; counter < counter_count; counter += 1u)
    {
        const unsigned int count = counters[counter];
        counters[counter] = used;
        used += count;
    }
    for (unsigned int symbol = 0u; symbol < symbol_count; symbol += 1u)
    {
        const unsigned int freq = freqs[symbol];
        if (freq != 0u)
        {
            const unsigned int counter = (freq < (counter_count - 1u)) ? freq : (counter_count - 1u);
            sorted[counters[counter]] = symbol | (freq << LIBDEFLATE_SYMBOL_BITS);
            counters[counter] += 1u;
        }
        else
        {
            lens[symbol] = 0u;
        }
    }
    libdeflate_heap_sorted(&sorted[counters[counter_count - 2u]],
                           counters[counter_count - 1u] - counters[counter_count - 2u]);
    return used;
}

// libdeflate's build_tree: the nodes that are not leaves, each with the place of its parent above its symbol
static void libdeflate_tree_built(unsigned int *nodes, unsigned int symbol_count)
{
    unsigned int leaf = 0u;
    unsigned int branch = 0u;
    unsigned int next_branch = 0u;
    do
    {
        unsigned int first = 0u;
        unsigned int second = 0u;
        if ((leaf != symbol_count) &&
            ((branch == next_branch) ||
             ((nodes[leaf] >> LIBDEFLATE_SYMBOL_BITS) <= (nodes[branch] >> LIBDEFLATE_SYMBOL_BITS))))
        {
            first = leaf;
            leaf += 1u;
        }
        else
        {
            first = branch;
            branch += 1u;
        }
        if ((leaf != symbol_count) &&
            ((branch == next_branch) ||
             ((nodes[leaf] >> LIBDEFLATE_SYMBOL_BITS) <= (nodes[branch] >> LIBDEFLATE_SYMBOL_BITS))))
        {
            second = leaf;
            leaf += 1u;
        }
        else
        {
            second = branch;
            branch += 1u;
        }
        const unsigned int freq_shifted = (nodes[first] & ~LIBDEFLATE_SYMBOL_MASK) +
                                          (nodes[second] & ~LIBDEFLATE_SYMBOL_MASK);
        nodes[first] = (nodes[first] & LIBDEFLATE_SYMBOL_MASK) | (next_branch << LIBDEFLATE_SYMBOL_BITS);
        nodes[second] = (nodes[second] & LIBDEFLATE_SYMBOL_MASK) | (next_branch << LIBDEFLATE_SYMBOL_BITS);
        nodes[next_branch] = (nodes[next_branch] & LIBDEFLATE_SYMBOL_MASK) | freq_shifted;
        next_branch += 1u;
    } while ((symbol_count - next_branch) > 1u);
}

// libdeflate's compute_length_counts: the count of codewords of each length, with its limit on the length
static void libdeflate_lengths_counted(unsigned int *nodes, unsigned int root, unsigned int *len_counts,
                                       unsigned int max_codeword_len)
{
    for (unsigned int len = 0u; len <= max_codeword_len; len += 1u)
    {
        len_counts[len] = 0u;
    }
    len_counts[1] = 2u;
    nodes[root] &= LIBDEFLATE_SYMBOL_MASK;
    for (unsigned int node = root; node > 0u; node -= 1u)
    {
        const unsigned int at = node - 1u;
        const unsigned int parent = nodes[at] >> LIBDEFLATE_SYMBOL_BITS;
        const unsigned int depth = (nodes[parent] >> LIBDEFLATE_SYMBOL_BITS) + 1u;
        unsigned int len = depth;
        nodes[at] = (nodes[at] & LIBDEFLATE_SYMBOL_MASK) | (depth << LIBDEFLATE_SYMBOL_BITS);
        if (len >= max_codeword_len)
        {
            len = max_codeword_len;
            do
            {
                len -= 1u;
            } while (len_counts[len] == 0u);
        }
        len_counts[len] -= 1u;
        len_counts[len + 1u] += 2u;
    }
}

// libdeflate's gen_codewords: the lengths to the symbols, then the canonical codewords in symbol order
static void libdeflate_codewords_made(unsigned int *codewords, unsigned char *lens, const unsigned int *len_counts,
                                      unsigned int max_codeword_len, unsigned int symbol_count)
{
    unsigned int next_codewords[LIBDEFLATE_MAX_CODEWORD + 1u];
    unsigned int at = 0u;
    for (unsigned int len = max_codeword_len; len >= 1u; len -= 1u)
    {
        for (unsigned int count = len_counts[len]; count > 0u; count -= 1u)
        {
            // Explicit cast keeps a length of 15 bits at most
            lens[codewords[at] & LIBDEFLATE_SYMBOL_MASK] = (unsigned char)len;
            at += 1u;
        }
    }
    next_codewords[0] = 0u;
    next_codewords[1] = 0u;
    for (unsigned int len = 2u; len <= max_codeword_len; len += 1u)
    {
        next_codewords[len] = (next_codewords[len - 1u] + len_counts[len - 1u]) << 1u;
    }
    for (unsigned int symbol = 0u; symbol < symbol_count; symbol += 1u)
    {
        codewords[symbol] = next_codewords[lens[symbol]];
        next_codewords[lens[symbol]] += 1u;
    }
}

// libdeflate's deflate_reverse_codeword: the low 16 bits reversed, then the high `len` bits of them
static unsigned int libdeflate_reversed(unsigned int codeword, unsigned int len)
{
    unsigned int value = ((codeword & 0x5555u) << 1u) | ((codeword & 0xAAAAu) >> 1u);
    value = ((value & 0x3333u) << 2u) | ((value & 0xCCCCu) >> 2u);
    value = ((value & 0x0F0Fu) << 4u) | ((value & 0xF0F0u) >> 4u);
    value = ((value & 0x00FFu) << 8u) | ((value & 0xFF00u) >> 8u);
    return value >> (16u - len);
}

// libdeflate's deflate_make_huffman_code: a canonical code of `max_codeword_len` bits at most, its codewords reversed.
// Where `fill_empty` is 1, as from 1.19 on, a code of no symbol takes the codewords of symbols 0 and 1
static void libdeflate_code_made(unsigned int symbol_count, unsigned int max_codeword_len, const unsigned int *freqs,
                                 unsigned char *lens, unsigned int *codewords, unsigned int fill_empty)
{
    const unsigned int used = libdeflate_symbols_sorted(symbol_count, freqs, lens, codewords);
    if ((used == 1u) || ((used == 0u) && (fill_empty != 0u)))
    {
        // one symbol needs a second codeword for a whole code, and the smaller symbol takes codeword 0
        const unsigned int symbol = (used != 0u) ? (codewords[0] & LIBDEFLATE_SYMBOL_MASK) : 0u;
        const unsigned int other = (symbol != 0u) ? symbol : 1u;
        codewords[0] = 0u;
        lens[0] = 1u;
        codewords[other] = 1u;
        lens[other] = 1u;
    }
    else if (used > 1u)
    {
        unsigned int len_counts[LIBDEFLATE_MAX_CODEWORD + 1u];
        libdeflate_tree_built(codewords, used);
        libdeflate_lengths_counted(codewords, used - 2u, len_counts, max_codeword_len);
        libdeflate_codewords_made(codewords, lens, len_counts, max_codeword_len, symbol_count);
    }
    for (unsigned int symbol = 0u; symbol < symbol_count; symbol += 1u)
    {
        codewords[symbol] = libdeflate_reversed(codewords[symbol], lens[symbol]);
    }
}

// libdeflate's deflate_make_huffman_codes: the code of the literals and lengths, then that of the offsets
static void libdeflate_codes_made(const unsigned int *freqs, DeflateLibdeflateCodes *codes, unsigned int fill_empty)
{
    libdeflate_code_made(LIBDEFLATE_LITLEN_SYMS, LIBDEFLATE_MAX_LITLEN_CODEWORD, freqs, codes->lens, codes->codewords,
                         fill_empty);
    libdeflate_code_made(LIBDEFLATE_OFFSET_SYMS, LIBDEFLATE_MAX_OFFSET_CODEWORD, &freqs[LIBDEFLATE_LITLEN_SYMS],
                         &codes->lens[LIBDEFLATE_LITLEN_SYMS], &codes->codewords[LIBDEFLATE_LITLEN_SYMS], fill_empty);
}

// 1 where the writer follows the compressor of 1.19 to 1.26
static unsigned int libdeflate_later(const DeflateLibdeflateState *writer)
{
    return writer->release == DEFLATE_LIBDEFLATE_RELEASE_1_19;
}

// libdeflate's deflate_init_static_codes and deflate_init_offset_slot_fast
static void libdeflate_tables_made(DeflateLibdeflateState *writer)
{
    for (unsigned int symbol = 0u; symbol < LIBDEFLATE_LITLEN_SYMS; symbol += 1u)
    {
        writer->freqs[symbol] = (symbol < 144u) ? 2u : ((symbol < 256u) ? 1u : ((symbol < 280u) ? 4u : 2u));
    }
    for (unsigned int symbol = 0u; symbol < LIBDEFLATE_OFFSET_SYMS; symbol += 1u)
    {
        writer->freqs[LIBDEFLATE_LITLEN_SYMS + symbol] = 1u;
    }
    libdeflate_codes_made(writer->freqs, &writer->static_codes, libdeflate_later(writer));
    for (unsigned int slot = 0u; slot < 30u; slot += 1u)
    {
        const unsigned int first = libdeflate_offset_slot_base[slot];
        const unsigned int end = first + (1u << libdeflate_extra_offset_bits[slot]);
        for (unsigned int offset = first; offset != end; offset += 1u)
        {
            // Explicit cast keeps a slot below 30
            writer->offset_slot_fast[offset] = (unsigned char)slot;
        }
    }
}

// libdeflate's deflate_length_slot table, as a walk of the slots' bases
static unsigned int libdeflate_length_slot(unsigned int length)
{
    unsigned int slot = 0u;
    while ((slot < 28u) && (libdeflate_length_slot_base[slot + 1u] <= length))
    {
        slot += 1u;
    }
    return slot;
}

// libdeflate's deflate_compute_precode_items: the lengths of the code as items of the precode, its runs coded
static unsigned int libdeflate_precode_items(DeflateLibdeflateState *writer, const unsigned char *lens,
                                             unsigned int len_count)
{
    unsigned int *const items = writer->precode_items;
    unsigned int *const freqs = writer->precode_freqs;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = freqs, .bytes = EMBED_SIZEOF(writer->precode_freqs), .val = 0);
    unsigned int item_count = 0u;
    unsigned int run_start = 0u;
    do
    {
        const unsigned int len = lens[run_start];
        // the run of the length at its start: memor.run counts the same lengths after the first.
        // Explicit cast keeps a count below 320 lengths
        const unsigned int run_end =
            run_start + 1u +
            (unsigned int)EMBED_CALL(memor.run, MemoriaCfg, .src = &lens[run_start + 1u],
                                     .bytes = (embed_word)(len_count - run_start - 1u), .val = (embed_u8)len);
        if (len == 0u)
        {
            while ((run_end - run_start) >= 11u)
            {
                const unsigned int extra = ((run_end - run_start - 11u) < 0x7Fu) ? (run_end - run_start - 11u) : 0x7Fu;
                freqs[18] += 1u;
                items[item_count] = 18u | (extra << 5u);
                item_count += 1u;
                run_start += 11u + extra;
            }
            if ((run_end - run_start) >= 3u)
            {
                const unsigned int extra = ((run_end - run_start - 3u) < 0x7u) ? (run_end - run_start - 3u) : 0x7u;
                freqs[17] += 1u;
                items[item_count] = 17u | (extra << 5u);
                item_count += 1u;
                run_start += 3u + extra;
            }
        }
        else if ((run_end - run_start) >= 4u)
        {
            freqs[len] += 1u;
            items[item_count] = len;
            item_count += 1u;
            run_start += 1u;
            do
            {
                const unsigned int extra = ((run_end - run_start - 3u) < 0x3u) ? (run_end - run_start - 3u) : 0x3u;
                freqs[16] += 1u;
                items[item_count] = 16u | (extra << 5u);
                item_count += 1u;
                run_start += 3u + extra;
            } while ((run_end - run_start) >= 3u);
        }
        while (run_start != run_end)
        {
            freqs[len] += 1u;
            items[item_count] = len;
            item_count += 1u;
            run_start += 1u;
        }
    } while (run_start != len_count);
    return item_count;
}

// libdeflate's deflate_precompute_huffman_header. The offsets' lengths move down next to the last used length of a
// literal for the items, and move back up after. The literals' lengths past them keep the offsets', as in libdeflate
static void libdeflate_header_made(DeflateLibdeflateState *writer)
{
    unsigned char *const lens = writer->codes.lens;
    writer->litlen_syms = LIBDEFLATE_LITLEN_SYMS;
    while ((writer->litlen_syms > 257u) && (lens[writer->litlen_syms - 1u] == 0u))
    {
        writer->litlen_syms -= 1u;
    }
    writer->offset_syms = LIBDEFLATE_OFFSET_SYMS;
    while ((writer->offset_syms > 1u) && (lens[LIBDEFLATE_LITLEN_SYMS + writer->offset_syms - 1u] == 0u))
    {
        writer->offset_syms -= 1u;
    }
    if (writer->litlen_syms != LIBDEFLATE_LITLEN_SYMS)
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &lens[writer->litlen_syms], .src = &lens[LIBDEFLATE_LITLEN_SYMS],
                   .bytes = writer->offset_syms);
    }
    writer->precode_item_count = libdeflate_precode_items(writer, lens, writer->litlen_syms + writer->offset_syms);
    libdeflate_code_made(LIBDEFLATE_PRECODE_SYMS, LIBDEFLATE_MAX_PRE_CODEWORD, writer->precode_freqs,
                         writer->precode_lens, writer->precode_codewords, libdeflate_later(writer));
    writer->explicit_lens = LIBDEFLATE_PRECODE_SYMS;
    while ((writer->explicit_lens > 4u) &&
           (writer->precode_lens[libdeflate_precode_order[writer->explicit_lens - 1u]] == 0u))
    {
        writer->explicit_lens -= 1u;
    }
    if (writer->litlen_syms != LIBDEFLATE_LITLEN_SYMS)
    {
        EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &lens[LIBDEFLATE_LITLEN_SYMS], .src = &lens[writer->litlen_syms],
                   .bytes = writer->offset_syms);
    }
}

// libdeflate's deflate_write_huffman_header
static void libdeflate_header_written(DeflateLibdeflateState *writer)
{
    libdeflate_bits(writer, writer->litlen_syms - 257u, 5u);
    libdeflate_bits(writer, writer->offset_syms - 1u, 5u);
    libdeflate_bits(writer, writer->explicit_lens - 4u, 4u);
    for (unsigned int at = 0u; at < writer->explicit_lens; at += 1u)
    {
        libdeflate_bits(writer, writer->precode_lens[libdeflate_precode_order[at]], 3u);
    }
    for (unsigned int at = 0u; at < writer->precode_item_count; at += 1u)
    {
        const unsigned int item = writer->precode_items[at];
        const unsigned int symbol = item & 0x1Fu;
        libdeflate_bits(writer, writer->precode_codewords[symbol], writer->precode_lens[symbol]);
        if (symbol >= 16u)
        {
            libdeflate_bits(writer, item >> 5u, (symbol == 16u) ? 2u : ((symbol == 17u) ? 3u : 7u));
        }
    }
}

// A match of `length` at `offset` under `codes`: its length symbol and bits, then its offset symbol and bits
static void libdeflate_match_written(DeflateLibdeflateState *writer, const DeflateLibdeflateCodes *codes,
                                     unsigned int length, unsigned int length_slot, unsigned int offset,
                                     unsigned int offset_slot)
{
    const unsigned int symbol = 257u + length_slot;
    libdeflate_bits(writer, codes->codewords[symbol], codes->lens[symbol]);
    libdeflate_bits(writer, length - libdeflate_length_slot_base[length_slot], libdeflate_extra_length_bits[length_slot]);
    libdeflate_bits(writer, codes->codewords[LIBDEFLATE_LITLEN_SYMS + offset_slot],
                    codes->lens[LIBDEFLATE_LITLEN_SYMS + offset_slot]);
    libdeflate_bits(writer, offset - libdeflate_offset_slot_base[offset_slot], libdeflate_extra_offset_bits[offset_slot]);
}

// libdeflate's deflate_write_sequences: each run of literals from the input at `at`, then its match
static void libdeflate_sequences_written(DeflateLibdeflateState *writer, const DeflateLibdeflateCodes *codes,
                                         unsigned long long at)
{
    unsigned long long cursor = at;
    for (unsigned int index = 0u;; index += 1u)
    {
        const DeflateLibdeflateSequence *const sequence = &writer->sequences[index];
        const unsigned int literals = sequence->literals_and_length & LIBDEFLATE_SEQUENCE_LITERALS;
        const unsigned int length = sequence->literals_and_length >> LIBDEFLATE_SEQUENCE_LENGTH_SHIFT;
        for (unsigned int literal = 0u; literal < literals; literal += 1u)
        {
            const unsigned int symbol = writer->in[cursor];
            libdeflate_bits(writer, codes->codewords[symbol], codes->lens[symbol]);
            cursor += 1ULL;
        }
        if (length == 0u)
        {
            return;
        }
        cursor += length;
        libdeflate_match_written(writer, codes, length, sequence->length_slot, sequence->offset,
                                 sequence->offset_symbol);
    }
}

// libdeflate's deflate_write_item_list: the items of the least-cost path of the block
static void libdeflate_items_written(DeflateLibdeflateState *writer, const DeflateLibdeflateCodes *codes,
                                     unsigned int block_length)
{
    unsigned int node = 0u;
    do
    {
        const unsigned int length = writer->nodes[node].item & LIBDEFLATE_OPTIMUM_LEN_MASK;
        const unsigned int offset = writer->nodes[node].item >> LIBDEFLATE_OPTIMUM_OFFSET_SHIFT;
        if (length == 1u)
        {
            libdeflate_bits(writer, codes->codewords[offset], codes->lens[offset]);
        }
        else
        {
            libdeflate_match_written(writer, codes, length, libdeflate_length_slot(length), offset,
                                     writer->offset_slot_fast[offset]);
        }
        node += length;
    } while (node != block_length);
}

// libdeflate's deflate_write_uncompressed_blocks: stored blocks of 65535 bytes at most
static void libdeflate_stored_written(DeflateLibdeflateState *writer, unsigned long long at, unsigned long long bytes,
                                      unsigned int final)
{
    unsigned long long from = at;
    unsigned long long left = bytes;
    do
    {
        const unsigned int length = (left < LIBDEFLATE_STORED_MOST) ? (unsigned int)left : LIBDEFLATE_STORED_MOST;
        libdeflate_bits(writer, ((final != 0u) && (length == left)) ? 1u : 0u, 1u);
        libdeflate_bits(writer, LIBDEFLATE_UNCOMPRESSED, 2u);
        libdeflate_aligned(writer);
        libdeflate_byte(writer, length & 0xFFu);
        libdeflate_byte(writer, length >> 8u);
        libdeflate_byte(writer, ~length & 0xFFu);
        libdeflate_byte(writer, (~length >> 8u) & 0xFFu);
        libdeflate_copied(writer, &writer->in[from], length);
        from += length;
        left -= length;
    } while (left != 0ULL);
}

// libdeflate's deflate_flush_block: the cheapest of a dynamic, a static and a stored block, written
static void libdeflate_block_flushed(DeflateLibdeflateState *writer, unsigned long long block_begin,
                                     unsigned int block_length, unsigned int final, unsigned int item_list)
{
    unsigned int *const freqs = writer->freqs;
    const unsigned char *const lens = writer->codes.lens;
    freqs[LIBDEFLATE_END_OF_BLOCK] += 1u;
    libdeflate_codes_made(freqs, &writer->codes, libdeflate_later(writer));
    libdeflate_header_made(writer);
    unsigned int dynamic_cost = 5u + 5u + 4u + (3u * writer->explicit_lens);
    unsigned int static_cost = 0u;
    for (unsigned int symbol = 0u; symbol < LIBDEFLATE_PRECODE_SYMS; symbol += 1u)
    {
        dynamic_cost +=
            writer->precode_freqs[symbol] * (libdeflate_extra_precode_bits[symbol] + writer->precode_lens[symbol]);
    }
    for (unsigned int symbol = 0u; symbol < 256u; symbol += 1u)
    {
        dynamic_cost += freqs[symbol] * lens[symbol];
        static_cost += freqs[symbol] * ((symbol < 144u) ? 8u : 9u);
    }
    dynamic_cost += lens[LIBDEFLATE_END_OF_BLOCK];
    static_cost += 7u;
    for (unsigned int symbol = 257u; symbol < (257u + 29u); symbol += 1u)
    {
        const unsigned int extra = libdeflate_extra_length_bits[symbol - 257u];
        dynamic_cost += freqs[symbol] * (extra + lens[symbol]);
        static_cost += freqs[symbol] * (extra + writer->static_codes.lens[symbol]);
    }
    for (unsigned int symbol = 0u; symbol < 30u; symbol += 1u)
    {
        const unsigned int extra = libdeflate_extra_offset_bits[symbol];
        dynamic_cost += freqs[LIBDEFLATE_LITLEN_SYMS + symbol] * (extra + lens[LIBDEFLATE_LITLEN_SYMS + symbol]);
        static_cost += freqs[LIBDEFLATE_LITLEN_SYMS + symbol] * (extra + 5u);
    }
    const unsigned int stored_blocks = (block_length + LIBDEFLATE_STORED_MOST - 1u) / LIBDEFLATE_STORED_MOST;
    const unsigned int uncompressed_cost =
        ((0u - (writer->bit_count + 3u)) & 7u) + 32u + (40u * (stored_blocks - 1u)) + (8u * block_length);
    const unsigned int least = (static_cost < uncompressed_cost) ? static_cost : uncompressed_cost;
    if ((dynamic_cost >= least) && (static_cost >= uncompressed_cost))
    {
        libdeflate_stored_written(writer, block_begin, block_length, final);
        return;
    }
    const unsigned int dynamic = dynamic_cost < least;
    const DeflateLibdeflateCodes *const codes = dynamic ? &writer->codes : &writer->static_codes;
    libdeflate_bits(writer, final, 1u);
    libdeflate_bits(writer, dynamic ? LIBDEFLATE_DYNAMIC : LIBDEFLATE_STATIC, 2u);
    if (dynamic)
    {
        libdeflate_header_written(writer);
    }
    if (item_list != 0u)
    {
        libdeflate_items_written(writer, codes, block_length);
    }
    else
    {
        libdeflate_sequences_written(writer, codes, block_begin);
    }
    libdeflate_bits(writer, codes->codewords[LIBDEFLATE_END_OF_BLOCK], codes->lens[LIBDEFLATE_END_OF_BLOCK]);
}

// libdeflate's init_block_split_stats
static void libdeflate_split_begun(DeflateLibdeflateState *writer)
{
    for (unsigned int type = 0u; type < LIBDEFLATE_OBSERVATIONS; type += 1u)
    {
        writer->new_observations[type] = 0u;
        writer->observations[type] = 0u;
    }
    writer->new_observation_count = 0u;
    writer->observation_count = 0u;
}

// libdeflate's observe_literal: the top 2 bits and the low bit of the literal
static void libdeflate_literal_observed(DeflateLibdeflateState *writer, unsigned int literal)
{
    writer->new_observations[((literal >> 5u) & 0x6u) | (literal & 1u)] += 1u;
    writer->new_observation_count += 1u;
}

// libdeflate's observe_match: a short match or a long one
static void libdeflate_match_observed(DeflateLibdeflateState *writer, unsigned int length)
{
    writer->new_observations[LIBDEFLATE_LITERAL_OBSERVATIONS + ((length >= 9u) ? 1u : 0u)] += 1u;
    writer->new_observation_count += 1u;
}

// libdeflate's should_end_block and do_end_block_check. 1 where the block ends at `at`
static unsigned int libdeflate_block_ends(DeflateLibdeflateState *writer, unsigned long long block_begin,
                                          unsigned long long at)
{
    const unsigned int least = libdeflate_later(writer) ? LIBDEFLATE_MIN_BLOCK_1_19 : LIBDEFLATE_MIN_BLOCK;
    if ((writer->new_observation_count < LIBDEFLATE_OBSERVATIONS_PER_CHECK) || ((at - block_begin) < least) ||
        ((writer->in_bytes - at) < least))
    {
        return 0u;
    }
    // Explicit cast keeps a block of 305000 bytes at most
    const unsigned int block_length = (unsigned int)(at - block_begin);
    if (writer->observation_count > 0u)
    {
        unsigned int total_delta = 0u;
        for (unsigned int type = 0u; type < LIBDEFLATE_OBSERVATIONS; type += 1u)
        {
            const unsigned int expected = writer->observations[type] * writer->new_observation_count;
            const unsigned int actual = writer->new_observations[type] * writer->observation_count;
            total_delta += (actual > expected) ? (actual - expected) : (expected - actual);
        }
        // Up to 1.8 the cutoff takes 512 new observations, and its factor is 200. From 1.19 on it takes the new count.
        // A short block of few items then raises it, so that a short block ends less often
        unsigned int cutoff = (LIBDEFLATE_OBSERVATIONS_PER_CHECK * 200u / 512u) * writer->observation_count;
        if (libdeflate_later(writer))
        {
            const unsigned int items = writer->observation_count + writer->new_observation_count;
            cutoff = ((writer->new_observation_count * 200u) / 512u) * writer->observation_count;
            if ((block_length < LIBDEFLATE_SHORT_BLOCK) && (items < LIBDEFLATE_SHORT_BLOCK_ITEMS))
            {
                // Explicit cast keeps the 32 bits of libdeflate's sum, as its u32 keeps them
                cutoff += (unsigned int)(((unsigned long long)cutoff * (LIBDEFLATE_SHORT_BLOCK_ITEMS - items)) /
                                         LIBDEFLATE_SHORT_BLOCK_ITEMS);
            }
        }
        if ((total_delta + ((block_length / 4096u) * writer->observation_count)) >= cutoff)
        {
            return 1u;
        }
    }
    for (unsigned int type = 0u; type < LIBDEFLATE_OBSERVATIONS; type += 1u)
    {
        writer->observation_count += writer->new_observations[type];
        writer->observations[type] += writer->new_observations[type];
        writer->new_observations[type] = 0u;
    }
    writer->new_observation_count = 0u;
    return 0u;
}

// libdeflate's deflate_choose_match: a match onto the block's sequences, after its run of literals
static void libdeflate_match_chosen(DeflateLibdeflateState *writer, unsigned int length, unsigned int offset,
                                    unsigned int *literals, unsigned int *sequence)
{
    const unsigned int length_slot = libdeflate_length_slot(length);
    const unsigned int offset_slot = writer->offset_slot_fast[offset];
    writer->freqs[257u + length_slot] += 1u;
    writer->freqs[LIBDEFLATE_LITLEN_SYMS + offset_slot] += 1u;
    DeflateLibdeflateSequence *const entry = &writer->sequences[*sequence];
    entry->literals_and_length = (length << LIBDEFLATE_SEQUENCE_LENGTH_SHIFT) | *literals;
    // Explicit casts keep an offset of 32768 at most, and slots below 30
    entry->offset = (unsigned short)offset;
    entry->length_slot = (unsigned char)length_slot;
    entry->offset_symbol = (unsigned char)offset_slot;
    *literals = 0u;
    *sequence += 1u;
}

// libdeflate's lz_hash
static unsigned int libdeflate_hash(unsigned int sequence, unsigned int bits)
{
    return (sequence * LIBDEFLATE_HASH_MULTIPLIER) >> (32u - bits);
}

// The 4 bytes at `at`, least byte first
static unsigned int libdeflate_word(const DeflateLibdeflateState *writer, unsigned long long at)
{
    // Explicit cast keeps the 32 bits that the read gives
    return (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &writer->in[at], .width = MMGR_ENDIAN_32);
}

// The 3 bytes at `at`, least byte first. The bytes read stop before the input's end
static unsigned int libdeflate_triple(const DeflateLibdeflateState *writer, unsigned long long at)
{
    // Explicit cast keeps the 24 bits that the read gives
    return (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &writer->in[at], .width = MMGR_ENDIAN_16) |
           ((unsigned int)writer->in[at + 2ULL] << 16u);
}

// libdeflate's lz_extend: the bytes at `earlier` and at `at` that agree from `start` on, `max_len` at most.
// cellul.diff gives it, a word at a time. Its read passes its extent by a word less one byte. It reads in place up to
// a word short of the input's end. The few bytes after that go through it from copies with room after them
static unsigned int libdeflate_extended(const DeflateLibdeflateState *writer, unsigned long long earlier,
                                        unsigned long long at, unsigned int start, unsigned int max_len)
{
    const unsigned long long limit = max_len - start;
    const unsigned long long from = at + start;
    const unsigned long long over = MMGR_SWAR_BYTES - 1ULL;
    const unsigned long long readable = writer->in_bytes - from;
    const unsigned long long in_place =
        (readable > (limit + over)) ? limit : ((readable > over) ? (readable - over) : 0ULL);
    const unsigned long long agreed =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = (const char *)&writer->in[earlier + start],
                   .other = (const char *)&writer->in[from], .cap = in_place);
    if ((agreed < in_place) || (in_place == limit))
    {
        // Explicit cast keeps a match of 258 bytes at most
        return start + (unsigned int)agreed;
    }
    // the bytes left are fewer than a word, copied with a word of room after them
    char first[2u * MMGR_SWAR_BYTES] = {0};
    char second[2u * MMGR_SWAR_BYTES] = {0};
    const unsigned long long left = limit - in_place;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = first, .src = &writer->in[earlier + start + in_place], .bytes = left);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = second, .src = &writer->in[from + in_place], .bytes = left);
    // Explicit cast keeps a match of 258 bytes at most
    return start + (unsigned int)(in_place + EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = first, .other = second,
                                                        .cap = left));
}

// The place in the input of the finder's place `place`, which may sit before the window's base
static unsigned long long libdeflate_place_at(const DeflateLibdeflateState *writer, int place)
{
    // Explicit casts: a place below 0 points back into the window before the base, and stays in the input
    return (unsigned long long)((long long)writer->base + (long long)place);
}

// The slot of `place` in a table of the window: its low 15 bits, as libdeflate masks it
static unsigned int libdeflate_window_slot(int place)
{
    // Explicit cast takes the place's bits as two's complement, as libdeflate's mask does
    return (unsigned int)place & (LIBDEFLATE_WINDOW - 1u);
}

// libdeflate's matchfinder_init: the hash tables empty. The links stay as they are, and no read meets one first
static void libdeflate_finder_begun(DeflateLibdeflateState *writer, unsigned int hash_places)
{
    for (unsigned int at = 0u; at < hash_places; at += 1u)
    {
        writer->places[at] = (short)LIBDEFLATE_POSITION_EMPTY;
    }
    writer->base = 0ULL;
    writer->next_hashes[0] = 0u;
    writer->next_hashes[1] = 0u;
}

// libdeflate's matchfinder_rebase: each place a window back, and a place that falls out of it empty
static void libdeflate_finder_slid(DeflateLibdeflateState *writer)
{
    for (unsigned int at = 0u; at < writer->place_count; at += 1u)
    {
        const int place = writer->places[at];
        // Explicit cast keeps a place from -32768 to -1
        writer->places[at] = (short)((place >= 0) ? (place - (int)LIBDEFLATE_WINDOW) : LIBDEFLATE_POSITION_EMPTY);
    }
}

// The place of `at` relative to the window's base, after a slide where the window is full
static unsigned int libdeflate_hc_place(DeflateLibdeflateState *writer, unsigned long long at)
{
    // Explicit cast keeps a place below the window of 32768
    unsigned int place = (unsigned int)(at - writer->base);
    if (place == LIBDEFLATE_WINDOW)
    {
        libdeflate_finder_slid(writer);
        writer->base += LIBDEFLATE_WINDOW;
        place = 0u;
    }
    return place;
}

// libdeflate's hc_matchfinder_longest_match: the longest match at `at` past `best_len`, and its offset into `offset`
static unsigned int libdeflate_hc_longest(DeflateLibdeflateState *writer, unsigned long long at, unsigned int best_len,
                                          unsigned int max_len, unsigned int nice_len, unsigned int max_search_depth,
                                          unsigned int *offset)
{
    short *const places = writer->places;
    unsigned int depth_remaining = max_search_depth;
    unsigned long long best_at = at;
    unsigned int best = best_len;
    const unsigned int place = libdeflate_hc_place(writer, at);
    const int cutoff = (int)place - (int)LIBDEFLATE_WINDOW;
    if (max_len >= 5u)
    {
        const unsigned int hash3 = writer->next_hashes[0];
        const unsigned int hash4 = writer->next_hashes[1];
        const int node3 = places[LIBDEFLATE_HC_HASH3_AT + hash3];
        int node4 = places[LIBDEFLATE_HC_HASH4_AT + hash4];
        // Explicit casts keep a place below the window of 32768
        places[LIBDEFLATE_HC_HASH3_AT + hash3] = (short)place;
        places[LIBDEFLATE_HC_HASH4_AT + hash4] = (short)place;
        places[LIBDEFLATE_HC_NEXT_AT + place] = (short)node4;
        const unsigned int next_sequence = libdeflate_word(writer, at + 1ULL);
        writer->next_hashes[0] = libdeflate_hash(next_sequence & 0xFFFFFFu, LIBDEFLATE_HC_HASH3_ORDER);
        writer->next_hashes[1] = libdeflate_hash(next_sequence, LIBDEFLATE_HC_HASH4_ORDER);
        unsigned int searching = 1u;
        if (best < 4u)
        {
            const unsigned int sequence4 = libdeflate_word(writer, at);
            searching = node3 > cutoff;
            if (searching && (best < 3u) &&
                (libdeflate_triple(writer, libdeflate_place_at(writer, node3)) == (sequence4 & 0xFFFFFFu)))
            {
                best = 3u;
                best_at = libdeflate_place_at(writer, node3);
            }
            searching = searching && (node4 > cutoff);
            unsigned int found = 0u;
            while (searching && !found)
            {
                if (libdeflate_word(writer, libdeflate_place_at(writer, node4)) == sequence4)
                {
                    found = 1u;
                }
                else
                {
                    node4 = places[LIBDEFLATE_HC_NEXT_AT + libdeflate_window_slot(node4)];
                    depth_remaining -= 1u;
                    searching = (node4 > cutoff) && (depth_remaining != 0u);
                }
            }
            if (found)
            {
                best_at = libdeflate_place_at(writer, node4);
                best = libdeflate_extended(writer, best_at, at, 4u, max_len);
                node4 = places[LIBDEFLATE_HC_NEXT_AT + libdeflate_window_slot(node4)];
                depth_remaining -= 1u;
                searching = (best < nice_len) && (node4 > cutoff) && (depth_remaining != 0u);
            }
        }
        else
        {
            searching = (node4 > cutoff) && (best < nice_len);
        }
        while (searching)
        {
            const unsigned long long match_at = libdeflate_place_at(writer, node4);
            // a node whose byte at the best length differs gives no longer match, as libdeflate's test of it shows
            if (writer->in[match_at + best] == writer->in[at + best])
            {
                const unsigned int len = libdeflate_extended(writer, match_at, at, 0u, max_len);
                if (len > best)
                {
                    best = len;
                    best_at = match_at;
                }
            }
            if (best >= nice_len)
            {
                break;
            }
            node4 = places[LIBDEFLATE_HC_NEXT_AT + libdeflate_window_slot(node4)];
            depth_remaining -= 1u;
            searching = (node4 > cutoff) && (depth_remaining != 0u);
        }
    }
    // Explicit cast keeps an offset of 32768 at most
    *offset = (unsigned int)(at - best_at);
    return best;
}

// libdeflate's hc_matchfinder_skip_positions: `count` places from `at` into the chains, no match sought. The answer is
// the place after them
static unsigned long long libdeflate_hc_skipped(DeflateLibdeflateState *writer, unsigned long long at,
                                                unsigned int count)
{
    if (((unsigned long long)count + 5ULL) > (writer->in_bytes - at))
    {
        return at + count;
    }
    short *const places = writer->places;
    unsigned long long next = at;
    unsigned int hash3 = writer->next_hashes[0];
    unsigned int hash4 = writer->next_hashes[1];
    for (unsigned int left = count; left > 0u; left -= 1u)
    {
        const unsigned int place = libdeflate_hc_place(writer, next);
        // Explicit casts keep a place below the window of 32768
        places[LIBDEFLATE_HC_HASH3_AT + hash3] = (short)place;
        places[LIBDEFLATE_HC_NEXT_AT + place] = places[LIBDEFLATE_HC_HASH4_AT + hash4];
        places[LIBDEFLATE_HC_HASH4_AT + hash4] = (short)place;
        next += 1ULL;
        const unsigned int sequence = libdeflate_word(writer, next);
        hash3 = libdeflate_hash(sequence & 0xFFFFFFu, LIBDEFLATE_HC_HASH3_ORDER);
        hash4 = libdeflate_hash(sequence, LIBDEFLATE_HC_HASH4_ORDER);
    }
    writer->next_hashes[0] = hash3;
    writer->next_hashes[1] = hash4;
    return next;
}

// The search limits near the input's end: the most length, and the nice length below it
static void libdeflate_limits(const DeflateLibdeflateState *writer, unsigned long long at, unsigned int *max_len,
                              unsigned int *nice_len)
{
    if ((writer->in_bytes - at) < *max_len)
    {
        // Explicit cast keeps a length below 258
        *max_len = (unsigned int)(writer->in_bytes - at);
        *nice_len = (*nice_len < *max_len) ? *nice_len : *max_len;
    }
}

// A block's end: the place of a soft end, 300000 bytes on at most. From 1.19 on, the block takes the input's end
// where less than 300000 bytes and a least block are left (choose_max_block_end)
static unsigned long long libdeflate_block_end(const DeflateLibdeflateState *writer, unsigned long long at)
{
    const unsigned long long left = writer->in_bytes - at;
    if (libdeflate_later(writer))
    {
        return (left < (LIBDEFLATE_SOFT_MAX_BLOCK + LIBDEFLATE_MIN_BLOCK_1_19)) ? writer->in_bytes
                                                                                : (at + LIBDEFLATE_SOFT_MAX_BLOCK);
    }
    return at + ((left < LIBDEFLATE_SOFT_MAX_BLOCK) ? left : LIBDEFLATE_SOFT_MAX_BLOCK);
}

// libdeflate's choose_min_match_len (1.26): the least match length for `used` literals in use. Few literals make a
// match of 3 bytes cost more than its literals. A shallow search finds few long matches, and so it caps the length
static unsigned int libdeflate_min_len_chosen(unsigned int used, unsigned int max_search_depth)
{
    if (used >= 80u)
    {
        return LIBDEFLATE_MIN_MATCH;
    }
    unsigned int min_len = 4u;
    min_len = (used < 45u) ? 5u : min_len;
    min_len = (used < 16u) ? 6u : min_len;
    min_len = (used < 10u) ? 7u : min_len;
    min_len = (used < 8u) ? 8u : min_len;
    min_len = (used < 6u) ? 9u : min_len;
    if (max_search_depth < 16u)
    {
        const unsigned int most = (max_search_depth < 5u) ? 4u : ((max_search_depth < 10u) ? 5u : 7u);
        min_len = (min_len < most) ? min_len : most;
    }
    return min_len;
}

// libdeflate's calculate_min_match_len (1.26): the literals in use among the first 4096 bytes of the `length` bytes
// at `at`. Less than 512 bytes keep the least match of Deflate
static unsigned int libdeflate_min_len_counted(const DeflateLibdeflateState *writer, unsigned long long at,
                                               unsigned long long length)
{
    if (length < LIBDEFLATE_MIN_LEN_LEAST_DATA)
    {
        return LIBDEFLATE_MIN_MATCH;
    }
    const unsigned long long count = (length < LIBDEFLATE_MIN_LEN_SAMPLE) ? length : LIBDEFLATE_MIN_LEN_SAMPLE;
    unsigned char seen[LIBDEFLATE_LITERALS] = {0u};
    // each byte marks its literal: the step of the count is the byte itself
    for (unsigned long long place = 0ULL; place < count; place += 1ULL)
    {
        seen[writer->in[at + place]] = 1u;
    }
    unsigned int used = 0u;
    for (unsigned int literal = 0u; literal < LIBDEFLATE_LITERALS; literal += 1u)
    {
        used += seen[literal];
    }
    return libdeflate_min_len_chosen(used, writer->max_search_depth);
}

// libdeflate's recalculate_min_match_len (1.26): the literals of the block so far that occur more than once in 1024
static unsigned int libdeflate_min_len_recounted(const DeflateLibdeflateState *writer)
{
    unsigned int literal_freq = 0u;
    for (unsigned int literal = 0u; literal < LIBDEFLATE_LITERALS; literal += 1u)
    {
        literal_freq += writer->freqs[literal];
    }
    const unsigned int cutoff = literal_freq >> 10u;
    unsigned int used = 0u;
    for (unsigned int literal = 0u; literal < LIBDEFLATE_LITERALS; literal += 1u)
    {
        used += (writer->freqs[literal] > cutoff) ? 1u : 0u;
    }
    return libdeflate_min_len_chosen(used, writer->max_search_depth);
}

// libdeflate's bsr32: the place of the highest set bit of `value`, which is above 0
static int libdeflate_top_bit(unsigned int value)
{
    // the count of the zeros is 32 to 63, and the place is 0 to 31
    return 63 - (int)EMBED_CALL(clz.lead, ClzCfg, .val = value);
}

// libdeflate's deflate_choose_literal: the literal at `at` onto the run, and its observation
static void libdeflate_literal_chosen(DeflateLibdeflateState *writer, unsigned long long at, unsigned int *literals)
{
    writer->freqs[writer->in[at]] += 1u;
    *literals += 1u;
    libdeflate_literal_observed(writer, writer->in[at]);
}

// libdeflate's deflate_compress_greedy: the longest match at each place. From 1.19 on, a match is the block's least
// length at least, and a match of 3 bytes lies within 4096 bytes. A block then holds 50000 matches at most
static void libdeflate_greedy(DeflateLibdeflateState *writer)
{
    const unsigned int later = libdeflate_later(writer);
    unsigned long long at = 0ULL;
    unsigned int max_len = LIBDEFLATE_MAX_MATCH;
    unsigned int nice_len = (writer->nice_match_length < max_len) ? writer->nice_match_length : max_len;
    libdeflate_finder_begun(writer, LIBDEFLATE_HC_NEXT_AT);
    do
    {
        const unsigned long long block_begin = at;
        const unsigned long long block_end = libdeflate_block_end(writer, at);
        unsigned int literals = 0u;
        unsigned int sequence = 0u;
        libdeflate_split_begun(writer);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = writer->freqs, .bytes = EMBED_SIZEOF(writer->freqs), .val = 0);
        const unsigned int min_len =
            later ? libdeflate_min_len_counted(writer, at, block_end - at) : LIBDEFLATE_MIN_MATCH;
        do
        {
            libdeflate_limits(writer, at, &max_len, &nice_len);
            unsigned int offset = 0u;
            const unsigned int length =
                libdeflate_hc_longest(writer, at, min_len - 1u, max_len, nice_len, writer->max_search_depth, &offset);
            if ((length >= min_len) && (!later || (length > LIBDEFLATE_MIN_MATCH) || (offset <= 4096u)))
            {
                libdeflate_match_chosen(writer, length, offset, &literals, &sequence);
                libdeflate_match_observed(writer, length);
                at = libdeflate_hc_skipped(writer, at + 1ULL, length - 1u);
            }
            else
            {
                libdeflate_literal_chosen(writer, at, &literals);
                at += 1ULL;
            }
        } while ((at < block_end) && (!later || (sequence < LIBDEFLATE_SEQUENCE_STORE)) &&
                 !libdeflate_block_ends(writer, block_begin, at));
        writer->sequences[sequence].literals_and_length = literals;
        // Explicit cast keeps a block of 300257 bytes at most
        libdeflate_block_flushed(writer, block_begin, (unsigned int)(at - block_begin), at == writer->in_bytes, 0u);
    } while (at != writer->in_bytes);
}

// libdeflate's deflate_compress_lazy: a match waits a place where the next place has a longer one
static void libdeflate_lazy(DeflateLibdeflateState *writer)
{
    unsigned long long at = 0ULL;
    unsigned int max_len = LIBDEFLATE_MAX_MATCH;
    unsigned int nice_len = (writer->nice_match_length < max_len) ? writer->nice_match_length : max_len;
    libdeflate_finder_begun(writer, LIBDEFLATE_HC_NEXT_AT);
    do
    {
        const unsigned long long block_begin = at;
        const unsigned long long block_end = libdeflate_block_end(writer, at);
        unsigned int literals = 0u;
        unsigned int sequence = 0u;
        libdeflate_split_begun(writer);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = writer->freqs, .bytes = EMBED_SIZEOF(writer->freqs), .val = 0);
        do
        {
            libdeflate_limits(writer, at, &max_len, &nice_len);
            unsigned int cur_offset = 0u;
            unsigned int cur_len = libdeflate_hc_longest(writer, at, LIBDEFLATE_MIN_MATCH - 1u, max_len, nice_len,
                                                         writer->max_search_depth, &cur_offset);
            at += 1ULL;
            if (cur_len < LIBDEFLATE_MIN_MATCH)
            {
                writer->freqs[writer->in[at - 1ULL]] += 1u;
                literals += 1u;
                libdeflate_literal_observed(writer, writer->in[at - 1ULL]);
                continue;
            }
            for (;;)
            {
                libdeflate_match_observed(writer, cur_len);
                if (cur_len >= nice_len)
                {
                    libdeflate_match_chosen(writer, cur_len, cur_offset, &literals, &sequence);
                    at = libdeflate_hc_skipped(writer, at, cur_len - 1u);
                    break;
                }
                libdeflate_limits(writer, at, &max_len, &nice_len);
                unsigned int next_offset = 0u;
                const unsigned int next_len = libdeflate_hc_longest(writer, at, cur_len, max_len, nice_len,
                                                                    writer->max_search_depth / 2u, &next_offset);
                at += 1ULL;
                if (next_len > cur_len)
                {
                    writer->freqs[writer->in[at - 2ULL]] += 1u;
                    literals += 1u;
                    cur_len = next_len;
                    cur_offset = next_offset;
                    continue;
                }
                libdeflate_match_chosen(writer, cur_len, cur_offset, &literals, &sequence);
                at = libdeflate_hc_skipped(writer, at, cur_len - 2u);
                break;
            }
        } while ((at < block_end) && !libdeflate_block_ends(writer, block_begin, at));
        writer->sequences[sequence].literals_and_length = literals;
        // Explicit cast keeps a block of 300257 bytes at most
        libdeflate_block_flushed(writer, block_begin, (unsigned int)(at - block_begin), at == writer->in_bytes, 0u);
    } while (at != writer->in_bytes);
}

// 1 where the search of the next place gives a match that beats the current one by more than `margin`. A longer match
// gains 4 for each byte, and a nearer one 1 for each bit of its offset (deflate_compress_lazy_generic)
static unsigned int libdeflate_next_better(unsigned int cur_len, unsigned int cur_offset, unsigned int next_len,
                                           unsigned int next_offset, int margin)
{
    if (next_len < cur_len)
    {
        return 0u;
    }
    // Explicit casts keep a length gain of 255 at most, and the bit places of 0 to 31
    const int gain =
        (4 * (int)(next_len - cur_len)) + (libdeflate_top_bit(cur_offset) - libdeflate_top_bit(next_offset));
    return (gain > margin) ? 1u : 0u;
}

// libdeflate's deflate_compress_lazy_generic of 1.26: lazy at levels 5 to 7, and lazy2 at 8 and 9. lazy2 tries two
// places on, not one. A block counts its least match length again each time that it doubles
static void libdeflate_lazy_later(DeflateLibdeflateState *writer, unsigned int lazy2)
{
    unsigned long long at = 0ULL;
    unsigned int max_len = LIBDEFLATE_MAX_MATCH;
    unsigned int nice_len = (writer->nice_match_length < max_len) ? writer->nice_match_length : max_len;
    libdeflate_finder_begun(writer, LIBDEFLATE_HC_NEXT_AT);
    do
    {
        const unsigned long long block_begin = at;
        const unsigned long long block_end = libdeflate_block_end(writer, at);
        const unsigned long long left = writer->in_bytes - at;
        unsigned long long next_recount =
            at + ((left < LIBDEFLATE_MIN_LEN_RECOUNT) ? left : LIBDEFLATE_MIN_LEN_RECOUNT);
        unsigned int literals = 0u;
        unsigned int sequence = 0u;
        libdeflate_split_begun(writer);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = writer->freqs, .bytes = EMBED_SIZEOF(writer->freqs), .val = 0);
        unsigned int min_len = libdeflate_min_len_counted(writer, at, block_end - at);
        do
        {
            if (at >= next_recount)
            {
                min_len = libdeflate_min_len_recounted(writer);
                const unsigned long long to_end = writer->in_bytes - next_recount;
                const unsigned long long so_far = at - block_begin;
                next_recount += (to_end < so_far) ? to_end : so_far;
            }
            libdeflate_limits(writer, at, &max_len, &nice_len);
            unsigned int cur_offset = 0u;
            unsigned int cur_len = libdeflate_hc_longest(writer, at, min_len - 1u, max_len, nice_len,
                                                         writer->max_search_depth, &cur_offset);
            if ((cur_len < min_len) || ((cur_len == LIBDEFLATE_MIN_MATCH) && (cur_offset > 8192u)))
            {
                libdeflate_literal_chosen(writer, at, &literals);
                at += 1ULL;
                continue;
            }
            at += 1ULL;
            for (;;)
            {
                if (cur_len >= nice_len)
                {
                    libdeflate_match_chosen(writer, cur_len, cur_offset, &literals, &sequence);
                    libdeflate_match_observed(writer, cur_len);
                    at = libdeflate_hc_skipped(writer, at, cur_len - 1u);
                    break;
                }
                libdeflate_limits(writer, at, &max_len, &nice_len);
                unsigned int next_offset = 0u;
                unsigned int next_len = libdeflate_hc_longest(writer, at, cur_len - 1u, max_len, nice_len,
                                                              writer->max_search_depth >> 1u, &next_offset);
                at += 1ULL;
                if (libdeflate_next_better(cur_len, cur_offset, next_len, next_offset, 2))
                {
                    libdeflate_literal_chosen(writer, at - 2ULL, &literals);
                    cur_len = next_len;
                    cur_offset = next_offset;
                    continue;
                }
                if (lazy2 == 0u)
                {
                    libdeflate_match_chosen(writer, cur_len, cur_offset, &literals, &sequence);
                    libdeflate_match_observed(writer, cur_len);
                    at = libdeflate_hc_skipped(writer, at, cur_len - 2u);
                    break;
                }
                libdeflate_limits(writer, at, &max_len, &nice_len);
                next_len = libdeflate_hc_longest(writer, at, cur_len - 1u, max_len, nice_len,
                                                 writer->max_search_depth >> 2u, &next_offset);
                at += 1ULL;
                if (libdeflate_next_better(cur_len, cur_offset, next_len, next_offset, 6))
                {
                    libdeflate_literal_chosen(writer, at - 3ULL, &literals);
                    libdeflate_literal_chosen(writer, at - 2ULL, &literals);
                    cur_len = next_len;
                    cur_offset = next_offset;
                    continue;
                }
                libdeflate_match_chosen(writer, cur_len, cur_offset, &literals, &sequence);
                libdeflate_match_observed(writer, cur_len);
                if (cur_len > 3u)
                {
                    at = libdeflate_hc_skipped(writer, at, cur_len - 3u);
                }
                break;
            }
        } while ((at < block_end) && (sequence < LIBDEFLATE_SEQUENCE_STORE) &&
                 !libdeflate_block_ends(writer, block_begin, at));
        writer->sequences[sequence].literals_and_length = literals;
        // Explicit cast keeps a block of 305000 bytes at most
        libdeflate_block_flushed(writer, block_begin, (unsigned int)(at - block_begin), at == writer->in_bytes, 0u);
    } while (at != writer->in_bytes);
}

// The slot of the left child of `node` in the binary trees, and the right child one after it
static unsigned int libdeflate_bt_left(int node)
{
    return LIBDEFLATE_BT_CHILD_AT + (2u * libdeflate_window_slot(node));
}

// libdeflate's bt_matchfinder_advance_one_byte: the place `at` into the binary trees. Where `matches` is not
// EMBED_NULL, each longer match goes there, and `*match_count` takes their count. The answer is the best length
static unsigned int libdeflate_bt_advanced(DeflateLibdeflateState *writer, unsigned long long at, unsigned int max_len,
                                           unsigned int nice_len, unsigned int max_search_depth,
                                           DeflateLibdeflateMatch *matches, unsigned int *match_count)
{
    short *const places = writer->places;
    const unsigned int record = matches != EMBED_NULL;
    // Explicit cast keeps a place below the window of 32768
    const unsigned int place = (unsigned int)(at - writer->base);
    const int cutoff = (int)place - (int)LIBDEFLATE_WINDOW;
    unsigned int depth_remaining = max_search_depth;
    unsigned int best_len = 3u;
    unsigned int count = 0u;
    const unsigned int next_sequence = libdeflate_word(writer, at + 1ULL);
    const unsigned int hash3 = writer->next_hashes[0];
    const unsigned int hash4 = writer->next_hashes[1];
    writer->next_hashes[0] = libdeflate_hash(next_sequence & 0xFFFFFFu, LIBDEFLATE_BT_HASH3_ORDER);
    writer->next_hashes[1] = libdeflate_hash(next_sequence, LIBDEFLATE_BT_HASH4_ORDER);
    const unsigned int way = LIBDEFLATE_BT_HASH3_AT + (hash3 * LIBDEFLATE_BT_HASH3_WAYS);
    const int node3 = places[way];
    const int node3_second = places[way + 1u];
    // Explicit casts keep a place below the window of 32768, and the first way's place
    places[way] = (short)place;
    places[way + 1u] = (short)node3;
    if (record && (node3 > cutoff))
    {
        const unsigned int sequence3 = libdeflate_triple(writer, at);
        if (sequence3 == libdeflate_triple(writer, libdeflate_place_at(writer, node3)))
        {
            matches[count].length = 3u;
            // Explicit cast keeps an offset of 32768 at most
            matches[count].offset = (unsigned short)(at - libdeflate_place_at(writer, node3));
            count += 1u;
        }
        else if ((node3_second > cutoff) &&
                 (sequence3 == libdeflate_triple(writer, libdeflate_place_at(writer, node3_second))))
        {
            matches[count].length = 3u;
            // Explicit cast keeps an offset of 32768 at most
            matches[count].offset = (unsigned short)(at - libdeflate_place_at(writer, node3_second));
            count += 1u;
        }
    }
    int node = places[LIBDEFLATE_BT_HASH4_AT + hash4];
    // Explicit cast keeps a place below the window of 32768
    places[LIBDEFLATE_BT_HASH4_AT + hash4] = (short)place;
    unsigned int pending_lt = libdeflate_bt_left((int)place);
    unsigned int pending_gt = pending_lt + 1u;
    unsigned int best_lt_len = 0u;
    unsigned int best_gt_len = 0u;
    unsigned int len = 0u;
    unsigned int searching = node > cutoff;
    unsigned int ended = 0u;
    while (searching)
    {
        const unsigned long long match_at = libdeflate_place_at(writer, node);
        if (writer->in[match_at + len] == writer->in[at + len])
        {
            len = libdeflate_extended(writer, match_at, at, len + 1u, max_len);
            if (!record || (len > best_len))
            {
                if (record)
                {
                    best_len = len;
                    // Explicit casts keep a length of 258 and an offset of 32768 at most
                    matches[count].length = (unsigned short)len;
                    matches[count].offset = (unsigned short)(at - match_at);
                    count += 1u;
                }
                if (len >= nice_len)
                {
                    places[pending_lt] = places[libdeflate_bt_left(node)];
                    places[pending_gt] = places[libdeflate_bt_left(node) + 1u];
                    ended = 1u;
                    break;
                }
            }
        }
        if (writer->in[match_at + len] < writer->in[at + len])
        {
            // Explicit cast keeps a place of the window
            places[pending_lt] = (short)node;
            pending_lt = libdeflate_bt_left(node) + 1u;
            node = places[pending_lt];
            best_lt_len = len;
            len = (best_gt_len < len) ? best_gt_len : len;
        }
        else
        {
            // Explicit cast keeps a place of the window
            places[pending_gt] = (short)node;
            pending_gt = libdeflate_bt_left(node);
            node = places[pending_gt];
            best_gt_len = len;
            len = (best_lt_len < len) ? best_lt_len : len;
        }
        depth_remaining -= 1u;
        searching = (node > cutoff) && (depth_remaining != 0u);
    }
    if (!ended)
    {
        places[pending_lt] = (short)LIBDEFLATE_POSITION_EMPTY;
        places[pending_gt] = (short)LIBDEFLATE_POSITION_EMPTY;
    }
    if (match_count != EMBED_NULL)
    {
        *match_count = count;
    }
    return best_len;
}

// The slide of the binary trees where `at` reaches the next slide, and the place of the slide after it
static void libdeflate_bt_slid(DeflateLibdeflateState *writer, unsigned long long at, unsigned long long *next_slide)
{
    if (at == *next_slide)
    {
        libdeflate_finder_slid(writer);
        writer->base = at;
        const unsigned long long left = writer->in_bytes - at;
        *next_slide = at + ((left < LIBDEFLATE_WINDOW) ? left : LIBDEFLATE_WINDOW);
    }
}

// libdeflate's deflate_set_costs_from_codes
static void libdeflate_costs_from_codes(DeflateLibdeflateState *writer, const unsigned char *lens)
{
    for (unsigned int literal = 0u; literal < LIBDEFLATE_LITERALS; literal += 1u)
    {
        const unsigned int bits = (lens[literal] != 0u) ? lens[literal] : LIBDEFLATE_LITERAL_NOSTAT_BITS;
        writer->literal_costs[literal] = bits << LIBDEFLATE_COST_SHIFT;
    }
    for (unsigned int length = LIBDEFLATE_MIN_MATCH; length <= LIBDEFLATE_MAX_MATCH; length += 1u)
    {
        const unsigned int slot = libdeflate_length_slot(length);
        const unsigned int symbol = 257u + slot;
        const unsigned int bits = ((lens[symbol] != 0u) ? lens[symbol] : LIBDEFLATE_LENGTH_NOSTAT_BITS) +
                                  libdeflate_extra_length_bits[slot];
        writer->length_costs[length] = bits << LIBDEFLATE_COST_SHIFT;
    }
    for (unsigned int slot = 0u; slot < 30u; slot += 1u)
    {
        const unsigned int len = lens[LIBDEFLATE_LITLEN_SYMS + slot];
        const unsigned int bits = ((len != 0u) ? len : LIBDEFLATE_OFFSET_NOSTAT_BITS) + libdeflate_extra_offset_bits[slot];
        writer->offset_slot_costs[slot] = bits << LIBDEFLATE_COST_SHIFT;
    }
}

// libdeflate's default costs, in eighths of a bit: 66 for a literal, 60 for a length symbol and 39 for an offset
// symbol. The extra bits come on top
static unsigned int libdeflate_default_length_cost(unsigned int length)
{
    return 60u + ((unsigned int)libdeflate_extra_length_bits[libdeflate_length_slot(length)] << LIBDEFLATE_COST_SHIFT);
}

static unsigned int libdeflate_default_offset_cost(unsigned int slot)
{
    return 39u + ((unsigned int)libdeflate_extra_offset_bits[slot] << LIBDEFLATE_COST_SHIFT);
}

// libdeflate's deflate_adjust_cost: the cost half way to the default. The halving falls toward minus infinity, as
// libdeflate's shift of a signed value does
static unsigned int libdeflate_cost_adjusted(unsigned int cost, unsigned int default_cost)
{
    // Explicit casts: each cost is below 2^16, and so the difference fits a signed int
    const int difference = (int)default_cost - (int)cost;
    const int half = (difference >= 0) ? (difference / 2) : -((1 - difference) / 2);
    // Explicit cast keeps a cost of 0 or more
    return (unsigned int)((int)cost + half);
}

// libdeflate's deflate_set_default_costs on the first block, and deflate_adjust_costs on the later ones
static void libdeflate_costs_begun(DeflateLibdeflateState *writer, unsigned int first_block)
{
    for (unsigned int literal = 0u; literal < LIBDEFLATE_LITERALS; literal += 1u)
    {
        writer->literal_costs[literal] =
            first_block ? 66u : libdeflate_cost_adjusted(writer->literal_costs[literal], 66u);
    }
    for (unsigned int length = LIBDEFLATE_MIN_MATCH; length <= LIBDEFLATE_MAX_MATCH; length += 1u)
    {
        const unsigned int default_cost = libdeflate_default_length_cost(length);
        writer->length_costs[length] =
            first_block ? default_cost : libdeflate_cost_adjusted(writer->length_costs[length], default_cost);
    }
    for (unsigned int slot = 0u; slot < 30u; slot += 1u)
    {
        const unsigned int default_cost = libdeflate_default_offset_cost(slot);
        writer->offset_slot_costs[slot] =
            first_block ? default_cost : libdeflate_cost_adjusted(writer->offset_slot_costs[slot], default_cost);
    }
}

// libdeflate's deflate_find_min_cost_path: the least cost to the block's end at each place, from the end back to the
// start. The matches come from the cache before `cache_end`
static void libdeflate_path_found(DeflateLibdeflateState *writer, unsigned int block_length, unsigned long long cache_end)
{
    DeflateLibdeflateNode *const nodes = writer->nodes;
    const DeflateLibdeflateMatch *const cache = writer->cache;
    unsigned long long cache_at = cache_end;
    unsigned int node = block_length;
    nodes[node].cost_to_end = 0u;
    do
    {
        node -= 1u;
        cache_at -= 1ULL;
        const unsigned int match_count = cache[cache_at].length;
        const unsigned int literal = cache[cache_at].offset;
        unsigned int best_cost_to_end = writer->literal_costs[literal] + nodes[node + 1u].cost_to_end;
        nodes[node].item = (literal << LIBDEFLATE_OPTIMUM_OFFSET_SHIFT) | 1u;
        if (match_count != 0u)
        {
            unsigned int len = LIBDEFLATE_MIN_MATCH;
            for (unsigned long long match = cache_at - match_count; match != cache_at; match += 1ULL)
            {
                const unsigned int offset = cache[match].offset;
                const unsigned int offset_cost = writer->offset_slot_costs[writer->offset_slot_fast[offset]];
                do
                {
                    const unsigned int cost_to_end =
                        offset_cost + writer->length_costs[len] + nodes[node + len].cost_to_end;
                    if (cost_to_end < best_cost_to_end)
                    {
                        best_cost_to_end = cost_to_end;
                        nodes[node].item = (offset << LIBDEFLATE_OPTIMUM_OFFSET_SHIFT) | len;
                    }
                    len += 1u;
                } while (len <= cache[match].length);
            }
            cache_at -= match_count;
        }
        nodes[node].cost_to_end = best_cost_to_end;
    } while (node != 0u);
}

// libdeflate's deflate_tally_item_list: the frequencies of the symbols of the least-cost path
static void libdeflate_items_tallied(DeflateLibdeflateState *writer, unsigned int block_length)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = writer->freqs, .bytes = EMBED_SIZEOF(writer->freqs), .val = 0);
    unsigned int node = 0u;
    do
    {
        const unsigned int length = writer->nodes[node].item & LIBDEFLATE_OPTIMUM_LEN_MASK;
        const unsigned int offset = writer->nodes[node].item >> LIBDEFLATE_OPTIMUM_OFFSET_SHIFT;
        if (length == 1u)
        {
            writer->freqs[offset] += 1u;
        }
        else
        {
            writer->freqs[257u + libdeflate_length_slot(length)] += 1u;
            writer->freqs[LIBDEFLATE_LITLEN_SYMS + writer->offset_slot_fast[offset]] += 1u;
        }
        node += length;
    } while (node != block_length);
}

// libdeflate's deflate_optimize_block: the passes of the least-cost path, each under the codes of the one before
static void libdeflate_block_optimized(DeflateLibdeflateState *writer, unsigned int block_length,
                                       unsigned long long cache_end, unsigned int first_block)
{
    const unsigned int reach = block_length - 1u + LIBDEFLATE_MAX_MATCH;
    const unsigned int last = (reach < (LIBDEFLATE_NODES_ALL - 1u)) ? reach : (LIBDEFLATE_NODES_ALL - 1u);
    for (unsigned int node = block_length; node <= last; node += 1u)
    {
        writer->nodes[node].cost_to_end = LIBDEFLATE_COST_FAR;
    }
    libdeflate_costs_begun(writer, first_block);
    for (unsigned int passes = writer->optimum_passes;; passes -= 1u)
    {
        libdeflate_path_found(writer, block_length, cache_end);
        libdeflate_items_tallied(writer, block_length);
        if (passes == 1u)
        {
            break;
        }
        libdeflate_codes_made(writer->freqs, &writer->codes, libdeflate_later(writer));
        libdeflate_costs_from_codes(writer, writer->codes.lens);
    }
}

// libdeflate's deflate_compress_near_optimal: the matches of each place into the cache, then the least-cost path
static void libdeflate_near_optimal(DeflateLibdeflateState *writer)
{
    unsigned long long at = 0ULL;
    unsigned long long next_slide = (writer->in_bytes < LIBDEFLATE_WINDOW) ? writer->in_bytes : LIBDEFLATE_WINDOW;
    unsigned int max_len = LIBDEFLATE_MAX_MATCH;
    unsigned int nice_len = (writer->nice_match_length < max_len) ? writer->nice_match_length : max_len;
    libdeflate_finder_begun(writer, LIBDEFLATE_BT_CHILD_AT);
    do
    {
        unsigned long long cache_at = 0ULL;
        const unsigned long long block_begin = at;
        const unsigned long long block_end = libdeflate_block_end(writer, at);
        unsigned long long next_observation = at;
        libdeflate_split_begun(writer);
        do
        {
            libdeflate_bt_slid(writer, at, &next_slide);
            libdeflate_limits(writer, at, &max_len, &nice_len);
            unsigned int match_count = 0u;
            unsigned int best_len = 0u;
            if (max_len >= LIBDEFLATE_BT_REQUIRED)
            {
                best_len = libdeflate_bt_advanced(writer, at, max_len, nice_len, writer->max_search_depth,
                                                  &writer->cache[cache_at], &match_count);
            }
            if (at >= next_observation)
            {
                if (best_len >= 4u)
                {
                    libdeflate_match_observed(writer, best_len);
                    next_observation = at + best_len;
                }
                else
                {
                    libdeflate_literal_observed(writer, writer->in[at]);
                    next_observation = at + 1ULL;
                }
            }
            cache_at += match_count;
            // Explicit casts keep a count of 256 matches at most, and a byte
            writer->cache[cache_at].length = (unsigned short)match_count;
            writer->cache[cache_at].offset = (unsigned short)writer->in[at];
            at += 1ULL;
            cache_at += 1ULL;
            if ((best_len >= LIBDEFLATE_MIN_MATCH) && (best_len >= nice_len))
            {
                for (unsigned int left = best_len - 1u; left > 0u; left -= 1u)
                {
                    libdeflate_bt_slid(writer, at, &next_slide);
                    libdeflate_limits(writer, at, &max_len, &nice_len);
                    if (max_len >= LIBDEFLATE_BT_REQUIRED)
                    {
                        (void)libdeflate_bt_advanced(writer, at, nice_len, nice_len, writer->max_search_depth,
                                                     EMBED_NULL, EMBED_NULL);
                    }
                    writer->cache[cache_at].length = 0u;
                    // Explicit cast keeps a byte
                    writer->cache[cache_at].offset = (unsigned short)writer->in[at];
                    at += 1ULL;
                    cache_at += 1ULL;
                }
            }
        } while ((at < block_end) && (cache_at < LIBDEFLATE_CACHE_LENGTH) &&
                 !libdeflate_block_ends(writer, block_begin, at));
        // Explicit cast keeps a block of 300257 bytes at most
        const unsigned int block_length = (unsigned int)(at - block_begin);
        libdeflate_block_optimized(writer, block_length, cache_at, block_begin == 0ULL);
        libdeflate_block_flushed(writer, block_begin, block_length, at == writer->in_bytes, 1u);
    } while (at != writer->in_bytes);
}

static void libdeflate_released(DeflateLibdeflateState *writer)
{
    if (writer == EMBED_NULL)
    {
        return;
    }
    platform_cell_released(writer->places, platform_place_g_program_owner);
    platform_cell_released(writer->sequences, platform_place_g_program_owner);
    platform_cell_released(writer->cache, platform_place_g_program_owner);
    platform_cell_released(writer->nodes, platform_place_g_program_owner);
    platform_cell_released(writer, platform_place_g_program_owner);
}

// The state for `recipe` and an input of `in_bytes`, as libdeflate_alloc_compressor sets it, or EMBED_NULL. Each cell
// takes the count that the input can fill, at most libdeflate's own
static DeflateLibdeflateState *libdeflate_begun(const DeflateLibdeflateRecipe *recipe, unsigned long long in_bytes)
{
    // the state and its cells end with the encode that begins them: cells of the temporary tier
    DeflateLibdeflateState *const writer = (DeflateLibdeflateState *)platform_cell_cleared(
        1u, EMBED_SIZEOF(DeflateLibdeflateState), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (writer == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const DeflateLibdeflateLevel *const row = (recipe->release == DEFLATE_LIBDEFLATE_RELEASE_1_19)
                                                  ? &libdeflate_levels_1_19[recipe->level]
                                                  : &libdeflate_levels[recipe->level];
    writer->level = recipe->level;
    writer->release = recipe->release;
    writer->max_search_depth = row->max_search_depth;
    writer->nice_match_length = row->nice_match_length;
    writer->optimum_passes = row->optimum_passes;
    // levels 8 and 9 of 1.19 take the lazy2 parse and its hash chains, not the binary trees
    const unsigned int near_optimal =
        (recipe->level >= LIBDEFLATE_NEAR_OPTIMAL_LEVEL) && (recipe->release != DEFLATE_LIBDEFLATE_RELEASE_1_19);
    writer->place_count = near_optimal ? LIBDEFLATE_BT_PLACES : LIBDEFLATE_HC_PLACES;
    writer->places = (short *)platform_cell_cleared(writer->place_count, EMBED_SIZEOF(short),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int whole = writer->places != EMBED_NULL;
    if (near_optimal)
    {
        // a place of the block puts 256 matches at most in the cache, then their count
        const unsigned long long cache_need = (in_bytes + 1ULL) * (LIBDEFLATE_MAX_MATCHES_PER_POS + 1ULL);
        const unsigned long long cache_count = (cache_need < LIBDEFLATE_CACHE_ALL) ? cache_need : LIBDEFLATE_CACHE_ALL;
        const unsigned long long node_need = in_bytes + LIBDEFLATE_MAX_MATCH + 1ULL;
        writer->node_count = (node_need < LIBDEFLATE_NODES_ALL) ? node_need : LIBDEFLATE_NODES_ALL;
        writer->cache = (DeflateLibdeflateMatch *)platform_cell_taken(
            (embed_word)(cache_count * EMBED_SIZEOF(DeflateLibdeflateMatch)), platform_place_g_program_owner,
            PLATFORM_TIER_TEMPORARY);
        writer->nodes = (DeflateLibdeflateNode *)platform_cell_taken(
            (embed_word)(writer->node_count * EMBED_SIZEOF(DeflateLibdeflateNode)), platform_place_g_program_owner,
            PLATFORM_TIER_TEMPORARY);
        whole = whole && (writer->cache != EMBED_NULL) && (writer->nodes != EMBED_NULL);
    }
    else
    {
        // a block holds a match in 3 bytes at most, and one run of literals at its end
        const unsigned long long sequence_need = (in_bytes / LIBDEFLATE_MIN_MATCH) + 2ULL;
        const unsigned long long sequence_count =
            (sequence_need < LIBDEFLATE_SEQUENCES_ALL) ? sequence_need : LIBDEFLATE_SEQUENCES_ALL;
        writer->sequences = (DeflateLibdeflateSequence *)platform_cell_taken(
            (embed_word)(sequence_count * EMBED_SIZEOF(DeflateLibdeflateSequence)), platform_place_g_program_owner,
            PLATFORM_TIER_TEMPORARY);
        whole = whole && (writer->sequences != EMBED_NULL);
    }
    if (!whole)
    {
        libdeflate_released(writer);
        return EMBED_NULL;
    }
    libdeflate_tables_made(writer);
    return writer;
}

// The stream of `request`. Where `raw` is 1, the stream has no zlib header and no Adler-32, as
// libdeflate_deflate_compress writes it
static long long libdeflate_written(const DeflateLibdeflateRequest *request, unsigned int raw)
{
    const DeflateLibdeflateRecipe *const recipe = (request != EMBED_NULL) ? &request->recipe : EMBED_NULL;
    if ((recipe == EMBED_NULL) || ((request->in == EMBED_NULL) && (request->in_bytes != 0ULL)) ||
        ((request->out == EMBED_NULL) && (request->against == EMBED_NULL)) ||
        (recipe->level < DEFLATE_LIBDEFLATE_LEVEL_LEAST) || (recipe->level > DEFLATE_LIBDEFLATE_LEVEL_MOST) ||
        (recipe->release >= DEFLATE_LIBDEFLATE_RELEASES) || (request->in_bytes > 0xFFFFFFFFULL) ||
        ((recipe->release == DEFLATE_LIBDEFLATE_RELEASE_1_19) &&
         ((recipe->level < 2u) || (recipe->level > LIBDEFLATE_LEVEL_MOST_1_19))))
    {
        return ENGINE_BYTES_ERROR;
    }
    DeflateLibdeflateState *const writer = libdeflate_begun(recipe, request->in_bytes);
    if (writer == EMBED_NULL)
    {
        return ENGINE_BYTES_ERROR;
    }
    writer->in = request->in;
    writer->in_bytes = request->in_bytes;
    writer->out = request->out;
    writer->out_capacity = request->out_capacity;
    writer->against = request->against;
    writer->against_bytes = request->against_bytes;
    if (raw == 0u)
    {
        // the zlib header: the method and window, then the level's hint, with a check that makes it a multiple of 31
        const unsigned int hint =
            (recipe->level < 2u) ? 0u : ((recipe->level < 6u) ? 1u : ((recipe->level < 8u) ? 2u : 3u));
        unsigned int header = LIBDEFLATE_ZLIB_HEADER | (hint << 6u);
        header |= 31u - (header % 31u);
        libdeflate_byte(writer, header >> 8u);
        libdeflate_byte(writer, header & 0xFFu);
    }
    // libdeflate_deflate_compress: an input below the size that the release gives goes as one stored block
    const unsigned long long stored_below =
        (recipe->release == DEFLATE_LIBDEFLATE_RELEASE_1_0) ? 16ULL : (56ULL - (4ULL * recipe->level));
    if (request->in_bytes < stored_below)
    {
        libdeflate_stored_written(writer, 0ULL, request->in_bytes, 1u);
    }
    else if ((recipe->release == DEFLATE_LIBDEFLATE_RELEASE_1_19) && (recipe->level >= LIBDEFLATE_LAZY_LEVEL))
    {
        libdeflate_lazy_later(writer, recipe->level >= LIBDEFLATE_LAZY2_LEVEL_1_19);
    }
    else if (recipe->level >= LIBDEFLATE_NEAR_OPTIMAL_LEVEL)
    {
        libdeflate_near_optimal(writer);
    }
    else if (recipe->level >= LIBDEFLATE_LAZY_LEVEL)
    {
        libdeflate_lazy(writer);
    }
    else
    {
        libdeflate_greedy(writer);
    }
    libdeflate_aligned(writer);
    if (raw == 0u)
    {
        const unsigned long long adler = zip_adler32(request->in, request->in_bytes);
        for (unsigned int shift = 24u;; shift -= 8u)
        {
            libdeflate_byte(writer, (unsigned int)((adler >> shift) & 0xFFULL));
            if (shift == 0u)
            {
                break;
            }
        }
    }
    const unsigned int differs = writer->differs;
    const unsigned int overflow = writer->overflow;
    const unsigned long long written = writer->written;
    libdeflate_released(writer);
    if (differs != 0u)
    {
        return DEFLATE_ZLIB_DIFFERS;
    }
    return (overflow != 0u) ? ENGINE_BYTES_ERROR : (long long)written;
}

long long deflate_libdeflate_encode(const DeflateLibdeflateRequest *request)
{
    return libdeflate_written(request, 0u);
}

long long deflate_libdeflate_raw_encode(const DeflateLibdeflateRequest *request)
{
    return libdeflate_written(request, 1u);
}

// The order of the search: level 7 first, the level that libtiff gives libdeflate at zlib's default. Then the levels
// that libtiff gives for zlib's 6, 9, 8 and 7, then the rest
static const unsigned char libdeflate_level_order[DEFLATE_LIBDEFLATE_LEVEL_MOST] = {7u, 6u, 10u, 9u, 8u, 1u,
                                                                                    5u, 4u, 3u,  2u, 11u, 12u};

int deflate_libdeflate_found(const unsigned char *in, unsigned long long in_bytes, const unsigned char *stream,
                             unsigned long long stream_bytes, DeflateLibdeflateRecipe *recipe)
{
    // the header names a window of 32 KiB and the level's hint (RFC 1950, Section 2.2)
    if ((recipe == EMBED_NULL) || (stream == EMBED_NULL) || ((in == EMBED_NULL) && (in_bytes != 0ULL)) ||
        (stream_bytes < 6ULL) || (stream[0] != 0x78u))
    {
        return 0;
    }
    const unsigned int hint = (unsigned int)stream[1] >> 6u;
    for (unsigned int order = 0u; order < DEFLATE_LIBDEFLATE_LEVEL_MOST; order += 1u)
    {
        const unsigned int level = libdeflate_level_order[order];
        const unsigned int level_hint = (level < 2u) ? 0u : ((level < 6u) ? 1u : ((level < 8u) ? 2u : 3u));
        if (level_hint != hint)
        {
            continue;
        }
        // 1.0 and 1.7 differ only where the input lies between their sizes for a stored block. 1.19 has levels 2 to 9
        const unsigned long long stored_below = 56ULL - (4ULL * level);
        const unsigned int differ = (in_bytes < stored_below) != (in_bytes < 16ULL);
        const unsigned int later = (level >= 2u) && (level <= LIBDEFLATE_LEVEL_MOST_1_19);
        for (unsigned int release = 0u; release < DEFLATE_LIBDEFLATE_RELEASES; release += 1u)
        {
            if (((release == DEFLATE_LIBDEFLATE_RELEASE_1_0) && !differ) ||
                ((release == DEFLATE_LIBDEFLATE_RELEASE_1_19) && !later))
            {
                continue;
            }
            const DeflateLibdeflateRecipe tried = {level, release};
            const DeflateLibdeflateRequest request = {in, in_bytes, EMBED_NULL, 0ULL, stream, stream_bytes, tried};
            const long long written = libdeflate_written(&request, 0u);
            if ((written >= 0LL) && ((unsigned long long)written == stream_bytes))
            {
                *recipe = tried;
                return 1;
            }
        }
    }
    return 0;
}
