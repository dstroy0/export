// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_av1.c: the cases of the source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/formats/av1/av1_video.c
// includes/formats/av1/av1_heads.c
// includes/formats/av1/av1_strength.c
// includes/formats/av1/av1_blocks.c
// includes/formats/av1/av1_put.c
// includes/formats/av1/av1_predict.c
// The suite leaves whole videos in av1_files as MP4 files. The planes that a reader must make stand beside them, for
// another reader
#include "codecs/zip/zip.h"
#include "formats/av1/av1.h"
#include "formats/av1/av1_write.h"
#include "formats/mp4/mp4.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/owners.h"
#include "platform/platform.h"
#include "platform/platform_pool.h"
#include "utils/test/support/suite.h"

#define WIDTH 150u
#define HEIGHT 70u
#define PIXELS (WIDTH * HEIGHT)
#define FILE_BYTES (PIXELS * 8u)
// the kinds of the parts of a stream: the head of the video, and a frame
#define PART_VIDEO 0x0au
#define PART_FRAME 0x32u
// the frames of a video that the suite leaves, and the count of frames from one key frame to the next one
#define FRAMES 24u
#define KEYS 10u
#define VIDEO_BYTES (1u << 20u)
// the bytes of the three planes of a frame
#define PLANES_BYTES (PIXELS + (2u * (WIDTH / 2u) * (HEIGHT / 2u)))

static Color s_pixels[PIXELS];
static unsigned char s_file[FILE_BYTES];
static void *s_video;

void setUp(void)
{
    cli_unity_begun();
    const Av1Cfg sides = {.width = WIDTH, .height = HEIGHT};
    s_video = g_platform_guard->temporary_buf_alloc((embed_word)av1_video_bytes(&sides), g_checks_owner);
    TEST_ASSERT_NOT_NULL(s_video);
    TEST_ASSERT_EQUAL_UINT(
        AV1_WRITTEN,
        av1_video_begun(
            &(Av1Cfg){.video = s_video, .width = WIDTH, .height = HEIGHT, .rate = 30u, .quality = 80u, .effort = 3u}));
}

void tearDown(void)
{
    g_platform_guard->buf_release(s_video, g_checks_owner);
}

// squares of two colors that go `step` pixels to the right
static void squares_drawn(unsigned int step)
{
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const unsigned int x = (at % WIDTH) + 64u - step;
        const unsigned int y = at / WIDTH;
        s_pixels[at] = ((((x / 16u) + (y / 16u)) & 1u) != 0u) ? RGBA(200u, 60u, 30u, 255u) : RGBA(20u, 90u, 160u, 255u);
    }
}

// the pixels as the next frame, with its size
static unsigned long long frame_put(unsigned int key)
{
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_UINT(
        AV1_WRITTEN,
        av1_video_frame(&(Av1Cfg){
            .video = s_video, .raster = &raster, .key = key, .out = s_file, .room = FILE_BYTES, .size_out = &size}));
    return size;
}

// the mean square between the luma of the raster and the plane `plane`, in hundredths
static unsigned int apart_from(const Av1Plane *plane)
{
    // the cell has the work at its start
    const Av1Work *const work = (const Av1Work *)s_video;
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const unsigned int x = at % WIDTH;
        const unsigned int y = at / WIDTH;
        const int less =
            (int)work->from[0].pixels[(y * work->from[0].stride) + x] - (int)plane->pixels[(y * plane->stride) + x];
        // a square is not below 0
        sum += (unsigned long long)(less * less);
    }
    return (unsigned int)((sum * 100ULL) / PIXELS);
}

// the same for the luma that a reader makes
static unsigned int apart(void)
{
    return apart_from(&((const Av1Work *)s_video)->last[0]);
}

// a ramp that a low quality cuts into flat blocks
static void ramp_drawn(void)
{
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const unsigned int gray = 40u + (at % WIDTH) + (at / WIDTH);
        s_pixels[at] = RGBA(gray, gray, gray, 255u);
    }
}

// the video begun again with a quality that leaves edges between the blocks
static void video_rough(void)
{
    TEST_ASSERT_EQUAL_UINT(
        AV1_WRITTEN,
        av1_video_begun(
            &(Av1Cfg){.video = s_video, .width = WIDTH, .height = HEIGHT, .rate = 30u, .quality = 10u, .effort = 3u}));
}

void test_a_key_frame_has_the_head_of_the_video(void)
{
    squares_drawn(0u);
    const unsigned long long size = frame_put(0u);
    TEST_ASSERT_GREATER_THAN_UINT64(30ULL, size);
    TEST_ASSERT_EQUAL_UINT(PART_VIDEO, s_file[0]);
    TEST_ASSERT_EQUAL_UINT(PART_FRAME, s_file[2u + s_file[1]]);
    TEST_ASSERT_LESS_THAN_UINT(400u, apart());
}

