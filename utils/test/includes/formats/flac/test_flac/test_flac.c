// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_flac.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/formats/flac/flac.c
// A reader here makes each frame again from the text of RFC 9639. It must get each sample back
#include "formats/flac/flac.h"
#include "utils/test/support/suite.h"

#define SAMPLES 10000u
#define CHANNELS 2u
#define RATE 48000u
// the bytes of a sample in both channels with no code
#define SAMPLE_BYTES 4u

// the reader of the bits of a frame
typedef struct
{
    const unsigned char *from;
    unsigned long long at;
} Bits;

static short s_samples[SAMPLES * CHANNELS];
static int s_lanes[CHANNELS][FLAC_BLOCK];
static _Alignas(16) unsigned char s_cell[FLAC_CELL];
static unsigned char s_frame[FLAC_FRAME];

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// a number that looks like chance, from its place alone
static unsigned int chance(unsigned int at)
{
    unsigned int value = (at * 2654435769u) + 12345u;
    value ^= value >> 15u;
    value *= 2246822519u;
    value ^= value >> 13u;
    return value;
}

static int level(unsigned int at, unsigned int channel)
{
    (void)at;
    return (channel == 0u) ? -1234 : 32767;
}

// a smooth wave of parabolas, which is a bit lower in the second channel
static int wave(unsigned int at, unsigned int channel)
{
    const int place = (int)(at % 200u);
    const int half = place % 100;
    const int high = half * (100 - half) * ((place < 100) ? 6 : -6);
    return (channel == 0u) ? high : (high - (high / 8));
}

static int same(unsigned int at, unsigned int channel)
{
    (void)channel;
    return wave(at, 0u);
}

static int noise(unsigned int at, unsigned int channel)
{
    // the low 16 bits less the half of their range
    return (int)(chance((at * 2u) + channel) & 0xffffu) - 32768;
}

static int jumps(unsigned int at, unsigned int channel)
{
    // the widest steps that 16 bits have, against each other in the two channels
    return (((at + channel) & 1u) != 0u) ? 32767 : -32768;
}

static int clicks(unsigned int at, unsigned int channel)
{
    return ((at % 997u) == (channel * 100u)) ? 30000 : ((int)(chance(at) & 3u) - 1);
}

static void sound_put(int (*value)(unsigned int at, unsigned int channel))
{
    for (unsigned int at = 0u; at < (SAMPLES * CHANNELS); at += 1u)
    {
        // each sound stays inside 16 bits
        s_samples[at] = (short)value(at / CHANNELS, at % CHANNELS);
    }
}

static unsigned long long bits_read(Bits *bits, unsigned int count)
{
    unsigned long long value = 0ULL;
    for (unsigned int bit = 0u; bit < count; bit += 1u)
    {
        value = (value << 1u) | ((bits->from[bits->at / 8u] >> (7u - (bits->at % 8u))) & 1u);
        bits->at += 1ULL;
    }
    return value;
}

static int signed_read(Bits *bits, unsigned int count)
{
    const long long value = (long long)bits_read(bits, count);
    // a sample has 17 bits at most
    return (int)((value >= (1LL << (count - 1u))) ? (value - (1LL << count)) : value);
}

// the CRC of `bytes` bytes, a bit a step, with the polynomial `poly` of `width` bits
static unsigned int crc_of(const unsigned char *data, unsigned long long bytes, unsigned int poly, unsigned int width)
{
    unsigned int crc = 0u;
    for (unsigned long long bit = 0ULL; bit < (bytes * 8ULL); bit += 1ULL)
    {
        const unsigned int in = (data[bit / 8ULL] >> (7u - (bit % 8ULL))) & 1u;
        const unsigned int out = ((crc >> (width - 1u)) & 1u) ^ in;
        crc = ((crc << 1u) & ((1u << width) - 1u)) ^ ((out != 0u) ? poly : 0u);
    }
    return crc;
}

// the value that the fixed predictor of `order` guesses from the samples before `sample`
static int guessed(const int *sample, unsigned int order)
{
    static const int s_parts[5][4] = {{0, 0, 0, 0}, {1, 0, 0, 0}, {2, -1, 0, 0}, {3, -3, 1, 0}, {4, -6, 4, -1}};
    int guess = 0;
    for (unsigned int back = 0u; back < order; back += 1u)
    {
        guess += s_parts[order][back] * sample[-1 - (int)back];
    }
    return guess;
}

