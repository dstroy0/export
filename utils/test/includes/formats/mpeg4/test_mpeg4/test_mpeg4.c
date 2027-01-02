// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_mpeg4.c: the cases of the sources, named below.
// Each function of the sources gets a case that shows what it does. The sources:
// includes/formats/mpeg4/mpeg4_video.c
// includes/formats/mpeg4/mpeg4_blocks.c
// includes/formats/mpeg4/mpeg4_put.c
// The suite leaves whole videos in mpeg4_files, as an AVI and as a MOV. The planes that a reader must make stand beside
// them, for another reader
#include "formats/avi/avi.h"
#include "formats/mov/mov.h"
#include "formats/mpeg4/mpeg4.h"
#include "formats/mpeg4/mpeg4_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/owners.h"
#include "platform/platform.h"
#include "platform/platform_pool.h"
#include "utils/test/support/suite.h"

// both sides are odd, and thus the frames have one more row and one more column
#define WIDTH 149u
#define HEIGHT 71u
#define PIXELS (WIDTH * HEIGHT)
#define EVEN_WIDTH MPEG4_EVEN(WIDTH)
#define EVEN_HEIGHT MPEG4_EVEN(HEIGHT)
#define MACROS (10u * 5u)
#define RATE 30u
#define FRAMES 40u
// a key frame comes after each run of this count of frames
#define KEYS 16u
#define FRAME_BYTES (1u << 17u)
#define DATA_BYTES (1u << 21u)
// the bytes of the three planes of a frame
#define PLANES_BYTES ((EVEN_WIDTH * EVEN_HEIGHT * 3u) / 2u)
// the room of the head and of the end of a file
#define ENDS_BYTES 8192u

// the reader of the bits of a head
typedef struct
{
    const unsigned char *from;
    unsigned long long at;
} Bits;

static Color s_pixels[PIXELS];
static Color s_shown[PIXELS];
static unsigned char s_frame[FRAME_BYTES];
static unsigned char s_data[DATA_BYTES];
static unsigned char s_file[DATA_BYTES + (2u * ENDS_BYTES)];
static unsigned char s_planes[FRAMES * PLANES_BYTES];
static unsigned int s_sizes[FRAMES];
static void *s_video;

// the video begun with `quality`
static void video_begun(unsigned int quality)
{
    TEST_ASSERT_EQUAL_UINT(MPEG4_WRITTEN,
                           EMBED_CALL(formats_mpeg4.video_begun, Mpeg4Cfg, .video = s_video, .width = WIDTH,
                                      .height = HEIGHT, .rate = RATE, .quality = quality));
}

void setUp(void)
{
    cli_unity_begun();
    const Mpeg4Cfg sides = {.width = WIDTH, .height = HEIGHT};
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(FRAME_BYTES, formats_mpeg4.bound(&sides));
    s_video = g_platform_guard->temporary_buf_alloc((embed_word)formats_mpeg4.video_bytes(&sides), g_checks_owner);
    TEST_ASSERT_NOT_NULL(s_video);
    video_begun(75u);
}

void tearDown(void)
{
    g_platform_guard->buf_release(s_video, g_checks_owner);
}

// squares of two colors over a ramp, `step` pixels to the right and the half of that down
static void squares_drawn(unsigned int step)
{
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const unsigned int x = (at % WIDTH) + 256u - step;
        const unsigned int y = (at / WIDTH) + 256u - (step / 2u);
        const unsigned int ramp = (x + y) & 63u;
        s_pixels[at] = ((((x / 16u) + (y / 16u)) & 1u) != 0u) ? RGBA(190u, 40u + ramp, 30u, 255u)
                                                              : RGBA(20u, 90u, 120u + ramp, 255u);
    }
}

// colors that look like chance, from their place and the frame alone
static void noise_drawn(unsigned int frame)
{
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        unsigned int value = (((frame * PIXELS) + at) * 2654435769u) + 12345u;
        value ^= value >> 15u;
        value *= 2246822519u;
        value ^= value >> 13u;
        s_pixels[at] = RGBA(value & 255u, (value >> 8u) & 255u, (value >> 16u) & 255u, 255u);
    }
}

// the pixels as the next frame at `out`, with its size
static unsigned long long frame_put(unsigned int key, unsigned char *out)
{
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    const Raster shown = {.width = WIDTH, .height = HEIGHT, .pixels = s_shown};
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_UINT(MPEG4_WRITTEN,
                           EMBED_CALL(formats_mpeg4.video_frame, Mpeg4Cfg, .video = s_video, .raster = &raster,
                                      .shown = &shown, .key = key, .out = out, .room = FRAME_BYTES, .size_out = &size));
    return size;
}

