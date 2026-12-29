// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_ac3.c: the cases of the sources, named below.
// Each function of the sources gets a case that shows what it does. The sources:
// includes/formats/ac3/ac3.c
// includes/formats/ac3/ac3_allocate.c
// The suite leaves whole streams in ac3_files, and an AVI file with such a sound. The samples of each stream stand
// beside it, for another reader
#include "formats/ac3/ac3.h"
#include "formats/ac3/ac3_internal.h"
#include "formats/avi/avi.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/owners.h"
#include "platform/platform.h"
#include "platform/platform_pool.h"
#include "utils/test/support/suite.h"

#define CHANNELS 2u
#define FRAMES 24u
#define SAMPLES (FRAMES * AC3_SAMPLES)
#define STREAM_BYTES (FRAMES * AC3_FRAME)
// the polynomial of the check sums without the highest power
#define POLYNOMIAL 0x8005u
// the sides of the video of the AVI file, and the bytes of its frame
#define SIDE 16u
#define IMAGE_BYTES (4u * SIDE * SIDE)

static short s_samples[SAMPLES * CHANNELS];
static unsigned char s_stream[STREAM_BYTES];
static unsigned char s_file[STREAM_BYTES + (FRAMES * (IMAGE_BYTES + 64u)) + 1024u];
static void *s_cell;

void setUp(void)
{
    cli_unity_begun();
    s_cell =
        g_platform_guard->temporary_buf_alloc((embed_word)formats_ac3.bytes(&(Ac3Cfg){.rate = 0u}), g_checks_owner);
    TEST_ASSERT_NOT_NULL(s_cell);
}