void test_a_frame_after_it_takes_the_one_before(void)
{
    // no edge of these squares is at the edge of a block
    squares_drawn(5u);
    const unsigned long long key = frame_put(0u);
    squares_drawn(8u);
    const unsigned long long moved = frame_put(0u);
    TEST_ASSERT_EQUAL_UINT(PART_FRAME, s_file[0]);
    TEST_ASSERT_LESS_THAN_UINT64(key, moved);
    TEST_ASSERT_LESS_THAN_UINT(400u, apart());
    // a picture that stays takes a few bytes
    TEST_ASSERT_LESS_THAN_UINT64(60ULL, frame_put(0u));
    // the caller asks for a key frame
    (void)frame_put(1u);
    TEST_ASSERT_EQUAL_UINT(PART_VIDEO, s_file[0]);
}

void test_the_setup_has_the_head_of_the_video(void)
{
    unsigned char setup[AV1_SETUP];
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_UINT(AV1_WRITTEN,
                           av1_setup(&(Av1Cfg){.video = s_video, .out = setup, .room = AV1_SETUP, .size_out = &size}));
    squares_drawn(0u);
    (void)frame_put(1u);
    // the marker with the version, the kind of the chroma, and the same head as in the stream
    TEST_ASSERT_EQUAL_UINT(0x81u, setup[0]);
    TEST_ASSERT_EQUAL_UINT(0x0cu, setup[2]);
    TEST_ASSERT_EQUAL_UINT64(4ULL + 2ULL + s_file[1], size);
    TEST_ASSERT_EQUAL_MEMORY(s_file, &setup[4], (embed_word)(size - 4ULL));
    TEST_ASSERT_EQUAL_UINT(AV1_LARGE,
                           av1_setup(&(Av1Cfg){.video = s_video, .out = setup, .room = 8ULL, .size_out = &size}));
}

void test_the_bytes_of_the_cell_hold_for_each_count_of_processors(void)
{
    const Av1Cfg sides = {.width = WIDTH, .height = HEIGHT * 8u};
    platform_processors_limited(1u);
    const unsigned long long one = av1_video_bytes(&sides);
    platform_processors_limited(0u);
    TEST_ASSERT_EQUAL_UINT64(one, av1_video_bytes(&sides));
}

void test_a_wrong_side_and_a_short_room_are_refusals(void)
{
    const Raster other = {.width = WIDTH - 1u, .height = HEIGHT, .pixels = s_pixels};
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    unsigned long long size = 7ULL;
    squares_drawn(0u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, av1_bound(&(Av1Cfg){.width = 0u, .height = 4u}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, av1_video_bytes(&(Av1Cfg){.width = AV1_SIDE + 1u, .height = 4u}));
    TEST_ASSERT_EQUAL_UINT(
        AV1_RANGE, av1_video_begun(&(Av1Cfg){.video = s_video, .width = WIDTH, .height = HEIGHT, .quality = 101u}));
    TEST_ASSERT_EQUAL_UINT(
        AV1_RANGE, av1_video_frame(&(Av1Cfg){
                       .video = s_video, .raster = &other, .out = s_file, .room = FILE_BYTES, .size_out = &size}));
    // a room for no head of a frame, and one for the heads alone
    static const unsigned long long s_rooms[2] = {4ULL, 330ULL};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(
            AV1_LARGE,
            av1_video_frame(
                &(Av1Cfg){.video = s_video, .raster = &raster, .out = s_file, .room = s_rooms[at], .size_out = &size}));
    }
    TEST_ASSERT_EQUAL_UINT64(7ULL, size);
    // the frame after a refusal is a key frame
    (void)frame_put(0u);
    TEST_ASSERT_EQUAL_UINT(PART_VIDEO, s_file[0]);
}

void test_a_frame_shows_the_colors_that_a_reader_gives(void)
{
    static Color s_shown[PIXELS];
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    const Raster shown = {.width = WIDTH, .height = HEIGHT, .pixels = s_shown};
    const Raster other = {.width = WIDTH, .height = HEIGHT - 1u, .pixels = s_shown};
    unsigned long long size = 0ULL;
    squares_drawn(0u);
    Av1Cfg frame = {
        .video = s_video, .raster = &raster, .shown = &other, .out = s_file, .room = FILE_BYTES, .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(AV1_RANGE, av1_video_frame(&frame));
    frame.shown = &shown;
    TEST_ASSERT_EQUAL_UINT(AV1_WRITTEN, av1_video_frame(&frame));
    // the middle of a square of each color
    const unsigned int places[2] = {(8u * WIDTH) + 8u, (8u * WIDTH) + 24u};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const Color given = s_pixels[places[at]];
        const Color back = s_shown[places[at]];
        const int red = (int)RED_OF(given) - (int)RED_OF(back);
        const int green = (int)GREEN_OF(given) - (int)GREEN_OF(back);
        const int blue = (int)BLUE_OF(given) - (int)BLUE_OF(back);
        // a square is not below 0
        TEST_ASSERT_LESS_THAN_UINT(200u, (unsigned int)((red * red) + (green * green) + (blue * blue)));
        TEST_ASSERT_EQUAL_UINT(255u, ALPHA_OF(back));
    }
}