// the partitions of the `count` samples of `lane`, whose first `order` ones are there
static void rest_read(Bits *bits, int *lane, unsigned int count, unsigned int order)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, bits_read(bits, 2u));
    const unsigned int power = (unsigned int)bits_read(bits, 4u);
    const unsigned int size = count >> power;
    TEST_ASSERT_LESS_OR_EQUAL_UINT(8u, power);
    TEST_ASSERT_EQUAL_UINT(count, size << power);
    TEST_ASSERT_GREATER_THAN_UINT(order, size);
    unsigned int rice = 0u;
    for (unsigned int at = order; at < count; at += 1u)
    {
        if ((at == order) || ((at % size) == 0u))
        {
            rice = (unsigned int)bits_read(bits, 4u);
        }
        unsigned int folded = 0u;
        while (bits_read(bits, 1u) == 0ULL)
        {
            folded += 1u;
            // no number of a frame has more zeros than the frame has bits
            TEST_ASSERT_LESS_THAN_UINT64(8ULL * FLAC_FRAME, bits->at);
        }
        folded = (folded << rice) | (unsigned int)bits_read(bits, rice);
        // the half of a number of 32 bits fits an int
        const int rest = ((folded & 1u) != 0u) ? (-(int)(folded >> 1u) - 1) : (int)(folded >> 1u);
        lane[at] = guessed(&lane[at], order) + rest;
    }
}

// the subframe of `count` samples of `depth` bits into `lane`
static void subframe_read(Bits *bits, int *lane, unsigned int count, unsigned int depth)
{
    const unsigned int kind = (unsigned int)(bits_read(bits, 8u) >> 1u);
    if (kind == 0u)
    {
        const int value = signed_read(bits, depth);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            lane[at] = value;
        }
        return;
    }
    TEST_ASSERT_TRUE((kind == 1u) || ((kind >= 8u) && (kind <= 12u)));
    const unsigned int whole = (kind == 1u) ? count : (kind - 8u);
    for (unsigned int at = 0u; at < whole; at += 1u)
    {
        lane[at] = signed_read(bits, depth);
    }
    if (kind != 1u)
    {
        rest_read(bits, lane, count, whole);
    }
}

// the number of a frame, in its code of 1 to 6 bytes
static unsigned int number_read(Bits *bits)
{
    unsigned int ones = 0u;
    while (bits_read(bits, 1u) != 0ULL)
    {
        ones += 1u;
    }
    TEST_ASSERT_TRUE((ones != 1u) && (ones <= 6u));
    unsigned long long number = bits_read(bits, 7u - ones);
    for (unsigned int left = (ones != 0u) ? (ones - 1u) : 0u; left != 0u; left -= 1u)
    {
        TEST_ASSERT_EQUAL_UINT64(2ULL, bits_read(bits, 2u));
        number = (number << 6u) | bits_read(bits, 6u);
    }
    // a number of a frame has 31 bits at most
    return (unsigned int)number;
}

// the frame `frame` of `bytes` bytes at s_frame read, against the `count` samples from `from` on
static void frame_checked(unsigned long long bytes, unsigned int frame, unsigned int from, unsigned int count)
{
    Bits bits = {.from = s_frame};
    TEST_ASSERT_EQUAL_UINT64(0xfff8ULL, bits_read(&bits, 16u));
    const unsigned int size_code = (unsigned int)bits_read(&bits, 4u);
    TEST_ASSERT_EQUAL_UINT64(10ULL, bits_read(&bits, 4u));
    const unsigned int pair = (unsigned int)bits_read(&bits, 4u);
    TEST_ASSERT_EQUAL_UINT64(8ULL, bits_read(&bits, 4u));
    TEST_ASSERT_EQUAL_UINT(frame, number_read(&bits));
    TEST_ASSERT_EQUAL_UINT((count == FLAC_BLOCK) ? 12u : 7u, size_code);
    TEST_ASSERT_EQUAL_UINT(count, (size_code == 12u) ? 4096u : ((unsigned int)bits_read(&bits, 16u) + 1u));
    const unsigned int head = crc_of(s_frame, bits.at / 8ULL, 0x07u, 8u);
    TEST_ASSERT_EQUAL_UINT64(head, bits_read(&bits, 8u));
    // the difference stands first in the code 9, and second in the codes 8 and 10
    subframe_read(&bits, s_lanes[0], count, (pair == 9u) ? 17u : 16u);
    subframe_read(&bits, s_lanes[1], count, ((pair == 8u) || (pair == 10u)) ? 17u : 16u);
    bits.at = (bits.at + 7ULL) & ~7ULL;
    TEST_ASSERT_EQUAL_UINT64(bytes - 2ULL, bits.at / 8ULL);
    TEST_ASSERT_EQUAL_UINT64(crc_of(s_frame, bytes - 2ULL, 0x8005u, 16u), bits_read(&bits, 16u));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int one = s_lanes[0][at];
        const int two = s_lanes[1][at];
        const int middle = (one * 2) + (two & 1);
        const int left = (pair == 9u) ? (one + two) : ((pair == 10u) ? ((middle + two) / 2) : one);
        const int right = (pair == 8u) ? (one - two) : ((pair == 10u) ? ((middle - two) / 2) : two);
        TEST_ASSERT_EQUAL_INT(s_samples[CHANNELS * (from + at)], left);
        TEST_ASSERT_EQUAL_INT(s_samples[(CHANNELS * (from + at)) + 1u], right);
    }
}

