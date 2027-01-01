// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_jpeg.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/export/includes/formats/jpeg/jpeg.c
// The suite writes its own files from blocks of coefficients. Each Huffman code is nine bits that hold the symbol, thus
// a code is the symbol itself. One writer gives the baseline form, and one gives the progressive form
#include "formats/jpeg/jpeg.h"
#include "platform/owners.h"
#include "utils/test/support/suite.h"

#define BLOCK 64u
#define CODE_BITS 9u

static unsigned char s_file[1u << 18u];
static unsigned long long s_size;
static unsigned int s_bits;
static unsigned int s_bit_count;
static Color s_pixels[1u << 19u];
static Raster s_raster;

void setUp(void)
{
    cli_unity_begun();
    s_size = 0ULL;
    s_bits = 0u;
    s_bit_count = 0u;
    s_raster = (Raster){.pixels = s_pixels};
}

void tearDown(void)
{
}

static void byte_put(unsigned int value)
{
    TEST_ASSERT_TRUE(s_size < EMBED_SIZEOF(s_file));
    // the mask keeps a byte
    s_file[s_size] = (unsigned char)(value & 0xffu);
    s_size += 1ULL;
}

static void bytes_put(const unsigned char *bytes, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        byte_put(bytes[at]);
    }
}

// `count` bits of `value` put into the scan, the first the highest. A byte of ones takes a zero byte after it
static void bits_put(unsigned int value, unsigned int count)
{
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        s_bits = (s_bits << 1u) | ((value >> (at - 1u)) & 1u);
        s_bit_count += 1u;
        if (s_bit_count == 8u)
        {
            byte_put(s_bits);
            if ((s_bits & 0xffu) == 0xffu)
            {
                byte_put(0u);
            }
            s_bits = 0u;
            s_bit_count = 0u;
        }
    }
}

// the last byte of a scan filled with ones
static void bits_ended(void)
{
    while (s_bit_count != 0u)
    {
        bits_put(1u, 1u);
    }
}

static unsigned int bits_of(int value)
{
    unsigned int magnitude = (unsigned int)((value < 0) ? -value : value);
    unsigned int bits = 0u;
    while (magnitude != 0u)
    {
        bits += 1u;
        magnitude >>= 1u;
    }
    return bits;
}

static void value_put(int value, unsigned int bits)
{
    // a value below 0 goes as its ones' complement
    bits_put((unsigned int)((value < 0) ? value + ((1 << bits) - 1) : value), bits);
}

// the start of a file, one table of steps that are all `step`, and one table of each class with every symbol
static void file_begun(unsigned int step)
{
    static const unsigned char s_head[] = {0xffu, 0xd8u, 0xffu, 0xe0u, 0u, 16u,  'J', 'F', 'I', 'F',
                                           0u,    1u,    2u,    1u,    0u, 144u, 0u,  72u, 0u,  0u};
    bytes_put(s_head, EMBED_SIZEOF(s_head));
    static const unsigned char s_steps[] = {0xffu, 0xdbu, 0u, 67u, 0u};
    bytes_put(s_steps, EMBED_SIZEOF(s_steps));
    for (unsigned int at = 0u; at < BLOCK; at += 1u)
    {
        byte_put(step);
    }
    for (unsigned int type = 0u; type < 2u; type += 1u)
    {
        static const unsigned char s_codes[] = {0xffu, 0xc4u, 1u, 18u};
        bytes_put(s_codes, EMBED_SIZEOF(s_codes));
        byte_put(type << 4u);
        for (unsigned int bits = 1u; bits <= 16u; bits += 1u)
        {
            byte_put((bits == CODE_BITS) ? 255u : 0u);
        }
        for (unsigned int symbol = 0u; symbol < 255u; symbol += 1u)
        {
            byte_put(symbol);
        }
    }
}

// The frame `marker` of `width` by `height` with `parts` components. The first has `sampling`, and the others 0x11
static void frame_put(unsigned int marker, unsigned int width, unsigned int height, unsigned int parts,
                      unsigned int sampling)
{
    byte_put(0xffu);
    byte_put(marker);
    byte_put(0u);
    byte_put(8u + (3u * parts));
    byte_put(8u);
    byte_put(height >> 8u);
    byte_put(height);
    byte_put(width >> 8u);
    byte_put(width);
    byte_put(parts);
    for (unsigned int part = 0u; part < parts; part += 1u)
    {
        byte_put(part + 1u);
        byte_put((part == 0u) ? sampling : 0x11u);
        byte_put(0u);
    }
}

// the head of a scan of `parts` components from `first`, with its band and its two shifts
static void scan_put(unsigned int first, unsigned int parts, unsigned int from, unsigned int to, unsigned int shifts)
{
    byte_put(0xffu);
    byte_put(0xdau);
    byte_put(0u);
    byte_put(6u + (2u * parts));
    byte_put(parts);
    for (unsigned int part = 0u; part < parts; part += 1u)
    {
        byte_put(first + part);
        byte_put(0u);
    }
    byte_put(from);
    byte_put(to);
    byte_put(shifts);
}

static void end_put(void)
{
    byte_put(0xffu);
    byte_put(0xd9u);
}

// the DC value `value` put as its difference from `*before`
static void dc_put(int value, int *before)
{
    const int difference = value - *before;
    const unsigned int bits = bits_of(difference);
    bits_put(bits, CODE_BITS);
    value_put(difference, bits);
    *before = value;
}