void test_the_filter_brings_a_frame_nearer_to_its_raster(void)
{
    const Av1Work *const work = (const Av1Work *)s_video;
    video_rough();
    ramp_drawn();
    (void)frame_put(1u);
    // the filter has a strength, and its frame is nearer than the one before the filter
    TEST_ASSERT_GREATER_THAN_UINT(0u, work->strengths[0]);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(AV1_STRENGTH_MOST, work->strengths[0]);
    TEST_ASSERT_EQUAL_UINT(work->strengths[0], work->strengths[1]);
    TEST_ASSERT_LESS_THAN_UINT(apart_from(&work->made[0]), apart());
}

void test_a_frame_has_the_same_bytes_for_each_count_of_processors(void)
{
    static unsigned char s_alone[FILE_BYTES];
    ramp_drawn();
    platform_processors_limited(1u);
    video_rough();
    const unsigned long long alone = frame_put(1u);
    TEST_ASSERT_EQUAL_UINT(1u, ((const Av1Work *)s_video)->workers_count);
    memor.cpy(&(MemoriaCfg){.dst = s_alone, .src = s_file, .bytes = (embed_word)alone});
    platform_processors_limited(0u);
    video_rough();
    TEST_ASSERT_EQUAL_UINT64(alone, frame_put(1u));
    TEST_ASSERT_EQUAL_MEMORY(s_alone, s_file, (embed_word)alone);
}

// two colors, the second one from the pixel `x` to the right and from the pixel `y` down
static void corner_drawn(unsigned int x, unsigned int y)
{
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const int second = ((at % WIDTH) >= x) || ((at / WIDTH) >= y);
        s_pixels[at] = second ? RGBA(20u, 90u, 160u, 255u) : RGBA(200u, 60u, 30u, 255u);
    }
}

// the block at the pixel `x`, `y` has the sides 2 to the power `wide` and 2 to the power `high`
static void block_checked(unsigned int x, unsigned int y, unsigned int wide, unsigned int high)
{
    const Av1Unit *const unit = av1_unit((const Av1Work *)s_video, x, y);
    TEST_ASSERT_EQUAL_UINT(wide, unit->wide);
    TEST_ASSERT_EQUAL_UINT(high, unit->high);
}

void test_the_edge_of_a_frame_takes_the_half_inside_it(void)
{
    // The frame has 152 by 72 pixels in whole units. The third superblock has 24 pixels across, and the second row 8
    corner_drawn(WIDTH, HEIGHT);
    for (unsigned int frame = 0u; frame < 2u; frame += 1u)
    {
        (void)frame_put(1u - frame);
        block_checked(0u, 0u, 6u, 6u);
        block_checked(128u, 0u, 5u, 6u);
        block_checked(0u, 64u, 6u, 5u);
        // both edges cut the last square, which is thus four squares, and the lower edge cuts the first of them once
        // more
        block_checked(128u, 64u, 5u, 4u);
        TEST_ASSERT_LESS_THAN_UINT(400u, apart());
    }
}

void test_the_least_effort_tries_no_halves(void)
{
    const Av1Work *const work = (const Av1Work *)s_video;
    TEST_ASSERT_EQUAL_UINT(
        AV1_WRITTEN,
        av1_video_begun(
            &(Av1Cfg){.video = s_video, .width = WIDTH, .height = HEIGHT, .rate = 30u, .quality = 80u, .effort = 1u}));
    corner_drawn(32u, 32u);
    (void)frame_put(1u);
    for (unsigned int at = 0u; at < (work->across * work->down); at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(work->units[at].wide, work->units[at].high);
    }
}

// squares that go to the right and down over a ramp, a thin bar that goes against them, and a field that looks like
// chance
static void scene_drawn(unsigned int frame)
{
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const unsigned int x = at % WIDTH;
        const unsigned int y = at / WIDTH;
        const unsigned int ramp = (x + 192u) - (3u * frame);
        const unsigned int low = (y + 64u) - frame;
        const unsigned int bar = (x + (5u * frame)) % 70u;
        unsigned int value = ((((x > 100u) && (y > 40u)) ? (frame / 4u) : 0u) * PIXELS + at) * 2654435769u;
        value ^= value >> 15u;
        value *= 2246822519u;
        value ^= value >> 13u;
        Color color = ((((ramp / 24u) + (low / 12u)) & 1u) != 0u) ? RGBA(190u, 40u + (ramp & 31u), 30u, 255u)
                                                                  : RGBA(20u, 90u, 120u + (low & 31u), 255u);
        color = (bar < 5u) ? RGBA(240u, 240u, 60u, 255u) : color;
        s_pixels[at] =
            ((x > 100u) && (y > 40u)) ? RGBA(value & 255u, (value >> 8u) & 255u, (value >> 16u) & 255u, 255u) : color;
    }
}