// each frame of the first `count` samples written with numbers from `first` on, and read again. The answer is the sum
// of their bytes
static unsigned long long sound_checked(unsigned int count, unsigned int first)
{
    unsigned long long sum = 0ULL;
    for (unsigned int from = 0u; from < count; from += FLAC_BLOCK)
    {
        const unsigned int run = ((count - from) < FLAC_BLOCK) ? (count - from) : FLAC_BLOCK;
        const unsigned int frame = first + (from / FLAC_BLOCK);
        unsigned long long size = 0ULL;
        TEST_ASSERT_EQUAL_UINT(FLAC_WRITTEN,
                               EMBED_CALL(formats_flac.frame, FlacCfg, .rate = RATE,
                                          .samples = &s_samples[CHANNELS * from], .count = run, .frame = frame,
                                          .cell = s_cell, .out = s_frame, .room = FLAC_FRAME, .size_out = &size));
        frame_checked(size, frame, from, run);
        sum += size;
    }
    return sum;
}

// the bytes of a whole sound for each 100 bytes with no code
static unsigned int part_of(int (*value)(unsigned int at, unsigned int channel))
{
    sound_put(value);
    // the part is near 100 at most
    return (unsigned int)((sound_checked(SAMPLES, 0u) * 100ULL) / ((unsigned long long)SAMPLES * SAMPLE_BYTES));
}

void test_a_sound_comes_back_with_each_sample_and_takes_fewer_bytes(void)
{
    TEST_ASSERT_LESS_OR_EQUAL_UINT(1u, part_of(level));
    const unsigned int two = part_of(wave);
    const unsigned int one = part_of(same);
    TEST_ASSERT_LESS_THAN_UINT(60u, two);
    // two equal channels cost no more than one
    TEST_ASSERT_LESS_THAN_UINT(two, one);
    TEST_ASSERT_LESS_THAN_UINT(30u, part_of(clicks));
}

void test_a_sound_with_no_order_stays_near_its_own_size(void)
{
    TEST_ASSERT_LESS_OR_EQUAL_UINT(101u, part_of(noise));
    TEST_ASSERT_LESS_OR_EQUAL_UINT(101u, part_of(jumps));
}

void test_a_short_frame_has_each_sample(void)
{
    // counts that have few partitions or none
    static const unsigned int s_counts[] = {1u, 2u, 3u, 4u, 5u, 7u, 16u, 100u, 256u, 4095u};
    static int (*const s_sounds[])(unsigned int at, unsigned int channel) = {level, wave, same, noise, jumps, clicks};
    for (unsigned int sound = 0u; sound < (EMBED_SIZEOF(s_sounds) / EMBED_SIZEOF(s_sounds[0])); sound += 1u)
    {
        sound_put(s_sounds[sound]);
        for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_counts) / EMBED_SIZEOF(s_counts[0])); at += 1u)
        {
            (void)sound_checked(s_counts[at], 0u);
        }
    }
}

void test_a_frame_has_its_number(void)
{
    // the first and the last number of each count of bytes
    static const unsigned int s_numbers[] = {0x7fu,     0x80u,     0x7ffu,     0x800u,     0xffffu,    0x10000u,
                                             0x1fffffu, 0x200000u, 0x3ffffffu, 0x4000000u, 0x7fffffffu};
    sound_put(wave);
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_numbers) / EMBED_SIZEOF(s_numbers[0])); at += 1u)
    {
        (void)sound_checked(64u, s_numbers[at]);
    }
}