void tearDown(void)
{
    g_platform_guard->buf_release(s_cell, g_checks_owner);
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

// Two tones, each a turn of a point by a small angle for each sample. The second channel has a part of the first one
static void tones_put(void)
{
    // the cosines and the sines of the two angles
    static const float s_turns[2][2] = {{0.998027f, 0.062791f}, {0.968583f, 0.248690f}};
    float points[2][2] = {{0.4f, 0.0f}, {0.2f, 0.0f}};
    for (unsigned int at = 0u; at < SAMPLES; at += 1u)
    {
        for (unsigned int tone = 0u; tone < 2u; tone += 1u)
        {
            const float across = points[tone][0];
            points[tone][0] = (across * s_turns[tone][0]) - (points[tone][1] * s_turns[tone][1]);
            points[tone][1] = (across * s_turns[tone][1]) + (points[tone][1] * s_turns[tone][0]);
        }
        // both sums stay below 0.7
        s_samples[2u * at] = (short)((points[0][0] + points[1][0]) * 32767.0f);
        s_samples[(2u * at) + 1u] = (short)(((0.7f * points[0][0]) - (0.5f * points[1][1])) * 32767.0f);
    }
}

// soft noise, and a hard stroke in each 5000 samples, which falls away
static void strokes_put(void)
{
    for (unsigned int at = 0u; at < (SAMPLES * CHANNELS); at += 1u)
    {
        const unsigned int since = (at / CHANNELS) % 5000u;
        const int size = (since < 1024u) ? (int)(24000u - (since * 23u)) : 60;
        // the noise is -1 to 1, times the size
        s_samples[at] = (short)((((int)(chance(at) & 0xffffu) - 32768) * size) / 32768);
    }
}

static void silence_put(void)
{
    memor.set(&(MemoriaCfg){.dst = s_samples, .val = 0, .bytes = EMBED_SIZEOF(s_samples)});
}

// the sum of `bytes` bytes, a bit a step
static unsigned int sum_of(const unsigned char *data, unsigned int bytes)
{
    unsigned int sum = 0u;
    for (unsigned int bit = 0u; bit < (bytes * 8u); bit += 1u)
    {
        const unsigned int in = (data[bit / 8u] >> (7u - (bit % 8u))) & 1u;
        const unsigned int out = ((sum >> 15u) & 1u) ^ in;
        sum = ((sum << 1u) & 0xffffu) ^ (out * POLYNOMIAL);
    }
    return sum;
}

// one frame at `frame` of `bytes` bytes, with its sync word, its two check sums and its codes
static void frame_checked(const unsigned char *frame, unsigned int bytes, unsigned int rate, unsigned int kbits)
{
    TEST_ASSERT_EQUAL_HEX8(0x0bu, frame[0]);
    TEST_ASSERT_EQUAL_HEX8(0x77u, frame[1]);
    const unsigned int words = bytes / 2u;
    // the first sum covers five eighths of the frame, and the second one all of it
    TEST_ASSERT_EQUAL_HEX(0u, sum_of(&frame[2], (2u * ((words / 2u) + (words / 8u))) - 2u));
    TEST_ASSERT_EQUAL_HEX(0u, sum_of(&frame[2], bytes - 2u));
    TEST_ASSERT_EQUAL_UINT((rate == 48000u) ? 0u : ((rate == 44100u) ? 1u : 2u), frame[4] >> 6u);
    TEST_ASSERT_EQUAL_UINT(kbits, ac3_rates[(frame[4] & 63u) / 2u]);
    // the version 8 with a complete main sound, and then two channels
    TEST_ASSERT_EQUAL_HEX8(0x40u, frame[5]);
    TEST_ASSERT_EQUAL_UINT(2u, frame[6] >> 5u);
}

// the samples as a stream at s_stream. Each frame goes through frame_checked. The answer is the bytes of the stream,
// and `sizes` gets those of each frame
static unsigned int stream_put(unsigned int rate, unsigned int kbits, unsigned int *sizes)
{
    unsigned int at = 0u;
    TEST_ASSERT_EQUAL_UINT(AC3_WRITTEN,
                           EMBED_CALL(formats_ac3.begun, Ac3Cfg, .cell = s_cell, .rate = rate, .kbits = kbits));
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        unsigned long long size = 0ULL;
        TEST_ASSERT_EQUAL_UINT(
            AC3_WRITTEN, EMBED_CALL(formats_ac3.frame, Ac3Cfg, .cell = s_cell,
                                    .samples = &s_samples[(unsigned long long)frame * AC3_SAMPLES * CHANNELS],
                                    .count = AC3_SAMPLES, .out = &s_stream[at], .room = AC3_FRAME, .size_out = &size));
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(AC3_FRAME, size);
        // a frame has at most AC3_FRAME bytes
        sizes[frame] = (unsigned int)size;
        frame_checked(&s_stream[at], sizes[frame], rate, kbits);
        at += sizes[frame];
    }
    return at;
}

void test_each_rate_has_frames_of_its_size(void)
{
    static const unsigned int s_rates[3] = {48000u, 44100u, 32000u};
    unsigned int sizes[FRAMES];
    strokes_put();
    for (unsigned int which = 0u; which < 3u; which += 1u)
    {
        for (unsigned int code = 0u; code < AC3_RATES; code += 1u)
        {
            const unsigned int kbits = ac3_rates[code];
            if (kbits < AC3_KBITS_LEAST)
            {
                continue;
            }
            const unsigned int bytes = stream_put(s_rates[which], kbits, sizes);
            // the frames keep to the bits of a second, up to one word
            const unsigned long long whole = ((unsigned long long)kbits * 125ULL * SAMPLES) / s_rates[which];
            TEST_ASSERT_UINT64_WITHIN(2ULL, whole, bytes);
            TEST_ASSERT_LESS_OR_EQUAL_UINT(2u, (sizes[0] > sizes[1]) ? (sizes[0] - sizes[1]) : (sizes[1] - sizes[0]));
        }
    }
}

