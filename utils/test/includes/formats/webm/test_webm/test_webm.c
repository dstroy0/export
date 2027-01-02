// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_webm.c: the cases of the sources, named below.
// Each function of the sources gets a case that shows what it does. The sources:
// includes/formats/webm/webm.c
// includes/formats/vp8/vp8_video.c
// includes/formats/vp8/vp8_motion.c
// includes/formats/ogg/vorbis_write.c
// includes/formats/ogg/vorbis_write_setup.c
//
// The sum of the video is the CRC-32 of frames that the decoder of ffmpeg reads to the planes of the writer, byte for
// byte. The writer of a video works in whole numbers, and thus the sum is the same on each system
#include "base/arith/arith.h"
#include "codecs/zip/zip.h"
#include "formats/ogg/vorbis_internal.h"
#include "formats/ogg/vorbis_write.h"
#include "formats/vp8/vp8_write.h"
#include "formats/webm/webm.h"
#include "platform/owners.h"
#include "platform/platform_pool.h"
#include "utils/test/support/suite.h"

#define WIDTH 278u
#define HEIGHT 155u
#define PIXELS (WIDTH * HEIGHT)
#define FILE_BYTES (1u << 20u)
#define VIDEO_SUM 0x43c82e25u
#define MOVES_SUM 0x549ee009u
#define MOVES_FRAMES 6u
#define RATE 44100u
#define COUNT 22050u

static Color s_pixels[PIXELS];
static unsigned char s_file[FILE_BYTES];
static embed_i16 s_samples[COUNT];
static float s_back[COUNT + 4096u];

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// squares of colors that a frame draws anew, with the ones of the frame before in one half
static void squares_drawn(unsigned int frame)
{
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const unsigned int square = (((at / WIDTH) / 5u) * 97u) + ((at % WIDTH) / 7u);
        const unsigned int turn = ((at % WIDTH) < (WIDTH / 2u)) ? (frame / 2u) : frame;
        unsigned int value = (square + (turn * 7919u) + 1u) * 2654435761u;
        value ^= value >> 15u;
        s_pixels[at] = 0xff000000u | ((value * 2246822519u) >> 8u);
    }
}

// a cell of `bytes` bytes for a case
static void *cell_taken(unsigned long long bytes)
{
    void *const cell = g_platform_guard->temporary_buf_alloc((embed_word)bytes, g_checks_owner);
    TEST_ASSERT_NOT_NULL(cell);
    return cell;
}

void test_the_frames_of_a_video_have_the_sum_that_a_decoder_reads(void)
{
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    unsigned long long size = 0ULL;
    Vp8Cfg video = {.width = WIDTH,
                    .height = HEIGHT,
                    .quality = 40u,
                    .effort = 5u,
                    .raster = &raster,
                    .size_out = &size,
                    .owner = g_checks_owner};
    video.video = cell_taken(vp8_video_bytes(&video));
    TEST_ASSERT_EQUAL_UINT(VP8_WRITTEN, vp8_video_begun(&video));
    unsigned long long at = 0ULL;
    for (unsigned int frame = 0u; frame < 4u; frame += 1u)
    {
        squares_drawn(frame);
        video.key = (frame == 0u) ? 1u : 0u;
        video.out = &s_file[at];
        video.room = FILE_BYTES - at;
        TEST_ASSERT_EQUAL_UINT(VP8_WRITTEN, vp8_video_frame(&video));
        at += size;
    }
    g_platform_guard->buf_release(video.video, g_checks_owner);
    TEST_ASSERT_EQUAL_UINT64(VIDEO_SUM, zip_crc32(s_file, at));
}

// The value 0 to 255 of a soft pattern at `x`, `y`. The corners of each square of 8 pixels have values of their own,
// and the pixels between them go from one to the next
static unsigned int soft_at(unsigned int x, unsigned int y, unsigned int seed)
{
    unsigned int corners[4];
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        unsigned int value = ((x / 8u) + (corner & 1u) + (((y / 8u) + (corner >> 1u)) * 977u) + seed) * 2654435761u;
        value ^= value >> 15u;
        corners[corner] = (value * 2246822519u) >> 24u;
    }
    const unsigned int across = x % 8u;
    const unsigned int down = y % 8u;
    const unsigned int above = (corners[0] * (8u - across)) + (corners[1] * across);
    const unsigned int below = (corners[2] * (8u - across)) + (corners[3] * across);
    return ((above * (8u - down)) + (below * down)) / 64u;
}

// the soft pattern, where each macroblock went its own one of four ways for `frame` frames
static void moves_drawn(unsigned int frame)
{
    static const int s_moves[4][2] = {{3, 1}, {-2, 5}, {-6, -4}, {7, -3}};
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const unsigned int x = at % WIDTH;
        const unsigned int y = at / WIDTH;
        const unsigned int macro = (((x / 16u) + ((y / 16u) * 31u) + 5u) * 2654435761u) >> 30u;
        // the pattern starts 256 pixels before the frame, and no macroblock goes that far
        const unsigned int from_x = (unsigned int)((int)(x + 256u) + (s_moves[macro][0] * (int)frame));
        const unsigned int from_y = (unsigned int)((int)(y + 256u) + (s_moves[macro][1] * (int)frame));
        s_pixels[at] =
            RGBA(soft_at(from_x, from_y, 1u), soft_at(from_x, from_y, 5000u), soft_at(from_x, from_y, 90000u), 255u);
    }
}

// `value` in `size` bytes at `to`, the low byte first
static void low_first(unsigned char *to, unsigned long long value, unsigned int size)
{
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        to[at] = (unsigned char)((value >> (8u * at)) & 255u);
    }
}