void test_a_frame_has_its_rate(void)
{
    unsigned long long size = 0ULL;
    FlacCfg call = {.rate = 44100u,
                    .samples = s_samples,
                    .count = FLAC_BLOCK,
                    .cell = s_cell,
                    .out = s_frame,
                    .room = FLAC_FRAME,
                    .size_out = &size};
    sound_put(wave);
    TEST_ASSERT_EQUAL_UINT(FLAC_WRITTEN, formats_flac.frame(&call));
    TEST_ASSERT_EQUAL_HEX8(0xc9u, s_frame[2]);
    // a rate with no code of its own stands after the number of the frame
    call.rate = 22050u;
    TEST_ASSERT_EQUAL_UINT(FLAC_WRITTEN, formats_flac.frame(&call));
    TEST_ASSERT_EQUAL_HEX8(0xcdu, s_frame[2]);
    TEST_ASSERT_EQUAL_UINT(22050u, ((unsigned int)s_frame[5] << 8u) | s_frame[6]);
}

void test_the_setup_describes_the_sound(void)
{
    unsigned char setup[FLAC_SETUP];
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_UINT(FLAC_WRITTEN, EMBED_CALL(formats_flac.setup, FlacCfg, .rate = RATE, .total = 0x123456789ULL,
                                                    .out = setup, .room = FLAC_SETUP, .size_out = &size));
    TEST_ASSERT_EQUAL_UINT64(FLAC_SETUP, size);
    Bits bits = {.from = setup};
    // the last block of metadata, of the kind 0 and of 34 bytes
    TEST_ASSERT_EQUAL_HEX64(0x80000022ULL, bits_read(&bits, 32u));
    TEST_ASSERT_EQUAL_UINT64(FLAC_BLOCK, bits_read(&bits, 16u));
    TEST_ASSERT_EQUAL_UINT64(FLAC_BLOCK, bits_read(&bits, 16u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, bits_read(&bits, 48u));
    TEST_ASSERT_EQUAL_UINT64(RATE, bits_read(&bits, 20u));
    TEST_ASSERT_EQUAL_UINT64(CHANNELS - 1u, bits_read(&bits, 3u));
    TEST_ASSERT_EQUAL_UINT64(15ULL, bits_read(&bits, 5u));
    TEST_ASSERT_EQUAL_HEX64(0x123456789ULL, bits_read(&bits, 36u));
}

void test_a_value_outside_its_range_and_a_small_room_refuse(void)
{
    unsigned long long size = 7ULL;
    const FlacCfg call = {.rate = RATE,
                          .total = 1ULL,
                          .samples = s_samples,
                          .count = 1u,
                          .cell = s_cell,
                          .out = s_frame,
                          .room = FLAC_FRAME,
                          .size_out = &size};
    FlacCfg wrong = call;
    wrong.rate = 0u;
    TEST_ASSERT_EQUAL_UINT(FLAC_RANGE, formats_flac.setup(&wrong));
    TEST_ASSERT_EQUAL_UINT(FLAC_RANGE, formats_flac.frame(&wrong));
    wrong = call;
    wrong.rate = FLAC_RATE + 1u;
    TEST_ASSERT_EQUAL_UINT(FLAC_RANGE, formats_flac.setup(&wrong));
    TEST_ASSERT_EQUAL_UINT(FLAC_RANGE, formats_flac.frame(&wrong));
    wrong = call;
    wrong.total = 1ULL << 36u;
    TEST_ASSERT_EQUAL_UINT(FLAC_RANGE, formats_flac.setup(&wrong));
    wrong = call;
    wrong.count = 0u;
    TEST_ASSERT_EQUAL_UINT(FLAC_RANGE, formats_flac.frame(&wrong));
    wrong.count = FLAC_BLOCK + 1u;
    TEST_ASSERT_EQUAL_UINT(FLAC_RANGE, formats_flac.frame(&wrong));
    wrong = call;
    wrong.frame = 1u << 31u;
    TEST_ASSERT_EQUAL_UINT(FLAC_RANGE, formats_flac.frame(&wrong));
    wrong = call;
    wrong.room = FLAC_SETUP - 1u;
    TEST_ASSERT_EQUAL_UINT(FLAC_LARGE, formats_flac.setup(&wrong));
    wrong.room = FLAC_FRAME - 1u;
    TEST_ASSERT_EQUAL_UINT(FLAC_LARGE, formats_flac.frame(&wrong));
    TEST_ASSERT_EQUAL_UINT64(7ULL, size);
}

void test_a_sound_past_what_the_head_counts_has_no_head(void)
{
    static const FlacCfg s_wrong[4] = {{.rate = 0u, .total = 1ULL},
                                       {.rate = FLAC_RATE + 1u, .total = 1ULL},
                                       {.rate = 48000u, .total = 0ULL},
                                       {.rate = 48000u, .total = 1ULL << 36u}};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        FlacCfg sound = s_wrong[at];
        sound.out = s_frame;
        sound.room = sizeof(s_frame);
        TEST_ASSERT_EQUAL_UINT(FLAC_RANGE, flac_setup(&sound));
    }
}