void test_silence_and_a_short_frame_fill_a_whole_frame(void)
{
    unsigned int sizes[FRAMES];
    silence_put();
    TEST_ASSERT_EQUAL_UINT(FRAMES * 768u, stream_put(48000u, 192u, sizes));
    // silence stands for the samples that a frame lacks
    static unsigned char s_short[AC3_FRAME];
    static unsigned char s_whole[AC3_FRAME];
    unsigned long long size = 0ULL;
    tones_put();
    Ac3Cfg call = {.cell = s_cell,
                   .rate = 48000u,
                   .kbits = 192u,
                   .samples = s_samples,
                   .count = 700u,
                   .out = s_short,
                   .room = AC3_FRAME,
                   .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(AC3_WRITTEN, formats_ac3.begun(&call));
    TEST_ASSERT_EQUAL_UINT(AC3_WRITTEN, formats_ac3.frame(&call));
    TEST_ASSERT_EQUAL_UINT64(768ULL, size);
    memor.set(&(MemoriaCfg){.dst = &s_samples[700u * CHANNELS], .val = 0, .bytes = 836u * CHANNELS * sizeof(short)});
    call.count = AC3_SAMPLES;
    call.out = s_whole;
    TEST_ASSERT_EQUAL_UINT(AC3_WRITTEN, formats_ac3.begun(&call));
    TEST_ASSERT_EQUAL_UINT(AC3_WRITTEN, formats_ac3.frame(&call));
    TEST_ASSERT_EQUAL_MEMORY(s_whole, s_short, 768u);
}

void test_the_quantizers_follow_the_exponents_and_the_offset(void)
{
    unsigned char exponents[AC3_LINES];
    unsigned char pointers[AC3_LINES];
    short mask[AC3_BANDS];
    for (unsigned int at = 0u; at < AC3_LINES; at += 1u)
    {
        // one loud line, and the others far below it
        exponents[at] = (at == 40u) ? 0u : 20u;
    }
    ac3_mask_made(exponents, 253u, 0u, mask);
    ac3_allocated(exponents, 253u, mask, 0u, pointers);
    for (unsigned int at = 0u; at < 253u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(0u, pointers[at]);
    }
    unsigned int before = 0u;
    for (unsigned int offset = 1u; offset < AC3_OFFSETS; offset += 73u)
    {
        ac3_allocated(exponents, 253u, mask, offset, pointers);
        // a greater offset gives no line fewer bits, and the loud line has the most of them
        TEST_ASSERT_GREATER_OR_EQUAL_UINT(before, pointers[40]);
        TEST_ASSERT_GREATER_OR_EQUAL_UINT(pointers[200], pointers[40]);
        before = pointers[40];
    }
    TEST_ASSERT_EQUAL_UINT(15u, before);
}

// the samples and their stream left at the two paths
static void stream_left(unsigned int rate, unsigned int kbits, const char *path, const char *samples)
{
    unsigned int sizes[FRAMES];
    const unsigned int bytes = stream_put(rate, kbits, sizes);
    (void)platform_folder_made("ac3_files");
    TEST_ASSERT_TRUE(platform_file_written(path, s_stream, bytes));
    TEST_ASSERT_TRUE(platform_file_written(samples, s_samples, EMBED_SIZEOF(s_samples)));
}

void test_whole_streams_go_into_files(void)
{
    tones_put();
    stream_left(48000u, 192u, "ac3_files/tones_48000_192.ac3", "ac3_files/tones_48000_192.pcm");
    stream_left(44100u, 96u, "ac3_files/tones_44100_96.ac3", "ac3_files/tones_44100_96.pcm");
    stream_left(32000u, 640u, "ac3_files/tones_32000_640.ac3", "ac3_files/tones_32000_640.pcm");
    strokes_put();
    stream_left(48000u, 640u, "ac3_files/strokes_48000_640.ac3", "ac3_files/strokes_48000_640.pcm");
    stream_left(44100u, 256u, "ac3_files/strokes_44100_256.ac3", "ac3_files/strokes_44100_256.pcm");
}

void test_an_avi_file_takes_the_stream_as_its_sound(void)
{
    unsigned int sounds[FRAMES];
    unsigned int images[FRAMES];
    unsigned long long size = 0ULL;
    tones_put();
    const unsigned int bytes = stream_put(48000u, 192u, sounds);
    // the last image has no sound of its own
    sounds[FRAMES - 2u] += sounds[FRAMES - 1u];
    sounds[FRAMES - 1u] = 0u;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        images[frame] = IMAGE_BYTES;
    }
    AviCfg call = {.width = SIDE,
                   .height = SIDE,
                   .rate = 25u,
                   .encoding = AVI_RAW,
                   .frames = FRAMES,
                   .sizes = images,
                   .sounds = sounds,
                   .sound_rate = 48000u,
                   .sound_kind = AVI_SOUND_AC3,
                   .sound_second = 24000u,
                   .out = s_file,
                   .room = EMBED_SIZEOF(s_file),
                   .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.head(&call));
    TEST_ASSERT_EQUAL_UINT64(AVI_HEAD_BYTES + AVI_AC3_HEAD_BYTES, size);
    unsigned long long at = size;
    unsigned int from = 0u;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        for (unsigned int part = 0u; part < ((sounds[frame] != 0u) ? 2u : 1u); part += 1u)
        {
            call.out = &s_file[at];
            call.room = EMBED_SIZEOF(s_file) - at;
            call.sound = (part != 0u) ? 1 : 0;
            call.bytes = (part != 0u) ? sounds[frame] : IMAGE_BYTES;
            if (part != 0u)
            {
                memor.cpy(&(MemoriaCfg){
                    .dst = &s_file[at + AVI_CHUNK_BYTES], .src = &s_stream[from], .bytes = sounds[frame]});
                from += sounds[frame];
            }
            else
            {
                // a gray that grows with the frames
                memor.set(&(MemoriaCfg){
                    .dst = &s_file[at + AVI_CHUNK_BYTES], .val = (int)(frame * 10u), .bytes = IMAGE_BYTES});
            }
            TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.frame(&call));
            at += size;
        }
    }
    TEST_ASSERT_EQUAL_UINT(bytes, from);
    call.out = &s_file[at];
    call.room = EMBED_SIZEOF(s_file) - at;
    TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.end(&call));
    // the index has a row for each image and for each chunk of sound
    TEST_ASSERT_EQUAL_UINT64(AVI_CHUNK_BYTES + (AVI_INDEX_BYTES * ((2ULL * FRAMES) - 1ULL)), size);
    (void)platform_folder_made("ac3_files");
    TEST_ASSERT_TRUE(platform_file_written("ac3_files/sound.avi", s_file, at + size));
    TEST_ASSERT_TRUE(platform_file_written("ac3_files/sound.ac3", s_stream, bytes));
}

