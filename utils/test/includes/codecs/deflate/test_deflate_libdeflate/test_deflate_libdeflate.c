// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deflate_libdeflate.c: the writer of the streams of libdeflate (deflate_libdeflate.c), at each release and level.
// A program that calls libdeflate 1.23 gave the sizes and the sums below, from the same input
#include "codecs/deflate/deflate.h"
#include "codecs/inflate/inflate.h"
#include "codecs/zip/zip.h"
#include "platform/owners.h"
#include "utils/test/support/suite.h"

// the bytes of the input, and those of each of its parts
#define BYTES 400000u
#define PART 50000u
#define SHORT_BYTES 5000u
#define ROOM (BYTES + (BYTES / 8u) + 1024u)

static unsigned char s_in[BYTES];
static unsigned char s_stream[ROOM];
static unsigned char s_out[BYTES];
static unsigned int s_random;

// a stream of libdeflate 1.23: its count of bytes and its CRC-32
typedef struct
{
    unsigned int bytes;
    unsigned int sum;
} Written;

// the zlib streams of the first SHORT_BYTES bytes and of the whole input, at each level from 1 on
static const Written s_written[DEFLATE_LIBDEFLATE_LEVEL_MOST][2] = {
    {{1434u, 0xdf5ba6d3u}, {133984u, 0x1a04940fu}}, {{1377u, 0x04ccfeb7u}, {125457u, 0x3c75fc26u}},
    {{1346u, 0x3c6a2daeu}, {123103u, 0x0f5cb0feu}}, {{1342u, 0xe4336265u}, {121660u, 0x6d02ea8bu}},
    {{1333u, 0x04769122u}, {121501u, 0x195cf4fbu}}, {{1323u, 0x70cab679u}, {118781u, 0x909309e6u}},
    {{1321u, 0x5ef9af66u}, {115240u, 0x38ef0340u}}, {{1321u, 0xf0a3f33bu}, {114469u, 0x7cd5b572u}},
    {{1321u, 0xf0a3f33bu}, {114488u, 0xc886b791u}}, {{1235u, 0xb954b804u}, {109904u, 0x7fe5c096u}},
    {{1228u, 0x4f52efd6u}, {109388u, 0xd1027727u}}, {{1227u, 0xcdfcaa49u}, {109255u, 0x7edc8302u}},
};

static unsigned int random_next(void)
{
    // the low bits of the state have short periods, and thus the answer takes the high ones
    s_random = (s_random * 1664525u) + 1013904223u;
    return s_random >> 8u;
}

// Words of a small set and of a large one, then noise, bytes of three values, and one value alone. Each change of the
// input gives a block its end
static void input_made(void)
{
    s_random = 1u;
    unsigned int at = 0u;
    while (at < BYTES)
    {
        const unsigned int part = at / PART;
        if ((part == 3u) || (part == 5u) || (part == 6u))
        {
            const unsigned int values = (part == 3u) ? 256u : 3u;
            s_in[at] = (part == 6u) ? 7u : (unsigned char)(random_next() % values);
            at += 1u;
            continue;
        }
        const unsigned int word = random_next() % ((part == 1u) ? 900u : 60u);
        const unsigned int length = 3u + (word % 7u);
        for (unsigned int letter = 0u; (letter <= length) && (at < BYTES); letter += 1u)
        {
            // a letter is at most 122
            s_in[at] = (letter == length) ? 32u : (unsigned char)(97u + (((word * (letter + 3u)) + letter) % 26u));
            at += 1u;
        }
    }
}

void setUp(void)
{
    cli_unity_begun();
    input_made();
}

void tearDown(void)
{
}

// 1 where the release `release` has the level `level`
static int release_has(unsigned int release, unsigned int level)
{
    return ((release != DEFLATE_LIBDEFLATE_RELEASE_1_16) && (release != DEFLATE_LIBDEFLATE_RELEASE_1_17)) ||
           (level >= 10u);
}