// the coefficients of `block` from `from` to `to`, each over 1 << `low`, put as runs and values, then the end of band
static void ac_put(const int *block, unsigned int from, unsigned int to, unsigned int low)
{
    unsigned int run = 0u;
    for (unsigned int place = from; place <= to; place += 1u)
    {
        const int value = block[place] / (1 << low);
        if (value == 0)
        {
            run += 1u;
            continue;
        }
        for (; run > 15u; run -= 16u)
        {
            bits_put(0xf0u, CODE_BITS);
        }
        const unsigned int bits = bits_of(value);
        bits_put((run << 4u) | bits, CODE_BITS);
        value_put(value, bits);
        run = 0u;
    }
    if (run != 0u)
    {
        bits_put(0u, CODE_BITS);
    }
}

// The bit `low` of the coefficients of `block` from `from` to `to`, as a scan that refines gives it. A coefficient with
// a bit above it takes its bit alone. A new one takes a code, after the bits of those that its run passes
static void ac_refined_put(const int *block, unsigned int from, unsigned int to, unsigned int low)
{
    unsigned int last = from;
    for (unsigned int place = from; place <= to; place += 1u)
    {
        const int value = (block[place] < 0) ? -block[place] : block[place];
        last = ((value >> low) == 1) ? place + 1u : last;
    }
    unsigned int held[BLOCK];
    unsigned int held_count = 0u;
    unsigned int run = 0u;
    for (unsigned int place = from; place <= to; place += 1u)
    {
        const int value = ((block[place] < 0) ? -block[place] : block[place]) >> low;
        if ((run == 16u) && (place < last))
        {
            bits_put(0xf0u, CODE_BITS);
            for (unsigned int one = 0u; one < held_count; one += 1u)
            {
                bits_put(held[one], 1u);
            }
            held_count = 0u;
            run = 0u;
        }
        if (value == 0)
        {
            run += 1u;
        }
        else if (value > 1)
        {
            held[held_count] = (unsigned int)value & 1u;
            held_count += 1u;
        }
        else
        {
            bits_put((run << 4u) | 1u, CODE_BITS);
            bits_put((block[place] < 0) ? 0u : 1u, 1u);
            for (unsigned int one = 0u; one < held_count; one += 1u)
            {
                bits_put(held[one], 1u);
            }
            held_count = 0u;
            run = 0u;
        }
    }
    if ((run != 0u) || (held_count != 0u))
    {
        bits_put(0u, CODE_BITS);
        for (unsigned int one = 0u; one < held_count; one += 1u)
        {
            bits_put(held[one], 1u);
        }
    }
}

// the file read into the raster within `side` pixels each way
static unsigned int file_read(unsigned int side)
{
    return EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = s_file, .size = s_size, .raster = &s_raster,
                      .capacity = EMBED_SIZEOF(s_pixels) / EMBED_SIZEOF(s_pixels[0]), .width_max = side,
                      .height_max = side, .owner = g_checks_owner);
}

static Color pixel_at(unsigned int x, unsigned int y)
{
    return s_pixels[(y * s_raster.width) + x];
}

void test_a_gray_file_gives_the_level_of_each_block_with_its_restarts(void)
{
    // a DC value times its step is eight times the level less 128
    static const int s_levels[4] = {-1024 / 8, 0, 512 / 8, 1016 / 8};
    file_begun(8u);
    static const unsigned char s_restart[] = {0xffu, 0xddu, 0u, 4u, 0u, 1u};
    bytes_put(s_restart, EMBED_SIZEOF(s_restart));
    frame_put(0xc0u, 32u, 5u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    for (unsigned int block = 0u; block < 4u; block += 1u)
    {
        int before = 0;
        dc_put(s_levels[block], &before);
        bits_put(0u, CODE_BITS);
        bits_ended();
        if (block < 3u)
        {
            byte_put(0xffu);
            byte_put(0xd0u + block);
        }
    }
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(100u));
    TEST_ASSERT_EQUAL_UINT(32u, s_raster.width);
    TEST_ASSERT_EQUAL_UINT(5u, s_raster.height);
    TEST_ASSERT_EQUAL_HEX32(0xff000000u, pixel_at(0u, 0u));
    TEST_ASSERT_EQUAL_HEX32(0xff808080u, pixel_at(12u, 4u));
    TEST_ASSERT_EQUAL_HEX32(0xffc0c0c0u, pixel_at(16u, 2u));
    TEST_ASSERT_EQUAL_HEX32(0xffffffffu, pixel_at(31u, 4u));
    // a raster of two pixels takes the mean of two blocks in each
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(2u));
    TEST_ASSERT_EQUAL_UINT(2u, s_raster.width);
    TEST_ASSERT_EQUAL_UINT(1u, s_raster.height);
    TEST_ASSERT_EQUAL_HEX32(0xff404040u, pixel_at(0u, 0u));
}

void test_a_coefficient_gives_the_cosine_that_the_format_gives_it(void)
{
    // the first coefficient across, 100, is 100 cos((2x + 1) pi / 16) / (4 sqrt 2) in each row
    static const unsigned int s_wave[8] = {128u + 17u, 128u + 15u, 128u + 10u, 128u + 3u,
                                           128u - 3u,  128u - 10u, 128u - 15u, 128u - 17u};
    int block[BLOCK] = {0};
    block[1] = 100;
    int before = 0;
    file_begun(1u);
    frame_put(0xc0u, 8u, 8u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    dc_put(0, &before);
    ac_put(block, 1u, 63u, 0u);
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(8u));
    for (unsigned int x = 0u; x < 8u; x += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_wave[x], RED_OF(pixel_at(x, 0u)));
        TEST_ASSERT_EQUAL_UINT(s_wave[x], BLUE_OF(pixel_at(x, 7u)));
    }
}