// fields of stripes, each field along a direction of its own. The directions change with the frames
static void stripes_drawn(unsigned int frame)
{
    // the steps of a stripe for a pixel to the right and for one down
    static const signed char s_ways[16][2] = {{16, 0},   {16, 3},  {15, 6},  {14, 8},  {11, 11}, {8, 14},
                                              {6, 15},   {3, 16},  {0, 16},  {-3, 16}, {-6, 15}, {-8, 14},
                                              {-11, 11}, {-14, 8}, {-15, 6}, {-16, 3}};
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const unsigned int x = at % WIDTH;
        const unsigned int y = at / WIDTH;
        const signed char *const way = s_ways[((x / 25u) + (3u * (y / 24u)) + (5u * frame)) % 16u];
        // the sum is above 0, as the greatest step back is 16 for each of 150 pixels
        const unsigned int place = (unsigned int)((way[0] * (int)x) + (way[1] * (int)y) + 4096);
        const unsigned int step = (place / 16u) % 14u;
        const unsigned int gray = 40u + (25u * ((step < 7u) ? step : (14u - step)));
        s_pixels[at] = RGBA(gray, 220u - gray, 90u, 255u);
    }
}

// the planes that a reader makes put at `out`, without the pixels past the frame
static void planes_kept(unsigned char *out)
{
    const Av1Work *const work = (const Av1Work *)s_video;
    for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
    {
        const unsigned int half = (plane != 0u) ? 1u : 0u;
        for (unsigned int y = 0u; y < (HEIGHT >> half); y += 1u)
        {
            memor.cpy(
                &(MemoriaCfg){.dst = out,
                              .src = work->last[plane].pixels + ((unsigned long long)y * work->last[plane].stride),
                              .bytes = WIDTH >> half});
            out += WIDTH >> half;
        }
    }
}

// the scene `drawn` as an MP4 file at `path` with its planes at `planes`
static void video_left(void (*drawn)(unsigned int frame), unsigned int quality, unsigned int effort, const char *path,
                       const char *planes)
{
    static unsigned char s_whole[VIDEO_BYTES];
    static unsigned char s_planes[FRAMES * PLANES_BYTES];
    unsigned int sizes[FRAMES];
    unsigned int lasts[FRAMES];
    unsigned int keys[FRAMES];
    unsigned long long places[FRAMES];
    unsigned int keys_count = 0u;
    unsigned char setup[AV1_SETUP];
    unsigned long long setup_bytes = 0ULL;
    TEST_ASSERT_EQUAL_UINT(
        AV1_WRITTEN,
        av1_video_begun(&(Av1Cfg){
            .video = s_video, .width = WIDTH, .height = HEIGHT, .rate = 30u, .quality = quality, .effort = effort}));
    TEST_ASSERT_EQUAL_UINT(
        AV1_WRITTEN, av1_setup(&(Av1Cfg){.video = s_video, .out = setup, .room = AV1_SETUP, .size_out = &setup_bytes}));
    unsigned long long size = 0ULL;
    Mp4Cfg file = {.width = WIDTH,
                   .height = HEIGHT,
                   .rate = 30u,
                   .frames = FRAMES,
                   .sizes = sizes,
                   .places = places,
                   .lasts = lasts,
                   .keys = keys,
                   .keys_count = FRAMES,
                   .setup = setup,
                   // a setup has at most AV1_SETUP bytes
                   .setup_bytes = (unsigned int)setup_bytes,
                   .out = s_whole,
                   .size_out = &size};
    file.head = formats_mp4.head_bytes(&file);
    file.room = file.head;
    unsigned long long at = file.head;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        const unsigned int key = ((frame % KEYS) == 0u) ? 1u : 0u;
        drawn(frame);
        const unsigned long long bytes = frame_put(key);
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(VIDEO_BYTES, at + bytes);
        memor.cpy(&(MemoriaCfg){.dst = &s_whole[at], .src = s_file, .bytes = (embed_word)bytes});
        places[frame] = at;
        // a frame of the suite is far below 4 GiB
        sizes[frame] = (unsigned int)bytes;
        lasts[frame] = 1u;
        keys[keys_count] = frame;
        keys_count += key;
        at += bytes;
        planes_kept(&s_planes[(unsigned long long)frame * PLANES_BYTES]);
    }
    file.keys_count = keys_count;
    file.bytes = at - file.head;
    TEST_ASSERT_EQUAL_UINT(MP4_WRITTEN, formats_mp4.head(&file));
    (void)platform_folder_made("av1_files");
    TEST_ASSERT_TRUE(platform_file_written(path, s_whole, at));
    TEST_ASSERT_TRUE(platform_file_written(planes, s_planes, EMBED_SIZEOF(s_planes)));
}

