// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deflate.c: the cases of the sources, named below. They are the writers of Deflate and the reader.
// The sources:
// includes/codecs/deflate/deflate_blocks.c
// includes/codecs/deflate/deflate_libdeflate.c
// includes/codecs/deflate/deflate_zlib.c
// includes/codecs/inflate/inflate_blocks.c
// includes/codecs/inflate/inflate_huffman.c
//
// The rows of the two tables come from zlib 1.3 and from libdeflate 1.19. Thus each writer has a judge outside of this
// tree. The reader then takes each stream back to its input
#include "codecs/deflate/deflate.h"
#include "codecs/deflate/deflate_internal.h"
#include "codecs/inflate/inflate.h"
#include "codecs/inflate/inflate_internal.h"
#include "codecs/zip/zip.h"
#include "platform/owners.h"
#include "utils/test/support/suite.h"

#define BYTES 150000u
#define ROOM (BYTES + 4096u)
#define KIND_MIXED 0u
#define KIND_NOISE 1u
#define KIND_RUNS 2u
#define KIND_ZEROS 3u
#define KINDS 4u
#define COUNT_OF(array_) (sizeof(array_) / sizeof((array_)[0]))

static unsigned char s_in[BYTES + 512u];
static unsigned char s_stream[ROOM];
static unsigned char s_other[ROOM];
static unsigned char s_out[ROOM];
static unsigned int s_random;

typedef struct
{
    unsigned int kind;
    unsigned int size;
    unsigned int level;
    unsigned int memory_level;
    unsigned int window_bits;
    unsigned int strategy;
    unsigned int bytes;
    unsigned int crc;
} ZlibRow;

typedef struct
{
    unsigned int kind;
    unsigned int size;
    unsigned int level;
    unsigned int bytes;
    unsigned int crc;
} LibdeflateRow;

static const ZlibRow s_zlib_rows[] = {
    {0u, 150000u, 1u, 8u, 15u, 0u, 15636u, 4291230089u}, {0u, 150000u, 1u, 8u, 15u, 1u, 15636u, 4291230089u},
    {0u, 150000u, 1u, 8u, 15u, 4u, 18958u, 4790238u},    {0u, 150000u, 2u, 8u, 15u, 0u, 14846u, 986239616u},
    {0u, 150000u, 2u, 8u, 15u, 1u, 14846u, 986239616u},  {0u, 150000u, 2u, 8u, 15u, 4u, 18170u, 4138388594u},
    {0u, 150000u, 3u, 8u, 15u, 0u, 14302u, 3280123432u}, {0u, 150000u, 3u, 8u, 15u, 1u, 14302u, 3280123432u},
    {0u, 150000u, 3u, 8u, 15u, 4u, 17635u, 558162774u},  {0u, 150000u, 4u, 8u, 15u, 0u, 12231u, 962029242u},
    {0u, 150000u, 4u, 8u, 15u, 1u, 11953u, 2715849218u}, {0u, 150000u, 4u, 8u, 15u, 4u, 14794u, 1049849396u},
    {0u, 150000u, 5u, 8u, 15u, 0u, 10922u, 1571763180u}, {0u, 150000u, 5u, 8u, 15u, 1u, 10664u, 2341776048u},
    {0u, 150000u, 5u, 8u, 15u, 4u, 13453u, 1665961719u}, {0u, 150000u, 6u, 8u, 15u, 0u, 8985u, 521566672u},
    {0u, 150000u, 6u, 8u, 15u, 1u, 8755u, 3357713837u},  {0u, 150000u, 6u, 8u, 15u, 4u, 11509u, 3583857032u},
    {0u, 150000u, 7u, 8u, 15u, 0u, 8589u, 2586140166u},  {0u, 150000u, 7u, 8u, 15u, 1u, 8375u, 3975871933u},
    {0u, 150000u, 7u, 8u, 15u, 4u, 11130u, 2251713573u}, {0u, 150000u, 8u, 8u, 15u, 0u, 8037u, 2560290690u},
    {0u, 150000u, 8u, 8u, 15u, 1u, 7816u, 3991702900u},  {0u, 150000u, 8u, 8u, 15u, 4u, 10591u, 1962480753u},
    {0u, 150000u, 9u, 8u, 15u, 0u, 8037u, 2560290690u},  {0u, 150000u, 9u, 8u, 15u, 1u, 7816u, 3991702900u},
    {0u, 150000u, 9u, 8u, 15u, 4u, 10591u, 1962480753u}, {0u, 150000u, 6u, 8u, 15u, 2u, 86128u, 1856258084u},
    {0u, 150000u, 6u, 8u, 15u, 3u, 86128u, 1856258084u}, {0u, 150000u, 1u, 1u, 15u, 0u, 26467u, 1374167197u},
    {0u, 150000u, 1u, 4u, 15u, 0u, 16004u, 1293266321u}, {0u, 150000u, 1u, 9u, 15u, 0u, 15644u, 1791140319u},
    {0u, 150000u, 6u, 1u, 15u, 0u, 11090u, 3751465372u}, {0u, 150000u, 6u, 4u, 15u, 0u, 9235u, 3851001262u},
    {0u, 150000u, 6u, 9u, 15u, 0u, 8988u, 2466692866u},  {0u, 150000u, 1u, 8u, 8u, 0u, 53631u, 4117003908u},
    {0u, 150000u, 1u, 8u, 9u, 0u, 53631u, 4117003908u},  {0u, 150000u, 1u, 8u, 12u, 0u, 32330u, 3214469046u},
    {0u, 150000u, 6u, 8u, 8u, 0u, 46325u, 731354556u},   {0u, 150000u, 6u, 8u, 9u, 0u, 46325u, 731354556u},
    {0u, 150000u, 6u, 8u, 12u, 0u, 24782u, 1087650572u}, {1u, 70000u, 1u, 8u, 15u, 0u, 70031u, 1143207690u},
    {1u, 70000u, 6u, 8u, 15u, 0u, 70031u, 2372930399u},  {1u, 70000u, 9u, 8u, 15u, 0u, 70031u, 586960948u},
    {2u, 100000u, 1u, 8u, 15u, 0u, 2139u, 1571865648u},  {2u, 100000u, 6u, 8u, 15u, 0u, 1550u, 356801587u},
    {2u, 100000u, 9u, 8u, 15u, 0u, 991u, 2005372674u},   {3u, 70000u, 1u, 8u, 15u, 0u, 329u, 790150020u},
    {3u, 70000u, 6u, 8u, 15u, 0u, 91u, 1112251363u},     {3u, 70000u, 9u, 8u, 15u, 0u, 91u, 2093300032u},
    {1u, 70000u, 6u, 8u, 15u, 2u, 70031u, 1143207690u},  {1u, 70000u, 6u, 8u, 15u, 3u, 70031u, 1143207690u},
    {1u, 70000u, 6u, 8u, 15u, 4u, 70031u, 1143207690u},  {2u, 100000u, 6u, 8u, 15u, 2u, 27746u, 997851485u},
    {2u, 100000u, 6u, 8u, 15u, 3u, 972u, 1707144800u},   {2u, 100000u, 6u, 8u, 15u, 4u, 2164u, 1900425085u},
    {3u, 70000u, 6u, 8u, 15u, 2u, 8814u, 1267004932u},   {3u, 70000u, 6u, 8u, 15u, 3u, 90u, 133027619u},
    {3u, 70000u, 6u, 8u, 15u, 4u, 452u, 3111669606u},    {0u, 0u, 1u, 8u, 15u, 0u, 8u, 1299389632u},
    {0u, 0u, 6u, 8u, 15u, 0u, 8u, 3278637884u},          {0u, 1u, 1u, 8u, 15u, 0u, 9u, 395454655u},
    {0u, 1u, 6u, 8u, 15u, 0u, 9u, 2736228767u},          {0u, 20u, 1u, 8u, 15u, 0u, 28u, 585182720u},
    {0u, 20u, 6u, 8u, 15u, 0u, 28u, 804025264u},         {0u, 60u, 1u, 8u, 15u, 0u, 60u, 3669515419u},
    {0u, 60u, 6u, 8u, 15u, 0u, 60u, 3684249433u},        {0u, 400u, 1u, 8u, 15u, 0u, 212u, 2447184720u},
    {0u, 400u, 6u, 8u, 15u, 0u, 212u, 2604701897u},
};