void test_a_color_file_with_half_the_chroma_gives_its_colors(void)
{
    // pure red in YCbCr is 76, 85 and 255
    file_begun(1u);
    frame_put(0xc0u, 16u, 16u, 3u, 0x22u);
    scan_put(1u, 3u, 0u, 63u, 0u);
    int before[3] = {0};
    for (unsigned int block = 0u; block < 4u; block += 1u)
    {
        dc_put(8 * (76 - 128), &before[0]);
        bits_put(0u, CODE_BITS);
    }
    dc_put(8 * (85 - 128), &before[1]);
    bits_put(0u, CODE_BITS);
    dc_put(8 * (255 - 128), &before[2]);
    bits_put(0u, CODE_BITS);
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(16u));
    const Color color = pixel_at(9u, 9u);
    TEST_ASSERT_INT_WITHIN(1, 254, (int)RED_OF(color));
    TEST_ASSERT_INT_WITHIN(1, 0, (int)GREEN_OF(color));
    TEST_ASSERT_INT_WITHIN(1, 0, (int)BLUE_OF(color));
}

// the two blocks that the baseline and the progressive files both hold, in the order of the scans
static void blocks_made(int block[3][BLOCK])
{
    memor.set(&(MemoriaCfg){.dst = block, .val = 0, .bytes = 3u * BLOCK * EMBED_SIZEOF(int)});
    block[0][0] = -37;
    block[0][1] = 45;
    block[0][2] = -6;
    block[0][5] = 1;
    block[0][7] = -1;
    block[0][30] = 3;
    block[0][33] = -2;
    block[0][60] = 1;
    block[1][0] = 90;
    block[1][3] = -13;
    block[1][25] = 1;
    block[1][63] = -5;
    block[2][0] = 12;
}

void test_the_progressive_form_gives_the_pixels_of_the_baseline_form(void)
{
    static Color s_baseline[24u * 8u];
    int block[3][BLOCK];
    blocks_made(block);
    file_begun(5u);
    frame_put(0xc0u, 24u, 8u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    int before = 0;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        dc_put(block[at][0], &before);
        ac_put(block[at], 1u, 63u, 0u);
    }
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(24u));
    memor.cpy(&(MemoriaCfg){.dst = s_baseline, .src = s_pixels, .bytes = EMBED_SIZEOF(s_baseline)});

    s_size = 0ULL;
    file_begun(5u);
    frame_put(0xc2u, 24u, 8u, 1u, 0x11u);
    // the DC values less their last bit, which drops toward the lower number
    scan_put(1u, 1u, 0u, 0u, 0x01u);
    before = 0;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const int value = block[at][0];
        dc_put((value - (value & 1)) / 2, &before);
    }
    bits_ended();
    // the band of the low coefficients at two shifts, then its two bits
    scan_put(1u, 1u, 1u, 20u, 0x02u);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        ac_put(block[at], 1u, 20u, 2u);
    }
    bits_ended();
    for (unsigned int low = 1u; low < 2u; low -= 1u)
    {
        scan_put(1u, 1u, 1u, 20u, ((low + 1u) << 4u) | low);
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            ac_refined_put(block[at], 1u, 20u, low);
        }
        bits_ended();
    }
    // the band above at three shifts is 0 in each block, and one end of band runs over all three
    scan_put(1u, 1u, 21u, 63u, 0x03u);
    bits_put(0x10u, CODE_BITS);
    bits_put(1u, 1u);
    bits_ended();
    for (unsigned int low = 2u; low < 3u; low -= 1u)
    {
        scan_put(1u, 1u, 21u, 63u, ((low + 1u) << 4u) | low);
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            ac_refined_put(block[at], 21u, 63u, low);
        }
        bits_ended();
    }
    scan_put(1u, 1u, 0u, 0u, 0x10u);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        bits_put((unsigned int)(block[at][0] & 1), 1u);
    }
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(24u));
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_baseline, s_pixels, 24u * 8u);
}

// a file of the marker `marker` with one gray block, whose DC value has a first scan and `more` scans after it
static void scans_made(unsigned int marker, unsigned int more)
{
    s_size = 0ULL;
    file_begun(5u);
    frame_put(marker, 8u, 8u, 1u, 0x11u);
    const int progressive = marker == 0xc2u;
    for (unsigned int scan = 0u; scan <= more; scan += 1u)
    {
        // the first scan drops 13 bits, and each one after it gives the next of them. A scan past those gives the last
        // again
        const unsigned int low = (scan < 13u) ? (13u - scan) : 0u;
        const unsigned int shifts = (scan == 0u) ? low : (((low + 1u) << 4u) | low);
        scan_put(1u, 1u, 0u, progressive ? 0u : 63u, progressive ? shifts : 0u);
        int before = 0;
        if (!progressive || (scan == 0u))
        {
            dc_put(0, &before);
        }
        else
        {
            bits_put(0u, 1u);
        }
        if (!progressive)
        {
            const int s_none[BLOCK] = {0};
            ac_put(s_none, 1u, 63u, 0u);
        }
        bits_ended();
    }
    end_put();
}

