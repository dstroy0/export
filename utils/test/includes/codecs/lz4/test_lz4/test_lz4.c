// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_lz4.c: the cases of the sources, named below.
// Each function of the sources gets a case that shows what it does. The sources:
// deps/export/includes/codecs/lz4/lz4_encode.c
// deps/export/includes/codecs/lz4/lz4_decode.c
// The two blocks at the top follow the block format by hand, and the decoder reads them with no encoder
#include "codecs/lz4/lz4_block.h"
#include "platform/owners.h"
#include "utils/test/support/suite.h"

#define BYTES (1u << 18u)
#define ROOM (BYTES + (BYTES / 128u) + 64u)
// the bytes after a room that must stay, and their value
#define GUARD 64u
#define GUARD_BYTE 0xa5u

static unsigned char s_in[BYTES];
static unsigned char s_block[ROOM];
static unsigned char s_out[BYTES + GUARD];
static unsigned int s_random;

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

// the `size` bytes at `block` unpacked into a room of `room` bytes. The bytes after the room stay as they were
static long long unpacked(const unsigned char *block, unsigned long long size, unsigned long long room)
{
    memor.set(&(MemoriaCfg){.dst = s_out + room, .val = GUARD_BYTE, .bytes = GUARD});
    const long long got =
        lz4_decode(&(EngineBytesRequest){.in = block, .in_bytes = size, .out = s_out, .out_capacity = room});
    TEST_ASSERT_EQUAL_UINT64(GUARD, memor.run(&(MemoriaCfg){.src = s_out + room, .bytes = GUARD, .val = GUARD_BYTE}));
    return got;
}

// The first `size` bytes of the input packed, then unpacked to the same bytes. The answer is the bytes of the block
static unsigned long long packed(unsigned int size)
{
    const long long bytes = lz4_encode(
        &(EngineBytesRequest){.in = s_in, .in_bytes = size, .out = s_block, .out_capacity = lz4_bound(size)});
    TEST_ASSERT_TRUE((bytes > 0LL) && ((unsigned long long)bytes <= lz4_bound(size)));
    TEST_ASSERT_EQUAL_INT64(size, unpacked(s_block, (unsigned long long)bytes, size));
    TEST_ASSERT_TRUE(memor.cmp(&(MemoriaCfg){.src = s_in, .other = s_out, .bytes = size}) == 0);
    return (unsigned long long)bytes;
}

// the input filled with random bytes below `values`
static void random_filled(unsigned int size, unsigned int values)
{
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        // a value of 256 at most, less one, fits a byte
        s_in[at] = (unsigned char)(random_next() % values);
    }
}

void test_a_block_of_the_format_unpacks(void)
{
    // three literals, a match of nine bytes from three back, then five literals
    static const unsigned char s_repeat[] = {0x35u, 97u, 98u, 99u, 3u, 0u, 0x50u, 49u, 50u, 51u, 52u, 53u};
    static const unsigned char s_text[] = "abcabcabcabc12345";
    TEST_ASSERT_EQUAL_INT64(17, unpacked(s_repeat, sizeof(s_repeat), 17ULL));
    TEST_ASSERT_TRUE(memor.cmp(&(MemoriaCfg){.src = s_out, .other = s_text, .bytes = 17u}) == 0);
    // one literal, a match of 4 + 15 + 255 + 2 bytes from one back, then five literals
    static const unsigned char s_long[] = {0x1fu, 7u, 1u, 0u, 255u, 2u, 0x50u, 1u, 2u, 3u, 4u, 5u};
    TEST_ASSERT_EQUAL_INT64(282, unpacked(s_long, sizeof(s_long), 282ULL));
    TEST_ASSERT_EQUAL_UINT64(277u, memor.run(&(MemoriaCfg){.src = s_out, .bytes = 282u, .val = 7u}));
}

void test_no_byte_is_a_block_of_one_token(void)
{
    TEST_ASSERT_EQUAL_UINT64(1u, packed(0u));
    TEST_ASSERT_EQUAL_UINT8(0u, s_block[0]);
}