void test_a_scene_has_both_ways_of_the_halves(void)
{
    const Av1Work *const work = (const Av1Work *)s_video;
    unsigned int level = 0u;
    unsigned int upright = 0u;
    for (unsigned int frame = 0u; frame < 4u; frame += 1u)
    {
        scene_drawn(frame);
        (void)frame_put(0u);
        // the units of the two superblocks that no edge of the frame cuts
        for (unsigned int at = 0u; at < (16u * 8u); at += 1u)
        {
            const Av1Unit *const unit = &work->units[((at / 16u) * work->across) + (at % 16u)];
            level += (unit->wide > unit->high) ? 1u : 0u;
            upright += (unit->wide < unit->high) ? 1u : 0u;
        }
    }
    TEST_ASSERT_GREATER_THAN_UINT(0u, level);
    TEST_ASSERT_GREATER_THAN_UINT(0u, upright);
}

void test_whole_videos_go_into_mp4_files(void)
{
    video_left(scene_drawn, 80u, 3u, "av1_files/middle.mp4", "av1_files/middle.yuv");
    video_left(scene_drawn, 5u, 2u, "av1_files/rough.mp4", "av1_files/rough.yuv");
    video_left(scene_drawn, 100u, 5u, "av1_files/best.mp4", "av1_files/best.yuv");
    video_left(stripes_drawn, 90u, 6u, "av1_files/stripes.mp4", "av1_files/stripes.yuv");
    video_left(stripes_drawn, 40u, 3u, "av1_files/stripes_low.mp4", "av1_files/stripes_low.yuv");
}

// the frames of a video of more than one tile
#define WIDE_FRAMES 3u