static const LibdeflateRow s_libdeflate_rows[] = {
    {0u, 150000u, 1u, 12657u, 1372330616u}, {0u, 150000u, 2u, 12835u, 3093028961u},
    {0u, 150000u, 3u, 12110u, 3273815767u}, {0u, 150000u, 4u, 10915u, 520299975u},
    {0u, 150000u, 5u, 10875u, 4231261814u}, {0u, 150000u, 6u, 9551u, 3006246294u},
    {0u, 150000u, 7u, 8755u, 1113782971u},  {0u, 150000u, 8u, 7970u, 1386754054u},
    {0u, 150000u, 9u, 7799u, 811265523u},   {0u, 150000u, 10u, 8440u, 2310249522u},
    {0u, 150000u, 11u, 7865u, 323474331u},  {0u, 150000u, 12u, 7777u, 714866723u},
    {1u, 70000u, 1u, 70016u, 1999153015u},  {1u, 70000u, 2u, 70016u, 1336108805u},
    {1u, 70000u, 6u, 70016u, 3472870438u},  {1u, 70000u, 9u, 70016u, 2215582989u},
    {1u, 70000u, 12u, 70016u, 2215582989u}, {2u, 100000u, 1u, 1609u, 3475431631u},
    {2u, 100000u, 2u, 1581u, 1389566840u},  {2u, 100000u, 6u, 1043u, 1701834900u},
    {2u, 100000u, 9u, 1100u, 844260469u},   {2u, 100000u, 12u, 997u, 3051752035u},
    {3u, 70000u, 1u, 90u, 2713354682u},     {3u, 70000u, 2u, 90u, 1193358290u},
    {3u, 70000u, 6u, 90u, 707714168u},      {3u, 70000u, 9u, 90u, 3405489311u},
    {3u, 70000u, 12u, 90u, 3405489311u},    {0u, 0u, 1u, 11u, 2390237681u},
    {0u, 0u, 2u, 11u, 3328703540u},         {0u, 0u, 6u, 11u, 3123520168u},
    {0u, 0u, 9u, 11u, 696866127u},          {0u, 0u, 12u, 11u, 696866127u},
    {0u, 1u, 1u, 12u, 2683282506u},         {0u, 1u, 2u, 12u, 1957268904u},
    {0u, 1u, 6u, 12u, 2372671513u},         {0u, 1u, 9u, 12u, 3012676533u},
    {0u, 1u, 12u, 12u, 3012676533u},        {0u, 20u, 1u, 31u, 2450684570u},
    {0u, 20u, 2u, 31u, 2003503080u},        {0u, 20u, 6u, 31u, 652794659u},
    {0u, 20u, 9u, 28u, 823559522u},         {0u, 20u, 12u, 28u, 823559522u},
    {0u, 60u, 1u, 60u, 602654159u},         {0u, 60u, 2u, 60u, 2975643730u},
    {0u, 60u, 6u, 60u, 583710221u},         {0u, 60u, 9u, 60u, 130460990u},
    {0u, 60u, 12u, 60u, 130460990u},        {0u, 400u, 1u, 210u, 3234598116u},
    {0u, 400u, 2u, 212u, 2260683987u},      {0u, 400u, 6u, 212u, 4264981562u},
    {0u, 400u, 9u, 212u, 4163807369u},      {0u, 400u, 12u, 212u, 4163807369u},
};

void setUp(void)
{
    cli_unity_begun();
    s_random = 1u;
}

void tearDown(void)
{
}

static unsigned int random_next(void)
{
    // the low bits of the state have short periods, and thus the answer takes the high ones
    s_random = (s_random * 1664525u) + 1013904223u;
    return s_random >> 8u;
}

// The input of the kind `kind`, `size` bytes of it. Mixed is letters with copies of what is before them, at distances
// up to a window. Runs are one value many times
static void input_filled(unsigned int kind, unsigned int size)
{
    s_random = 1u;
    unsigned int at = 0u;
    while (at < size)
    {
        if (kind == KIND_MIXED)
        {
            const unsigned int drawn = random_next();
            if (((drawn % 8u) == 0u) && (at > 300u))
            {
                const unsigned int length = 3u + (random_next() % 300u);
                const unsigned int distance = 1u + (random_next() % ((at < 32768u) ? at : 32768u));
                for (unsigned int step = 0u; step < length; step += 1u)
                {
                    s_in[at] = s_in[at - distance];
                    at += 1u;
                }
            }
            else
            {
                // a letter fits a byte
                s_in[at] = (unsigned char)(97u + ((drawn >> 3u) % 26u));
                at += 1u;
            }
        }
        else if (kind == KIND_NOISE)
        {
            // a value below 256 fits a byte
            s_in[at] = (unsigned char)(random_next() % 256u);
            at += 1u;
        }
        else if (kind == KIND_RUNS)
        {
            const unsigned int value = random_next() % 4u;
            const unsigned int length = 1u + (random_next() % 300u);
            memor.set(&(MemoriaCfg){.dst = s_in + at, .val = (unsigned char)value, .bytes = length});
            at += length;
        }
        else
        {
            memor.set(&(MemoriaCfg){.dst = s_in, .val = 0u, .bytes = size});
            at = size;
        }
    }
}