// the first `bytes` bytes of the input as the zlib stream of `level` and `release`: its count of bytes
static unsigned long long written(unsigned int bytes, unsigned int level, unsigned int release)
{
    const long long size = deflate_libdeflate_encode(&(DeflateLibdeflateRequest){
        .in = s_in, .in_bytes = bytes, .out = s_stream, .out_capacity = ROOM, .recipe = {level, release}});
    TEST_ASSERT_GREATER_THAN_INT64(0, size);
    return (unsigned long long)size;
}

// The stream of `size` bytes read back to the first `bytes` bytes of the input
static void read_back(unsigned long long size, unsigned int bytes)
{
    TEST_ASSERT_EQUAL_INT64(bytes, inflate_zlib_decode(&(EngineBytesRequest){
                                       .in = s_stream, .in_bytes = size, .out = s_out, .out_capacity = BYTES}));
    TEST_ASSERT_TRUE(memor.cmp(&(MemoriaCfg){.src = s_in, .other = s_out, .bytes = bytes}) == 0);
}

void test_each_level_writes_the_stream_of_libdeflate(void)
{
    static const unsigned int s_bytes[2] = {SHORT_BYTES, BYTES};
    for (unsigned int level = DEFLATE_LIBDEFLATE_LEVEL_LEAST; level <= DEFLATE_LIBDEFLATE_LEVEL_MOST; level += 1u)
    {
        for (unsigned int turn = 0u; turn < 2u; turn += 1u)
        {
            const Written *const wanted = &s_written[level - 1u][turn];
            const unsigned long long size = written(s_bytes[turn], level, DEFLATE_LIBDEFLATE_RELEASE_1_19);
            TEST_ASSERT_EQUAL_UINT64(wanted->bytes, size);
            TEST_ASSERT_EQUAL_UINT64(wanted->sum, zip_crc32(s_stream, size));
        }
    }
}

void test_each_release_and_level_reads_back(void)
{
    // a stored block, a block of a few symbols, and blocks of each kind
    static const unsigned int s_bytes[] = {0u, 1u, 20u, 60u, 300u, SHORT_BYTES, BYTES};
    for (unsigned int release = 0u; release < DEFLATE_LIBDEFLATE_RELEASES; release += 1u)
    {
        for (unsigned int level = DEFLATE_LIBDEFLATE_LEVEL_LEAST; level <= DEFLATE_LIBDEFLATE_LEVEL_MOST; level += 1u)
        {
            for (unsigned int turn = 0u; release_has(release, level) && (turn < (sizeof(s_bytes) / sizeof(s_bytes[0])));
                 turn += 1u)
            {
                read_back(written(s_bytes[turn], level, release), s_bytes[turn]);
            }
        }
    }
}

void test_a_raw_stream_has_no_header_and_no_sum(void)
{
    const unsigned long long size = written(SHORT_BYTES, 6u, DEFLATE_LIBDEFLATE_RELEASE_1_19);
    const long long raw =
        deflate_libdeflate_raw_encode(&(DeflateLibdeflateRequest){.in = s_in,
                                                                  .in_bytes = SHORT_BYTES,
                                                                  .out = s_out,
                                                                  .out_capacity = BYTES,
                                                                  .recipe = {6u, DEFLATE_LIBDEFLATE_RELEASE_1_19}});
    TEST_ASSERT_EQUAL_INT64(size - 6ULL, raw);
    TEST_ASSERT_TRUE(memor.cmp(&(MemoriaCfg){.src = s_stream + 2u, .other = s_out, .bytes = size - 6ULL}) == 0);
}