// each plane of the frame that a decoder has now, its rows of the picture alone, after `at` in `planes`
static unsigned long long planes_put(const Vp8Work *work, unsigned char *planes, unsigned long long at)
{
    for (unsigned int plane = 0u; plane < 3u; plane += 1u)
    {
        const unsigned int width = (plane == 0u) ? WIDTH : ((WIDTH + 1u) / 2u);
        const unsigned int height = (plane == 0u) ? HEIGHT : ((HEIGHT + 1u) / 2u);
        for (unsigned int row = 0u; row < height; row += 1u)
        {
            memor.cpy(
                &(MemoriaCfg){.dst = &planes[at],
                              .src = work->last[plane].pixels + ((unsigned long long)row * work->last[plane].stride),
                              .bytes = width});
            at += width;
        }
    }
    return at;
}

void test_a_video_whose_parts_go_four_ways_has_the_sum_that_a_decoder_reads(void)
{
    static unsigned char s_planes[MOVES_FRAMES * PIXELS * 2u];
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    unsigned long long size = 0ULL;
    Vp8Cfg video = {.width = WIDTH,
                    .height = HEIGHT,
                    .quality = 60u,
                    .effort = VP8_EFFORT_MOST,
                    .raster = &raster,
                    .size_out = &size,
                    .owner = g_checks_owner};
    video.video = cell_taken(vp8_video_bytes(&video));
    TEST_ASSERT_EQUAL_UINT(VP8_WRITTEN, vp8_video_begun(&video));
    // the head of an IVF file, which a decoder reads
    memor.set(&(MemoriaCfg){.dst = s_file, .val = 0, .bytes = 32u});
    memor.cpy(&(MemoriaCfg){.dst = s_file, .src = "DKIF", .bytes = 4u});
    low_first(&s_file[6], 32ULL, 2u);
    memor.cpy(&(MemoriaCfg){.dst = &s_file[8], .src = "VP80", .bytes = 4u});
    low_first(&s_file[12], WIDTH, 2u);
    low_first(&s_file[14], HEIGHT, 2u);
    low_first(&s_file[16], 30ULL, 4u);
    low_first(&s_file[20], 1ULL, 4u);
    low_first(&s_file[24], MOVES_FRAMES, 4u);
    unsigned long long at = 32ULL;
    unsigned long long planes = 0ULL;
    for (unsigned int frame = 0u; frame < MOVES_FRAMES; frame += 1u)
    {
        moves_drawn(frame);
        video.key = (frame == 0u) ? 1u : 0u;
        video.out = &s_file[at + 12ULL];
        video.room = FILE_BYTES - at - 12ULL;
        TEST_ASSERT_EQUAL_UINT(VP8_WRITTEN, vp8_video_frame(&video));
        low_first(&s_file[at], size, 4u);
        low_first(&s_file[at + 4ULL], frame, 8u);
        at += 12ULL + size;
        // the cell of a video has the work at its start
        planes = planes_put((const Vp8Work *)video.video, s_planes, planes);
    }
    g_platform_guard->buf_release(video.video, g_checks_owner);
    TEST_ASSERT_TRUE(platform_file_written("vp8_moves.ivf", s_file, at));
    TEST_ASSERT_TRUE(platform_file_written("vp8_moves.yuv", s_planes, planes));
    TEST_ASSERT_EQUAL_HEX32(MOVES_SUM, zip_crc32(s_file, at));
}

void test_a_frame_that_does_not_change_takes_few_bytes(void)
{
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    unsigned long long size = 0ULL;
    Vp8Cfg video = {.width = WIDTH,
                    .height = HEIGHT,
                    .quality = 75u,
                    .effort = 4u,
                    .raster = &raster,
                    .key = 1u,
                    .out = s_file,
                    .room = FILE_BYTES,
                    .size_out = &size,
                    .owner = g_checks_owner};
    video.video = cell_taken(vp8_video_bytes(&video));
    TEST_ASSERT_EQUAL_UINT(VP8_WRITTEN, vp8_video_begun(&video));
    // clear pixels take no bits, whatever their colors are
    memor.set(&(MemoriaCfg){.dst = s_pixels, .val = 0, .bytes = sizeof(s_pixels)});
    TEST_ASSERT_EQUAL_UINT(VP8_WRITTEN, vp8_video_frame(&video));
    TEST_ASSERT_TRUE(size < 200ULL);
    video.key = 0u;
    TEST_ASSERT_EQUAL_UINT(VP8_WRITTEN, vp8_video_frame(&video));
    TEST_ASSERT_TRUE(size < 60ULL);
    const Raster other = {.width = WIDTH - 1u, .height = HEIGHT, .pixels = s_pixels};
    video.raster = &other;
    TEST_ASSERT_EQUAL_UINT(VP8_RANGE, vp8_video_frame(&video));
    g_platform_guard->buf_release(video.video, g_checks_owner);
}