void test_a_coefficient_has_one_scan_for_each_of_its_bits_at_most(void)
{
    // the first scan and one for each of the 13 bits that it can drop
    scans_made(0xc2u, 13u);
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(8u));
    TEST_ASSERT_EQUAL_HEX32(0xff808080u, s_pixels[0]);
    scans_made(0xc2u, 14u);
    TEST_ASSERT_EQUAL_UINT(JPEG_UNREAD, file_read(8u));
    scans_made(0xc2u, 4000u);
    TEST_ASSERT_EQUAL_UINT(JPEG_UNREAD, file_read(8u));
    // the baseline form has one scan of a component, and a file that repeats it has the same bound
    scans_made(0xc0u, 0u);
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(8u));
    scans_made(0xc0u, 4000u);
    TEST_ASSERT_EQUAL_UINT(JPEG_UNREAD, file_read(8u));
}

void test_the_head_gives_the_size_and_the_density_of_the_file(void)
{
    file_begun(1u);
    frame_put(0xc0u, 300u, 7u, 3u, 0x22u);
    scan_put(1u, 3u, 0u, 63u, 0u);
    JpegHead head = {0};
    TEST_ASSERT_EQUAL_UINT(JPEG_READ,
                           EMBED_CALL(formats_jpeg.head, JpegCfg, .bytes = s_file, .size = s_size, .head = &head));
    TEST_ASSERT_EQUAL_UINT(300u, head.width);
    TEST_ASSERT_EQUAL_UINT(7u, head.height);
    TEST_ASSERT_EQUAL_UINT(3u, head.components);
    TEST_ASSERT_EQUAL_UINT(JPEG_DENSITY_INCH, head.density_unit);
    TEST_ASSERT_EQUAL_UINT(144u, head.density_across);
    TEST_ASSERT_EQUAL_UINT(72u, head.density_down);
}

void test_a_file_that_is_no_jpeg_and_a_form_that_the_call_does_not_read_refuse(void)
{
    s_raster.width = 3u;
    bytes_put((const unsigned char *)"no picture", 10u);
    TEST_ASSERT_EQUAL_UINT(JPEG_UNREAD, file_read(8u));
    // the arithmetic form
    s_size = 0ULL;
    file_begun(1u);
    frame_put(0xc9u, 8u, 8u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    TEST_ASSERT_EQUAL_UINT(JPEG_UNREAD, file_read(8u));
    // a raster with no room for the image
    s_size = 0ULL;
    file_begun(1u);
    frame_put(0xc0u, 8u, 8u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    TEST_ASSERT_EQUAL_UINT(JPEG_LARGE,
                           EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = s_file, .size = s_size, .raster = &s_raster,
                                      .capacity = 63ULL, .width_max = 8u, .height_max = 8u, .owner = g_checks_owner));
    TEST_ASSERT_EQUAL_UINT(3u, s_raster.width);
}

void test_a_photograph_gives_the_pixels_that_another_reader_gives(void)
{
    // the suite runs in build/cli_unit, two folders under the tree's top
    static const char s_path[] = "../../utils/test/fixtures/pictures/round-01.jpg";
    static const unsigned int s_known[9][3] = {
        {5u, 5u, 0x11151eu},     {174u, 6u, 0xff9955u},   {100u, 60u, 0x22344cu},
        {219u, 158u, 0x4e95b3u}, {300u, 200u, 0x3e5370u}, {60u, 250u, 0x302b31u},
        {430u, 310u, 0x181c25u}, {180u, 90u, 0x2a577eu},  {250u, 120u, 0x626d8bu}};
    TEST_ASSERT_TRUE(platform_file_read(s_path, s_file, EMBED_SIZEOF(s_file), &s_size));
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(1000u));
    TEST_ASSERT_EQUAL_UINT(438u, s_raster.width);
    TEST_ASSERT_EQUAL_UINT(316u, s_raster.height);
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        const Color color = pixel_at(s_known[at][0], s_known[at][1]);
        char place[64];
        VerbaLinea line = {place, EMBED_SIZEOF(place), 0ULL};
        mmgr_line_put(&line, "pixel ");
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_INT_WITHIN_MESSAGE(6, (int)RED_OF(s_known[at][2]), (int)RED_OF(color), place);
        TEST_ASSERT_INT_WITHIN_MESSAGE(6, (int)GREEN_OF(s_known[at][2]), (int)GREEN_OF(color), place);
        TEST_ASSERT_INT_WITHIN_MESSAGE(6, (int)BLUE_OF(s_known[at][2]), (int)BLUE_OF(color), place);
    }
    // the mean of each channel over the image is that of the other reader, within half a level
    unsigned long long sum[3] = {0ULL};
    for (unsigned int at = 0u; at < 438u * 316u; at += 1u)
    {
        sum[0] += RED_OF(s_pixels[at]);
        sum[1] += GREEN_OF(s_pixels[at]);
        sum[2] += BLUE_OF(s_pixels[at]);
    }
    TEST_ASSERT_UINT64_WITHIN(69204ULL, 5702450ULL, sum[0]);
    TEST_ASSERT_UINT64_WITHIN(69204ULL, 7716897ULL, sum[1]);
    TEST_ASSERT_UINT64_WITHIN(69204ULL, 10222208ULL, sum[2]);
}

#if defined(__linux__)
static int swept_run(void)
{
    const unsigned int back = file_read(24u);
    return ((back == JPEG_READ) || (back == JPEG_NO_CELL)) ? 0 : 1;
}
#endif

