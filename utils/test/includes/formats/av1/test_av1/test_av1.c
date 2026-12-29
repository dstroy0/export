// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_av1.c: the cases of the source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/formats/av1/av1_video.c
// includes/formats/av1/av1_heads.c
// includes/formats/av1/av1_strength.c
// includes/formats/av1/av1_blocks.c
// includes/formats/av1/av1_put.c
// The suite leaves whole videos in av1_files as MP4 files. The planes that a reader must make stand beside them, for
// another reader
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
    TEST_ASSERT_EQUAL_UINT(AV1_LARGE,
                           av1_video_frame(&(Av1Cfg){
                               .video = s_video, .raster = &raster, .out = s_file, .room = 330ULL, .size_out = &size}));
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

// the scene as an MP4 file at `path` with its planes at `planes`
static void video_left(unsigned int quality, unsigned int effort, const char *path, const char *planes)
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
        scene_drawn(frame);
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
    video_left(80u, 3u, "av1_files/middle.mp4", "av1_files/middle.yuv");
    video_left(5u, 2u, "av1_files/rough.mp4", "av1_files/rough.yuv");
    video_left(100u, 5u, "av1_files/best.mp4", "av1_files/best.yuv");
}