static long long zlib_written(unsigned int size, DeflateZlibRecipe recipe)
{
    return deflate_zlib_encode(
        &(DeflateZlibRequest){.in = s_in, .in_bytes = size, .out = s_stream, .out_capacity = ROOM, .recipe = recipe});
}

static long long libdeflate_made(unsigned int size, DeflateLibdeflateRecipe recipe)
{
    return deflate_libdeflate_encode(&(DeflateLibdeflateRequest){
        .in = s_in, .in_bytes = size, .out = s_stream, .out_capacity = ROOM, .recipe = recipe});
}

static EngineBytesRequest reading(const unsigned char *in, unsigned long long bytes, unsigned long long room)
{
    return (EngineBytesRequest){.in = in, .in_bytes = bytes, .out = s_out, .out_capacity = room};
}

// the zlib stream of `bytes` bytes at s_stream read back to the `size` bytes of the input
static void stream_reads_back(long long bytes, unsigned int size)
{
    TEST_ASSERT_TRUE(bytes > 0LL);
    const EngineBytesRequest request = reading(s_stream, (unsigned long long)bytes, ROOM);
    TEST_ASSERT_EQUAL_INT64(size, inflate_zlib_decode(&request));
    TEST_ASSERT_TRUE(memor.cmp(&(MemoriaCfg){.src = s_in, .other = s_out, .bytes = size}) == 0);
}

void test_the_zlib_writer_gives_the_bytes_of_zlib(void)
{
    unsigned int kind = KINDS;
    unsigned int size = 0u;
    for (unsigned int at = 0u; at < COUNT_OF(s_zlib_rows); at += 1u)
    {
        const ZlibRow *const row = &s_zlib_rows[at];
        if ((row->kind != kind) || (row->size != size))
        {
            kind = row->kind;
            size = row->size;
            input_filled(kind, size);
        }
        const long long bytes =
            zlib_written(size, (DeflateZlibRecipe){row->level, row->memory_level, row->window_bits, row->strategy});
        TEST_ASSERT_EQUAL_INT64(row->bytes, bytes);
        TEST_ASSERT_EQUAL_UINT64(row->crc, zip_crc32(s_stream, (unsigned long long)bytes));
        stream_reads_back(bytes, size);
    }
}

void test_the_libdeflate_writer_gives_the_bytes_of_libdeflate(void)
{
    unsigned int kind = KINDS;
    unsigned int size = 0u;
    for (unsigned int at = 0u; at < COUNT_OF(s_libdeflate_rows); at += 1u)
    {
        const LibdeflateRow *const row = &s_libdeflate_rows[at];
        if ((row->kind != kind) || (row->size != size))
        {
            kind = row->kind;
            size = row->size;
            input_filled(kind, size);
        }
        const long long bytes =
            libdeflate_made(size, (DeflateLibdeflateRecipe){row->level, DEFLATE_LIBDEFLATE_RELEASE_1_19});
        TEST_ASSERT_EQUAL_INT64(row->bytes, bytes);
        TEST_ASSERT_EQUAL_UINT64(row->crc, zip_crc32(s_stream, (unsigned long long)bytes));
        stream_reads_back(bytes, size);
    }
}

void test_each_release_of_libdeflate_reads_back(void)
{
    static const unsigned int s_sizes[] = {0u, 12u, 40u, 300u, 40000u};
    for (unsigned int kind = 0u; kind < KINDS; kind += 1u)
    {
        for (unsigned int each = 0u; each < COUNT_OF(s_sizes); each += 1u)
        {
            input_filled(kind, s_sizes[each]);
            for (unsigned int release = 0u; release < DEFLATE_LIBDEFLATE_RELEASES; release += 1u)
            {
                const int optimal_alone =
                    (release == DEFLATE_LIBDEFLATE_RELEASE_1_16) || (release == DEFLATE_LIBDEFLATE_RELEASE_1_17);
                for (unsigned int level = 1u; level <= DEFLATE_LIBDEFLATE_LEVEL_MOST; level += 1u)
                {
                    const long long bytes = libdeflate_made(s_sizes[each], (DeflateLibdeflateRecipe){level, release});
                    if (optimal_alone && (level < 10u))
                    {
                        TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, bytes);
                        continue;
                    }
                    stream_reads_back(bytes, s_sizes[each]);
                }
            }
        }
    }
}

void test_a_stream_gives_the_settings_that_wrote_it(void)
{
    static const DeflateZlibRecipe s_recipes[] = {{6u, 8u, 15u, DEFLATE_ZLIB_DEFAULT},
                                                  {9u, 9u, 12u, DEFLATE_ZLIB_FILTERED},
                                                  {1u, 8u, 15u, DEFLATE_ZLIB_FIXED},
                                                  {6u, 1u, 9u, DEFLATE_ZLIB_RLE},
                                                  {6u, 8u, 15u, DEFLATE_ZLIB_HUFFMAN_ONLY}};
    input_filled(KIND_MIXED, 6000u);
    for (unsigned int at = 0u; at < COUNT_OF(s_recipes); at += 1u)
    {
        const long long bytes = zlib_written(6000u, s_recipes[at]);
        TEST_ASSERT_TRUE(bytes > 0LL);
        DeflateZlibRecipe found = {0};
        TEST_ASSERT_EQUAL_INT(1, deflate_zlib_found(s_in, 6000ULL, s_stream, (unsigned long long)bytes, &found));
        // more than one group of settings can write a stream, and what counts is that the bytes are the same
        const long long again = deflate_zlib_encode(&(DeflateZlibRequest){
            .in = s_in, .in_bytes = 6000ULL, .out = s_other, .out_capacity = ROOM, .recipe = found});
        TEST_ASSERT_EQUAL_INT64(bytes, again);
        TEST_ASSERT_EQUAL_MEMORY(s_stream, s_other, (unsigned long long)bytes);
    }
}

void test_a_raw_stream_gives_the_settings_that_wrote_it(void)
{
    input_filled(KIND_MIXED, 3000u);
    const DeflateZlibRequest request = {.in = s_in,
                                        .in_bytes = 3000ULL,
                                        .out = s_stream,
                                        .out_capacity = ROOM,
                                        .recipe = {9u, 8u, 14u, DEFLATE_ZLIB_DEFAULT}};
    const long long bytes = deflate_zlib_raw_encode(&request);
    TEST_ASSERT_TRUE(bytes > 0LL);
    const EngineBytesRequest back = reading(s_stream, (unsigned long long)bytes, 3000ULL);
    TEST_ASSERT_EQUAL_INT64(3000LL, inflate_raw_decode(&back));
    TEST_ASSERT_EQUAL_MEMORY(s_in, s_out, 3000u);
    DeflateZlibRecipe found = {0};
    TEST_ASSERT_EQUAL_INT(1, deflate_zlib_raw_found(s_in, 3000ULL, s_stream, (unsigned long long)bytes, &found));
    // a stream of another input has no settings
    s_in[0] ^= 1u;
    TEST_ASSERT_EQUAL_INT(0, deflate_zlib_raw_found(s_in, 60ULL, s_stream, (unsigned long long)bytes, &found));
}