void test_each_cell_of_a_file_that_the_pool_refuses(void)
{
#if defined(__linux__)
    // the file of the progressive form, which reads through the most cells
    s_size = 0ULL;
    test_the_progressive_form_gives_the_pixels_of_the_baseline_form();
    cli_unity_takes_swept(g_checks_owner, swept_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

#define COUNT_OF(array_) (sizeof(array_) / sizeof((array_)[0]))

// some bytes that a case puts into a file, and what the read then answers
typedef struct
{
    const char *name;
    unsigned char bytes[24];
    unsigned int count;
    unsigned int want;
} MarkerRow;

// a gray block at the level of the middle, in a scan of its own
static void gray_put(void)
{
    int before = 0;
    scan_put(1u, 1u, 0u, 63u, 0u);
    dc_put(0, &before);
    bits_put(0u, CODE_BITS);
    bits_ended();
    end_put();
}

static void file_empty(void)
{
    s_size = 0ULL;
    s_bits = 0u;
    s_bit_count = 0u;
}

void test_each_marker_before_the_frame_reads_or_refuses(void)
{
    static const MarkerRow s_rows[] = {
        {"steps of three bytes", {0xffu, 0xdbu, 0u, 3u, 0x20u}, 5u, JPEG_UNREAD},
        {"a fifth table of steps", {0xffu, 0xdbu, 0u, 3u, 0x04u}, 5u, JPEG_UNREAD},
        {"steps cut short", {0xffu, 0xdbu, 0u, 8u, 0u, 1u, 1u, 1u, 1u, 1u}, 10u, JPEG_UNREAD},
        {"a third class of codes", {0xffu, 0xc4u, 0u, 3u, 0x20u}, 5u, JPEG_UNREAD},
        {"a fifth table of codes", {0xffu, 0xc4u, 0u, 3u, 0x04u}, 5u, JPEG_UNREAD},
        {"codes cut short", {0xffu, 0xc4u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u}, 10u, JPEG_UNREAD},
        {"three codes of one bit",
         {0xffu, 0xc4u, 0u, 22u, 1u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
         24u,
         JPEG_UNREAD},
        {"codes with no symbols",
         {0xffu, 0xc4u, 0u, 20u, 1u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
         22u,
         JPEG_UNREAD},
        {"more codes than symbols",
         {0xffu, 0xc4u, 0u, 19u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 255u},
         21u,
         JPEG_UNREAD},
        {"a restart cut short", {0xffu, 0xddu, 0u, 3u, 0u}, 5u, JPEG_UNREAD},
        {"a restart after no unit", {0xffu, 0xddu, 0u, 4u, 0u, 0u}, 6u, JPEG_READ},
        {"another head", {0xffu, 0xe0u, 0u, 14u, 'J', 'F', 'X', 'X', 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16u, JPEG_READ},
        {"a short head", {0xffu, 0xe0u, 0u, 4u, 'J', 'F'}, 6u, JPEG_READ},
        {"another maker", {0xffu, 0xeeu, 0u, 14u, 'A', 'd', 'o', 'b', 'i', 0u, 0u, 0u, 0u, 0u, 0u, 1u}, 16u, JPEG_READ},
        {"a short maker", {0xffu, 0xeeu, 0u, 4u, 'A', 'd'}, 6u, JPEG_READ},
        {"a comment", {0xffu, 0xfeu, 0u, 4u, 'h', 'i'}, 6u, JPEG_READ},
        {"an extension", {0xffu, 0xc8u, 0u, 2u}, 4u, JPEG_READ},
        {"the arithmetic tables", {0xffu, 0xccu, 0u, 2u}, 4u, JPEG_READ},
        {"markers with no length", {0xffu, 0x01u, 0xffu, 0xd8u, 0xffu, 0xd3u}, 6u, JPEG_READ},
        {"bytes between the markers", {0xffu, 0xffu, 0xffu, 0u, 7u}, 5u, JPEG_READ},
        {"a length of one", {0xffu, 0xfeu, 0u, 1u}, 4u, JPEG_UNREAD},
        {"a length past the file", {0xffu, 0xfeu, 0xffu, 0xffu}, 4u, JPEG_UNREAD},
        {"the end", {0xffu, 0xd9u}, 2u, JPEG_UNREAD},
        {"a lossless frame", {0xffu, 0xc3u, 0u, 2u}, 4u, JPEG_UNREAD},
        {"the last frame of the format", {0xffu, 0xcfu, 0u, 2u}, 4u, JPEG_UNREAD},
        {"a frame cut short", {0xffu, 0xc0u, 0u, 7u, 8u, 0u, 8u, 0u, 8u}, 9u, JPEG_UNREAD},
        {"samples of 12 bits", {0xffu, 0xc1u, 0u, 11u, 12u, 0u, 8u, 0u, 8u, 1u, 1u, 0x11u, 0u}, 13u, JPEG_UNREAD},
        {"no width", {0xffu, 0xc0u, 0u, 11u, 8u, 0u, 8u, 0u, 0u, 1u, 1u, 0x11u, 0u}, 13u, JPEG_UNREAD},
        {"no height", {0xffu, 0xc0u, 0u, 11u, 8u, 0u, 0u, 0u, 8u, 1u, 1u, 0x11u, 0u}, 13u, JPEG_UNREAD},
        {"two components",
         {0xffu, 0xc0u, 0u, 14u, 8u, 0u, 8u, 0u, 8u, 2u, 1u, 0x11u, 0u, 2u, 0x11u, 0u},
         16u,
         JPEG_UNREAD},
        {"three components in the room of one",
         {0xffu, 0xc0u, 0u, 11u, 8u, 0u, 8u, 0u, 8u, 3u, 1u, 0x11u, 0u},
         13u,
         JPEG_UNREAD},
        {"a fifth table for a component",
         {0xffu, 0xc0u, 0u, 11u, 8u, 0u, 8u, 0u, 8u, 1u, 1u, 0x11u, 4u},
         13u,
         JPEG_UNREAD},
        {"a frame before the frame", {0xffu, 0xc0u, 0u, 11u, 8u, 0u, 8u, 0u, 8u, 1u, 1u, 0x11u, 0u}, 13u, JPEG_UNREAD},
        {"a scan before the frame", {0xffu, 0xdau, 0u, 8u, 1u, 1u, 0u, 0u, 63u, 0u}, 10u, JPEG_UNREAD}};
    for (unsigned int row = 0u; row < COUNT_OF(s_rows); row += 1u)
    {
        file_empty();
        file_begun(1u);
        bytes_put(s_rows[row].bytes, s_rows[row].count);
        frame_put(0xc0u, 8u, 8u, 1u, 0x11u);
        gray_put();
        TEST_ASSERT_EQUAL_UINT_MESSAGE(s_rows[row].want, file_read(8u), s_rows[row].name);
        if (s_rows[row].want == JPEG_READ)
        {
            TEST_ASSERT_EQUAL_HEX32_MESSAGE(0xff808080u, s_pixels[63], s_rows[row].name);
        }
    }
}

void test_each_sampling_of_a_component_has_its_range(void)
{
    static const unsigned char s_samplings[][2] = {{0x01u, JPEG_UNREAD}, {0x10u, JPEG_UNREAD}, {0x51u, JPEG_UNREAD},
                                                   {0x15u, JPEG_UNREAD}, {0x44u, JPEG_UNREAD}, {0x41u, JPEG_READ},
                                                   {0x14u, JPEG_READ},   {0x12u, JPEG_READ},   {0x21u, JPEG_READ}};
    for (unsigned int row = 0u; row < COUNT_OF(s_samplings); row += 1u)
    {
        int before[3] = {0};
        file_empty();
        file_begun(1u);
        frame_put(0xc0u, 32u, 32u, 3u, s_samplings[row][0]);
        scan_put(1u, 3u, 0u, 63u, 0u);
        // more units than the image has in each way
        for (unsigned int unit = 0u; unit < 16u; unit += 1u)
        {
            const unsigned int blocks = (unsigned int)(s_samplings[row][0] >> 4u) * (s_samplings[row][0] & 15u);
            for (unsigned int block = 0u; block < (blocks + 2u); block += 1u)
            {
                dc_put(0, &before[(block < blocks) ? 0u : (block - blocks + 1u)]);
                bits_put(0u, CODE_BITS);
            }
        }
        bits_ended();
        end_put();
        TEST_ASSERT_EQUAL_UINT(s_samplings[row][1], file_read(32u));
        if (s_samplings[row][1] == JPEG_READ)
        {
            TEST_ASSERT_EQUAL_HEX32(0xff808080u, pixel_at(31u, 31u));
        }
    }
}

// the head of a scan as its bytes after the length, and whether the frame is progressive and has three components
typedef struct
{
    const char *name;
    unsigned char bytes[12];
    unsigned int count;
    unsigned int marker;
    unsigned int parts;
} ScanRow;

void test_a_scan_that_the_format_does_not_give_is_refused(void)
{
    static const ScanRow s_rows[] = {
        {"no byte", {0u}, 0u, 0xc0u, 1u},
        {"no component", {0u, 0u, 63u, 0u}, 4u, 0xc0u, 1u},
        {"more components than the frame", {2u, 1u, 0u, 1u, 0u, 0u, 63u, 0u}, 8u, 0xc0u, 1u},
        {"a head cut short", {1u, 1u, 0u, 0u, 63u}, 5u, 0xc0u, 1u},
        {"a name of no component", {1u, 9u, 0u, 0u, 63u, 0u}, 6u, 0xc0u, 1u},
        {"a fifth table of the first class", {1u, 1u, 0x40u, 0u, 63u, 0u}, 6u, 0xc0u, 1u},
        {"a fifth table of the second class", {1u, 1u, 0x04u, 0u, 63u, 0u}, 6u, 0xc0u, 1u},
        {"a table of the first class that is not there", {1u, 1u, 0x10u, 0u, 63u, 0u}, 6u, 0xc0u, 1u},
        {"a table of the second class that is not there", {1u, 1u, 0x01u, 0u, 63u, 0u}, 6u, 0xc0u, 1u},
        {"a band past the block", {1u, 1u, 0u, 1u, 64u, 0u}, 6u, 0xc2u, 1u},
        {"a band that goes down", {1u, 1u, 0u, 9u, 8u, 0u}, 6u, 0xc2u, 1u},
        {"a shift of 14", {1u, 1u, 0u, 0u, 0u, 0x0eu}, 6u, 0xc2u, 1u},
        {"a band of two components", {2u, 1u, 0u, 2u, 0u, 1u, 5u, 0u}, 8u, 0xc2u, 3u},
        {"a band with the first value in it", {1u, 1u, 0u, 0u, 5u, 0u}, 6u, 0xc2u, 1u}};
    for (unsigned int row = 0u; row < COUNT_OF(s_rows); row += 1u)
    {
        file_empty();
        file_begun(1u);
        frame_put(s_rows[row].marker, 8u, 8u, s_rows[row].parts, 0x11u);
        byte_put(0xffu);
        byte_put(0xdau);
        byte_put(0u);
        byte_put(2u + s_rows[row].count);
        bytes_put(s_rows[row].bytes, s_rows[row].count);
        bits_put(0u, 32u);
        bits_ended();
        end_put();
        TEST_ASSERT_EQUAL_UINT_MESSAGE(JPEG_UNREAD, file_read(8u), s_rows[row].name);
    }
}

void test_bits_that_are_no_code_or_no_value_are_refused(void)
{
    // each scan: its band and its shifts, then up to three symbols. The symbol 255 is a code that the table does not
    // have
    static const struct
    {
        const char *name;
        unsigned int marker;
        unsigned int from;
        unsigned int to;
        unsigned int shifts;
        unsigned int symbol[6];
        unsigned int count;
    } s_rows[] = {{"no first code", 0xc0u, 0u, 63u, 0u, {255u}, 1u},
                  {"a first value of 16 bits", 0xc0u, 0u, 63u, 0u, {16u}, 1u},
                  {"no second code", 0xc0u, 0u, 63u, 0u, {0u, 255u}, 2u},
                  {"values past the block", 0xc0u, 0u, 63u, 0u, {0u, 0xf0u, 0xf0u, 0xf0u, 0xf1u}, 5u},
                  {"no code in a band", 0xc2u, 1u, 5u, 0u, {255u}, 1u},
                  {"no code in a band that refines", 0xc2u, 1u, 5u, 0x10u, {255u}, 1u}};
    for (unsigned int row = 0u; row < COUNT_OF(s_rows); row += 1u)
    {
        file_empty();
        file_begun(1u);
        frame_put(s_rows[row].marker, 8u, 8u, 1u, 0x11u);
        scan_put(1u, 1u, s_rows[row].from, s_rows[row].to, s_rows[row].shifts);
        for (unsigned int at = 0u; at < s_rows[row].count; at += 1u)
        {
            bits_put((s_rows[row].symbol[at] == 255u) ? 0x1feu : s_rows[row].symbol[at], CODE_BITS);
        }
        bits_put(0u, 24u);
        bits_ended();
        end_put();
        TEST_ASSERT_EQUAL_UINT_MESSAGE(JPEG_UNREAD, file_read(8u), s_rows[row].name);
    }
}

void test_steps_of_two_bytes_and_values_past_a_short_keep_their_bounds(void)
{
    file_begun(1u);
    static const unsigned char s_wide[] = {0xffu, 0xdbu, 0u, 131u, 0x10u};
    bytes_put(s_wide, sizeof(s_wide));
    for (unsigned int at = 0u; at < BLOCK; at += 1u)
    {
        byte_put(0x01u);
        byte_put(0x00u);
    }
    frame_put(0xc0u, 16u, 8u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    // a value of 1 is a level of 32 over the middle with a step of 256
    int before = 0;
    dc_put(1, &before);
    bits_put(0u, CODE_BITS);
    // two differences of 15 bits go past the values of a short, and the sample stays white
    bits_put(15u, CODE_BITS);
    bits_put(0x7fffu, 15u);
    bits_put(0u, CODE_BITS);
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(16u));
    TEST_ASSERT_EQUAL_HEX32(0xffa0a0a0u, pixel_at(3u, 3u));
    TEST_ASSERT_EQUAL_HEX32(0xffffffffu, pixel_at(12u, 3u));
    for (unsigned int way = 0u; way < 2u; way += 1u)
    {
        file_empty();
        file_begun(1u);
        frame_put(0xc0u, 24u, 8u, 1u, 0x11u);
        scan_put(1u, 1u, 0u, 63u, 0u);
        for (unsigned int block = 0u; block < 3u; block += 1u)
        {
            bits_put(15u, CODE_BITS);
            bits_put((way == 0u) ? 0x7fffu : 0u, 15u);
            bits_put(0u, CODE_BITS);
        }
        bits_ended();
        end_put();
        TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(24u));
        TEST_ASSERT_EQUAL_HEX32((way == 0u) ? 0xffffffffu : 0xff000000u, pixel_at(20u, 3u));
    }
}

// An image of `parts` components named from `names` at the levels `levels`. Where `transform` is not 9, the marker of
// Adobe has it
static Color color_of(unsigned int parts, const char *names, const unsigned int *levels, unsigned int transform)
{
    file_empty();
    file_begun(1u);
    if (transform != 9u)
    {
        static const unsigned char s_maker[] = {0xffu, 0xeeu, 0u,   14u, 'A', 'd', 'o', 'b',
                                                'e',   0u,    100u, 0u,  0u,  0u,  0u};
        bytes_put(s_maker, sizeof(s_maker));
        byte_put(transform);
    }
    frame_put(0xc0u, 8u, 8u, parts, 0x11u);
    for (unsigned int part = 0u; part < parts; part += 1u)
    {
        s_file[s_size - (3ULL * (parts - part))] = (unsigned char)names[part];
    }
    byte_put(0xffu);
    byte_put(0xdau);
    byte_put(0u);
    byte_put(6u + (2u * parts));
    byte_put(parts);
    for (unsigned int part = 0u; part < parts; part += 1u)
    {
        byte_put((unsigned char)names[part]);
        byte_put(0u);
    }
    byte_put(0u);
    byte_put(63u);
    byte_put(0u);
    for (unsigned int part = 0u; part < parts; part += 1u)
    {
        int before = 0;
        dc_put(8 * ((int)levels[part] - 128), &before);
        bits_put(0u, CODE_BITS);
    }
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(8u));
    return pixel_at(4u, 4u);
}

void test_each_space_of_colors_gives_its_color(void)
{
    static const unsigned int s_levels[4] = {100u, 200u, 50u, 102u};
    // red, green and blue as they are: by their names, and by the marker of Adobe
    TEST_ASSERT_EQUAL_HEX32(FORMATS_RGB(100u, 200u, 50u), color_of(3u, "RGB", s_levels, 9u));
    TEST_ASSERT_EQUAL_HEX32(FORMATS_RGB(100u, 200u, 50u), color_of(3u, "abc", s_levels, 0u));
    // the same levels as light and two differences are another color, and a name that differs says so
    const Color mixed = color_of(3u, "abc", s_levels, 9u);
    TEST_ASSERT_TRUE(mixed != FORMATS_RGB(100u, 200u, 50u));
    TEST_ASSERT_EQUAL_HEX32(mixed, color_of(3u, "RGC", s_levels, 9u));
    TEST_ASSERT_EQUAL_HEX32(mixed, color_of(3u, "RXB", s_levels, 9u));
    TEST_ASSERT_EQUAL_HEX32(mixed, color_of(3u, "RGB", s_levels, 1u));
    // four inks: the light that each one and the black leave. Adobe writes the light itself
    TEST_ASSERT_EQUAL_HEX32(FORMATS_RGB(93u, 33u, 123u), color_of(4u, "CMYK", s_levels, 9u));
    TEST_ASSERT_EQUAL_HEX32(FORMATS_RGB(40u, 80u, 20u), color_of(4u, "CMYK", s_levels, 0u));
    TEST_ASSERT_TRUE(color_of(4u, "CMYK", s_levels, 2u) != FORMATS_RGB(40u, 80u, 20u));
}

void test_an_image_past_its_bound_keeps_its_shape(void)
{
    static const unsigned int s_sizes[][4] = {{8u, 64u, 1u, 8u}, {64u, 8u, 8u, 1u},  {1u, 64u, 1u, 8u},
                                              {64u, 1u, 8u, 1u}, {16u, 32u, 4u, 8u}, {32u, 16u, 8u, 4u}};
    for (unsigned int row = 0u; row < COUNT_OF(s_sizes); row += 1u)
    {
        file_empty();
        file_begun(1u);
        frame_put(0xc0u, s_sizes[row][0], s_sizes[row][1], 1u, 0x11u);
        // a file that ends inside its scan gives the blocks before the end, and the others are the middle
        gray_put();
        TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(8u));
        TEST_ASSERT_EQUAL_UINT(s_sizes[row][2], s_raster.width);
        TEST_ASSERT_EQUAL_UINT(s_sizes[row][3], s_raster.height);
        TEST_ASSERT_EQUAL_HEX32(0xff808080u, s_pixels[0]);
    }
}

void test_a_restart_that_is_not_there_changes_no_other_block(void)
{
    file_begun(8u);
    static const unsigned char s_restart[] = {0xffu, 0xddu, 0u, 4u, 0u, 1u};
    bytes_put(s_restart, sizeof(s_restart));
    frame_put(0xc0u, 24u, 8u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    int before = 0;
    dc_put(64, &before);
    bits_put(0u, CODE_BITS);
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(24u));
    TEST_ASSERT_EQUAL_HEX32(0xffc0c0c0u, pixel_at(0u, 0u));
    TEST_ASSERT_EQUAL_HEX32(0xff808080u, pixel_at(20u, 0u));
}

// the file at hand cut at each byte and with each bit changed: each read gives an image inside its bound, or refuses
static void file_damaged(unsigned int side)
{
    static unsigned char s_whole[8192];
    const unsigned long long whole = s_size;
    TEST_ASSERT_TRUE(whole <= sizeof(s_whole));
    memor.cpy(&(MemoriaCfg){.dst = s_whole, .src = s_file, .bytes = (embed_word)whole});
    unsigned int reads = 0u;
    for (unsigned long long bytes = 0ULL; bytes < whole; bytes += 1ULL)
    {
        s_size = bytes;
        reads += (file_read(side) == JPEG_READ) ? 1u : 0u;
    }
    s_size = whole;
    for (unsigned long long bit = 0ULL; bit < (whole * 8ULL); bit += 1ULL)
    {
        s_file[bit >> 3u] ^= (unsigned char)(1u << (bit & 7ULL));
        const unsigned int answer = file_read(side);
        TEST_ASSERT_TRUE((answer == JPEG_READ) || (answer == JPEG_UNREAD) || (answer == JPEG_NO_CELL));
        TEST_ASSERT_TRUE((s_raster.width <= side) && (s_raster.height <= side));
        reads += (answer == JPEG_READ) ? 1u : 0u;
        s_file[bit >> 3u] ^= (unsigned char)(1u << (bit & 7ULL));
    }
    TEST_ASSERT_TRUE(reads != 0u);
}

void test_a_damaged_file_stays_inside_its_room(void)
{
    test_the_progressive_form_gives_the_pixels_of_the_baseline_form();
    file_damaged(24u);
    file_empty();
    test_a_color_file_with_half_the_chroma_gives_its_colors();
    file_damaged(16u);
}
