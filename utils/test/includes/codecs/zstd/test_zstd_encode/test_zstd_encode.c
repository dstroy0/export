// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_zstd_encode.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/codecs/zstd/zstd_encode.c
//
// Its cases come from the first suite test_remote.
//
// test_remote.c: the remote link and its codecs. BLAKE3 gives the digests of the published vectors, in one call and in
// pieces. The zstd encoder packs nothing, a few bytes, lines that repeat and bytes with no pattern. Its decoder and the
// reference zstd each read every frame back whole.
//
// A link joins over a transport in memory, and its bodies come in order. A link whose transport ends goes on over a new
// one, and each body comes once. A payload comes whole, and its second send is its name. A far end with no session of
// the token begins a new one. A link with no transport past its grace loses its session.
//
// The host takes each connection to the session that its hello names, and it echoes each body once over a new
// connection. Each tree and each build of imp starts its own host. The far tree crosses the link whole, and the near
// end lists each folder from it. The remote mode refuses each start of a program
#include "codecs/blake3/blake3.h"
#include "codecs/zip/zip.h"
#include "codecs/zstd/zstd.h"
#include "utils/test/support/suite.h"

// the bytes that a zstd case packs, the frame that they pack into, and the bytes that the frame reads back as
#define TEST_REMOTE_ZSTD_BYTES (700u << 10u)

static unsigned char s_zstd_input[TEST_REMOTE_ZSTD_BYTES];

static unsigned char s_zstd_frame[TEST_REMOTE_ZSTD_BYTES + (64u << 10u)];

static unsigned char s_zstd_output[TEST_REMOTE_ZSTD_BYTES];

// The first `size` bytes of s_zstd_input packed and read back: the size of the frame. The bytes that come back are
// the bytes that went in
static unsigned long long zstd_round_trip(unsigned long long size)
{
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(EMBED_SIZEOF(s_zstd_frame), zstd_encode_bound(size));
    const long long packed = zstd_encode(&(EngineBytesRequest){
        .in = s_zstd_input, .in_bytes = size, .out = s_zstd_frame, .out_capacity = EMBED_SIZEOF(s_zstd_frame)});
    TEST_ASSERT_GREATER_THAN_INT64(0LL, packed);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(zstd_encode_bound(size), (unsigned long long)packed);
    const long long read = zstd_decode(&(EngineBytesRequest){.in = s_zstd_frame,
                                                             .in_bytes = (unsigned long long)packed,
                                                             .out = s_zstd_output,
                                                             .out_capacity = EMBED_SIZEOF(s_zstd_output)});
    TEST_ASSERT_EQUAL_INT64((long long)size, read);
    if (size > 0ULL)
    {
        TEST_ASSERT_EQUAL_MEMORY(s_zstd_input, s_zstd_output, size);
    }
    return (unsigned long long)packed;
}