void test_a_value_outside_its_range_and_a_small_room_refuse(void)
{
    unsigned long long size = 7ULL;
    const Ac3Cfg call = {.cell = s_cell,
                         .rate = 48000u,
                         .kbits = 192u,
                         .samples = s_samples,
                         .count = AC3_SAMPLES,
                         .out = s_stream,
                         .room = AC3_FRAME,
                         .size_out = &size};
    static const unsigned int s_wrong_rates[3] = {0u, 22050u, 96000u};
    static const unsigned int s_wrong_kbits[3] = {0u, 80u, 200u};
    Ac3Cfg wrong = call;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        wrong = call;
        wrong.rate = s_wrong_rates[at];
        TEST_ASSERT_EQUAL_UINT(AC3_RANGE, formats_ac3.begun(&wrong));
        wrong = call;
        wrong.kbits = s_wrong_kbits[at];
        TEST_ASSERT_EQUAL_UINT(AC3_RANGE, formats_ac3.begun(&wrong));
    }
    TEST_ASSERT_EQUAL_UINT(AC3_WRITTEN, formats_ac3.begun(&call));
    wrong = call;
    wrong.count = AC3_SAMPLES + 1u;
    TEST_ASSERT_EQUAL_UINT(AC3_RANGE, formats_ac3.frame(&wrong));
    wrong = call;
    wrong.room = AC3_FRAME - 1u;
    TEST_ASSERT_EQUAL_UINT(AC3_LARGE, formats_ac3.frame(&wrong));
    TEST_ASSERT_EQUAL_UINT64(7ULL, size);
}