void test_a_tone_comes_back_near_what_it_was(void)
{
    static unsigned char s_head[VORBIS_WRITE_HEAD];
    static unsigned char s_packet[VORBIS_WRITE_PACKET];
    unsigned int packets[3] = {0u, 0u, 0u};
    unsigned long long size = 0ULL;
    unsigned long long time = 0ULL;
    VorbisWriteCfg stream = {.rate = RATE,
                             .channels = 1u,
                             .quality = 6u,
                             .packets = packets,
                             .out = s_head,
                             .room = sizeof(s_head),
                             .size_out = &size,
                             .time_out = &time};
    stream.cell = cell_taken(vorbis_write_bytes(&stream));
    TEST_ASSERT_EQUAL_UINT(VORBIS_WRITTEN, vorbis_write_begun(&stream));
    VorbisSetup *const setup = (VorbisSetup *)cell_taken(sizeof(VorbisSetup));
    const unsigned char *const third = s_head + packets[0] + packets[1];
    TEST_ASSERT_EQUAL_UINT(OGG_READ, vorbis_begun(s_head, packets[0], setup));
    TEST_ASSERT_EQUAL_UINT(OGG_READ, vorbis_setup_read(third, packets[2], setup));
    VorbisWork *const work = (VorbisWork *)cell_taken(sizeof(VorbisWork) + setup->tables);
    TEST_ASSERT_EQUAL_UINT(OGG_READ, vorbis_tables_made(third, packets[2], setup, work + 1));
    memor.set(&(MemoriaCfg){.dst = work, .val = 0, .bytes = sizeof(VorbisWork)});
    vorbis_work_begun(setup, work);
    for (unsigned int at = 0u; at < COUNT; at += 1u)
    {
        // a third of a full sample at 440 hertz
        s_samples[at] = (embed_i16)(10000.0 * arith_sin(6.283185307179586 * 440.0 * (double)at / (double)RATE));
    }
    unsigned int count = 0u;
    stream.out = s_packet;
    stream.room = sizeof(s_packet) - VORBIS_PAST;
    for (unsigned int from = 0u; from < COUNT; from += stream.count)
    {
        stream.samples = &s_samples[from];
        stream.count = ((COUNT - from) < 1000u) ? (COUNT - from) : 1000u;
        TEST_ASSERT_EQUAL_UINT(VORBIS_WRITTEN, vorbis_write_put(&stream));
        stream.ends = (from + stream.count) == COUNT;
        while (vorbis_write_packet(&stream) == VORBIS_WRITTEN)
        {
            TEST_ASSERT_EQUAL_UINT64(count, time);
            memor.set(&(MemoriaCfg){.dst = &s_packet[size], .val = 0, .bytes = VORBIS_PAST});
            VorbisBits bits = {.text = s_packet, .end = size * 8ULL};
            VorbisHead head;
            TEST_ASSERT_TRUE(vorbis_head_read(setup, &bits, &head) != 0);
            const unsigned int ended = vorbis_block_read(setup, work, &bits, &head);
            TEST_ASSERT_TRUE((count + ended) <= (COUNT + 4096u));
            memor.cpy(&(MemoriaCfg){.dst = &s_back[count], .src = work->lines[0], .bytes = ended * sizeof(float)});
            count += ended;
        }
    }
    g_platform_guard->buf_release(work, g_checks_owner);
    g_platform_guard->buf_release(setup, g_checks_owner);
    g_platform_guard->buf_release(stream.cell, g_checks_owner);
    TEST_ASSERT_TRUE(count >= COUNT);
    double sound = 0.0;
    double error = 0.0;
    for (unsigned int at = 0u; at < COUNT; at += 1u)
    {
        const double was = (double)s_samples[at] / 32768.0;
        const double apart = (double)s_back[at] - was;
        sound += was * was;
        error += apart * apart;
    }
    // 25 decibels
    TEST_ASSERT_TRUE(error < (sound / 316.0));
}

void test_a_stream_outside_its_range_is_a_refusal(void)
{
    static unsigned char s_head[VORBIS_WRITE_HEAD];
    unsigned int packets[3] = {0u, 0u, 0u};
    unsigned long long size = 0ULL;
    VorbisWriteCfg stream = {
        .rate = RATE, .channels = 3u, .packets = packets, .out = s_head, .room = sizeof(s_head), .size_out = &size};
    stream.cell = cell_taken(vorbis_write_bytes(&stream));
    TEST_ASSERT_EQUAL_UINT(VORBIS_RANGE, vorbis_write_begun(&stream));
    stream.channels = 2u;
    stream.room = 100ULL;
    TEST_ASSERT_EQUAL_UINT(VORBIS_LARGE, vorbis_write_begun(&stream));
    // a refusal writes no count
    TEST_ASSERT_EQUAL_UINT64(0ULL, size);
    stream.room = sizeof(s_head);
    TEST_ASSERT_EQUAL_UINT(VORBIS_WRITTEN, vorbis_write_begun(&stream));
    stream.count = VORBIS_WRITE_RUN + 1u;
    TEST_ASSERT_EQUAL_UINT(VORBIS_LARGE, vorbis_write_put(&stream));
    g_platform_guard->buf_release(stream.cell, g_checks_owner);
}

void test_the_head_of_a_file_has_the_same_size_at_the_end(void)
{
    static const unsigned char s_setup[5] = {2u, 1u, 1u, 7u, 7u};
    unsigned long long size = 0ULL;
    WebmCfg webm = {.width = 640u,
                    .height = 360u,
                    .alpha = 1u,
                    .sound_rate = RATE,
                    .channels = 2u,
                    .setup = s_setup,
                    .setup_bytes = 5u,
                    .out = s_file,
                    .room = FILE_BYTES,
                    .size_out = &size};
    const unsigned long long before = webm_head_bytes(&webm);
    webm.time = 1ULL << 40u;
    webm.file_bytes = 1ULL << 41u;
    webm.cues_place = 1ULL << 40u;
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_head(&webm));
    TEST_ASSERT_EQUAL_UINT64(before, size);
    static const unsigned char s_kind[4] = {0x1au, 0x45u, 0xdfu, 0xa3u};
    static const unsigned char s_segment[4] = {0x18u, 0x53u, 0x80u, 0x67u};
    TEST_ASSERT_EQUAL_MEMORY(s_kind, s_file, 4u);
    TEST_ASSERT_EQUAL_MEMORY(s_segment, &s_file[43], 4u);
    webm.room = before - 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_LARGE, webm_head(&webm));
    webm.width = 0u;
    TEST_ASSERT_EQUAL_UINT(WEBM_RANGE, webm_head(&webm));
}