// the mean square between the luma of the raster and that of a reader, in hundredths
static unsigned int apart(void)
{
    // the cell has the work at its start
    const Mpeg4Work *const work = (const Mpeg4Work *)s_video;
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const unsigned int x = at % WIDTH;
        const unsigned int y = at / WIDTH;
        const int less = (int)work->from[0].pixels[(y * work->from[0].stride) + x] -
                         (int)work->last[0].pixels[(y * work->last[0].stride) + x];
        // a square is not negative
        sum += (unsigned int)(less * less);
    }
    // the mean of the squares of bytes is far inside 32 bits
    return (unsigned int)((sum * 100ULL) / PIXELS);
}

// the planes that a reader makes put at `out`, without the pixels past the frame
static void planes_kept(unsigned char *out)
{
    const Mpeg4Work *const work = (const Mpeg4Work *)s_video;
    for (unsigned int plane = 0u; plane < MPEG4_PLANES; plane += 1u)
    {
        const unsigned int half = (plane != 0u) ? 1u : 0u;
        for (unsigned int y = 0u; y < (EVEN_HEIGHT >> half); y += 1u)
        {
            memor.cpy(&(MemoriaCfg){.dst = out,
                                    .src = work->last[plane].pixels + (y * work->last[plane].stride),
                                    .bytes = EVEN_WIDTH >> half});
            out += EVEN_WIDTH >> half;
        }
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

// the end of a part read: a zero and then ones up to a whole byte
static void end_read(Bits *bits)
{
    // the end of a part takes 1 to 8 bits
    const unsigned int count = 8u - (unsigned int)(bits->at % 8ULL);
    TEST_ASSERT_EQUAL_HEX64((1ULL << (count - 1u)) - 1ULL, bits_read(bits, count));
}

void test_the_setup_describes_the_video(void)
{
    unsigned char setup[MPEG4_SETUP];
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_UINT(MPEG4_WRITTEN, EMBED_CALL(formats_mpeg4.setup, Mpeg4Cfg, .video = s_video, .out = setup,
                                                     .room = MPEG4_SETUP, .size_out = &size));
    Bits bits = {.from = setup};
    TEST_ASSERT_EQUAL_HEX64(0x1b0ULL, bits_read(&bits, 32u));
    // the Simple profile at its level 1, as the frame has 50 macroblocks
    TEST_ASSERT_EQUAL_HEX64(1ULL, bits_read(&bits, 8u));
    TEST_ASSERT_EQUAL_HEX64(0x1b5ULL, bits_read(&bits, 32u));
    bits.at += 11u;
    TEST_ASSERT_EQUAL_HEX64(0x060606ULL, bits_read(&bits, 24u));
    end_read(&bits);
    TEST_ASSERT_EQUAL_HEX64(0x100ULL, bits_read(&bits, 32u));
    TEST_ASSERT_EQUAL_HEX64(0x120ULL, bits_read(&bits, 32u));
    // up to the one before the units of a second
    bits.at += 18u;
    TEST_ASSERT_EQUAL_UINT64(RATE, bits_read(&bits, 16u));
    bits.at += 3u;
    TEST_ASSERT_EQUAL_UINT64(EVEN_WIDTH, bits_read(&bits, 13u));
    bits.at += 1u;
    TEST_ASSERT_EQUAL_UINT64(EVEN_HEIGHT, bits_read(&bits, 13u));
    bits.at += 10u;
    end_read(&bits);
    TEST_ASSERT_EQUAL_UINT64(size, bits.at / 8ULL);
}

void test_a_key_frame_has_the_setup_before_it(void)
{
    unsigned char setup[MPEG4_SETUP];
    unsigned long long size = 0ULL;
    static const unsigned char s_start[4] = {0u, 0u, 1u, 0xb6u};
    TEST_ASSERT_EQUAL_UINT(MPEG4_WRITTEN, EMBED_CALL(formats_mpeg4.setup, Mpeg4Cfg, .video = s_video, .out = setup,
                                                     .room = MPEG4_SETUP, .size_out = &size));
    squares_drawn(0u);
    // the first frame is a key frame, whatever the call says
    for (unsigned int frame = 0u; frame < 3u; frame += 1u)
    {
        (void)frame_put((frame == 2u) ? 1u : 0u, s_frame);
        const int key = frame != 1u;
        const unsigned long long before = key ? size : 0ULL;
        if (key)
        {
            TEST_ASSERT_EQUAL_HEX8_ARRAY(setup, s_frame, (embed_word)size);
        }
        TEST_ASSERT_EQUAL_HEX8_ARRAY(s_start, s_frame + before, 4u);
        // the two bits of the kind are 0 for a key frame, and 1 for one that takes from the frame before
        TEST_ASSERT_EQUAL_UINT(key ? 0u : 1u, s_frame[before + 4ULL] >> 6u);
    }
}

void test_a_frame_is_near_its_raster_and_takes_only_what_changed(void)
{
    // no edge of these squares is at the edge of a macroblock
    squares_drawn(5u);
    const unsigned long long whole = frame_put(1u, s_frame);
    TEST_ASSERT_LESS_THAN_UINT(4000u, apart());
    for (unsigned int frame = 1u; frame < 6u; frame += 1u)
    {
        squares_drawn(5u + (3u * frame));
        TEST_ASSERT_LESS_THAN_UINT64(whole, frame_put(0u, s_frame));
        TEST_ASSERT_LESS_THAN_UINT(4000u, apart());
    }
    // the same raster once more changes next to nothing
    TEST_ASSERT_LESS_THAN_UINT64(whole / 4ULL, frame_put(0u, s_frame));
}

void test_a_better_quality_is_nearer(void)
{
    static const unsigned int s_qualities[4] = {0u, 40u, 80u, 100u};
    unsigned int before = 0xffffffffu;
    squares_drawn(5u);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        video_begun(s_qualities[at]);
        (void)frame_put(1u, s_frame);
        const unsigned int now = apart();
        TEST_ASSERT_LESS_THAN_UINT(before, now);
        before = now;
    }
    // the best quality is less than one step of the luma apart
    TEST_ASSERT_LESS_THAN_UINT(100u, before);
}

void test_the_shown_raster_has_the_colors_of_a_reader(void)
{
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        s_pixels[at] = RGBA(200u, 60u, 30u, 9u);
    }
    video_begun(100u);
    (void)frame_put(1u, s_frame);
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        TEST_ASSERT_INT_WITHIN(4, 200, (int)RED_OF(s_shown[at]));
        TEST_ASSERT_INT_WITHIN(4, 60, (int)GREEN_OF(s_shown[at]));
        TEST_ASSERT_INT_WITHIN(4, 30, (int)BLUE_OF(s_shown[at]));
        TEST_ASSERT_EQUAL_UINT(255u, ALPHA_OF(s_shown[at]));
    }
}

