// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_prores.c: the cases of the source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/formats/prores/prores.c
#include "endian/endian.h"
#include "formats/prores/prores.h"
#include "platform/owners.h"
#include "platform/platform_pool.h"
#include "utils/test/support/suite.h"

#define WIDTH 150u
#define HEIGHT 35u
#define PIXELS (WIDTH * HEIGHT)
#define FILE_BYTES (PIXELS * 16u)

static Color s_pixels[PIXELS];
static Color s_shown[PIXELS];
static unsigned char s_file[FILE_BYTES];

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the big number of `width` bytes at the place `at` of the frame
static unsigned long long number_at(unsigned int at, mmgr_endian_width width)
{
    return magna_extremitas.rd(&(EndianCfg){.src = &s_file[at], .width = width});
}

// a slope of colors whose alpha falls from one side to the other, with clear pixels at the end of each row
static void slope_drawn(void)
{
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        const unsigned int x = at % WIDTH;
        const unsigned int y = at / WIDTH;
        const unsigned int alpha = (x < 100u) ? 255u : ((x < 125u) ? (255u - ((x - 100u) * 10u)) : 0u);
        s_pixels[at] = RGBA(x, y * 7u, 255u - x, alpha);
    }
}

// the slope as a frame of `quality`, with its size
static unsigned long long frame_made(unsigned int quality)
{
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    const Raster shown = {.width = WIDTH, .height = HEIGHT, .pixels = s_shown};
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_UINT(PRORES_WRITTEN, prores_frame(&(ProresCfg){.raster = &raster,
                                                                     .shown = &shown,
                                                                     .quality = quality,
                                                                     .out = s_file,
                                                                     .room = FILE_BYTES,
                                                                     .size_out = &size,
                                                                     .owner = g_checks_owner}));
    return size;
}

// the mean square of the colors that show, in hundredths
static unsigned int apart(void)
{
    unsigned long long sum = 0ULL;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        if (ALPHA_OF(s_pixels[at]) != 0u)
        {
            const int red = (int)RED_OF(s_pixels[at]) - (int)RED_OF(s_shown[at]);
            const int green = (int)GREEN_OF(s_pixels[at]) - (int)GREEN_OF(s_shown[at]);
            const int blue = (int)BLUE_OF(s_pixels[at]) - (int)BLUE_OF(s_shown[at]);
            // squares are not below 0
            sum += (unsigned long long)((red * red) + (green * green) + (blue * blue));
            count += 3u;
        }
    }
    return (unsigned int)((sum * 100ULL) / count);
}

void test_a_frame_has_its_head_and_the_sizes_of_its_slices(void)
{
    slope_drawn();
    const unsigned long long size = frame_made(90u);
    TEST_ASSERT_EQUAL_UINT64(size, number_at(0u, MMGR_ENDIAN_32));
    TEST_ASSERT_EQUAL_MEMORY("icpf", &s_file[4], 4u);
    TEST_ASSERT_EQUAL_UINT64(20ULL, number_at(8u, MMGR_ENDIAN_16));
    TEST_ASSERT_EQUAL_UINT64(WIDTH, number_at(16u, MMGR_ENDIAN_16));
    TEST_ASSERT_EQUAL_UINT64(HEIGHT, number_at(18u, MMGR_ENDIAN_16));
    // 10 macroblocks make a slice of 8 and one of 2, in 3 rows
    TEST_ASSERT_EQUAL_UINT64(size - 28ULL, number_at(29u, MMGR_ENDIAN_32));
    TEST_ASSERT_EQUAL_UINT64(6ULL, number_at(33u, MMGR_ENDIAN_16));
    unsigned long long sum = 36ULL + 12ULL;
    for (unsigned int slice = 0u; slice < 6u; slice += 1u)
    {
        sum += number_at(36u + (2u * slice), MMGR_ENDIAN_16);
    }
    TEST_ASSERT_EQUAL_UINT64(size, sum);
}

void test_the_colors_come_near_and_the_alpha_stays(void)
{
    slope_drawn();
    const unsigned long long best = frame_made(100u);
    TEST_ASSERT_TRUE(apart() < 100u);
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(ALPHA_OF(s_pixels[at]), ALPHA_OF(s_shown[at]));
    }
    const unsigned long long low = frame_made(10u);
    TEST_ASSERT_TRUE(low < best);
    TEST_ASSERT_TRUE(apart() < 6000u);
}

void test_a_frame_of_one_value_takes_few_bytes(void)
{
    memor.set(&(MemoriaCfg){.dst = s_pixels, .val = 255, .bytes = sizeof(s_pixels)});
    // the heads of 6 slices, and less than 40 bytes for what each one has
    TEST_ASSERT_TRUE(frame_made(90u) < (48ULL + (6ULL * 48ULL)));
    TEST_ASSERT_EQUAL_UINT32(0xffffffffu, s_shown[PIXELS - 1u]);
}

void test_a_value_outside_its_range_and_a_small_room_refuse(void)
{
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    unsigned long long size = 5ULL;
    ProresCfg frame = {.raster = &raster,
                       .quality = 101u,
                       .out = s_file,
                       .room = FILE_BYTES,
                       .size_out = &size,
                       .owner = g_checks_owner};
    slope_drawn();
    TEST_ASSERT_EQUAL_UINT(PRORES_RANGE, prores_frame(&frame));
    frame.quality = 90u;
    frame.room = 40ULL;
    TEST_ASSERT_EQUAL_UINT(PRORES_LARGE, prores_frame(&frame));
    frame.room = 300ULL;
    TEST_ASSERT_EQUAL_UINT(PRORES_LARGE, prores_frame(&frame));
    TEST_ASSERT_EQUAL_UINT64(5ULL, size);
    TEST_ASSERT_EQUAL_UINT64(0ULL, prores_bound(&(ProresCfg){.width = PRORES_SIDE + 1u, .height = 1u}));
    TEST_ASSERT_TRUE(prores_bound(&(ProresCfg){.width = 1u, .height = 1u}) != 0ULL);
}

void test_a_frame_with_no_cell_or_with_no_side_refuses(void)
{
    const Raster raster = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    const Raster none = {.width = WIDTH, .height = 0u, .pixels = s_pixels};
    unsigned long long size = 5ULL;
    ProresCfg frame = {.raster = &raster,
                       .quality = 90u,
                       .out = s_file,
                       .room = FILE_BYTES,
                       .size_out = &size,
                       .owner = g_checks_owner};
    slope_drawn();
    cli_unity_pool_filled(g_checks_owner);
    const unsigned int answer = prores_frame(&frame);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_UINT(PRORES_NO_CELL, answer);
    frame.raster = &none;
    TEST_ASSERT_EQUAL_UINT(PRORES_RANGE, prores_frame(&frame));
    TEST_ASSERT_EQUAL_UINT64(5ULL, size);
    TEST_ASSERT_EQUAL_UINT64(0ULL, prores_bound(&(ProresCfg){.width = 0u, .height = 1u}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, prores_bound(&(ProresCfg){.width = 1u, .height = PRORES_SIDE + 1u}));
}