void test_a_video_of_av1_has_its_setup_and_no_alpha(void)
{
    static const unsigned char s_coded[4] = {0x81u, 0x04u, 0x0cu, 0x00u};
    unsigned long long size = 0ULL;
    WebmCfg webm = {.width = 640u,
                    .height = 360u,
                    .coded = s_coded,
                    .coded_bytes = 4u,
                    .out = s_file,
                    .room = FILE_BYTES,
                    .size_out = &size};
    const unsigned long long before = webm_head_bytes(&webm);
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_head(&webm));
    TEST_ASSERT_EQUAL_UINT64(before, size);
    // the name of the codec with its element, and the setup after it with the count of its bytes
    static const unsigned char s_name[7] = {0x86u, 0x85u, 0x56u, 0x5fu, 0x41u, 0x56u, 0x31u};
    static const unsigned char s_private[14] = {0x63u, 0xa2u, 0x01u, 0u,    0u,    0u,    0u,
                                                0u,    0u,    0x04u, 0x81u, 0x04u, 0x0cu, 0x00u};
    unsigned int names = 0u;
    unsigned int setups = 0u;
    for (unsigned long long at = 0ULL; (at + 14ULL) <= size; at += 1ULL)
    {
        names += (memor.cmp(&(MemoriaCfg){.src = s_name, .other = &s_file[at], .bytes = 7u}) == 0) ? 1u : 0u;
        setups += (memor.cmp(&(MemoriaCfg){.src = s_private, .other = &s_file[at], .bytes = 14u}) == 0) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(1u, names);
    TEST_ASSERT_EQUAL_UINT(1u, setups);
    webm.alpha = 1u;
    TEST_ASSERT_EQUAL_UINT(WEBM_RANGE, webm_head(&webm));
    // a setup past its bound has no head, and the count of its bytes is 0
    static const unsigned char s_long[65] = {0x81u};
    webm.alpha = 0u;
    webm.coded = s_long;
    webm.coded_bytes = 65u;
    TEST_ASSERT_EQUAL_UINT64(0ULL, webm_head_bytes(&webm));
    TEST_ASSERT_EQUAL_UINT(WEBM_RANGE, webm_head(&webm));
}

void test_a_frame_has_its_bytes_round_it(void)
{
    unsigned long long size = 0ULL;
    memor.set(&(MemoriaCfg){.dst = s_file, .val = 0x5a, .bytes = 256u});
    WebmCfg webm = {.bytes = 9ULL,
                    .alpha_bytes = 5ULL,
                    .time = 0x0123ULL,
                    .gone = 33u,
                    .lasts = 40ULL,
                    .out = s_file,
                    .room = 256ULL,
                    .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_frame(&webm));
    // the group, the block and its number, its time and its flags
    static const unsigned char s_before[WEBM_FRAME_BEFORE] = {0xa0u, 1u, 0u, 0u, 0u, 0u, 0u,  0u,    68u, 0xa1u, 1u,
                                                              0u,    0u, 0u, 0u, 0u, 0u, 13u, 0x81u, 1u,  0x23u, 0u};
    TEST_ASSERT_EQUAL_MEMORY(s_before, s_file, WEBM_FRAME_BEFORE);
    TEST_ASSERT_EQUAL_UINT8(0x5au, s_file[WEBM_FRAME_BEFORE + 8u]);
    TEST_ASSERT_EQUAL_UINT8(0x75u, s_file[WEBM_FRAME_BEFORE + 9u]);
    TEST_ASSERT_EQUAL_UINT8(0xa5u, s_file[WEBM_FRAME_BEFORE + 9u + 22u]);
    TEST_ASSERT_EQUAL_UINT8(0x5au, s_file[WEBM_FRAME_BEFORE + 9u + WEBM_ALPHA_BEFORE]);
    // the frame before lies 33 milliseconds back, and this one lasts 40
    static const unsigned char s_after[WEBM_FRAME_AFTER] = {0xfbu, 0x82u, 0xffu, 0xdfu, 0x9bu, 0x84u, 0u, 0u, 0u, 40u};
    TEST_ASSERT_EQUAL_MEMORY(s_after, &s_file[size - WEBM_FRAME_AFTER], WEBM_FRAME_AFTER);
    TEST_ASSERT_EQUAL_UINT64(9ULL + 68ULL, size);
    webm.time = WEBM_CLUSTER_TIME + 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_RANGE, webm_frame(&webm));
    webm.time = 0ULL;
    webm.room = 70ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_LARGE, webm_frame(&webm));
}

void test_the_clusters_the_sounds_and_the_cues_have_their_sizes(void)
{
    unsigned long long size = 0ULL;
    static const WebmCue s_cues[2] = {{0ULL, 400ULL}, {2000ULL, 9000ULL}};
    WebmCfg webm = {.time = 7ULL,
                    .bytes = 100ULL,
                    .cues = s_cues,
                    .count = 2u,
                    .out = s_file,
                    .room = FILE_BYTES,
                    .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_cluster(&webm));
    TEST_ASSERT_EQUAL_UINT64(WEBM_CLUSTER_BYTES, size);
    TEST_ASSERT_EQUAL_UINT8(110u, s_file[11]);
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_sound(&webm));
    TEST_ASSERT_EQUAL_UINT64(WEBM_SOUND_BEFORE + 100ULL, size);
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_cues(&webm));
    TEST_ASSERT_EQUAL_UINT64(WEBM_CUES_BYTES + (2ULL * WEBM_CUE_BYTES), size);
    // the place of the second cue counts from the data of the segment, 55 bytes into the file
    TEST_ASSERT_EQUAL_UINT8((9000u - 55u) >> 8u, s_file[size - 2ULL]);
    TEST_ASSERT_EQUAL_UINT8((9000u - 55u) & 255u, s_file[size - 1ULL]);
    webm.room = 10ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_LARGE, webm_cluster(&webm));
    TEST_ASSERT_EQUAL_UINT(WEBM_LARGE, webm_cues(&webm));
    TEST_ASSERT_EQUAL_UINT(WEBM_LARGE, webm_sound(&webm));
}