void test_a_held_frame_takes_a_bit_for_each_macroblock(void)
{
    static unsigned char s_before[PLANES_BYTES];
    static unsigned char s_after[PLANES_BYTES];
    unsigned long long size = 7ULL;
    const Mpeg4Cfg held = {.video = s_video, .out = s_frame, .room = FRAME_BYTES, .size_out = &size};
    // a video with no frame has none to hold
    TEST_ASSERT_EQUAL_UINT(MPEG4_RANGE, formats_mpeg4.video_held(&held));
    TEST_ASSERT_EQUAL_UINT64(7ULL, size);
    squares_drawn(0u);
    (void)frame_put(1u, s_frame);
    planes_kept(s_before);
    TEST_ASSERT_EQUAL_UINT(MPEG4_WRITTEN, formats_mpeg4.video_held(&held));
    TEST_ASSERT_LESS_OR_EQUAL_UINT64((MACROS / 8u) + 10u, size);
    planes_kept(s_after);
    TEST_ASSERT_EQUAL_MEMORY(s_before, s_after, PLANES_BYTES);
}

void test_a_frame_has_the_same_bytes_for_each_count_of_processors(void)
{
    unsigned long long ends[2] = {0ULL, 0ULL};
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        platform_processors_limited((turn == 0u) ? 1u : 0u);
        video_begun(60u);
        for (unsigned int frame = 0u; frame < 4u; frame += 1u)
        {
            squares_drawn(5u * frame);
            ends[turn] += frame_put(0u, &s_data[(turn * (DATA_BYTES / 2u)) + ends[turn]]);
        }
    }
    platform_processors_limited(0u);
    TEST_ASSERT_EQUAL_UINT64(ends[0], ends[1]);
    TEST_ASSERT_EQUAL_MEMORY(s_data, &s_data[DATA_BYTES / 2u], (embed_word)ends[0]);
}