// A video of `width` by `height` as an MP4 file at `path`, with the planes that a reader makes at `planes`. A frame
// past 4096 pixels across has a tile for each part of it, and so has one past the most area of a tile. The answer is
// the sum of the file
static unsigned int wide_left(unsigned int width, unsigned int height, const char *path, const char *planes)
{
    const unsigned long long pixels_count = (unsigned long long)width * height;
    const unsigned long long plane_bytes = pixels_count + (2ULL * (width / 2u) * (height / 2u));
    const unsigned long long frame_room = pixels_count * 3ULL;
    Color *const pixels =
        g_platform_guard->temporary_buf_alloc((embed_word)(pixels_count * sizeof(Color)), g_checks_owner);
    unsigned char *const whole =
        g_platform_guard->temporary_buf_alloc((embed_word)(WIDE_FRAMES * frame_room), g_checks_owner);
    unsigned char *const kept =
        g_platform_guard->temporary_buf_alloc((embed_word)(WIDE_FRAMES * plane_bytes), g_checks_owner);
    const Av1Cfg sides = {.width = width, .height = height};
    void *const video = g_platform_guard->temporary_buf_alloc((embed_word)av1_video_bytes(&sides), g_checks_owner);
    TEST_ASSERT_TRUE((pixels != EMBED_NULL) && (whole != EMBED_NULL) && (kept != EMBED_NULL) && (video != EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(
        AV1_WRITTEN, av1_video_begun(&(Av1Cfg){
                         .video = video, .width = width, .height = height, .rate = 30u, .quality = 60u, .effort = 1u}));
    unsigned char setup[AV1_SETUP];
    unsigned long long setup_bytes = 0ULL;
    TEST_ASSERT_EQUAL_UINT(
        AV1_WRITTEN, av1_setup(&(Av1Cfg){.video = video, .out = setup, .room = AV1_SETUP, .size_out = &setup_bytes}));
    unsigned int sizes[WIDE_FRAMES];
    unsigned int lasts[WIDE_FRAMES];
    unsigned int keys[WIDE_FRAMES] = {0u};
    unsigned long long places[WIDE_FRAMES];
    unsigned long long size = 0ULL;
    Mp4Cfg file = {.width = width,
                   .height = height,
                   .rate = 30u,
                   .frames = WIDE_FRAMES,
                   .sizes = sizes,
                   .places = places,
                   .lasts = lasts,
                   .keys = keys,
                   .keys_count = WIDE_FRAMES,
                   .setup = setup,
                   .setup_bytes = (unsigned int)setup_bytes,
                   .out = whole,
                   .size_out = &size};
    file.head = formats_mp4.head_bytes(&file);
    file.room = file.head;
    unsigned long long at = file.head;
    unsigned char *planes_at = kept;
    for (unsigned int frame = 0u; frame < WIDE_FRAMES; frame += 1u)
    {
        for (unsigned long long one = 0ULL; one < pixels_count; one += 1ULL)
        {
            // squares over a ramp that go to the right, with the places about the edge of a tile among them
            const unsigned int x = (unsigned int)(one % width) + (3u * frame);
            const unsigned int y = (unsigned int)(one / width);
            const unsigned int square = ((x / 24u) + (y / 20u)) & 1u;
            pixels[one] = RGBA(square ? 200u : (x & 127u), 40u + (y & 63u), square ? 30u : 160u, 255u);
        }
        const Raster raster = {.pixels = pixels, .width = width, .height = height};
        unsigned long long bytes = 0ULL;
        TEST_ASSERT_EQUAL_UINT(AV1_WRITTEN, av1_video_frame(&(Av1Cfg){.video = video,
                                                                      .raster = &raster,
                                                                      .key = (frame == 0u) ? 1u : 0u,
                                                                      .out = &whole[at],
                                                                      .room = (WIDE_FRAMES * frame_room) - at,
                                                                      .size_out = &bytes}));
        places[frame] = at;
        // a frame of the suite is far below 4 GiB
        sizes[frame] = (unsigned int)bytes;
        lasts[frame] = 1u;
        at += bytes;
        const Av1Work *const work = (const Av1Work *)video;
        for (unsigned int plane = 0u; plane < AV1_PLANES; plane += 1u)
        {
            const unsigned int half = (plane != 0u) ? 1u : 0u;
            for (unsigned int y = 0u; y < (height >> half); y += 1u)
            {
                memor.cpy(
                    &(MemoriaCfg){.dst = planes_at,
                                  .src = work->last[plane].pixels + ((unsigned long long)y * work->last[plane].stride),
                                  .bytes = width >> half});
                planes_at += width >> half;
            }
        }
    }
    file.keys_count = 1u;
    file.bytes = at - file.head;
    TEST_ASSERT_EQUAL_UINT(MP4_WRITTEN, formats_mp4.head(&file));
    (void)platform_folder_made("av1_files");
    TEST_ASSERT_TRUE(platform_file_written(path, whole, at));
    TEST_ASSERT_TRUE(platform_file_written(planes, kept, WIDE_FRAMES * plane_bytes));
    const unsigned int sum = (unsigned int)zip_crc32(whole, at);
    g_platform_guard->buf_release(video, g_checks_owner);
    g_platform_guard->buf_release(kept, g_checks_owner);
    g_platform_guard->buf_release(whole, g_checks_owner);
    g_platform_guard->buf_release(pixels, g_checks_owner);
    return sum;
}

void test_a_frame_past_the_side_of_a_tile_has_two(void)
{
    // ffmpeg reads this file to the planes beside it
    TEST_ASSERT_EQUAL_HEX32(0x81B0A431u, wide_left(4104u, 72u, "av1_files/wide.mp4", "av1_files/wide.yuv"));
}

void test_the_tiles_of_each_size_are_inside_their_bounds(void)
{
    static const unsigned int s_sides[][2] = {{1u, 1u},        {4096u, 2304u},   {4097u, 64u},
                                              {4096u, 2305u},  {5000u, 3000u},   {8192u, 4352u},
                                              {16384u, 8704u}, {16384u, 16384u}, {64u, 16384u}};
    static Av1Work s_work;
    for (unsigned int at = 0u; at < (sizeof(s_sides) / sizeof(s_sides[0])); at += 1u)
    {
        s_work.width = s_sides[at][0];
        s_work.height = s_sides[at][1];
        s_work.across = (s_work.width + AV1_LITTLE - 1u) / AV1_LITTLE;
        s_work.down = (s_work.height + AV1_LITTLE - 1u) / AV1_LITTLE;
        av1_tiles_found(&s_work);
        const Av1Tiles *const tiles = &s_work.tiles;
        // the bounds of the format: 64 tiles each way, 4096 pixels across, and 4096 by 2304 pixels in one
        TEST_ASSERT_TRUE((tiles->across >= 1u) && (tiles->across <= 64u) && (tiles->down >= 1u) &&
                         (tiles->down <= 64u));
        TEST_ASSERT_TRUE((tiles->width * 64u) <= 4096u);
        TEST_ASSERT_TRUE(((unsigned long long)tiles->width * tiles->height * 4096ULL) <= (4096ULL * 2304ULL));
        TEST_ASSERT_TRUE((tiles->width * tiles->across * 64u) >= s_work.width);
        TEST_ASSERT_TRUE((tiles->height * tiles->down * 64u) >= s_work.height);
    }
}

void test_a_video_has_the_level_of_the_format(void)
{
    // the sizes and the rates of Annex A of the format, and the number of the level of each
    static const unsigned int s_videos[][4] = {
        {426u, 240u, 30u, 0u},     {640u, 360u, 30u, 1u},     {854u, 480u, 30u, 4u},    {1280u, 720u, 30u, 5u},
        {1920u, 1080u, 30u, 8u},   {1920u, 1080u, 60u, 9u},   {3840u, 2160u, 30u, 12u}, {3840u, 2160u, 60u, 13u},
        {3840u, 2160u, 120u, 14u}, {7680u, 4320u, 30u, 16u},  {7680u, 4320u, 60u, 17u}, {7680u, 4320u, 120u, 18u},
        {7680u, 4320u, 240u, 31u}, {16384u, 16384u, 1u, 31u}, {2050u, 64u, 30u, 1u}};
    static Av1Work s_work;
    for (unsigned int at = 0u; at < (sizeof(s_videos) / sizeof(s_videos[0])); at += 1u)
    {
        s_work.width = s_videos[at][0];
        s_work.height = s_videos[at][1];
        s_work.rate = s_videos[at][2];
        TEST_ASSERT_EQUAL_UINT(s_videos[at][3], av1_level(&s_work));
    }
}

// the count of the units with a slanted mode in the last column of the frame and in its last row
static void slants_counted(unsigned int *right, unsigned int *lower)
{
    const Av1Work *const work = (const Av1Work *)s_video;
    for (unsigned int at = 0u; at < (work->across * work->down); at += 1u)
    {
        const Av1Unit *const unit = &work->units[at];
        const int slanted = (unit->moved == 0u) && AV1_HAS_DIRECTION(unit->mode) && (unit->mode > AV1_ACROSS);
        *right += (slanted && ((at % work->across) == (work->across - 1u))) ? 1u : 0u;
        *lower += (slanted && ((at / work->across) == (work->down - 1u))) ? 1u : 0u;
    }
}

void test_stripes_take_slanted_modes_up_to_the_edges_of_the_frame(void)
{
    unsigned int right = 0u;
    unsigned int lower = 0u;
    for (unsigned int frame = 0u; frame < 8u; frame += 1u)
    {
        stripes_drawn(frame);
        (void)frame_put(1u);
        slants_counted(&right, &lower);
        TEST_ASSERT_LESS_THAN_UINT(900u, apart());
    }
    TEST_ASSERT_GREATER_THAN_UINT(0u, right);
    TEST_ASSERT_GREATER_THAN_UINT(0u, lower);
    // the least effort has no such mode
    TEST_ASSERT_EQUAL_UINT(
        AV1_WRITTEN,
        av1_video_begun(
            &(Av1Cfg){.video = s_video, .width = WIDTH, .height = HEIGHT, .rate = 30u, .quality = 80u, .effort = 1u}));
    right = 0u;
    lower = 0u;
    stripes_drawn(0u);
    (void)frame_put(1u);
    slants_counted(&right, &lower);
    TEST_ASSERT_EQUAL_UINT(0u, right + lower);
}

// the side of the field of pixels that a prediction starts from, and the first pixel of the block both ways
#define FIELD 260u
#define FIELD_AT 70u

static unsigned char s_field[FIELD * FIELD];

// The pixel `at` of the row above the block, or of the column to its left where `down` is 1. The pixel -1 is the
// corner. Past the pixels that a reader has, the last one stands
static int beside_at(const Av1Beside *beside, int at, int down)
{
    const int side = 1 << (down ? beside->high : beside->wide);
    const int more = down ? beside->foot : beside->right;
    const int inside = (int)(down ? beside->down : beside->across);
    const int ready = more ? (2 * side) : side;
    const int count = (ready < inside) ? ready : inside;
    const int place = (at < count) ? at : (count - 1);
    // the field has pixels on each side of the block
    const long long step = down ? (((long long)place * FIELD) - 1LL) : ((long long)place - (long long)FIELD);
    return beside->to[(at < 0) ? (-1LL - (long long)FIELD) : step];
}

// the pixel `x`, `y` of a prediction along `angle`, in the order of the text of section 7.11.2.4
static int slanted_at(const Av1Beside *beside, int angle, int x, int y)
{
    // the slope of each angle in degrees
    static const unsigned short s_slopes[88] = {
        [3] = 1023u, [6] = 547u,  [9] = 372u,  [14] = 273u, [17] = 215u, [20] = 178u, [23] = 151u,
        [26] = 132u, [29] = 116u, [32] = 102u, [36] = 90u,  [39] = 80u,  [42] = 71u,  [45] = 64u,
        [48] = 57u,  [51] = 51u,  [54] = 45u,  [58] = 40u,  [61] = 35u,  [64] = 31u,  [67] = 27u,
        [70] = 23u,  [73] = 19u,  [76] = 15u,  [81] = 11u,  [84] = 7u,   [87] = 3u};
    const int last = (1 << beside->wide) + (1 << beside->high) - 1;
    int down = 0;
    int along = 0;
    if (angle < 90)
    {
        along = ((y + 1) * s_slopes[angle]) + (x * 64);
        if ((along >> 6) >= last)
        {
            return beside_at(beside, last, 0);
        }
    }
    else if (angle < 180)
    {
        along = (x * 64) - ((y + 1) * s_slopes[180 - angle]);
        if ((along >> 6) < -1)
        {
            down = 1;
            along = (y * 64) - ((x + 1) * s_slopes[angle - 90]);
        }
    }
    else
    {
        down = 1;
        along = ((x + 1) * s_slopes[270 - angle]) + (y * 64);
    }
    const int part = (along >> 1) & 31;
    const int first = along >> 6;
    return ((beside_at(beside, first, down) * (32 - part)) + (beside_at(beside, first + 1, down) * part) + 16) >> 5;
}

// Each angle of a block of the sides `wide` and `high`. The frame has `across` and `down` halves of its sides from its
// first pixel on
static void angles_checked(unsigned int wide, unsigned int high, unsigned int across, unsigned int down)
{
    static const unsigned char s_angles[9] = {0u, 90u, 180u, 45u, 135u, 113u, 157u, 203u, 67u};
    static unsigned char s_out[AV1_SIDE_MOST * AV1_SIDE_MOST];
    for (unsigned int way = 0u; way < (4u * 8u * 7u); way += 1u)
    {
        const unsigned int mode = AV1_UP + ((way / 4u) % 8u);
        // the turn is -3 to 3
        const int turn = (int)(way / 32u) - 3;
        const int angle = s_angles[mode] + (3 * turn);
        const Av1Beside beside = {.to = &s_field[(FIELD_AT * FIELD) + FIELD_AT],
                                  .stride = FIELD,
                                  .wide = wide,
                                  .high = high,
                                  .above = 1,
                                  .left = 1,
                                  .across = (across << wide) / 2u,
                                  .down = (down << high) / 2u,
                                  .right = (way & 1u) != 0u,
                                  .foot = (way & 2u) != 0u};
        if ((angle == 90) || (angle == 180))
        {
            continue;
        }
        av1_predicted(&beside, AV1_TURNED(mode, turn), s_out);
        for (unsigned int at = 0u; at < (1u << (wide + high)); at += 1u)
        {
            const unsigned int x = at & ((1u << wide) - 1u);
            const unsigned int y = at >> wide;
            // both sides are at most 64
            TEST_ASSERT_EQUAL_INT(slanted_at(&beside, angle, (int)x, (int)y), s_out[(y * AV1_SIDE_MOST) + x]);
        }
    }
}

void test_each_angle_takes_the_pixels_of_its_line(void)
{
    for (unsigned int at = 0u; at < (FIELD * FIELD); at += 1u)
    {
        unsigned int value = (at * 2654435769u) + 77u;
        value ^= value >> 15u;
        value *= 2246822519u;
        // the high byte of the number
        s_field[at] = (unsigned char)(value >> 24u);
    }
    for (unsigned int wide = AV1_LEAST; wide <= AV1_BLOCK_MOST; wide += 1u)
    {
        for (unsigned int high = AV1_LEAST; high <= AV1_BLOCK_MOST; high += 1u)
        {
            if ((wide > (high + 1u)) || (high > (wide + 1u)))
            {
                continue;
            }
            // the block far inside the frame, at its right edge, at its lower edge, and cut by both edges
            angles_checked(wide, high, 5u, 5u);
            angles_checked(wide, high, 2u, 5u);
            angles_checked(wide, high, 5u, 2u);
            angles_checked(wide, high, 1u, 1u);
            angles_checked(wide, high, 3u, 3u);
        }
    }
}

void test_each_bound_of_a_video_of_av1(void)
{
    static const unsigned int s_rows[][4] = {{0u, 8u, 0u, 0u},
                                             {8u, 0u, 0u, 0u},
                                             {AV1_SIDE + 1u, 8u, 0u, 0u},
                                             {8u, AV1_SIDE + 1u, 0u, 0u},
                                             {8u, 8u, AV1_QUALITY_MOST + 1u, 0u},
                                             {8u, 8u, 0u, AV1_EFFORT_MOST + 1u}};
    for (unsigned int at = 0u; at < (sizeof(s_rows) / sizeof(s_rows[0])); at += 1u)
    {
        const Av1Cfg video = {.width = s_rows[at][0],
                              .height = s_rows[at][1],
                              .rate = 30u,
                              .quality = s_rows[at][2],
                              .effort = s_rows[at][3]};
        // the first four have no size
        TEST_ASSERT_TRUE((at >= 4u) == (av1_bound(&video) != 0ULL));
        TEST_ASSERT_TRUE((at >= 4u) == (av1_video_bytes(&video) != 0ULL));
        TEST_ASSERT_EQUAL_UINT(AV1_RANGE, av1_video_begun(&video));
    }
    TEST_ASSERT_TRUE(av1_bound(&(Av1Cfg){.width = AV1_SIDE, .height = AV1_SIDE}) != 0ULL);
}