void test_the_head_packets_of_a_sound_join_with_their_sizes(void)
{
    static unsigned char s_packets[600];
    static const unsigned int s_sizes[3] = {30u, 300u, 270u};
    unsigned long long size = 0ULL;
    s_packets[0] = 9u;
    const WebmCfg webm = {.setup = s_packets, .packets = s_sizes, .out = s_file, .room = FILE_BYTES, .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_setup(&webm));
    static const unsigned char s_start[5] = {2u, 30u, 255u, 45u, 9u};
    TEST_ASSERT_EQUAL_MEMORY(s_start, s_file, 5u);
    TEST_ASSERT_EQUAL_UINT64(604ULL, size);
    WebmCfg small = webm;
    small.room = 603ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_LARGE, webm_setup(&small));
    small.room = 604ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_setup(&small));
}

// a sound written and read back: its rate, its channels, its quality, and the most that the error can be of the sound
typedef struct
{
    const char *name;
    unsigned int rate;
    unsigned int channels;
    unsigned int quality;
    double share;
} SoundCase;

// the sample `at` of `channel` in the sound `name`
static embed_i16 sound_at(const SoundCase *sound, unsigned int at, unsigned int channel)
{
    const double wave = arith_sin(6.283185307179586 * 440.0 * (double)at / (double)sound->rate);
    switch (sound->name[0])
    {
    case 's':
        // the two channels have near the same tone
        return (embed_i16)(((channel == 0u) ? 10000.0 : 7000.0) * wave);
    case 'o':
        // the second channel goes the other way
        return (embed_i16)(((channel == 0u) ? 9000.0 : -9000.0) * wave);
    case 'l':
        // one channel alone has sound, and only in the middle
        return ((channel == 0u) && (at > 6000u) && (at < 9000u)) ? (embed_i16)(20000.0 * wave) : 0;
    case 'f':
        // a square of full size
        return (wave > 0.0) ? 32767 : -32768;
    default:
        return 0;
    }
}

static void sound_round(const SoundCase *sound)
{
    enum
    {
        ROUND = 12000
    };
    static unsigned char s_head[VORBIS_WRITE_HEAD];
    static unsigned char s_packet[VORBIS_WRITE_PACKET];
    static embed_i16 s_sides[ROUND * 2];
    static float s_sides_back[2][ROUND + 4096];
    unsigned int packets[3] = {0u, 0u, 0u};
    unsigned long long size = 0ULL;
    unsigned long long time = 0ULL;
    VorbisWriteCfg stream = {.rate = sound->rate,
                             .channels = sound->channels,
                             .quality = sound->quality,
                             .packets = packets,
                             .out = s_head,
                             .room = sizeof(s_head),
                             .size_out = &size,
                             .time_out = &time};
    stream.cell = cell_taken(vorbis_write_bytes(&stream));
    TEST_ASSERT_EQUAL_UINT_MESSAGE(VORBIS_WRITTEN, vorbis_write_begun(&stream), sound->name);
    VorbisSetup *const setup = (VorbisSetup *)cell_taken(sizeof(VorbisSetup));
    const unsigned char *const third = s_head + packets[0] + packets[1];
    TEST_ASSERT_EQUAL_UINT(OGG_READ, vorbis_begun(s_head, packets[0], setup));
    TEST_ASSERT_EQUAL_UINT(OGG_READ, vorbis_setup_read(third, packets[2], setup));
    TEST_ASSERT_EQUAL_UINT(sound->channels, setup->channels);
    VorbisWork *const work = (VorbisWork *)cell_taken(sizeof(VorbisWork) + setup->tables);
    TEST_ASSERT_EQUAL_UINT(OGG_READ, vorbis_tables_made(third, packets[2], setup, work + 1));
    memor.set(&(MemoriaCfg){.dst = work, .val = 0, .bytes = sizeof(VorbisWork)});
    vorbis_work_begun(setup, work);
    for (unsigned int at = 0u; at < ROUND; at += 1u)
    {
        for (unsigned int channel = 0u; channel < sound->channels; channel += 1u)
        {
            s_sides[(at * sound->channels) + channel] = sound_at(sound, at, channel);
        }
    }
    unsigned int count = 0u;
    stream.out = s_packet;
    stream.room = sizeof(s_packet) - VORBIS_PAST;
    for (unsigned int from = 0u; from < ROUND; from += stream.count)
    {
        stream.samples = &s_sides[from * sound->channels];
        stream.count = ((ROUND - from) < 1000u) ? (ROUND - from) : 1000u;
        TEST_ASSERT_EQUAL_UINT(VORBIS_WRITTEN, vorbis_write_put(&stream));
        stream.ends = (from + stream.count) == ROUND;
        while (vorbis_write_packet(&stream) == VORBIS_WRITTEN)
        {
            memor.set(&(MemoriaCfg){.dst = &s_packet[size], .val = 0, .bytes = VORBIS_PAST});
            VorbisBits bits = {.text = s_packet, .end = size * 8ULL};
            VorbisHead head;
            TEST_ASSERT_TRUE(vorbis_head_read(setup, &bits, &head) != 0);
            const unsigned int ended = vorbis_block_read(setup, work, &bits, &head);
            TEST_ASSERT_TRUE((count + ended) <= (ROUND + 4096u));
            for (unsigned int channel = 0u; channel < sound->channels; channel += 1u)
            {
                memor.cpy(&(MemoriaCfg){
                    .dst = &s_sides_back[channel][count], .src = work->lines[channel], .bytes = ended * sizeof(float)});
            }
            count += ended;
        }
    }
    g_platform_guard->buf_release(work, g_checks_owner);
    g_platform_guard->buf_release(setup, g_checks_owner);
    g_platform_guard->buf_release(stream.cell, g_checks_owner);
    TEST_ASSERT_TRUE_MESSAGE(count >= ROUND, sound->name);
    double whole = 0.0;
    double error = 0.0;
    for (unsigned int at = 0u; at < (ROUND * sound->channels); at += 1u)
    {
        const double was = (double)s_sides[at] / 32768.0;
        const double apart = (double)s_sides_back[at % sound->channels][at / sound->channels] - was;
        whole += was * was;
        error += apart * apart;
    }
    TEST_ASSERT_TRUE_MESSAGE(error <= (whole * sound->share), sound->name);
}