// the frames of s_data as an AVI at `path`
static void avi_left(const char *path, const unsigned int *keys, unsigned int keys_count)
{
    unsigned long long size = 0ULL;
    AviCfg avi = {.width = EVEN_WIDTH,
                  .height = EVEN_HEIGHT,
                  .rate = RATE,
                  .encoding = AVI_MPEG4,
                  .keys = keys,
                  .keys_count = keys_count,
                  .frames = FRAMES,
                  .sizes = s_sizes,
                  .out = s_file,
                  .room = EMBED_SIZEOF(s_file),
                  .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.head(&avi));
    unsigned long long at = size;
    unsigned long long from = 0ULL;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = &s_file[at + AVI_CHUNK_BYTES], .src = &s_data[from], .bytes = s_sizes[frame]});
        avi.bytes = s_sizes[frame];
        avi.out = &s_file[at];
        avi.room = EMBED_SIZEOF(s_file) - at;
        TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.frame(&avi));
        at += size;
        from += s_sizes[frame];
    }
    avi.out = &s_file[at];
    avi.room = EMBED_SIZEOF(s_file) - at;
    TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.end(&avi));
    TEST_ASSERT_TRUE(platform_file_written(path, s_file, at + size));
}

// the same frames as a MOV at `path`
static void mov_left(const char *path, const unsigned int *keys, unsigned int keys_count, unsigned long long bytes)
{
    unsigned char setup[MPEG4_SETUP];
    unsigned long long setup_bytes = 0ULL;
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_UINT(MPEG4_WRITTEN, EMBED_CALL(formats_mpeg4.setup, Mpeg4Cfg, .video = s_video, .out = setup,
                                                     .room = MPEG4_SETUP, .size_out = &setup_bytes));
    MovCfg mov = {.width = EVEN_WIDTH,
                  .height = EVEN_HEIGHT,
                  .rate = RATE,
                  .encoding = MOV_MPEG4,
                  .keys = keys,
                  .keys_count = keys_count,
                  .setup = setup,
                  // a setup has at most MPEG4_SETUP bytes
                  .setup_bytes = (unsigned int)setup_bytes,
                  .frames = FRAMES,
                  .sizes = s_sizes,
                  .out = s_file,
                  .room = EMBED_SIZEOF(s_file),
                  .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(MOV_WRITTEN, formats_mov.head(&mov));
    memor.cpy(&(MemoriaCfg){.dst = &s_file[size], .src = s_data, .bytes = (embed_word)bytes});
    const unsigned long long at = size + bytes;
    mov.out = &s_file[at];
    mov.room = EMBED_SIZEOF(s_file) - at;
    TEST_ASSERT_EQUAL_UINT(MOV_WRITTEN, formats_mov.end(&mov));
    TEST_ASSERT_TRUE(platform_file_written(path, s_file, at + size));
}

// A video of FRAMES frames, where each eighth one but a key frame shows the one before it once more. The call leaves it
// as an AVI, as a MOV and as its planes. `noise` is 1 for colors that look like chance
static void video_left(unsigned int quality, int noise, const char *avi, const char *mov, const char *planes)
{
    static unsigned int s_keys[FRAMES];
    unsigned int keys_count = 0u;
    unsigned long long at = 0ULL;
    video_begun(quality);
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        const unsigned int key = ((frame % KEYS) == 0u) ? 1u : 0u;
        unsigned long long size = 0ULL;
        if ((key == 0u) && ((frame % 8u) == 7u))
        {
            TEST_ASSERT_EQUAL_UINT(MPEG4_WRITTEN, EMBED_CALL(formats_mpeg4.video_held, Mpeg4Cfg, .video = s_video,
                                                             .out = s_frame, .room = FRAME_BYTES, .size_out = &size));
        }
        else
        {
            if (noise && ((frame % 3u) == 0u))
            {
                noise_drawn(frame);
            }
            else
            {
                squares_drawn((frame * 7u) % 50u);
            }
            size = frame_put(key, s_frame);
        }
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(DATA_BYTES, at + size);
        memor.cpy(&(MemoriaCfg){.dst = &s_data[at], .src = s_frame, .bytes = (embed_word)size});
        // a frame of the suite is far below 4 GiB
        s_sizes[frame] = (unsigned int)size;
        s_keys[keys_count] = frame;
        keys_count += key;
        at += size;
        planes_kept(&s_planes[(unsigned long long)frame * PLANES_BYTES]);
    }
    (void)platform_folder_made("mpeg4_files");
    TEST_ASSERT_TRUE(platform_file_written(planes, s_planes, EMBED_SIZEOF(s_planes)));
    avi_left(avi, s_keys, keys_count);
    mov_left(mov, s_keys, keys_count, at);
}