void test_a_stream_of_libdeflate_gives_its_level_and_release(void)
{
    static const DeflateLibdeflateRecipe s_recipes[] = {{7u, DEFLATE_LIBDEFLATE_RELEASE_1_7},
                                                        {1u, DEFLATE_LIBDEFLATE_RELEASE_1_19},
                                                        {3u, DEFLATE_LIBDEFLATE_RELEASE_1_9},
                                                        {12u, DEFLATE_LIBDEFLATE_RELEASE_1_16},
                                                        {10u, DEFLATE_LIBDEFLATE_RELEASE_1_17}};
    static const unsigned int s_sizes[] = {20u, 5000u};
    for (unsigned int each = 0u; each < COUNT_OF(s_sizes); each += 1u)
    {
        input_filled(KIND_MIXED, s_sizes[each]);
        for (unsigned int at = 0u; at < COUNT_OF(s_recipes); at += 1u)
        {
            const long long bytes = libdeflate_made(s_sizes[each], s_recipes[at]);
            TEST_ASSERT_TRUE(bytes > 0LL);
            DeflateLibdeflateRecipe found = {0};
            TEST_ASSERT_EQUAL_INT(
                1, deflate_libdeflate_found(s_in, s_sizes[each], s_stream, (unsigned long long)bytes, &found));
            const long long again = deflate_libdeflate_encode(&(DeflateLibdeflateRequest){
                .in = s_in, .in_bytes = s_sizes[each], .out = s_other, .out_capacity = ROOM, .recipe = found});
            TEST_ASSERT_EQUAL_INT64(bytes, again);
            TEST_ASSERT_EQUAL_MEMORY(s_stream, s_other, (unsigned long long)bytes);
        }
    }
    DeflateLibdeflateRecipe none = {0};
    s_stream[3] ^= 0x55u;
    TEST_ASSERT_EQUAL_INT(0, deflate_libdeflate_found(s_in, 5000ULL, s_stream, 2000ULL, &none));
    TEST_ASSERT_EQUAL_INT(0, deflate_libdeflate_found(s_in, 5000ULL, s_stream, 2000ULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, deflate_libdeflate_found(s_in, 5000ULL, EMBED_NULL, 2000ULL, &none));
    TEST_ASSERT_EQUAL_INT(0, deflate_libdeflate_found(EMBED_NULL, 5000ULL, s_stream, 2000ULL, &none));
    TEST_ASSERT_EQUAL_INT(0, deflate_libdeflate_found(s_in, 5000ULL, s_stream, 5ULL, &none));
    s_stream[0] = 0x58u;
    TEST_ASSERT_EQUAL_INT(0, deflate_libdeflate_found(s_in, 5000ULL, s_stream, 2000ULL, &none));
}

void test_a_search_of_zlib_refuses_what_is_no_stream(void)
{
    static const unsigned char s_method[] = {0x77u, 0x9cu, 0u, 0u, 0u, 0u, 0u};
    static const unsigned char s_wide[] = {0x88u, 0x9cu, 0u, 0u, 0u, 0u, 0u};
    static const unsigned char s_narrow[] = {0x08u, 0x9cu, 0u, 0u, 0u, 0u, 0u};
    static const unsigned char s_whole[] = {0x78u, 0x9cu, 0u, 0u, 0u, 0u, 0u};
    DeflateZlibRecipe found = {0};
    input_filled(KIND_MIXED, 40u);
    TEST_ASSERT_EQUAL_INT(0, deflate_zlib_found(s_in, 40ULL, EMBED_NULL, 7ULL, &found));
    TEST_ASSERT_EQUAL_INT(0, deflate_zlib_found(s_in, 40ULL, s_whole, 5ULL, &found));
    TEST_ASSERT_EQUAL_INT(0, deflate_zlib_found(s_in, 40ULL, s_method, 7ULL, &found));
    TEST_ASSERT_EQUAL_INT(0, deflate_zlib_found(s_in, 40ULL, s_wide, 7ULL, &found));
    TEST_ASSERT_EQUAL_INT(0, deflate_zlib_found(s_in, 40ULL, s_narrow, 7ULL, &found));
    TEST_ASSERT_EQUAL_INT(0, deflate_zlib_found(s_in, 40ULL, s_whole, 7ULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, deflate_zlib_found(EMBED_NULL, 40ULL, s_whole, 7ULL, &found));
    TEST_ASSERT_EQUAL_INT(0, deflate_zlib_raw_found(s_in, 40ULL, EMBED_NULL, 7ULL, &found));
}

void test_a_writer_stops_where_the_stream_differs_or_the_room_ends(void)
{
    input_filled(KIND_MIXED, 40000u);
    DeflateZlibRequest zlib = {.in = s_in,
                               .in_bytes = 40000ULL,
                               .out = s_stream,
                               .out_capacity = ROOM,
                               .recipe = {6u, 8u, 15u, DEFLATE_ZLIB_DEFAULT}};
    DeflateLibdeflateRequest libdeflate = {.in = s_in,
                                           .in_bytes = 40000ULL,
                                           .out = s_other,
                                           .out_capacity = ROOM,
                                           .recipe = {6u, DEFLATE_LIBDEFLATE_RELEASE_1_19}};
    const long long of_zlib = deflate_zlib_encode(&zlib);
    const long long of_libdeflate = deflate_libdeflate_encode(&libdeflate);
    TEST_ASSERT_TRUE((of_zlib > 100LL) && (of_libdeflate > 100LL));
    zlib.out = EMBED_NULL;
    zlib.against = s_stream;
    zlib.against_bytes = (unsigned long long)of_zlib;
    TEST_ASSERT_EQUAL_INT64(of_zlib, deflate_zlib_encode(&zlib));
    libdeflate.out = EMBED_NULL;
    libdeflate.against = s_other;
    libdeflate.against_bytes = (unsigned long long)of_libdeflate;
    TEST_ASSERT_EQUAL_INT64(of_libdeflate, deflate_libdeflate_encode(&libdeflate));
    zlib.against_bytes -= 1ULL;
    libdeflate.against_bytes -= 1ULL;
    TEST_ASSERT_EQUAL_INT64(DEFLATE_ZLIB_DIFFERS, deflate_zlib_encode(&zlib));
    TEST_ASSERT_EQUAL_INT64(DEFLATE_ZLIB_DIFFERS, deflate_libdeflate_encode(&libdeflate));
    zlib.against = s_other;
    libdeflate.against = s_stream;
    TEST_ASSERT_EQUAL_INT64(DEFLATE_ZLIB_DIFFERS, deflate_zlib_encode(&zlib));
    TEST_ASSERT_EQUAL_INT64(DEFLATE_ZLIB_DIFFERS, deflate_libdeflate_encode(&libdeflate));
    // each strategy stops at a byte that differs
    for (unsigned int strategy = 0u; strategy <= DEFLATE_ZLIB_FIXED; strategy += 1u)
    {
        for (unsigned int level = 1u; level <= 9u; level += 4u)
        {
            zlib.recipe = (DeflateZlibRecipe){level, 1u, 15u, strategy};
            zlib.against = s_in;
            TEST_ASSERT_EQUAL_INT64(DEFLATE_ZLIB_DIFFERS, deflate_zlib_encode(&zlib));
        }
    }
    zlib = (DeflateZlibRequest){.in = s_in,
                                .in_bytes = 40000ULL,
                                .out = s_stream,
                                .out_capacity = 100ULL,
                                .recipe = {6u, 8u, 15u, DEFLATE_ZLIB_DEFAULT}};
    libdeflate = (DeflateLibdeflateRequest){.in = s_in,
                                            .in_bytes = 40000ULL,
                                            .out = s_other,
                                            .out_capacity = 100ULL,
                                            .recipe = {6u, DEFLATE_LIBDEFLATE_RELEASE_1_19}};
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_zlib_encode(&zlib));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_libdeflate_encode(&libdeflate));
}