void test_the_search_finds_settings_that_write_the_stream(void)
{
    for (unsigned int release = 0u; release < DEFLATE_LIBDEFLATE_RELEASES; release += 1u)
    {
        for (unsigned int level = DEFLATE_LIBDEFLATE_LEVEL_LEAST; level <= DEFLATE_LIBDEFLATE_LEVEL_MOST; level += 1u)
        {
            if (!release_has(release, level))
            {
                continue;
            }
            const unsigned long long size = written(SHORT_BYTES, level, release);
            DeflateLibdeflateRecipe found = {0u, DEFLATE_LIBDEFLATE_RELEASES};
            TEST_ASSERT_EQUAL_INT(1, deflate_libdeflate_found(s_in, SHORT_BYTES, s_stream, size, &found));
            // two levels can write the same stream, and thus the settings write it again
            const long long again = deflate_libdeflate_encode(&(DeflateLibdeflateRequest){
                .in = s_in, .in_bytes = SHORT_BYTES, .against = s_stream, .against_bytes = size, .recipe = found});
            TEST_ASSERT_EQUAL_INT64(size, again);
        }
    }
}

void test_the_search_finds_none_for_another_input(void)
{
    const unsigned long long size = written(SHORT_BYTES, 6u, DEFLATE_LIBDEFLATE_RELEASE_1_19);
    DeflateLibdeflateRecipe found = {0u, 0u};
    TEST_ASSERT_EQUAL_INT(0, deflate_libdeflate_found(s_in + 1u, SHORT_BYTES, s_stream, size, &found));
    TEST_ASSERT_EQUAL_INT(0, deflate_libdeflate_found(s_in, SHORT_BYTES, s_stream, 5ULL, &found));
    s_stream[0] = 0x58u;
    TEST_ASSERT_EQUAL_INT(0, deflate_libdeflate_found(s_in, SHORT_BYTES, s_stream, size, &found));
}

void test_a_stream_that_differs_stops_the_writer(void)
{
    const unsigned long long size = written(SHORT_BYTES, 6u, DEFLATE_LIBDEFLATE_RELEASE_1_19);
    s_stream[size / 2ULL] ^= 1u;
    TEST_ASSERT_EQUAL_INT64(DEFLATE_ZLIB_DIFFERS, deflate_libdeflate_encode(&(DeflateLibdeflateRequest){
                                                      .in = s_in,
                                                      .in_bytes = SHORT_BYTES,
                                                      .against = s_stream,
                                                      .against_bytes = size,
                                                      .recipe = {6u, DEFLATE_LIBDEFLATE_RELEASE_1_19}}));
}

void test_a_request_out_of_range_refuses(void)
{
    const DeflateLibdeflateRequest whole = {
        .in = s_in, .in_bytes = SHORT_BYTES, .out = s_stream, .out_capacity = ROOM, .recipe = {6u, 0u}};
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_libdeflate_encode(EMBED_NULL));
    static const DeflateLibdeflateRecipe s_refused[] = {{0u, 0u},
                                                        {DEFLATE_LIBDEFLATE_LEVEL_MOST + 1u, 0u},
                                                        {6u, DEFLATE_LIBDEFLATE_RELEASES},
                                                        {9u, DEFLATE_LIBDEFLATE_RELEASE_1_16},
                                                        {9u, DEFLATE_LIBDEFLATE_RELEASE_1_17}};
    for (unsigned int at = 0u; at < (sizeof(s_refused) / sizeof(s_refused[0])); at += 1u)
    {
        DeflateLibdeflateRequest refused = whole;
        refused.recipe = s_refused[at];
        TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_libdeflate_encode(&refused));
    }
    DeflateLibdeflateRequest small = whole;
    small.out_capacity = 100ULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_libdeflate_encode(&small));
}

// an input whose blocks are all alike, longer than two blocks of the most bytes
#define STEADY_BYTES 1000000u

static unsigned char s_steady[STEADY_BYTES];
static unsigned char s_steady_stream[STEADY_BYTES];
static unsigned char s_steady_out[STEADY_BYTES];

