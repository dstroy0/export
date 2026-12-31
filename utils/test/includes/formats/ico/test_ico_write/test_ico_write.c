// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_ico_write.c: the cases of the write of an icon (includes/formats/ico/ico_write.c). The judge is a file that Pillow reads
// back with each color in its place. The write must give the same bytes, by their CRC-32
#include "codecs/zip/zip.h"
#include "formats/ico/ico_write.h"
#include "utils/test/support/suite.h"

#define ICON_BYTES 276282ULL
#define ICON_CRC 0x11e101edULL

static const unsigned int s_sizes[] = {1u, 16u, 33u, 256u};
static Color s_pixels[ICO_WRITE_SIDE * ICO_WRITE_SIDE];
static unsigned char s_out[ICON_BYTES + 1ULL];
static unsigned int s_refused;

// each pixel with a color of its own, or a refusal for the size s_refused
static int icon_drawn(unsigned int size, Color *pixels)
{
    for (unsigned int at = 0u; at < (size * size); at += 1u)
    {
        pixels[at] = (at * 2654435761u) + (size * 40503u);
    }
    return size != s_refused;
}

static unsigned int icon_written(const unsigned int *sizes, unsigned int count, unsigned long long room,
                                 unsigned long long *size)
{
    return ico_written(&(IcoWriteCfg){.sizes = sizes, .count = count, .drawn = icon_drawn, .pixels = s_pixels, .out = s_out,
                                      .room = room, .size_out = size});
}

void setUp(void)
{
    s_refused = 0u;
}

void tearDown(void)
{
}

void test_an_icon_has_the_bytes_that_pillow_reads(void)
{
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_UINT64(ICON_BYTES, ico_write_bound(&(IcoWriteCfg){.sizes = s_sizes, .count = 4u}));
    s_out[ICON_BYTES] = 0x5Au;
    TEST_ASSERT_EQUAL_UINT(ICO_WRITTEN, icon_written(s_sizes, 4u, ICON_BYTES, &size));
    TEST_ASSERT_EQUAL_UINT64(ICON_BYTES, size);
    TEST_ASSERT_EQUAL_HEX64(ICON_CRC, zip_crc32(s_out, size));
    TEST_ASSERT_EQUAL_HEX8(0x5Au, s_out[ICON_BYTES]);
}

void test_a_refusal_gives_no_size(void)
{
    static const unsigned int s_none[] = {16u, 0u};
    static const unsigned int s_wide[] = {257u};
    static const unsigned int s_many[ICO_WRITE_IMAGES + 1u] = {1u};
    unsigned long long size = 7ULL;
    TEST_ASSERT_EQUAL_UINT(ICO_WRITE_RANGE, icon_written(s_none, 2u, sizeof(s_out), &size));
    TEST_ASSERT_EQUAL_UINT(ICO_WRITE_RANGE, icon_written(s_wide, 1u, sizeof(s_out), &size));
    TEST_ASSERT_EQUAL_UINT(ICO_WRITE_RANGE, icon_written(s_sizes, 0u, sizeof(s_out), &size));
    TEST_ASSERT_EQUAL_UINT(ICO_WRITE_RANGE, icon_written(s_many, ICO_WRITE_IMAGES + 1u, sizeof(s_out), &size));
    TEST_ASSERT_EQUAL_UINT(ICO_WRITE_LARGE, icon_written(s_sizes, 4u, ICON_BYTES - 1ULL, &size));
    s_refused = 33u;
    TEST_ASSERT_EQUAL_UINT(ICO_WRITE_UNDRAWN, icon_written(s_sizes, 4u, sizeof(s_out), &size));
    TEST_ASSERT_EQUAL_UINT64(7ULL, size);
}