void test_settings_out_of_range_refuse(void)
{
    static const DeflateZlibRecipe s_wrong[] = {{0u, 8u, 15u, 0u},  {10u, 8u, 15u, 0u}, {6u, 0u, 15u, 0u},
                                                {6u, 10u, 15u, 0u}, {6u, 8u, 7u, 0u},   {6u, 8u, 16u, 0u},
                                                {6u, 8u, 15u, 5u}};
    static const DeflateLibdeflateRecipe s_other_wrong[] = {
        {0u, 0u}, {13u, 0u}, {6u, DEFLATE_LIBDEFLATE_RELEASES}, {9u, DEFLATE_LIBDEFLATE_RELEASE_1_16}};
    input_filled(KIND_MIXED, 100u);
    for (unsigned int at = 0u; at < COUNT_OF(s_wrong); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, zlib_written(100u, s_wrong[at]));
    }
    for (unsigned int at = 0u; at < COUNT_OF(s_other_wrong); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, libdeflate_made(100u, s_other_wrong[at]));
    }
    DeflateZlibRequest zlib = {.in_bytes = 1ULL, .out = s_stream, .out_capacity = ROOM, .recipe = {6u, 8u, 15u, 0u}};
    DeflateLibdeflateRequest libdeflate = {.in_bytes = 1ULL, .out = s_stream, .out_capacity = ROOM, .recipe = {6u, 0u}};
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_zlib_encode(EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_libdeflate_encode(EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_zlib_encode(&zlib));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_libdeflate_encode(&libdeflate));
    zlib.in = s_in;
    zlib.out = EMBED_NULL;
    libdeflate.in = s_in;
    libdeflate.out = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_zlib_encode(&zlib));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_libdeflate_encode(&libdeflate));
    // a raw stream has no window of 8 bits
    zlib.out = s_stream;
    zlib.recipe.window_bits = 8u;
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_zlib_raw_encode(&zlib));
    libdeflate.out = s_stream;
    libdeflate.in_bytes = 0x100000000ULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_libdeflate_raw_encode(&libdeflate));
}

void test_a_pool_with_no_cell_refuses(void)
{
    input_filled(KIND_MIXED, 1000u);
    cli_unity_pool_filled(g_checks_owner);
    const long long of_zlib = zlib_written(1000u, (DeflateZlibRecipe){6u, 8u, 15u, 0u});
    const long long of_libdeflate = libdeflate_made(1000u, (DeflateLibdeflateRecipe){6u, 0u});
    const long long of_optimal = libdeflate_made(1000u, (DeflateLibdeflateRecipe){12u, 2u});
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, of_zlib);
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, of_libdeflate);
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, of_optimal);
}

// a gzip member of `size` bytes of the input at s_other, with the flags `flags`: its bytes
static unsigned long long member_made(unsigned int size, unsigned int flags)
{
    static const unsigned char s_extra[] = {3u, 0u, 1u, 2u, 3u};
    unsigned long long at = 10ULL;
    memor.set(&(MemoriaCfg){.dst = s_other, .val = 0u, .bytes = 10u});
    s_other[0] = 0x1fu;
    s_other[1] = 0x8bu;
    s_other[2] = 8u;
    // the flags of RFC 1952 fit a byte
    s_other[3] = (unsigned char)flags;
    if ((flags & 4u) != 0u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_other + at, .src = s_extra, .bytes = sizeof(s_extra)});
        at += sizeof(s_extra);
    }
    for (unsigned int flag = 8u; flag <= 16u; flag *= 2u)
    {
        if ((flags & flag) != 0u)
        {
            memor.cpy(&(MemoriaCfg){.dst = s_other + at, .src = "name", .bytes = 5u});
            at += 5ULL;
        }
    }
    if ((flags & 2u) != 0u)
    {
        const unsigned long long crc = zip_crc32(s_other, at);
        // each cast takes one byte of the CRC
        s_other[at] = (unsigned char)(crc & 0xffu);
        s_other[at + 1ULL] = (unsigned char)((crc >> 8u) & 0xffu);
        at += 2ULL;
    }
    const long long raw = deflate_zlib_raw_encode(&(DeflateZlibRequest){.in = s_in,
                                                                        .in_bytes = size,
                                                                        .out = s_other + at,
                                                                        .out_capacity = ROOM - at - 8ULL,
                                                                        .recipe = {6u, 8u, 15u, 0u}});
    TEST_ASSERT_TRUE(raw > 0LL);
    at += (unsigned long long)raw;
    const unsigned long long crc = zip_crc32(s_in, size);
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        // each cast takes one byte of the word
        s_other[at + byte] = (unsigned char)((crc >> (8u * byte)) & 0xffu);
        s_other[at + 4ULL + byte] = (unsigned char)((size >> (8u * byte)) & 0xffu);
    }
    return at + 8ULL;
}