// the bytes of s_zstd_input from `from` for `size`, the lines of a C source that repeat with a counter in each
static void zstd_lines_written(unsigned long long from, unsigned long long size)
{
    char line[96];
    unsigned long long at = from;
    for (unsigned int number = 0u; at < (from + size); number += 1u)
    {
        VerbaLinea written = {line, EMBED_SIZEOF(line), 0ULL};
        mmgr_line_put(&written, "    const unsigned int value_");
        mmgr_line_decimal(&written, number % 977u, 1u);
        mmgr_line_put(&written, " = table[at] + offset; // the next value\n");
        const unsigned long long length = written.at;
        for (unsigned long long copy = 0ULL; (copy < length) && (at < (from + size)); copy += 1ULL)
        {
            s_zstd_input[at] = (unsigned char)line[copy];
            at += 1ULL;
        }
    }
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_zstd_packs_nothing_and_a_few_bytes_into_frames_that_read_back(void)
{
    (void)zstd_round_trip(0ULL);
    s_zstd_input[0] = 'a';
    (void)zstd_round_trip(1ULL);
    zstd_lines_written(0ULL, 300ULL);
    (void)zstd_round_trip(3ULL);
    (void)zstd_round_trip(255ULL);
    (void)zstd_round_trip(256ULL);
    (void)zstd_round_trip(300ULL);
}

void test_zstd_packs_lines_that_repeat_to_a_fraction_of_their_bytes_across_blocks(void)
{
    zstd_lines_written(0ULL, TEST_REMOTE_ZSTD_BYTES);
    const unsigned long long packed = zstd_round_trip(TEST_REMOTE_ZSTD_BYTES);
    TEST_ASSERT_LESS_THAN_UINT64(TEST_REMOTE_ZSTD_BYTES / 4ULL, packed);
    // a size of two bytes in the header, from 256 to 65791, and one that ends a block a byte early
    (void)zstd_round_trip(65791ULL);
    (void)zstd_round_trip(131071ULL);
    (void)zstd_round_trip(131072ULL);
    (void)zstd_round_trip(131073ULL);
}

void test_zstd_stores_bytes_with_no_pattern_raw_within_its_bound(void)
{
    // the bytes of a linear congruential generator, its high byte each time, which no match shortens
    unsigned int state = 12345u;
    for (unsigned int at = 0u; at < TEST_REMOTE_ZSTD_BYTES; at += 1u)
    {
        state = (state * 1103515245u) + 12345u;
        s_zstd_input[at] = (unsigned char)(state >> 24u);
    }
    const unsigned long long packed = zstd_round_trip(TEST_REMOTE_ZSTD_BYTES);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(zstd_encode_bound(TEST_REMOTE_ZSTD_BYTES), packed);
    // lines, then noise, then the same lines again, which match across the noise
    zstd_lines_written(0ULL, 100000ULL);
    zstd_lines_written(400000ULL, 100000ULL);
    (void)zstd_round_trip(500000ULL);
}

#if defined(__linux__)
static int swept_run(void)
{
    const unsigned long long size = 300000ULL;
    zstd_lines_written(0ULL, size);
    const long long packed = zstd_encode(&(EngineBytesRequest){
        .in = s_zstd_input, .in_bytes = size, .out = s_zstd_frame, .out_capacity = EMBED_SIZEOF(s_zstd_frame)});
    if (packed <= 0LL)
    {
        return 0;
    }
    const long long back = zstd_decode(&(EngineBytesRequest){.in = s_zstd_frame,
                                                             .in_bytes = (unsigned long long)packed,
                                                             .out = s_zstd_output,
                                                             .out_capacity = EMBED_SIZEOF(s_zstd_output)});
    return ((back < 0LL) ||
            ((back == (long long)size) &&
             (memor.cmp(&(MemoriaCfg){.src = s_zstd_input, .other = s_zstd_output, .bytes = (embed_word)size}) == 0)))
               ? 0
               : 1;
}
#endif

void test_each_cell_of_a_frame_that_the_pool_refuses(void)
{
#if defined(__linux__)
    (void)swept_run();
    cli_unity_takes_swept(g_checks_owner, swept_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

// the bytes of a large case, and the sums of its frames, which the reference zstd 1.6.0 reads back
#define LARGE_BYTES (1400u << 10u)
#define BLOCK_BYTES (128u << 10u)
#define BLOCK_WORDS (BLOCK_BYTES / 4u)

static unsigned char s_large[LARGE_BYTES];
static unsigned char s_large_frame[LARGE_BYTES + (64u << 10u)];
static unsigned char s_large_back[LARGE_BYTES];

static unsigned int s_state;

static unsigned int drawn(void)
{
    s_state = (s_state * 1664525u) + 1013904223u;
    return s_state >> 8u;
}

// `size` bytes of s_large packed, read back, and left in the file `name` for another reader: the sum of the frame
static unsigned int large_packed(unsigned long long size, const char *name)
{
    const long long packed = zstd_encode(&(EngineBytesRequest){
        .in = s_large, .in_bytes = size, .out = s_large_frame, .out_capacity = sizeof(s_large_frame)});
    TEST_ASSERT_GREATER_THAN_INT64(0LL, packed);
    TEST_ASSERT_EQUAL_INT64((long long)size, zstd_decode(&(EngineBytesRequest){.in = s_large_frame,
                                                                               .in_bytes = (unsigned long long)packed,
                                                                               .out = s_large_back,
                                                                               .out_capacity = sizeof(s_large_back)}));
    TEST_ASSERT_TRUE(memor.cmp(&(MemoriaCfg){.src = s_large, .other = s_large_back, .bytes = (embed_word)size}) == 0);
    TEST_ASSERT_TRUE(platform_file_written(name, s_large_frame, (unsigned long long)packed));
    // a CRC-32 has 32 bits
    return (unsigned int)zip_crc32(s_large_frame, (unsigned long long)packed);
}

void test_a_block_of_matches_alone_has_the_long_count(void)
{
    // the first block has words of 4 bytes, each with a number of its own. The second has the same words in another
    // order, where no match goes on past its word
    static unsigned int s_order[BLOCK_WORDS];
    s_state = 1u;
    for (unsigned int word = 0u; word < BLOCK_WORDS; word += 1u)
    {
        const unsigned int mixed = word * 40503u;
        s_order[word] = word;
        s_large[(word * 4u) + 0u] = (unsigned char)(word & 255u);
        s_large[(word * 4u) + 1u] = (unsigned char)((mixed >> 3u) & 255u);
        s_large[(word * 4u) + 2u] = (unsigned char)((word >> 8u) & 127u);
        s_large[(word * 4u) + 3u] = (unsigned char)((mixed >> 11u) & 255u);
    }
    for (unsigned int word = BLOCK_WORDS - 1u; word > 0u; word -= 1u)
    {
        const unsigned int other = drawn() % (word + 1u);
        const unsigned int held = s_order[word];
        s_order[word] = s_order[other];
        s_order[other] = held;
    }
    for (unsigned int word = 0u; word < BLOCK_WORDS; word += 1u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = &s_large[BLOCK_BYTES + (word * 4u)], .src = &s_large[s_order[word] * 4u], .bytes = 4u});
    }
    TEST_ASSERT_EQUAL_HEX32(0xFB357E89u, large_packed(2u * BLOCK_BYTES, "zstd_many.zst"));
}

void test_a_match_past_the_window_is_none(void)
{
    // lines, then more noise than the window holds, and then the same lines
    s_state = 2u;
    for (unsigned int at = 0u; at < LARGE_BYTES; at += 1u)
    {
        // the high bits of the generator have the long period
        s_large[at] = (unsigned char)((drawn() >> 14u) & 255u);
    }
    zstd_lines_written(0ULL, 100000ULL);
    memor.cpy(&(MemoriaCfg){.dst = s_large, .src = s_zstd_input, .bytes = 100000u});
    memor.cpy(&(MemoriaCfg){.dst = s_large + LARGE_BYTES - 100000u, .src = s_zstd_input, .bytes = 100000u});
    TEST_ASSERT_EQUAL_HEX32(0x91CE04EFu, large_packed(LARGE_BYTES, "zstd_far.zst"));
}

void test_a_frame_in_a_room_too_small_is_refused_at_each_byte(void)
{
    zstd_lines_written(0ULL, 2000ULL);
    EngineBytesRequest request = {.in = s_zstd_input, .in_bytes = 2000ULL, .out = s_zstd_frame};
    request.out_capacity = sizeof(s_zstd_frame);
    const long long whole = zstd_encode(&request);
    TEST_ASSERT_GREATER_THAN_INT64(0LL, whole);
    unsigned long long least = (unsigned long long)whole;
    for (unsigned long long room = 0ULL; room < (unsigned long long)whole; room += 1ULL)
    {
        // no byte past the room changes
        s_zstd_frame[room] = 0xa5u;
        request.out_capacity = room;
        TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, zstd_encode(&request));
        TEST_ASSERT_EQUAL_HEX8(0xa5u, s_zstd_frame[room]);
    }
    request.out_capacity = least;
    TEST_ASSERT_EQUAL_INT64(whole, zstd_encode(&request));
    // a request with no bytes to read or to write, and one past the most
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, zstd_encode(EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR,
                            zstd_encode(&(EngineBytesRequest){.in_bytes = 1ULL, .out = s_zstd_frame}));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR,
                            zstd_encode(&(EngineBytesRequest){.in = s_zstd_input, .in_bytes = 1ULL}));
    request.in_bytes = 0xFFFFFFFFULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, zstd_encode(&request));
}