void test_each_small_size_comes_back(void)
{
    for (unsigned int size = 0u; size < 300u; size += 1u)
    {
        random_filled(size, 4u);
        (void)packed(size);
    }
}

void test_a_short_pattern_takes_few_bytes(void)
{
    static const unsigned int s_periods[] = {1u, 2u, 3u, 4u, 5u, 7u, 8u, 12u, 15u, 16u, 17u, 31u, 33u, 64u, 100u};
    for (unsigned int turn = 0u; turn < (sizeof(s_periods) / sizeof(s_periods[0])); turn += 1u)
    {
        const unsigned int period = s_periods[turn];
        random_filled(period, 256u);
        for (unsigned int at = period; at < 5000u; at += 1u)
        {
            s_in[at] = s_in[at - period];
        }
        TEST_ASSERT_LESS_THAN_UINT64(period + 64u, packed(5000u));
    }
}

void test_noise_stays_inside_its_bound(void)
{
    random_filled(BYTES, 256u);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(BYTES, packed(BYTES));
}

void test_a_match_goes_back_65535_bytes_and_no_farther(void)
{
    random_filled(65536u, 256u);
    memor.cpy(&(MemoriaCfg){.dst = s_in + 65535u, .src = s_in, .bytes = 65535u});
    TEST_ASSERT_LESS_THAN_UINT64(67000u, packed(131070u));
    random_filled(65536u, 256u);
    memor.cpy(&(MemoriaCfg){.dst = s_in + 65536u, .src = s_in, .bytes = 65535u});
    TEST_ASSERT_GREATER_THAN_UINT64(131000u, packed(131071u));
}

void test_a_damaged_block_stays_inside_its_rooms(void)
{
    random_filled(8192u, 3u);
    const unsigned long long block = packed(8192u);
    for (unsigned int turn = 0u; turn < 4000u; turn += 1u)
    {
        const unsigned long long at = random_next() % block;
        const unsigned char was = s_block[at];
        // a byte of a random number
        s_block[at] = (unsigned char)random_next();
        const long long got = unpacked(s_block, ((turn % 4u) == 0u) ? (random_next() % block) : block, 8192ULL);
        TEST_ASSERT_TRUE((got >= ENGINE_BYTES_ERROR) && (got <= 8192LL));
        s_block[at] = was;
    }
}

void test_a_block_that_is_not_valid_refuses(void)
{
    static const unsigned char s_zero[] = {0x10u, 7u, 0u, 0u, 0x50u, 1u, 2u, 3u, 4u, 5u};
    static const unsigned char s_before[] = {0x10u, 7u, 2u, 0u, 0x50u, 1u, 2u, 3u, 4u, 5u};
    static const unsigned char s_open[] = {0xf0u, 255u, 255u};
    static const unsigned char s_half[] = {0x10u, 7u, 1u};
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, unpacked(s_zero, 0ULL, 64ULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, unpacked(s_zero, sizeof(s_zero), 64ULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, unpacked(s_before, sizeof(s_before), 64ULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, unpacked(s_open, sizeof(s_open), 64ULL));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, unpacked(s_half, sizeof(s_half), 64ULL));
}

void test_a_small_room_and_an_input_past_the_ceiling_refuse(void)
{
    random_filled(5000u, 5u);
    const unsigned long long block = packed(5000u);
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, unpacked(s_block, block, 4999ULL));
    EngineBytesRequest request = {.in = s_in, .in_bytes = 5000ULL, .out = s_out, .out_capacity = block - 1ULL};
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, lz4_encode(&request));
    request.in_bytes = LZ4_INPUT_CEILING + 1ULL;
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, lz4_encode(&request));
}

void test_a_pool_with_no_room_packs_nothing(void)
{
    random_filled(5000u, 5u);
    const EngineBytesRequest request = {
        .in = s_in, .in_bytes = 5000ULL, .out = s_block, .out_capacity = lz4_bound(5000ULL)};
    cli_unity_pool_filled(g_checks_owner);
    const long long bytes = lz4_encode(&request);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, bytes);
}