void test_a_gzip_member_reads_with_each_field(void)
{
    input_filled(KIND_MIXED, 2000u);
    for (unsigned int flags = 0u; flags < 32u; flags += 1u)
    {
        const unsigned long long bytes = member_made(2000u, flags);
        EngineBytesRequest request = reading(s_other, bytes, ROOM);
        TEST_ASSERT_EQUAL_INT64(2000LL, inflate_gzip_decode(&request));
        TEST_ASSERT_EQUAL_MEMORY(s_in, s_out, 2000u);
        const long long header = inflate_gzip_header(s_other, bytes);
        TEST_ASSERT_TRUE(header >= 10LL);
        // no part of the header is enough
        for (unsigned long long part = 0ULL; part < (unsigned long long)header; part += 1ULL)
        {
            TEST_ASSERT_EQUAL_INT64(-1LL, inflate_gzip_header(s_other, part));
        }
        // the trailer has a CRC and a size, and a member ends with both
        s_other[bytes - 1ULL] ^= 1u;
        TEST_ASSERT_TRUE(inflate_gzip_decode(&request) < 0LL);
        s_other[bytes - 1ULL] ^= 1u;
        s_other[bytes - 8ULL] ^= 1u;
        TEST_ASSERT_TRUE(inflate_gzip_decode(&request) < 0LL);
        request.in_bytes = bytes - 1ULL;
        TEST_ASSERT_TRUE(inflate_gzip_decode(&request) < 0LL);
    }
    const unsigned long long bytes = member_made(2000u, 2u);
    s_other[10] ^= 1u;
    TEST_ASSERT_EQUAL_INT64(-1LL, inflate_gzip_header(s_other, bytes));
    s_other[3] = 0x20u;
    TEST_ASSERT_EQUAL_INT64(-1LL, inflate_gzip_header(s_other, bytes));
    s_other[2] = 7u;
    TEST_ASSERT_EQUAL_INT64(-1LL, inflate_gzip_header(s_other, bytes));
    s_other[1] = 0u;
    TEST_ASSERT_EQUAL_INT64(-1LL, inflate_gzip_header(s_other, bytes));
    s_other[0] = 0u;
    TEST_ASSERT_EQUAL_INT64(-1LL, inflate_gzip_header(s_other, bytes));
    const EngineBytesRequest none = reading(s_other, 0ULL, ROOM);
    TEST_ASSERT_TRUE(inflate_gzip_decode(&none) < 0LL);
}

void test_two_members_of_gzip_read_as_one(void)
{
    input_filled(KIND_MIXED, 2000u);
    const unsigned long long bytes = member_made(2000u, 0u);
    memor.cpy(&(MemoriaCfg){.dst = s_stream, .src = s_other, .bytes = bytes});
    memor.cpy(&(MemoriaCfg){.dst = s_stream + bytes, .src = s_other, .bytes = bytes});
    const EngineBytesRequest request = reading(s_stream, 2ULL * bytes, ROOM);
    TEST_ASSERT_EQUAL_INT64(4000LL, inflate_gzip_decode(&request));
    TEST_ASSERT_EQUAL_MEMORY(s_in, s_out, 2000u);
    TEST_ASSERT_EQUAL_MEMORY(s_in, s_out + 2000u, 2000u);
}

void test_a_damaged_stream_stays_inside_its_room(void)
{
    static const unsigned int s_strategies[] = {DEFLATE_ZLIB_DEFAULT, DEFLATE_ZLIB_FIXED, DEFLATE_ZLIB_HUFFMAN_ONLY};
    input_filled(KIND_MIXED, 5000u);
    for (unsigned int each = 0u; each < COUNT_OF(s_strategies); each += 1u)
    {
        const long long made = zlib_written(5000u, (DeflateZlibRecipe){6u, 8u, 15u, s_strategies[each]});
        TEST_ASSERT_TRUE(made > 0LL);
        const unsigned long long bytes = (unsigned long long)made;
        for (unsigned int turn = 0u; turn < 3000u; turn += 1u)
        {
            // the tables of the code are at the start, and half of the turns go there
            const unsigned long long at = random_next() % (((turn % 2u) == 0u) ? 90ULL : bytes);
            const unsigned char was = s_stream[at];
            // a byte of a random number
            s_stream[at] = (unsigned char)random_next();
            const unsigned long long given = ((turn % 4u) == 1u) ? (random_next() % bytes) : bytes;
            const EngineBytesRequest request = reading(s_stream, given, 5000ULL);
            memor.set(&(MemoriaCfg){.dst = s_out + 5000u, .val = 0xa5u, .bytes = 64u});
            TEST_ASSERT_TRUE(inflate_zlib_decode(&request) <= 5000LL);
            const long long part = inflate_zlib_part(&request);
            TEST_ASSERT_TRUE((part >= 0LL) && (part <= 5000LL));
            TEST_ASSERT_EQUAL_UINT64(64u, memor.run(&(MemoriaCfg){.src = s_out + 5000u, .bytes = 64u, .val = 0xa5u}));
            s_stream[at] = was;
        }
    }
}

void test_a_block_that_is_not_valid_refuses(void)
{
    // the type 3, a stored block whose count differs from its complement, and a stored block past its bytes
    static const unsigned char s_type[] = {0x07u, 0u, 0u, 0u};
    static const unsigned char s_count[] = {0x01u, 5u, 0u, 0u, 0u, 1u, 2u, 3u, 4u, 5u};
    static const unsigned char s_short[] = {0x01u, 5u, 0u, 0xfau, 0xffu, 1u, 2u};
    static const unsigned char s_stored[] = {0x01u, 3u, 0u, 0xfcu, 0xffu, 7u, 8u, 9u};
    EngineBytesRequest request = reading(s_type, sizeof(s_type), ROOM);
    TEST_ASSERT_TRUE(inflate_raw_decode(&request) < 0LL);
    request = reading(s_count, sizeof(s_count), ROOM);
    TEST_ASSERT_TRUE(inflate_raw_decode(&request) < 0LL);
    request = reading(s_short, sizeof(s_short), ROOM);
    TEST_ASSERT_TRUE(inflate_raw_decode(&request) < 0LL);
    request = reading(s_stored, sizeof(s_stored), 2ULL);
    TEST_ASSERT_TRUE(inflate_raw_decode(&request) < 0LL);
    request = reading(s_stored, sizeof(s_stored), 3ULL);
    TEST_ASSERT_EQUAL_INT64(3LL, inflate_raw_decode(&request));
    TEST_ASSERT_EQUAL_MEMORY(s_stored + 5, s_out, 3u);
}