void test_whole_videos_go_into_an_avi_and_a_mov(void)
{
    video_left(75u, 0, "mpeg4_files/squares.avi", "mpeg4_files/squares.mov", "mpeg4_files/squares.yuv");
    video_left(5u, 0, "mpeg4_files/rough.avi", "mpeg4_files/rough.mov", "mpeg4_files/rough.yuv");
    // at the best quality the levels of noise take each way to put a level
    video_left(100u, 1, "mpeg4_files/noise.avi", "mpeg4_files/noise.mov", "mpeg4_files/noise.yuv");
}

void test_a_value_outside_its_range_and_a_small_room_refuse(void)
{
    unsigned long long size = 7ULL;
    const Mpeg4Cfg begun = {.video = s_video, .width = WIDTH, .height = HEIGHT, .rate = RATE, .quality = 50u};
    Mpeg4Cfg wrong = begun;
    wrong.width = 0u;
    TEST_ASSERT_EQUAL_UINT64(0ULL, formats_mpeg4.bound(&wrong));
    TEST_ASSERT_EQUAL_UINT64(0ULL, formats_mpeg4.video_bytes(&wrong));
    TEST_ASSERT_EQUAL_UINT(MPEG4_RANGE, formats_mpeg4.video_begun(&wrong));
    wrong = begun;
    wrong.height = MPEG4_SIDE + 1u;
    TEST_ASSERT_EQUAL_UINT64(0ULL, formats_mpeg4.bound(&wrong));
    TEST_ASSERT_EQUAL_UINT(MPEG4_RANGE, formats_mpeg4.video_begun(&wrong));
    wrong = begun;
    wrong.rate = 0u;
    TEST_ASSERT_EQUAL_UINT(MPEG4_RANGE, formats_mpeg4.video_begun(&wrong));
    wrong.rate = MPEG4_RATE + 1u;
    TEST_ASSERT_EQUAL_UINT(MPEG4_RANGE, formats_mpeg4.video_begun(&wrong));
    wrong = begun;
    wrong.quality = MPEG4_QUALITY_MOST + 1u;
    TEST_ASSERT_EQUAL_UINT(MPEG4_RANGE, formats_mpeg4.video_begun(&wrong));
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    const Raster narrow = {.width = WIDTH - 1u, .height = HEIGHT, .pixels = s_pixels};
    const Mpeg4Cfg frame = {
        .video = s_video, .raster = &raster, .out = s_frame, .room = FRAME_BYTES, .size_out = &size};
    wrong = frame;
    wrong.raster = &narrow;
    TEST_ASSERT_EQUAL_UINT(MPEG4_RANGE, formats_mpeg4.video_frame(&wrong));
    wrong = frame;
    wrong.shown = &narrow;
    TEST_ASSERT_EQUAL_UINT(MPEG4_RANGE, formats_mpeg4.video_frame(&wrong));
    wrong = frame;
    wrong.room = formats_mpeg4.bound(&begun) - 1ULL;
    TEST_ASSERT_EQUAL_UINT(MPEG4_LARGE, formats_mpeg4.video_frame(&wrong));
    wrong.room = MPEG4_SETUP - 1u;
    TEST_ASSERT_EQUAL_UINT(MPEG4_LARGE, formats_mpeg4.setup(&wrong));
    TEST_ASSERT_EQUAL_UINT64(7ULL, size);
}

void test_a_frame_that_stays_needs_the_room_of_its_head(void)
{
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    unsigned long long size = 0ULL;
    Mpeg4Cfg frame = {.video = s_video, .raster = &raster, .out = s_frame, .room = FRAME_BYTES, .size_out = &size};
    // no frame stays before the first one
    TEST_ASSERT_EQUAL_UINT(MPEG4_RANGE, mpeg4_video_held(&frame));
    TEST_ASSERT_EQUAL_UINT(MPEG4_WRITTEN, mpeg4_video_frame(&frame));
    size = 7ULL;
    frame.room = 4ULL;
    TEST_ASSERT_EQUAL_UINT(MPEG4_LARGE, mpeg4_video_held(&frame));
    TEST_ASSERT_EQUAL_UINT64(7ULL, size);
    frame.room = FRAME_BYTES;
    TEST_ASSERT_EQUAL_UINT(MPEG4_WRITTEN, mpeg4_video_held(&frame));
    TEST_ASSERT_TRUE((size != 7ULL) && (size < 64ULL));
}