void test_two_channels_come_back_each_near_what_it_was(void)
{
    static const SoundCase s_sounds[] = {
        {"same, good", 44100u, 2u, 10u, 0.01}, {"same, small", 44100u, 2u, 0u, 0.1},
        {"same, slow", 8000u, 2u, 5u, 0.1},    {"same, fast", 48000u, 2u, 5u, 0.05},
        {"other way", 44100u, 2u, 6u, 0.05},   {"left alone", 44100u, 2u, 6u, 0.1},
        {"full square", 44100u, 1u, 10u, 0.1}, {"full square, two", 44100u, 2u, 10u, 0.1},
        {"nothing", 44100u, 2u, 6u, 0.0}};
    for (unsigned int at = 0u; at < (sizeof(s_sounds) / sizeof(s_sounds[0])); at += 1u)
    {
        sound_round(&s_sounds[at]);
    }
}

void test_each_value_of_a_sound_stream_has_its_range(void)
{
    static const unsigned int s_wrong[][3] = {{RATE, 0u, 6u}, {7999u, 1u, 6u}, {48001u, 1u, 6u}, {RATE, 1u, 11u}};
    static unsigned char s_head[VORBIS_WRITE_HEAD];
    unsigned int packets[3] = {0u, 0u, 0u};
    unsigned long long size = 0ULL;
    unsigned long long time = 0ULL;
    VorbisWriteCfg stream = {.rate = RATE,
                             .channels = 1u,
                             .quality = 6u,
                             .packets = packets,
                             .out = s_head,
                             .room = sizeof(s_head),
                             .size_out = &size,
                             .time_out = &time};
    stream.cell = cell_taken(vorbis_write_bytes(&stream));
    for (unsigned int at = 0u; at < (sizeof(s_wrong) / sizeof(s_wrong[0])); at += 1u)
    {
        VorbisWriteCfg wrong = stream;
        wrong.rate = s_wrong[at][0];
        wrong.channels = s_wrong[at][1];
        wrong.quality = s_wrong[at][2];
        TEST_ASSERT_EQUAL_UINT(VORBIS_RANGE, vorbis_write_begun(&wrong));
    }
    TEST_ASSERT_EQUAL_UINT(VORBIS_WRITTEN, vorbis_write_begun(&stream));
    // each room under the whole head refuses, also one that has the packets and not the zeros after them
    const unsigned long long whole = size;
    for (unsigned long long room = 0ULL; room < (whole + VORBIS_PAST); room += 7ULL)
    {
        stream.room = room;
        TEST_ASSERT_EQUAL_UINT(VORBIS_LARGE, vorbis_write_begun(&stream));
    }
    stream.room = whole + VORBIS_PAST;
    TEST_ASSERT_EQUAL_UINT(VORBIS_WRITTEN, vorbis_write_begun(&stream));
    // a buffer that no packet takes from fills up, and a packet with no room refuses
    unsigned int runs = 0u;
    stream.samples = s_samples;
    stream.count = 4000u;
    while ((vorbis_write_put(&stream) == VORBIS_WRITTEN) && (runs < 100u))
    {
        runs += 1u;
    }
    TEST_ASSERT_TRUE((runs != 0u) && (runs < 100u));
    stream.room = 2ULL;
    TEST_ASSERT_EQUAL_UINT(VORBIS_LARGE, vorbis_write_packet(&stream));
    g_platform_guard->buf_release(stream.cell, g_checks_owner);
}

// a frame of the alpha alone: its luma is the alpha, and a reader gives a gray for each pixel
void test_a_frame_of_the_alpha_has_it_as_its_luma(void)
{
    static Color s_gray[PIXELS];
    unsigned long long size = 0ULL;
    unsigned int width = 0u;
    unsigned int height = 0u;
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        // the alpha goes up across the frame, and the colors say nothing of it
        const unsigned int alpha = 16u + (((at % WIDTH) * 219u) / (WIDTH - 1u));
        s_pixels[at] = RGBA((at * 7u) & 255u, (at * 13u) & 255u, (at * 29u) & 255u, alpha);
    }
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    const Raster gray = {.width = WIDTH, .height = HEIGHT, .pixels = s_gray};
    TEST_ASSERT_EQUAL_UINT(VP8_WRITTEN, vp8_frame(&(Vp8Cfg){.width = WIDTH,
                                                            .height = HEIGHT,
                                                            .raster = &raster,
                                                            .quality = 100u,
                                                            .effort = 4u,
                                                            .mask = 1u,
                                                            .out = s_file,
                                                            .room = FILE_BYTES,
                                                            .size_out = &size,
                                                            .owner = g_checks_owner}));
    Vp8Cfg back = {.coded = s_file, .coded_bytes = size, .width_out = &width, .height_out = &height};
    TEST_ASSERT_EQUAL_UINT(VP8_READ, vp8_sized(&back));
    TEST_ASSERT_EQUAL_UINT(WIDTH, width);
    TEST_ASSERT_EQUAL_UINT(HEIGHT, height);
    back.picture = &gray;
    back.owner = g_checks_owner;
    TEST_ASSERT_EQUAL_UINT(VP8_READ, vp8_read(&back));
    unsigned int wrong = 0u;
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        // BT.601: a luma of 16 is black and one of 235 is white
        const int wanted = (int)((((ALPHA_OF(s_pixels[at]) - 16u) * 298u) + 128u) >> 8u);
        const int red = (int)RED_OF(s_gray[at]);
        const int green = (int)GREEN_OF(s_gray[at]);
        const int blue = (int)BLUE_OF(s_gray[at]);
        wrong += ((red > (wanted + 5)) || (red < (wanted - 5)) || (green > (red + 2)) || (green < (red - 2)) ||
                  (blue > (red + 2)) || (blue < (red - 2)))
                     ? 1u
                     : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(0u, wrong);
}