#if defined(__linux__)
// each writer over an input, its stream read back, and the search for its settings. Each stream must read back whole
static int swept_run(void)
{
    static const DeflateLibdeflateRecipe s_recipes[3] = {{1u, 2u}, {6u, 2u}, {12u, 2u}};
    int wrong = 0;
    input_filled(KIND_MIXED, 6000u);
    const long long of_zlib = zlib_written(6000u, (DeflateZlibRecipe){6u, 8u, 15u, DEFLATE_ZLIB_DEFAULT});
    if (of_zlib > 0LL)
    {
        const EngineBytesRequest back = reading(s_stream, (unsigned long long)of_zlib, ROOM);
        wrong = (inflate_zlib_decode(&back) == 6000LL) ? wrong : 1;
        DeflateZlibRecipe found = {0};
        (void)deflate_zlib_found(s_in, 6000ULL, s_stream, (unsigned long long)of_zlib, &found);
    }
    const DeflateZlibRequest raw = {
        .in = s_in, .in_bytes = 6000ULL, .out = s_stream, .out_capacity = ROOM, .recipe = {1u, 8u, 15u, 0u}};
    const long long of_raw = deflate_zlib_raw_encode(&raw);
    if (of_raw > 0LL)
    {
        DeflateZlibRecipe found = {0};
        (void)deflate_zlib_raw_found(s_in, 6000ULL, s_stream, (unsigned long long)of_raw, &found);
    }
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const long long bytes = libdeflate_made(6000u, s_recipes[at]);
        if (bytes > 0LL)
        {
            const EngineBytesRequest back = reading(s_stream, (unsigned long long)bytes, ROOM);
            wrong = (inflate_zlib_decode(&back) == 6000LL) ? wrong : 2;
            DeflateLibdeflateRecipe found = {0};
            (void)deflate_libdeflate_found(s_in, 6000ULL, s_stream, (unsigned long long)bytes, &found);
        }
    }
    return wrong;
}
#endif

void test_each_cell_of_the_writers_that_the_pool_refuses(void)
{
#if defined(__linux__)
    (void)swept_run();
    cli_unity_takes_swept(g_checks_owner, swept_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

// The streams that zlib 1.3 writes where the counts of the symbols are 1, 1, 3, 4, 7, 11 and on. Each count is more
// than the sum of those before the last one. The tree of such counts is a chain, and its last codes pass the most bits
typedef struct
{
    unsigned int symbols;
    unsigned int level;
    unsigned int strategy;
    unsigned int bytes;
    unsigned int crc;
} SteepRow;

static const SteepRow s_steep_rows[] = {
    {16u, 6u, 2u, 1203u, 1499818634u}, {16u, 1u, 2u, 1203u, 1499818634u}, {16u, 9u, 0u, 67u, 88022490u},
    {18u, 6u, 2u, 3096u, 1509422256u}, {18u, 1u, 2u, 3096u, 1509422256u}, {18u, 9u, 0u, 82u, 4286992643u},
    {19u, 6u, 2u, 4989u, 1629848178u}, {19u, 1u, 2u, 4989u, 1629848178u}, {19u, 9u, 0u, 94u, 3792530457u},
};

// the input of `symbols` symbols with the counts 1, 1, 3, 4, 7, 11 and on: its size
static unsigned int steep_filled(unsigned int symbols)
{
    unsigned int before = 2u;
    unsigned int count = 1u;
    unsigned int size = 0u;
    for (unsigned int at = 0u; at < symbols; at += 1u)
    {
        // a symbol of the row fits a byte
        memor.set(&(MemoriaCfg){.dst = s_in + size, .val = (unsigned char)((7u * at) + 3u), .bytes = count});
        size += count;
        // the first symbol comes before the chain
        const unsigned int next = (at == 0u) ? 1u : (before + count);
        before = (at == 0u) ? 2u : count;
        count = next;
    }
    return size;
}

void test_a_code_past_the_most_bits_is_repaired_as_zlib_does(void)
{
    for (unsigned int at = 0u; at < COUNT_OF(s_steep_rows); at += 1u)
    {
        const SteepRow *const row = &s_steep_rows[at];
        const unsigned int size = steep_filled(row->symbols);
        const long long bytes = zlib_written(size, (DeflateZlibRecipe){row->level, 8u, 15u, row->strategy});
        TEST_ASSERT_EQUAL_INT64(row->bytes, bytes);
        TEST_ASSERT_EQUAL_UINT64(row->crc, zip_crc32(s_stream, (unsigned long long)bytes));
        stream_reads_back(bytes, size);
        for (unsigned int level = 1u; level <= DEFLATE_LIBDEFLATE_LEVEL_MOST; level += 1u)
        {
            stream_reads_back(libdeflate_made(size, (DeflateLibdeflateRecipe){level, DEFLATE_LIBDEFLATE_RELEASE_1_19}),
                              size);
        }
    }
}

void test_the_sums_of_two_runs_give_the_sum_of_both(void)
{
    static const unsigned int s_lengths[] = {0u, 1u, 2u, 255u, 5552u, 65521u, 70000u};
    input_filled(KIND_NOISE, 70000u + 300u);
    for (unsigned int at = 0u; at < COUNT_OF(s_lengths); at += 1u)
    {
        const unsigned int after = s_lengths[at];
        TEST_ASSERT_EQUAL_HEX64(zip_crc32(s_in, 300u + after),
                                zip_crc32_combined(zip_crc32(s_in, 300u), zip_crc32(s_in + 300u, after), after));
        TEST_ASSERT_EQUAL_HEX64(zip_adler32(s_in, 300u + after),
                                zip_adler32_combined(zip_adler32(s_in, 300u), zip_adler32(s_in + 300u, after), after));
    }
}

// ---- an input that the caller makes a span at a time ----

#define SPANS_NOISE 0u
#define SPANS_FEW 1u
#define SPANS_LETTERS 2u
#define SPANS_KINDS 3u
#define SPANS_BYTES ((unsigned int)DEFLATE_PART_BYTES + 70000u)
#define SPANS_ROOM (SPANS_BYTES + 4096u)

static unsigned char s_spans_stream[SPANS_ROOM];
static unsigned char s_spans_out[SPANS_ROOM];

// A byte of the input at `at`, which no byte before it gives. Noise has each value, and the few have four. The letters
// have runs of seven places with one value
static unsigned char spans_byte(unsigned int kind, unsigned long long at)
{
    // Explicit cast keeps the low 32 bits of the place, as the input has fewer bytes
    embed_u32 mixed = (embed_u32)((kind == SPANS_LETTERS) ? (at / 7ULL) : at);
    mixed = (mixed ^ (mixed >> 15u)) * 0x2C1B3C6Du;
    mixed = (mixed ^ (mixed >> 12u)) * 0x297A2D39u;
    mixed ^= mixed >> 15u;
    // each value is below 256
    return (unsigned char)((kind == SPANS_NOISE) ? (mixed & 255u)
                                                 : ((kind == SPANS_FEW) ? (mixed & 3u) : (97u + (mixed % 26u))));
}

static void spans_filled(void *context, void *room, unsigned long long from, unsigned long long bytes,
                         unsigned char *to)
{
    // Explicit cast reads the context as the kind that the case gave
    const unsigned int kind = *(const unsigned int *)context;
    (void)room;
    for (unsigned long long at = 0ULL; at < bytes; at += 1ULL)
    {
        to[at] = spans_byte(kind, from + at);
    }
}

static long long spans_written(unsigned int kind, unsigned int size, unsigned int level, unsigned int *adler)
{
    return deflate_raw_encode(&(DeflateRequest){.filled = spans_filled,
                                                .context = &kind,
                                                .in_bytes = size,
                                                .out = s_spans_stream,
                                                .out_capacity = deflate_raw_bound(size),
                                                .adler_out = adler,
                                                .level = level});
}

void test_an_input_of_more_than_one_part_reads_back(void)
{
    static const unsigned int s_sizes[] = {0u, 1u, 70000u, SPANS_BYTES};
    static const unsigned int s_levels[] = {1u, 0u, DEFLATE_LEVEL_STORED};
    for (unsigned int kind = 0u; kind < SPANS_KINDS; kind += 1u)
    {
        for (unsigned int each = 0u; each < (COUNT_OF(s_sizes) * COUNT_OF(s_levels)); each += 1u)
        {
            const unsigned int size = s_sizes[each % COUNT_OF(s_sizes)];
            unsigned int adler = 0u;
            TEST_ASSERT_TRUE(deflate_raw_bound(size) <= SPANS_ROOM);
            const long long bytes = spans_written(kind, size, s_levels[each / COUNT_OF(s_sizes)], &adler);
            TEST_ASSERT_TRUE(bytes > 0LL);
            TEST_ASSERT_TRUE((unsigned long long)bytes <= deflate_raw_bound(size));
            const EngineBytesRequest request = {.in = s_spans_stream,
                                                .in_bytes = (unsigned long long)bytes,
                                                .out = s_spans_out,
                                                .out_capacity = SPANS_ROOM};
            TEST_ASSERT_EQUAL_INT64(size, inflate_raw_decode(&request));
            unsigned long long wrong = 0ULL;
            for (unsigned int at = 0u; at < size; at += 1u)
            {
                wrong += (s_spans_out[at] != spans_byte(kind, at)) ? 1ULL : 0ULL;
            }
            TEST_ASSERT_EQUAL_UINT64(0ULL, wrong);
            TEST_ASSERT_EQUAL_HEX64(zip_adler32(s_spans_out, size), adler);
        }
    }
}

void test_an_input_or_a_level_out_of_range_refuses(void)
{
    unsigned int adler = 0u;
    unsigned int kind = SPANS_NOISE;
    DeflateRequest request = {.filled = spans_filled,
                              .context = &kind,
                              .in_bytes = 100ULL,
                              .out = s_spans_stream,
                              .out_capacity = deflate_raw_bound(100ULL) - 1ULL,
                              .adler_out = &adler,
                              .level = 1u};
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_raw_encode(&request));
    request.out_capacity = SPANS_ROOM;
    request.level = DEFLATE_LEVEL_STORED + 1u;
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_raw_encode(&request));
    request.level = 1u;
    request.in_bytes = DEFLATE_INPUT_CEILING + 1ULL;
    request.out_capacity = ~0ULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, deflate_raw_encode(&request));
}