void test_a_frame_in_a_pool_with_a_gap_is_whole_or_refused(void)
{
    const unsigned long long size = 300000ULL;
    unsigned int refused = 0u;
    zstd_lines_written(0ULL, size);
    // the gap goes from 1 KiB to 32 MiB
    for (unsigned int shift = 10u; shift <= 25u; shift += 1u)
    {
        void *const gap = g_platform_guard->temporary_buf_alloc((embed_word)1u << shift, g_checks_owner);
        TEST_ASSERT_NOT_NULL(gap);
        cli_unity_pool_filled(g_checks_owner);
        g_platform_guard->buf_release(gap, g_checks_owner);
        const long long packed = zstd_encode(&(EngineBytesRequest){
            .in = s_zstd_input, .in_bytes = size, .out = s_zstd_frame, .out_capacity = EMBED_SIZEOF(s_zstd_frame)});
        cli_unity_pool_emptied();
        refused += (packed == ENGINE_BYTES_ERROR) ? 1u : 0u;
        if (packed != ENGINE_BYTES_ERROR)
        {
            TEST_ASSERT_EQUAL_INT64((long long)size,
                                    zstd_decode(&(EngineBytesRequest){.in = s_zstd_frame,
                                                                      .in_bytes = (unsigned long long)packed,
                                                                      .out = s_zstd_output,
                                                                      .out_capacity = EMBED_SIZEOF(s_zstd_output)}));
            TEST_ASSERT_TRUE(
                memor.cmp(&(MemoriaCfg){.src = s_zstd_input, .other = s_zstd_output, .bytes = (embed_word)size}) == 0);
        }
    }
    TEST_ASSERT_TRUE((refused > 0u) && (refused < 16u));
}