void test_a_frame_out_of_its_range_is_a_refusal(void)
{
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    unsigned long long size = 0ULL;
    static const unsigned int s_wrong[][4] = {{0u, 1u, 0u, 0u},
                                              {1u, 0u, 0u, 0u},
                                              {VP8_SIDE + 1u, 1u, 0u, 0u},
                                              {1u, VP8_SIDE + 1u, 0u, 0u},
                                              {1u, 1u, VP8_QUALITY_MOST + 1u, 0u},
                                              {1u, 1u, 0u, VP8_EFFORT_MOST + 1u}};
    for (unsigned int at = 0u; at < (sizeof(s_wrong) / sizeof(s_wrong[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(VP8_RANGE, vp8_frame(&(Vp8Cfg){.width = s_wrong[at][0],
                                                              .height = s_wrong[at][1],
                                                              .quality = s_wrong[at][2],
                                                              .effort = s_wrong[at][3],
                                                              .raster = &raster,
                                                              .out = s_file,
                                                              .room = FILE_BYTES,
                                                              .size_out = &size,
                                                              .owner = g_checks_owner}));
    }
}

#define CARRY_BYTES 64u
#define CARRY_BITS 300u

// The bits that a reader takes from a byte and zeros after it, put into a partition again. The value of such a
// partition is the first one of a byte. The interval of the coder has that place in it for many bits, with its low end
// under it. Thus a later bit carries into the bytes that went out, and those are often 255
void test_a_bit_that_carries_goes_through_the_bytes_before_it(void)
{
    static unsigned char s_bits[CARRY_BITS];
    static unsigned char s_chances[CARRY_BITS];
    unsigned int state = 5u;
    for (unsigned int round = 0u; round < 510u; round += 1u)
    {
        unsigned char from[CARRY_BYTES] = {0u};
        unsigned char out[CARRY_BYTES * 2u];
        // 1 to 255
        from[0] = (unsigned char)(1u + (round % 255u));
        Vp8Reader reader;
        Vp8Bits bits;
        vp8_reader_begun(&reader, from, CARRY_BYTES);
        vp8_bits_begun(&bits, out, sizeof(out));
        for (unsigned int at = 0u; at < CARRY_BITS; at += 1u)
        {
            state = (state * 1664525u) + 1013904223u;
            // an even chance in the first rounds, and then one from 1 to 255
            s_chances[at] = (unsigned char)((round < 255u) ? 128u : (1u + ((state >> 8u) % 255u)));
            s_bits[at] = (unsigned char)vp8_bit_read(&reader, s_chances[at]);
            vp8_bit_put(&bits, s_bits[at], s_chances[at]);
        }
        vp8_bits_ended(&bits);
        TEST_ASSERT_EQUAL_INT(0, bits.overflow);
        vp8_reader_begun(&reader, out, bits.at);
        unsigned int wrong = 0u;
        for (unsigned int at = 0u; at < CARRY_BITS; at += 1u)
        {
            wrong += (vp8_bit_read(&reader, s_chances[at]) != s_bits[at]) ? 1u : 0u;
        }
        TEST_ASSERT_EQUAL_UINT(0u, wrong);
    }
}

void test_a_head_of_vp8_past_its_bytes_is_refused(void)
{
    Color pixels[256];
    const Raster picture = {.width = 16u, .height = 16u, .pixels = pixels};
    const Raster larger = {.width = 17u, .height = 16u, .pixels = pixels};
    unsigned char coded[128] = {0u};
    // a head of 8 partitions of tokens: no segment, a filter of no strength with no change, and then the 8 as 3
    Vp8Bits bits;
    vp8_bits_begun(&bits, &coded[10], 64ULL);
    vp8_number_put(&bits, 0u, 13u);
    vp8_number_put(&bits, 1u, 1u);
    vp8_number_put(&bits, 0u, 1u);
    vp8_number_put(&bits, 3u, 2u);
    vp8_bits_ended(&bits);
    const unsigned int first = (unsigned int)bits.at;
    static const unsigned char s_mark[] = {0x9du, 0x01u, 0x2au, 16u, 0u, 16u, 0u};
    memor.cpy(&(MemoriaCfg){.dst = &coded[3], .src = s_mark, .bytes = sizeof(s_mark)});
    // a key frame that shows, and the size of its first partition, which is below 64
    const unsigned int tag = 0x10u | (first << 5u);
    coded[0] = (unsigned char)(tag & 255u);
    coded[1] = (unsigned char)(tag >> 8u);
    Vp8Cfg frame = {.coded = coded, .coded_bytes = 10ULL + first, .picture = &picture, .owner = g_checks_owner};
    // the sizes of the first 7 partitions take 21 bytes, and here are none, and then 20
    TEST_ASSERT_EQUAL_UINT(VP8_UNREAD, vp8_read(&frame));
    frame.coded_bytes = 10ULL + first + 20ULL;
    TEST_ASSERT_EQUAL_UINT(VP8_UNREAD, vp8_read(&frame));
    // the sizes are there, and the first one is larger than the bytes after them
    coded[10u + first] = 200u;
    frame.coded_bytes = 10ULL + first + 21ULL + 8ULL;
    TEST_ASSERT_EQUAL_UINT(VP8_UNREAD, vp8_read(&frame));
    // a first partition larger than the frame, a picture of another size, and a frame that is none
    frame.coded_bytes = 10ULL + first - 1ULL;
    TEST_ASSERT_EQUAL_UINT(VP8_UNREAD, vp8_read(&frame));
    frame.picture = &larger;
    TEST_ASSERT_EQUAL_UINT(VP8_LARGE, vp8_read(&frame));
    coded[3] = 0u;
    TEST_ASSERT_EQUAL_UINT(VP8_UNREAD, vp8_read(&frame));
}

void test_each_bound_of_a_head_a_frame_and_a_sound_of_webm(void)
{
    static const unsigned char s_setup[16] = {0u};
    unsigned long long size = 7ULL;
    // each row changes one value: the width, the height, the bytes of the setup and of the coded head, and the alpha
    static const unsigned int s_heads[][5] = {
        {0u, 1u, 16u, 0u, 0u},    {1u, 0u, 16u, 0u, 0u},  {16384u, 1u, 16u, 0u, 0u}, {1u, 16384u, 16u, 0u, 0u},
        {1u, 1u, 65537u, 0u, 0u}, {1u, 1u, 16u, 65u, 0u}, {1u, 1u, 16u, 4u, 1u}};
    for (unsigned int at = 0u; at < (sizeof(s_heads) / sizeof(s_heads[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(WEBM_RANGE, webm_head(&(WebmCfg){.width = s_heads[at][0],
                                                                .height = s_heads[at][1],
                                                                .setup = s_setup,
                                                                .setup_bytes = s_heads[at][2],
                                                                .coded = s_setup,
                                                                .coded_bytes = s_heads[at][3],
                                                                .alpha = s_heads[at][4],
                                                                .out = s_file,
                                                                .room = FILE_BYTES,
                                                                .size_out = &size}));
    }
    WebmCfg frame = {.bytes = 10ULL, .out = s_file, .size_out = &size};
    // the room of a frame, of a sound, of a cluster and of the cues, and one byte less
    frame.room = WEBM_FRAME_BEFORE + 10ULL + WEBM_FRAME_AFTER - 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_LARGE, webm_frame(&frame));
    frame.room += 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_frame(&frame));
    frame.room = WEBM_SOUND_BEFORE + 10ULL - 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_LARGE, webm_sound(&frame));
    frame.room += 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_sound(&frame));
    TEST_ASSERT_EQUAL_UINT64(frame.room, size);
    frame.room = WEBM_CLUSTER_BYTES - 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_LARGE, webm_cluster(&frame));
    frame.room += 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_cluster(&frame));
    static const WebmCue s_cue = {.time = 1ULL, .place = 100ULL};
    frame.cues = &s_cue;
    frame.count = 1u;
    frame.room = WEBM_CUES_BYTES + WEBM_CUE_BYTES - 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_LARGE, webm_cues(&frame));
    frame.room += 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_cues(&frame));
    TEST_ASSERT_EQUAL_UINT64(frame.room, size);
    // the last time of a cluster, and the first one past it
    frame.room = FILE_BYTES;
    frame.time = WEBM_CLUSTER_TIME;
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_frame(&frame));
    TEST_ASSERT_EQUAL_UINT(WEBM_WRITTEN, webm_sound(&frame));
    frame.time = WEBM_CLUSTER_TIME + 1ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_RANGE, webm_frame(&frame));
    TEST_ASSERT_EQUAL_UINT(WEBM_RANGE, webm_sound(&frame));
    frame.time = 0ULL;
    frame.gone = WEBM_CLUSTER_TIME + 1u;
    TEST_ASSERT_EQUAL_UINT(WEBM_RANGE, webm_frame(&frame));
    frame.gone = 0u;
    frame.lasts = 0x100000000ULL;
    TEST_ASSERT_EQUAL_UINT(WEBM_RANGE, webm_frame(&frame));
}