// the bytes of the input of a writer in a pool with a gap
#define GAP_INPUT 60000u

// one writer of the gap cases over the input: its bytes, or the refusal
static long long gap_written(unsigned int writer)
{
    static const DeflateLibdeflateRecipe s_recipes[2] = {{6u, 2u}, {12u, 2u}};
    return (writer == 0u) ? zlib_written(GAP_INPUT, (DeflateZlibRecipe){6u, 8u, 15u, DEFLATE_ZLIB_DEFAULT})
                          : libdeflate_made(GAP_INPUT, s_recipes[writer - 1u]);
}

void test_a_writer_in_a_pool_with_a_gap_writes_whole_or_refuses(void)
{
    input_filled(KIND_MIXED, GAP_INPUT);
    for (unsigned int writer = 0u; writer < 3u; writer += 1u)
    {
        unsigned int refused = 0u;
        // the gap goes from 1 KiB to 32 MiB. The cells of a writer find no room one after the other, and then all do
        for (unsigned int shift = 10u; shift <= 25u; shift += 1u)
        {
            void *const gap = g_platform_guard->temporary_buf_alloc((embed_word)1u << shift, g_checks_owner);
            TEST_ASSERT_NOT_NULL(gap);
            cli_unity_pool_filled(g_checks_owner);
            g_platform_guard->buf_release(gap, g_checks_owner);
            const long long bytes = gap_written(writer);
            cli_unity_pool_emptied();
            refused += (bytes == ENGINE_BYTES_ERROR) ? 1u : 0u;
            if (bytes != ENGINE_BYTES_ERROR)
            {
                stream_reads_back(bytes, GAP_INPUT);
            }
        }
        // the smallest gap holds no writer, and the largest one holds each of them
        TEST_ASSERT_TRUE((refused > 0u) && (refused < 16u));
    }
}

void test_a_stream_that_ends_in_the_head_of_a_part_refuses(void)
{
    // a stored block with a part of its length, and a second member that is none
    static const unsigned char s_stored[4] = {1u, 0u, 0u, 0xffu};
    const EngineBytesRequest stored = reading(s_stored, sizeof(s_stored), ROOM);
    TEST_ASSERT_TRUE(inflate_raw_decode(&stored) < 0LL);
    input_filled(KIND_MIXED, 2000u);
    const unsigned long long bytes = member_made(2000u, 0u);
    memor.cpy(&(MemoriaCfg){.dst = s_other + bytes, .src = "junk", .bytes = 4u});
    const EngineBytesRequest two = reading(s_other, bytes + 4ULL, ROOM);
    TEST_ASSERT_TRUE(inflate_gzip_decode(&two) < 0LL);
}

void test_a_code_of_one_symbol_has_one_bit_or_is_none(void)
{
    static InflateHuffman s_code;
    static const unsigned char s_one[2] = {0u, 1u};
    static const unsigned char s_long[2] = {0u, 2u};
    static const unsigned char s_none[2] = {0u, 0u};
    static const unsigned char s_many[3] = {1u, 1u, 1u};
    TEST_ASSERT_EQUAL_INT(1, inflate_build(&s_code, s_one, 2u, 1));
    TEST_ASSERT_EQUAL_INT(0, inflate_build(&s_code, s_one, 2u, 0));
    TEST_ASSERT_EQUAL_INT(0, inflate_build(&s_code, s_long, 2u, 1));
    TEST_ASSERT_EQUAL_INT(1, inflate_build(&s_code, s_none, 2u, 1));
    TEST_ASSERT_EQUAL_INT(0, inflate_build(&s_code, s_many, 3u, 1));
}