void test_blocks_that_are_alike_read_back(void)
{
    // the case leaves the input and a stream for each level. utils/test/libdeflate_judge.py compares them with those of
    // the library
    static const char *const s_names[3] = {"deflate_steady.10", "deflate_steady.11", "deflate_steady.12"};
    s_random = 3u;
    for (unsigned int at = 0u; at < STEADY_BYTES;)
    {
        const unsigned int word = random_next() % 400u;
        const unsigned int length = 3u + (word % 7u);
        for (unsigned int letter = 0u; (letter <= length) && (at < STEADY_BYTES); letter += 1u)
        {
            // a letter is at most 122
            s_steady[at] = (letter == length) ? 32u : (unsigned char)(97u + (((word * (letter + 3u)) + letter) % 26u));
            at += 1u;
        }
    }
    TEST_ASSERT_TRUE(platform_file_written("deflate_steady.bin", s_steady, STEADY_BYTES));
    for (unsigned int level = 10u; level <= DEFLATE_LIBDEFLATE_LEVEL_MOST; level += 1u)
    {
        const long long size =
            deflate_libdeflate_encode(&(DeflateLibdeflateRequest){.in = s_steady,
                                                                  .in_bytes = STEADY_BYTES,
                                                                  .out = s_steady_stream,
                                                                  .out_capacity = STEADY_BYTES,
                                                                  .recipe = {level, DEFLATE_LIBDEFLATE_RELEASE_1_19}});
        TEST_ASSERT_GREATER_THAN_INT64(0LL, size);
        TEST_ASSERT_EQUAL_INT64(STEADY_BYTES,
                                inflate_zlib_decode(&(EngineBytesRequest){.in = s_steady_stream,
                                                                          .in_bytes = (unsigned long long)size,
                                                                          .out = s_steady_out,
                                                                          .out_capacity = STEADY_BYTES}));
        TEST_ASSERT_TRUE(memor.cmp(&(MemoriaCfg){.src = s_steady, .other = s_steady_out, .bytes = STEADY_BYTES}) == 0);
        TEST_ASSERT_TRUE(platform_file_written(s_names[level - 10u], s_steady_stream, (unsigned long long)size));
    }
}

void test_a_stored_block_stops_where_the_stream_differs_or_the_room_ends(void)
{
    // the noise of the input, which no level makes shorter
    const DeflateLibdeflateRecipe recipe = {6u, DEFLATE_LIBDEFLATE_RELEASE_1_19};
    DeflateLibdeflateRequest request = {
        .in = &s_in[3u * PART], .in_bytes = SHORT_BYTES, .out = s_stream, .out_capacity = ROOM, .recipe = recipe};
    const long long size = deflate_libdeflate_encode(&request);
    TEST_ASSERT_GREATER_THAN_INT64(SHORT_BYTES, size);
    request.out = EMBED_NULL;
    request.out_capacity = 0ULL;
    request.against = s_stream;
    request.against_bytes = (unsigned long long)size;
    TEST_ASSERT_EQUAL_INT64(size, deflate_libdeflate_encode(&request));
    // a stream that ends in the block, and one that ends before it
    static const unsigned long long s_ends[] = {SHORT_BYTES / 2u, 4u, 1u};
    for (unsigned int at = 0u; at < (sizeof(s_ends) / sizeof(s_ends[0])); at += 1u)
    {
        request.against_bytes = s_ends[at];
        TEST_ASSERT_EQUAL_INT64(DEFLATE_ZLIB_DIFFERS, deflate_libdeflate_encode(&request));
    }
    request.against_bytes = (unsigned long long)size;
    s_stream[SHORT_BYTES / 2u] ^= 1u;
    TEST_ASSERT_EQUAL_INT64(DEFLATE_ZLIB_DIFFERS, deflate_libdeflate_encode(&request));
    // no byte past the room changes
    request.against = EMBED_NULL;
    request.out = s_out;
    for (unsigned int at = 0u; at < (sizeof(s_ends) / sizeof(s_ends[0])); at += 1u)
    {
        request.out_capacity = s_ends[at];
        s_out[s_ends[at]] = 0xa5u;
        TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_libdeflate_encode(&request));
        TEST_ASSERT_EQUAL_HEX8(0xa5u, s_out[s_ends[at]]);
    }
}