// The filter takes an edge where no two pixels next to each other beside it differ by more than this. Section 15.2 of
// RFC 6386 makes the limit from the strength of a macroblock and the sharpness of the frame
static unsigned int step_most(unsigned int strength, unsigned int sharpness)
{
    static const unsigned int s_shifts[8] = {0u, 1u, 1u, 1u, 1u, 2u, 2u, 2u};
    unsigned int most = strength >> s_shifts[sharpness];
    most = ((sharpness != 0u) && (most > (9u - sharpness))) ? (9u - sharpness) : most;
    return (most == 0u) ? 1u : most;
}

void test_a_sharper_filter_takes_smaller_steps(void)
{
    static unsigned char s_luma[32u * 16u];
    static unsigned char s_chroma[2][16u * 8u];
    const Vp8Plane planes[3] = {{s_luma, 32u}, {s_chroma[0], 16u}, {s_chroma[1], 16u}};
    for (unsigned int sharpness = 0u; sharpness < 8u; sharpness += 1u)
    {
        for (unsigned int strength = 1u; strength < 64u; strength += 1u)
        {
            // the edge between two macroblocks, for the second one alone
            const Vp8Edge edges[2] = {{0u, 0u}, {(unsigned char)strength, 0u}};
            unsigned int most = 0u;
            for (unsigned int step = 1u; step <= 70u; step += 1u)
            {
                memor.set(&(MemoriaCfg){.dst = s_chroma, .val = 100, .bytes = sizeof(s_chroma)});
                for (unsigned int at = 0u; at < sizeof(s_luma); at += 1u)
                {
                    // a low step of 2 over the edge, and the step of the case three pixels before it
                    const unsigned int across = at % 32u;
                    s_luma[at] = (unsigned char)((across >= 16u) ? 102u : ((across == 12u) ? (100u + step) : 100u));
                }
                vp8_filtered(planes, edges, 2u, 1u, 0u, sharpness, 0u);
                most = (s_luma[16] != 102u) ? step : most;
            }
            TEST_ASSERT_EQUAL_UINT(step_most(strength, sharpness), most);
        }
    }
}

void test_a_video_past_the_bounds_of_vp8_has_no_cell_and_does_not_begin(void)
{
    const Vp8Cfg wrong[3] = {{.width = 0u, .height = 16u},
                             {.width = 16u, .height = 16u, .quality = VP8_QUALITY_MOST + 1u},
                             {.width = 16u, .height = 16u, .effort = VP8_EFFORT_MOST + 1u}};
    TEST_ASSERT_EQUAL_UINT64(0ULL, vp8_video_bytes(&wrong[0]));
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(VP8_RANGE, vp8_video_begun(&wrong[at]));
    }
}
