// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_webp.c: the cases of the sources, named below.
// Each function of the sources gets a case that shows what it does. The sources:
// deps/export/includes/formats/webp/webp.c
// deps/export/includes/formats/webp/webp_lossless.c
// deps/export/includes/formats/webp/webp_forms.c
// deps/export/includes/formats/webp/webp_read.c
// deps/export/includes/formats/webp/webp_lossless_read.c
// deps/export/includes/formats/webp/webp_back.c
// deps/export/includes/formats/vp8/vp8.c
// deps/export/includes/formats/vp8/vp8_bits.c
// deps/export/includes/formats/vp8/vp8_predict.c
// deps/export/includes/formats/vp8/vp8_read.c
// deps/export/includes/formats/vp8/vp8_filter.c
// deps/export/includes/formats/vp8/vp8_colors.c
//
// The four files at the top come from the libraries of WebP and of VP8. Each has 40 by 30 pixels, and the sum beside it
// is the CRC-32 of the pixels that the library of WebP reads from it, blue first
#include "formats/vp8/vp8_internal.h"
#include "formats/webp/webp.h"
#include "formats/webp/webp_internal.h"
#include "platform/owners.h"
#include "utils/test/support/suite.h"

#define SIDE 128u
#define PIXELS (SIDE * SIDE)
#define FILE_BYTES (1u << 20u)
#define WIDTH 40u
#define HEIGHT 30u

// a slope of the library with its transforms
static const unsigned char s_lossless[] = {
    82u,  73u,  70u,  70u,  182u, 0u,   0u,   0u,   87u,  69u,  66u,  80u,  86u,  80u,  56u,  76u,  170u, 0u,   0u,
    0u,   47u,  39u,  64u,  7u,   16u,  1u,   129u, 108u, 178u, 231u, 143u, 30u,  64u,  68u,  255u, 51u,  183u, 93u,
    68u,  244u, 63u,  28u,  140u, 219u, 182u, 145u, 244u, 24u,  108u, 255u, 61u,  199u, 25u,  44u,  148u, 10u,  230u,
    66u,  60u,  7u,   139u, 64u,  32u,  105u, 179u, 254u, 153u, 183u, 95u,  145u, 219u, 182u, 141u, 58u,  237u, 139u,
    242u, 142u, 53u,  162u, 106u, 125u, 98u,  91u,  140u, 30u,  48u,  129u, 109u, 191u, 128u, 247u, 182u, 63u,  31u,
    19u,  136u, 199u, 4u,   62u,  175u, 226u, 158u, 81u,  194u, 130u, 224u, 189u, 138u, 94u,  228u, 133u, 5u,   126u,
    124u, 253u, 49u,  26u,  22u,  88u,  51u,  240u, 62u,  211u, 74u,  77u,  5u,   65u,  87u,  220u, 51u,  74u,  88u,
    16u,  116u, 87u,  244u, 34u,  47u,  44u,  112u, 243u, 245u, 199u, 40u,  44u,  176u, 102u, 224u, 125u, 102u, 41u,
    45u,  42u,  8u,   86u,  197u, 61u,  163u, 132u, 5u,   193u, 90u,  21u,  189u, 200u, 11u,  11u,  188u, 248u, 250u,
    99u,  36u,  22u,  88u,  51u,  240u, 62u,  115u, 149u, 46u,  21u,  4u,   183u, 226u, 158u, 81u,  162u, 130u, 11u};
// an image of three colors of the library
static const unsigned char s_palette[] = {
    82u,  73u,  70u, 70u,  88u,  0u,   0u,   0u,   87u,  69u,  66u,  80u,  86u,  80u,  56u,  76u,
    76u,  0u,   0u,  0u,   47u,  39u,  64u,  7u,   16u,  23u,  32u,  16u,  72u,  194u, 25u,  123u,
    108u, 129u, 64u, 18u,  224u, 224u, 99u,  9u,   4u,   82u,  28u,  201u, 36u,  11u,  8u,   138u,
    174u, 91u,  46u, 160u, 251u, 14u,  106u, 34u,  73u,  82u,  54u,  62u,  117u, 247u, 36u,  17u,
    215u, 231u, 51u, 196u, 17u,  253u, 87u,  219u, 182u, 13u,  163u, 209u, 37u,  229u, 141u, 16u,
    9u,   13u,  20u, 132u, 85u,  40u,  104u, 132u, 85u,  160u, 109u, 102u, 149u, 47u,  255u, 75u};
// a lossy image of the library with its alpha
static const unsigned char s_lossy[] = {
    82u,  73u,  70u,  70u,  134u, 1u,   0u,   0u,   87u,  69u,  66u,  80u,  86u,  80u,  56u,  88u,  10u,  0u,   0u,
    0u,   16u,  0u,   0u,   0u,   39u,  0u,   0u,   29u,  0u,   0u,   65u,  76u,  80u,  72u,  194u, 0u,   0u,   0u,
    17u,  111u, 96u,  166u, 109u, 155u, 63u,  46u,  218u, 241u, 255u, 70u,  34u,  34u,  242u, 38u,  249u, 128u, 131u,
    218u, 90u,  243u, 102u, 147u, 208u, 73u,  104u, 37u,  100u, 18u,  58u,  9u,   155u, 132u, 77u,  66u,  34u,  33u,
    149u, 208u, 74u,  72u,  37u,  36u,  18u,  90u,  9u,   53u,  3u,   15u,  246u, 103u, 32u,  162u, 255u, 8u,   211u,
    182u, 141u, 139u, 73u,  218u, 237u, 146u, 227u, 47u,  179u, 153u, 241u, 223u, 44u,  31u,  180u, 90u,  235u, 59u,
    43u,  198u, 181u, 85u,  78u,  17u,  118u, 255u, 71u,  145u, 177u, 217u, 156u, 86u,  102u, 139u, 182u, 21u,  109u,
    22u,  118u, 223u, 101u, 118u, 104u, 70u,  109u, 57u,  115u, 247u, 156u, 178u, 98u,  210u, 49u,  69u,  224u, 152u,
    85u,  130u, 219u, 130u, 30u,  99u,  124u, 30u,  59u,  118u, 95u,  1u,   187u, 185u, 37u,  245u, 65u,  214u, 178u,
    120u, 222u, 21u,  77u,  220u, 168u, 210u, 136u, 250u, 82u,  71u,  5u,   251u, 196u, 155u, 104u, 64u,  90u,  131u,
    96u,  246u, 132u, 219u, 109u, 12u,  225u, 208u, 159u, 186u, 35u,  197u, 107u, 232u, 5u,   188u, 228u, 140u, 20u,
    7u,   130u, 157u, 25u,  66u,  127u, 33u,  216u, 145u, 98u,  119u, 108u, 173u, 154u, 29u,  57u,  244u, 221u, 217u,
    146u, 188u, 60u,  1u,   86u,  80u,  56u,  32u,  158u, 0u,   0u,   0u,   240u, 6u,   0u,   157u, 1u,   42u,  40u,
    0u,   30u,  0u,   63u,  13u,  112u, 177u, 80u,  44u,  63u,  164u, 162u, 176u, 21u,  93u,  83u,  240u, 33u,  137u,
    108u, 0u,   157u, 51u,  142u, 124u, 160u, 22u,  14u,  5u,   114u, 219u, 150u, 217u, 254u, 241u, 155u, 142u, 186u,
    236u, 138u, 65u,  2u,   97u,  46u,  69u,  33u,  167u, 115u, 76u,  154u, 172u, 191u, 26u,  56u,  112u, 184u, 0u,
    0u,   254u, 252u, 200u, 128u, 116u, 208u, 159u, 1u,   51u,  15u,  136u, 149u, 55u,  191u, 84u,  66u,  109u, 244u,
    92u,  202u, 254u, 234u, 16u,  85u,  167u, 236u, 247u, 53u,  76u,  162u, 101u, 98u,  213u, 27u,  154u, 123u, 201u,
    217u, 187u, 123u, 186u, 222u, 47u,  127u, 142u, 107u, 157u, 245u, 248u, 95u,  220u, 62u,  100u, 214u, 23u,  245u,
    65u,  233u, 108u, 206u, 82u,  117u, 157u, 176u, 35u,  93u,  110u, 30u,  223u, 193u, 142u, 144u, 210u, 44u,  250u,
    129u, 40u,  144u, 207u, 147u, 1u,   121u, 199u, 164u, 171u, 4u,   92u,  124u, 56u,  192u, 0u,   0u,   0u};
// a key frame of the library of VP8 with the simple filter
static const unsigned char s_frame[] = {
    82u,  73u,  70u,  70u,  144u, 0u,   0u,   0u,   87u,  69u,  66u,  80u,  86u,  80u,  56u,  32u,  131u, 0u,   0u,
    0u,   146u, 4u,   0u,   157u, 1u,   42u,  40u,  0u,   30u,  0u,   19u,  199u, 8u,   133u, 133u, 136u, 133u, 132u,
    136u, 164u, 130u, 2u,   185u, 58u,  36u,  244u, 133u, 127u, 2u,   80u,  197u, 130u, 23u,  48u,  204u, 104u, 122u,
    101u, 73u,  121u, 214u, 199u, 147u, 200u, 92u,  128u, 38u,  0u,   0u,   36u,  0u,   0u,   1u,   0u,   0u,   254u,
    234u, 145u, 231u, 112u, 207u, 234u, 39u,  53u,  148u, 228u, 84u,  227u, 139u, 23u,  101u, 247u, 188u, 201u, 119u,
    3u,   159u, 144u, 14u,  69u,  115u, 105u, 15u,  251u, 250u, 166u, 214u, 181u, 158u, 168u, 30u,  196u, 0u,   2u,
    66u,  106u, 100u, 1u,   140u, 190u, 229u, 160u, 68u,  44u,  3u,   168u, 0u,   2u,   7u,   201u, 174u, 197u, 33u,
    22u,  172u, 252u, 46u,  3u,   212u, 221u, 0u,   126u, 27u,  3u,   150u, 204u, 248u, 162u, 0u,   0u,   0u,   0u};

static Color s_pixels[PIXELS];
static Color s_read[PIXELS];
static unsigned char s_file[FILE_BYTES];
static unsigned int s_random;
static Raster s_raster;

void setUp(void)
{
    cli_unity_begun();
    s_random = 1u;
    s_raster = (Raster){.pixels = s_read};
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

// a slope of colors with an alpha that goes down
static void slope_made(unsigned int width, unsigned int height)
{
    for (unsigned int at = 0u; at < (width * height); at += 1u)
    {
        const unsigned int x = at % width;
        s_pixels[at] = RGBA((x * 255u) / width, ((at / width) * 255u) / height, 128u, 255u - ((x * 128u) / width));
    }
}

// the raster of the case written at `quality`, or with no loss for one past the most. The answer is the bytes
static unsigned long long file_made(unsigned int width, unsigned int height, unsigned int quality)
{
    const Raster source = {.width = width, .height = height, .pixels = s_pixels};
    const int lossy = quality <= WEBP_QUALITY_MOST;
    unsigned long long size = 0ULL;
    WebpCfg webp = {.width = width,
                    .height = height,
                    .raster = &source,
                    .effort = 4u,
                    .lossy = lossy,
                    .quality = lossy ? quality : 0u,
                    .out = s_file,
                    .size_out = &size,
                    .owner = g_checks_owner};
    webp.room = webp_bound(&webp);
    TEST_ASSERT_TRUE((webp.room != 0ULL) && (webp.room <= FILE_BYTES));
    TEST_ASSERT_EQUAL_UINT(WEBP_WRITTEN, webp_written(&webp));
    return size;
}

static unsigned int file_read(const unsigned char *file, unsigned long long size, unsigned long long capacity)
{
    const WebpCfg webp = {
        .file = file, .file_bytes = size, .picture = &s_raster, .capacity = capacity, .owner = g_checks_owner};
    return webp_read(&webp);
}

// whether the pixels that came back are those of the case
static int pixels_same(unsigned int count)
{
    return memor.cmp(&(MemoriaCfg){.src = s_pixels, .other = s_read, .bytes = count * sizeof(Color)}) == 0;
}

// the file `file` of a library read to the pixels of the sum `sum`
static void library_checked(const unsigned char *file, unsigned long long size, unsigned long long sum)
{
    WebpPicture picture = {0};
    const WebpCfg webp = {.file = file, .file_bytes = size, .image = &picture};
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, webp_sized(&webp));
    TEST_ASSERT_EQUAL_UINT(WIDTH, picture.width);
    TEST_ASSERT_EQUAL_UINT(HEIGHT, picture.height);
    TEST_ASSERT_EQUAL_UINT(1u, picture.frames);
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, file_read(file, size, PIXELS));
    TEST_ASSERT_EQUAL_UINT(WIDTH, s_raster.width);
    TEST_ASSERT_EQUAL_UINT(HEIGHT, s_raster.height);
    TEST_ASSERT_EQUAL_UINT64(sum, cli_unity_words_crc(s_read, WIDTH * HEIGHT));
}

void test_a_lossless_file_of_the_library_reads_to_its_pixels(void)
{
    library_checked(s_lossless, sizeof(s_lossless), 0xa01b99a0ULL);
}

void test_a_file_with_a_palette_reads_to_its_pixels(void)
{
    library_checked(s_palette, sizeof(s_palette), 0x3cfa6318ULL);
}

void test_a_lossy_file_with_an_alpha_reads_to_the_pixels_of_the_library(void)
{
    library_checked(s_lossy, sizeof(s_lossy), 0x915b5f2aULL);
}

void test_a_key_frame_with_the_simple_filter_and_four_partitions_reads(void)
{
    library_checked(s_frame, sizeof(s_frame), 0x2f7c0745ULL);
}

void test_a_lossless_file_comes_back_with_each_pixel(void)
{
    static const unsigned int s_colors[] = {1u, 2u, 4u, 16u, 200u, 0u};
    for (unsigned int turn = 0u; turn < (sizeof(s_colors) / sizeof(s_colors[0])); turn += 1u)
    {
        const unsigned int width = 61u + turn;
        Color colors[256];
        for (unsigned int at = 0u; at < 256u; at += 1u)
        {
            colors[at] = (random_next() << 8u) ^ random_next();
        }
        for (unsigned int at = 0u; at < (width * 50u); at += 1u)
        {
            const unsigned int next = random_next();
            s_pixels[at] = (s_colors[turn] == 0u) ? ((next << 8u) ^ next) : colors[(next % 256u) % s_colors[turn]];
        }
        const unsigned long long size = file_made(width, 50u, WEBP_QUALITY_MOST + 1u);
        TEST_ASSERT_EQUAL_UINT(WEBP_READ, file_read(s_file, size, PIXELS));
        TEST_ASSERT_TRUE(pixels_same(width * 50u));
    }
}

void test_a_lossy_file_comes_back_near_its_colors_with_its_alpha(void)
{
    slope_made(100u, 70u);
    const unsigned long long size = file_made(100u, 70u, 90u);
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, file_read(s_file, size, PIXELS));
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < 7000u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(ALPHA_OF(s_pixels[at]), ALPHA_OF(s_read[at]));
        for (unsigned int shift = 0u; shift < 24u; shift += 8u)
        {
            // each channel is a byte
            const int apart = (int)((s_pixels[at] >> shift) & 0xffu) - (int)((s_read[at] >> shift) & 0xffu);
            sum += (unsigned long long)(apart * apart);
        }
    }
    TEST_ASSERT_LESS_THAN_UINT64(12ULL * 3ULL * 7000ULL, sum);
}

void test_a_clear_pixel_of_a_multiplied_image_stays_black(void)
{
    // a white square on a clear ground
    for (unsigned int at = 0u; at < (64u * 64u); at += 1u)
    {
        const unsigned int x = at % 64u;
        const unsigned int y = at / 64u;
        s_pixels[at] = ((x >= 16u) && (x < 48u) && (y >= 16u) && (y < 48u)) ? 0xffffffffu : 0u;
    }
    const Raster source = {.width = 64u, .height = 64u, .pixels = s_pixels};
    for (unsigned int multiplied = 0u; multiplied < 2u; multiplied += 1u)
    {
        unsigned long long size = 0ULL;
        // the flag is 0 or 1
        const WebpCfg webp = {.width = 64u,
                              .height = 64u,
                              .raster = &source,
                              .effort = 4u,
                              .lossy = 1,
                              .quality = 90u,
                              .multiplied = (int)multiplied,
                              .out = s_file,
                              .room = FILE_BYTES,
                              .size_out = &size,
                              .owner = g_checks_owner};
        TEST_ASSERT_EQUAL_UINT(WEBP_WRITTEN, webp_written(&webp));
        TEST_ASSERT_EQUAL_UINT(WEBP_READ, file_read(s_file, size, PIXELS));
        // a pixel of the ground to the right of the square, more than a macroblock from it
        const unsigned int green = GREEN_OF(s_read[(32u * 64u) + 63u]);
        TEST_ASSERT_TRUE((multiplied != 0u) ? (green < 8u) : (green > 247u));
    }
}

void test_an_animation_gives_its_first_frame(void)
{
    slope_made(WIDTH, HEIGHT);
    const Raster source = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    unsigned long long size = 0ULL;
    unsigned long long head = 0ULL;
    WebpCfg webp = {.width = WIDTH,
                    .height = HEIGHT,
                    .raster = &source,
                    .delay = 40u,
                    .out = s_file + WEBP_HEAD_BYTES,
                    .room = FILE_BYTES - WEBP_HEAD_BYTES,
                    .size_out = &size,
                    .owner = g_checks_owner};
    TEST_ASSERT_EQUAL_UINT(WEBP_WRITTEN, webp_frame(&webp));
    webp.out = s_file;
    webp.room = WEBP_HEAD_BYTES;
    webp.bytes = size;
    webp.alpha = 1;
    webp.size_out = &head;
    TEST_ASSERT_EQUAL_UINT(WEBP_WRITTEN, webp_head(&webp));
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, file_read(s_file, head + size, PIXELS));
    TEST_ASSERT_TRUE(pixels_same(WIDTH * HEIGHT));
}

void test_a_room_too_small_and_a_file_that_is_not_whole_refuse(void)
{
    slope_made(WIDTH, HEIGHT);
    const unsigned long long size = file_made(WIDTH, HEIGHT, 50u);
    TEST_ASSERT_EQUAL_UINT(WEBP_LARGE, file_read(s_file, size, (WIDTH * HEIGHT) - 1u));
    TEST_ASSERT_EQUAL_UINT(0u, s_raster.width);
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, file_read(s_file, size / 2ULL, PIXELS));
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, file_read(s_file, 0ULL, PIXELS));
    s_file[0] = 88u;
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, file_read(s_file, size, PIXELS));
}

// A damaged frame can give any coefficient that a short holds. The products of the inverse transform pass 32 bits then,
// and the pixels stay those of exact numbers
void test_the_largest_coefficients_give_their_pixels(void)
{
    static const unsigned char s_exact[16] = {255u, 255u, 0u, 0u, 0u,   0u,   255u, 255u,
                                              255u, 255u, 0u, 0u, 255u, 255u, 0u,   0u};
    short in[16] = {0};
    unsigned char guess[16u * 4u];
    unsigned char out[16];
    for (unsigned int row = 0u; row < 4u; row += 1u)
    {
        in[(4u * row) + 1u] = 24000;
    }
    memor.set(&(MemoriaCfg){.dst = guess, .val = 128u, .bytes = sizeof(guess)});
    vp8_backward(in, guess, out, 4u);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_exact, out, 16u);
}

void test_a_damaged_file_stays_inside_its_room(void)
{
    const unsigned int count = WIDTH * HEIGHT;
    slope_made(WIDTH, HEIGHT);
    for (unsigned int kind = 0u; kind < 2u; kind += 1u)
    {
        const unsigned long long size = file_made(WIDTH, HEIGHT, (kind == 0u) ? 40u : (WEBP_QUALITY_MOST + 1u));
        for (unsigned int turn = 0u; turn < 300u; turn += 1u)
        {
            const unsigned long long at = random_next() % size;
            const unsigned char was = s_file[at];
            // a byte of a random number
            s_file[at] = (unsigned char)random_next();
            s_read[count] = 0x5aa5c33cu;
            TEST_ASSERT_LESS_OR_EQUAL_UINT(WEBP_NO_CELL, file_read(s_file, size, count));
            TEST_ASSERT_EQUAL_UINT(0x5aa5c33cu, s_read[count]);
            s_file[at] = was;
        }
    }
}

#if defined(__linux__)
// the quality of the file that the swept run writes, one past the most for no loss
static unsigned int s_swept_quality;

static int swept_run(void)
{
    const Raster source = {.width = 40u, .height = 30u, .pixels = s_pixels};
    const int lossy = s_swept_quality <= WEBP_QUALITY_MOST;
    unsigned long long size = 0ULL;
    WebpCfg webp = {.width = 40u,
                    .height = 30u,
                    .raster = &source,
                    .effort = 4u,
                    .lossy = lossy,
                    .quality = lossy ? s_swept_quality : 0u,
                    .out = s_file,
                    .size_out = &size,
                    .owner = g_checks_owner};
    webp.room = webp_bound(&webp);
    const unsigned int written = webp_written(&webp);
    if (written != WEBP_WRITTEN)
    {
        return (written == WEBP_NO_CELL) ? 0 : 1;
    }
    const unsigned int back = file_read(s_file, size, PIXELS);
    if (back != WEBP_READ)
    {
        return (back == WEBP_NO_CELL) ? 0 : 2;
    }
    return (lossy || pixels_same(1200u)) ? 0 : 3;
}
#endif

void test_each_cell_of_a_file_that_the_pool_refuses(void)
{
#if defined(__linux__)
    static const unsigned int s_qualities[3] = {WEBP_QUALITY_MOST + 1u, 90u, 10u};
    slope_made(40u, 30u);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_swept_quality = s_qualities[at];
        cli_unity_takes_swept(g_checks_owner, swept_run);
    }
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

// the bits of an image that a case writes by hand into s_file
static WebpBits s_bits;

static void bits_begun(void)
{
    s_bits = (WebpBits){.out = s_file, .room = FILE_BYTES};
}

// a code of the symbol `first` alone, or of `first` and `second` with a bit each, where `second` is above 0
static void simple_put(unsigned int first, unsigned int second)
{
    const unsigned int wide = (first > 1u) ? 1u : 0u;
    webp_bits_put(&s_bits, 1u, 1u);
    webp_bits_put(&s_bits, (second != 0u) ? 1u : 0u, 1u);
    webp_bits_put(&s_bits, wide, 1u);
    webp_bits_put(&s_bits, first, (wide != 0u) ? 8u : 1u);
    if (second != 0u)
    {
        webp_bits_put(&s_bits, second, 8u);
    }
}

// The code of the lengths of the symbols `first` and `second`, each of a bit, among `count` symbols. The lengths go
// through a code of 0, 1, 2 and the run of many zeros, with two bits each
static void lengths_put(unsigned int first, unsigned int second, unsigned int count)
{
    static const unsigned int s_own[5] = {0u, 2u, 2u, 2u, 2u};
    webp_bits_put(&s_bits, 0u, 1u);
    webp_bits_put(&s_bits, 1u, 4u);
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        webp_bits_put(&s_bits, s_own[at], 3u);
    }
    webp_bits_put(&s_bits, 0u, 1u);
    for (unsigned int symbol = 0u; symbol < count;)
    {
        const unsigned int next = (symbol <= first) ? first : ((symbol <= second) ? second : count);
        const unsigned int zeros = next - symbol;
        if (zeros >= 11u)
        {
            // the code of the run is 11, and a run has 138 zeros at most
            const unsigned int run = (zeros > 138u) ? 138u : zeros;
            webp_bits_put(&s_bits, 3u, 2u);
            webp_bits_put(&s_bits, run - 11u, 7u);
            symbol += run;
            continue;
        }
        // the code of a 0 is 00, and that of a 1 is 01 with its high bit first
        webp_bits_put(&s_bits, (zeros != 0u) ? 0u : 2u, 2u);
        symbol += 1u;
    }
}

// the image of s_bits read into s_read
static unsigned int bits_read(unsigned int width, unsigned int height)
{
    webp_bits_ended(&s_bits);
    return webp_lossless_read(&(WebpLosslessReadCfg){.bytes = s_file,
                                                     .size = s_bits.at,
                                                     .width = width,
                                                     .height = height,
                                                     .pixels = s_read,
                                                     .owner = g_checks_owner});
}

// An image of 12 by 8 pixels with two groups of codes, its blocks of 4 pixels in the groups 0 and 1 in turn. The group
// 0 has the green 7 and copies, and the group 1 the green 9 alone. `before` greens come before a copy of `length`
static void groups_put(unsigned int before, unsigned int length)
{
    bits_begun();
    // no transform, no cache, and the groups of the blocks with no cache of their own
    webp_bits_put(&s_bits, 4u, 3u);
    webp_bits_put(&s_bits, 0u, 3u);
    webp_bits_put(&s_bits, 0u, 1u);
    simple_put(0u, 1u);
    for (unsigned int code = 1u; code < 5u; code += 1u)
    {
        simple_put(0u, 0u);
    }
    for (unsigned int block = 0u; block < 6u; block += 1u)
    {
        webp_bits_put(&s_bits, block & 1u, 1u);
    }
    for (unsigned int group = 0u; group < 2u; group += 1u)
    {
        if (group == 0u)
        {
            lengths_put(7u, 260u, 280u);
        }
        else
        {
            simple_put(9u, 0u);
        }
        simple_put(0u, 0u);
        simple_put(0u, 0u);
        simple_put(255u, 0u);
        // the code 2 of a distance is the pixel to the left
        simple_put(1u, 0u);
    }
    for (unsigned int at = 0u; at < 96u;)
    {
        const unsigned int group = (((at / 12u) / 4u) * 3u + ((at % 12u) / 4u)) & 1u;
        const int copies = (at == before) || (at == 91u);
        const unsigned int count = (at == 91u) ? 5u : length;
        if (group == 0u)
        {
            webp_bits_put(&s_bits, copies ? 1u : 0u, 1u);
        }
        if ((group == 0u) && copies)
        {
            webp_bits_put(&s_bits, count - 5u, 1u);
            at += count;
            continue;
        }
        at += 1u;
    }
}

void test_a_copy_that_ends_in_a_block_of_another_group_takes_its_codes(void)
{
    for (unsigned int turn = 0u; turn < 6u; turn += 1u)
    {
        const unsigned int before = 1u + (turn % 3u);
        const unsigned int length = 5u + (turn / 3u);
        groups_put(before, length);
        TEST_ASSERT_EQUAL_UINT(WEBP_READ, bits_read(12u, 8u));
        for (unsigned int at = 0u; at < 96u; at += 1u)
        {
            const unsigned int group = (((at / 12u) / 4u) * 3u + ((at % 12u) / 4u)) & 1u;
            const int copied = (at < (before + length)) || (at >= 91u);
            TEST_ASSERT_EQUAL_HEX32(RGBA(0u, (copied || (group == 0u)) ? 7u : 9u, 0u, 255u), s_read[at]);
        }
    }
    // the same bytes cut before the last one are no whole image
    for (unsigned long long size = 0ULL; size < (s_bits.at - 1ULL); size += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT(
            WEBP_UNREAD,
            webp_lossless_read(&(WebpLosslessReadCfg){
                .bytes = s_file, .size = size, .width = 12u, .height = 8u, .pixels = s_read, .owner = g_checks_owner}));
    }
}

void test_a_distance_to_no_pixel_before_is_the_pixel_before(void)
{
    // In an image of one column, the place one row above and one pixel to the right is the pixel itself. The code of
    // the place is 4, and the copy has 3 pixels
    bits_begun();
    webp_bits_put(&s_bits, 0u, 3u);
    lengths_put(7u, 258u, 280u);
    simple_put(0u, 0u);
    simple_put(0u, 0u);
    simple_put(255u, 0u);
    simple_put(3u, 0u);
    webp_bits_put(&s_bits, 2u, 2u);
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, bits_read(1u, 4u));
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_EQUAL_HEX32(0xff000700u, s_read[at]);
    }
    // a copy before the first pixel, and one past the last
    bits_begun();
    webp_bits_put(&s_bits, 0u, 3u);
    lengths_put(7u, 258u, 280u);
    simple_put(0u, 0u);
    simple_put(0u, 0u);
    simple_put(255u, 0u);
    simple_put(3u, 0u);
    webp_bits_put(&s_bits, 1u, 2u);
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, bits_read(1u, 4u));
    s_bits = (WebpBits){.out = s_file, .room = FILE_BYTES, .at = s_bits.at - 1ULL};
    webp_bits_put(&s_bits, 2u, 8u);
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, bits_read(1u, 3u));
}

void test_an_image_of_three_bytes_reads(void)
{
    bits_begun();
    webp_bits_put(&s_bits, 0u, 3u);
    simple_put(1u, 0u);
    simple_put(0u, 0u);
    simple_put(1u, 0u);
    simple_put(1u, 0u);
    simple_put(0u, 0u);
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, bits_read(5u, 5u));
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_bits.at);
    for (unsigned int at = 0u; at < 25u; at += 1u)
    {
        TEST_ASSERT_EQUAL_HEX32(0x01000101u, s_read[at]);
    }
}

void test_a_lossless_image_out_of_its_form_is_refused(void)
{
    // each row has up to ten numbers with their bits, and zeros after them
    static const struct
    {
        const char *name;
        unsigned int value[10];
        unsigned int bits[10];
    } s_rows[] = {{"a transform two times", {1u, 2u, 1u, 2u}, {1u, 2u, 1u, 2u}},
                  {"a cache of no bits", {0u, 1u, 0u}, {1u, 1u, 4u}},
                  {"a cache of twelve bits", {0u, 1u, 12u}, {1u, 1u, 4u}},
                  {"more lengths than symbols",
                   {0u, 0u, 1u, 0u, 2u, 2u, 2u, 2u, 15u, 0xffffu},
                   {3u, 1u, 4u, 3u, 3u, 3u, 3u, 3u, 4u, 16u}},
                  {"a code of lengths with three of a bit", {0u, 0u, 0u, 1u, 1u, 1u}, {3u, 1u, 4u, 3u, 3u, 3u}},
                  {"a code of lengths with a free place", {0u, 0u, 0u, 2u, 2u, 2u}, {3u, 1u, 4u, 3u, 3u, 3u}},
                  {"a symbol past the distances", {0u, 2u, 2u, 2u, 2u, 7u, 40u}, {3u, 4u, 4u, 4u, 4u, 3u, 8u}},
                  {"a transform with a cache of no bits", {1u, 0u, 0u, 1u, 0u}, {1u, 2u, 3u, 1u, 4u}},
                  {"groups with a cache of no bits", {4u, 0u, 1u, 0u}, {3u, 3u, 1u, 4u}}};
    for (unsigned int row = 0u; row < (sizeof(s_rows) / sizeof(s_rows[0])); row += 1u)
    {
        bits_begun();
        for (unsigned int at = 0u; at < 10u; at += 1u)
        {
            webp_bits_put(&s_bits, s_rows[row].value[at], s_rows[row].bits[at]);
        }
        for (unsigned int zeros = 0u; zeros < 32u; zeros += 1u)
        {
            webp_bits_put(&s_bits, 0u, 32u);
        }
        TEST_ASSERT_EQUAL_UINT_MESSAGE(WEBP_UNREAD, bits_read(16u, 16u), s_rows[row].name);
    }
    // the head of an image: its bytes, its mark and its version
    unsigned int width = 0u;
    unsigned int height = 0u;
    WebpLosslessReadCfg sized = {.bytes = s_lossless + 20u, .size = 5ULL, .width_out = &width, .height_out = &height};
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, webp_lossless_sized(&sized));
    TEST_ASSERT_EQUAL_UINT(WIDTH, width);
    TEST_ASSERT_EQUAL_UINT(HEIGHT, height);
    sized.size = 4ULL;
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, webp_lossless_sized(&sized));
    static const unsigned char s_heads[2][5] = {{0x2eu, 0u, 0u, 0u, 0u}, {0x2fu, 0u, 0u, 0u, 0x20u}};
    sized.size = 5ULL;
    for (unsigned int head = 0u; head < 2u; head += 1u)
    {
        sized.bytes = s_heads[head];
        TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, webp_lossless_sized(&sized));
    }
}

// The prediction of a channel under the mode `mode`, as the format says it. It comes from the channel to the left and
// from three of the row above: at the corner, right above and beyond
static int channel_predicted(unsigned int mode, int left, int above, int corner, int beyond)
{
    const int half = ((left + above) / 2) + ((((left + above) / 2) - corner) / 2);
    const int full = left + above - corner;
    const int rows[14] = {0,
                          left,
                          above,
                          beyond,
                          corner,
                          (((left + beyond) / 2) + above) / 2,
                          (left + corner) / 2,
                          (left + above) / 2,
                          (corner + above) / 2,
                          (above + beyond) / 2,
                          (((left + corner) / 2) + ((above + beyond) / 2)) / 2,
                          0,
                          (full < 0) ? 0 : ((full > 255) ? 255 : full),
                          (half < 0) ? 0 : ((half > 255) ? 255 : half)};
    return rows[mode];
}

void test_each_mode_of_a_prediction_gives_the_pixels_of_the_format(void)
{
    const unsigned int width = 30u;
    const unsigned int height = 9u;
    Color modes[24];
    static Color s_differences[30u * 9u];
    for (unsigned int first = 0u; first < 16u; first += 1u)
    {
        for (unsigned int tile = 0u; tile < 24u; tile += 1u)
        {
            modes[tile] = RGBA(77u, (first + tile) % 16u, 200u, 3u);
        }
        for (unsigned int at = 0u; at < (width * height); at += 1u)
        {
            s_differences[at] = (random_next() << 8u) ^ random_next();
            s_read[at] = s_differences[at];
        }
        webp_back_put(&(WebpBack){.kind = WEBP_BACK_PREDICTION, .width = width, .bits = 2u, .data = modes}, s_read,
                      height);
        for (unsigned int at = 0u; at < (width * height); at += 1u)
        {
            const unsigned int x = at % width;
            const unsigned int y = at / width;
            const unsigned int given = GREEN_OF(modes[((y / 4u) * 8u) + (x / 4u)]);
            const unsigned int mode = (y == 0u) ? 1u : ((x == 0u) ? 2u : ((given > 13u) ? 0u : given));
            const Color left = (x != 0u) ? s_read[at - 1u] : 0u;
            const Color above = (y != 0u) ? s_read[at - width] : 0u;
            const Color corner = ((x != 0u) && (y != 0u)) ? s_read[at - width - 1u] : 0u;
            const Color beyond = (y != 0u) ? s_read[at - width + 1u] : 0u;
            int apart[2] = {0, 0};
            for (unsigned int shift = 0u; shift < 32u; shift += 8u)
            {
                const int step_down = (int)((above >> shift) & 0xffu) - (int)((corner >> shift) & 0xffu);
                const int step_across = (int)((left >> shift) & 0xffu) - (int)((corner >> shift) & 0xffu);
                apart[0] += (step_down < 0) ? -step_down : step_down;
                apart[1] += (step_across < 0) ? -step_across : step_across;
            }
            for (unsigned int shift = 0u; shift < 32u; shift += 8u)
            {
                const int near_left = (int)((left >> shift) & 0xffu);
                const int near_above = (int)((above >> shift) & 0xffu);
                int guess = channel_predicted((mode == 11u) ? 0u : mode, near_left, near_above,
                                              (int)((corner >> shift) & 0xffu), (int)((beyond >> shift) & 0xffu));
                guess = (mode == 11u) ? ((apart[0] < apart[1]) ? near_left : near_above) : guess;
                guess = (((mode == 0u) || (at == 0u)) && (shift == 24u)) ? 255 : guess;
                const unsigned int sum = (((s_differences[at] >> shift) & 0xffu) + (unsigned int)guess) & 0xffu;
                TEST_ASSERT_EQUAL_UINT(sum, (s_read[at] >> shift) & 0xffu);
            }
        }
    }
}

// a file put together from its chunks, and its bytes
static unsigned char s_made[FILE_BYTES];
static unsigned int s_made_bytes;

static void long_put(unsigned int at, unsigned int value)
{
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        // the mask leaves a byte
        s_made[at + byte] = (unsigned char)((value >> (8u * byte)) & 0xffu);
    }
}

static void chunks_begun(void)
{
    memor.cpy(&(MemoriaCfg){.dst = s_made, .src = "RIFF\0\0\0\0WEBP", .bytes = 12u});
    s_made_bytes = 12u;
}

static void chunk_put(const char *letters, const unsigned char *bytes, unsigned int size)
{
    memor.cpy(&(MemoriaCfg){.dst = &s_made[s_made_bytes], .src = letters, .bytes = 4u});
    long_put(s_made_bytes + 4u, size);
    if (size != 0u)
    {
        memor.cpy(&(MemoriaCfg){.dst = &s_made[s_made_bytes + 8u], .src = bytes, .bytes = size});
    }
    s_made_bytes += 8u + size;
    s_made[s_made_bytes] = 0u;
    s_made_bytes += size & 1u;
    long_put(4u, s_made_bytes - 8u);
}

// the chunk VP8X of a picture of `width` by `height` with the flags `flags`
static void extended_put(unsigned int flags, unsigned int width, unsigned int height)
{
    const unsigned char bytes[10] = {(unsigned char)flags,         0u, 0u, 0u, (unsigned char)(width - 1u), 0u, 0u,
                                     (unsigned char)(height - 1u), 0u, 0u};
    chunk_put("VP8X", bytes, 10u);
}

static unsigned int made_read(void)
{
    return file_read(s_made, s_made_bytes, PIXELS);
}

void test_each_filter_of_an_alpha_comes_off(void)
{
    // an opaque lossy image, its chunk after the head and the chunk VP8X
    for (unsigned int at = 0u; at < (WIDTH * HEIGHT); at += 1u)
    {
        s_pixels[at] = RGBA(at % 256u, 90u, 20u, 255u);
    }
    (void)file_made(WIDTH, HEIGHT, 60u);
    const unsigned int colors = s_file[34] | ((unsigned int)s_file[35] << 8u);
    static unsigned char s_alpha[WIDTH * HEIGHT];
    static unsigned char s_coded[1u + (WIDTH * HEIGHT)];
    for (unsigned int at = 0u; at < (WIDTH * HEIGHT); at += 1u)
    {
        // the mask leaves a byte
        s_alpha[at] = (unsigned char)(random_next() & 0xffu);
    }
    for (unsigned int filter = 0u; filter < 4u; filter += 1u)
    {
        s_coded[0] = (unsigned char)(filter << 2u);
        for (unsigned int at = 0u; at < (WIDTH * HEIGHT); at += 1u)
        {
            const unsigned int x = at % WIDTH;
            const int left = (x != 0u) ? s_alpha[at - 1u] : 0;
            const int above = (at >= WIDTH) ? s_alpha[at - WIDTH] : 0;
            const int corner = ((x != 0u) && (at >= WIDTH)) ? s_alpha[at - WIDTH - 1u] : 0;
            const int sum = left + above - corner;
            const int held = (sum < 0) ? 0 : ((sum > 255) ? 255 : sum);
            const int guesses[4] = {0, left, above, held};
            // the first row has the byte to the left, and the first column the byte above
            const int guess = (filter == 0u) ? 0 : ((at < WIDTH) ? left : ((x == 0u) ? above : guesses[filter]));
            s_coded[1u + at] = (unsigned char)((unsigned int)((int)s_alpha[at] - guess) & 0xffu);
        }
        chunks_begun();
        extended_put(0x10u, WIDTH, HEIGHT);
        chunk_put("ALPH", s_coded, sizeof(s_coded));
        chunk_put("VP8 ", &s_file[38], colors);
        chunk_put("EXIF", s_coded, 9u);
        TEST_ASSERT_EQUAL_UINT(WEBP_READ, made_read());
        for (unsigned int at = 0u; at < (WIDTH * HEIGHT); at += 1u)
        {
            TEST_ASSERT_EQUAL_UINT(s_alpha[at], ALPHA_OF(s_read[at]));
        }
    }
    // an alpha of no byte, one that is a byte short, and one of a form that the format does not have
    static const struct
    {
        unsigned char head;
        unsigned int bytes;
    } s_refused[3] = {{0u, 0u}, {0u, WIDTH * HEIGHT}, {2u, 1u + (WIDTH * HEIGHT)}};
    for (unsigned int row = 0u; row < 3u; row += 1u)
    {
        s_coded[0] = s_refused[row].head;
        chunks_begun();
        extended_put(0x10u, WIDTH, HEIGHT);
        chunk_put("ALPH", s_coded, s_refused[row].bytes);
        chunk_put("VP8 ", &s_file[38], colors);
        TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, made_read());
    }
}

void test_the_chunks_of_a_file_give_its_first_image(void)
{
    const unsigned char *const image = &s_lossless[20];
    const unsigned int bytes = (unsigned int)sizeof(s_lossless) - 20u;
    static const unsigned char s_odd[3] = {1u, 2u, 3u};
    // a chunk VP8X too small to read, a chunk that no picture needs, and a second image
    chunks_begun();
    chunk_put("VP8X", s_odd, 3u);
    chunk_put("ICCP", s_odd, 3u);
    chunk_put("VP8L", image, bytes);
    chunk_put("VP8L", s_odd, 3u);
    chunk_put("ALPH", s_odd, 3u);
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, made_read());
    TEST_ASSERT_EQUAL_UINT64(0xa01b99a0ULL, cli_unity_words_crc(s_read, WIDTH * HEIGHT));
    // the last chunk with no byte after its odd count, and then a chunk with less than its head or its bytes
    s_made_bytes -= 1u;
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, made_read());
    s_made_bytes -= 8u;
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, made_read());
    // a picture of other sides than its image, across and down
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        chunks_begun();
        extended_put(0u, WIDTH + side, HEIGHT + 1u - side);
        chunk_put("VP8L", image, bytes);
        TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, made_read());
    }
    // no image at all, and a file of another kind
    chunks_begun();
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, made_read());
    WebpPicture picture = {.width = 5u};
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD,
                           webp_sized(&(WebpCfg){.file = s_made, .file_bytes = s_made_bytes, .image = &picture}));
    TEST_ASSERT_EQUAL_UINT(5u, picture.width);
    s_made[8] = 'X';
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, made_read());
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, file_read(EMBED_NULL, 100ULL, PIXELS));
}

// the animation of a frame of 40 by 30 at (`left`, `top`) in a picture of `width` by `height`, two times, into s_made
static void animation_made(unsigned int left, unsigned int top, unsigned int width, unsigned int height)
{
    slope_made(WIDTH, HEIGHT);
    const Raster source = {.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_UINT(WEBP_WRITTEN, webp_frame(&(WebpCfg){.width = WIDTH,
                                                               .height = HEIGHT,
                                                               .raster = &source,
                                                               .delay = 40u,
                                                               .out = s_file,
                                                               .room = FILE_BYTES,
                                                               .size_out = &size,
                                                               .owner = g_checks_owner}));
    // the place of a frame goes in steps of two pixels
    s_file[8] = (unsigned char)(left / 2u);
    s_file[11] = (unsigned char)(top / 2u);
    chunks_begun();
    extended_put(0x02u, width, height);
    chunk_put("ANMF", &s_file[8], (unsigned int)size - 8u);
    chunk_put("ANMF", &s_file[8], 3u);
}

void test_a_frame_smaller_than_its_picture_goes_to_its_place(void)
{
    animation_made(6u, 10u, 60u, 50u);
    WebpPicture picture = {0};
    TEST_ASSERT_EQUAL_UINT(WEBP_READ,
                           webp_sized(&(WebpCfg){.file = s_made, .file_bytes = s_made_bytes, .image = &picture}));
    TEST_ASSERT_EQUAL_UINT(60u, picture.width);
    TEST_ASSERT_EQUAL_UINT(50u, picture.height);
    TEST_ASSERT_EQUAL_UINT(2u, picture.frames);
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, made_read());
    for (unsigned int at = 0u; at < (60u * 50u); at += 1u)
    {
        const unsigned int x = at % 60u;
        const unsigned int y = at / 60u;
        const int inside = (x >= 6u) && (x < 46u) && (y >= 10u) && (y < 40u);
        TEST_ASSERT_EQUAL_HEX32(inside ? s_pixels[((y - 10u) * WIDTH) + (x - 6u)] : 0u, s_read[at]);
    }
    // a frame that is as wide as the picture and not as high, then a frame past each side
    animation_made(0u, 2u, WIDTH, HEIGHT + 2u);
    TEST_ASSERT_EQUAL_UINT(WEBP_READ, made_read());
    animation_made(22u, 0u, 60u, 50u);
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, made_read());
    animation_made(0u, 22u, 60u, 50u);
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, made_read());
    // a frame with other sides than its image, at the bytes 6 and 9 of the chunk after its head
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        animation_made(0u, 0u, 60u, 50u);
        s_made[12u + 18u + 8u + 6u + (3u * side)] -= 1u;
        TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, made_read());
    }
    // a first frame too small for its head
    chunks_begun();
    extended_put(0x02u, 60u, 50u);
    chunk_put("ANMF", s_lossless, 15u);
    TEST_ASSERT_EQUAL_UINT(WEBP_UNREAD, made_read());
}

void test_a_write_out_of_its_ranges_or_past_its_room_is_refused(void)
{
    slope_made(20u, 12u);
    const Raster source = {.width = 20u, .height = 12u, .pixels = s_pixels};
    unsigned long long size = 0ULL;
    const WebpCfg good = {.width = 20u,
                          .height = 12u,
                          .raster = &source,
                          .effort = 3u,
                          .quality = 70u,
                          .out = s_file,
                          .room = FILE_BYTES,
                          .size_out = &size,
                          .owner = g_checks_owner};
    static const unsigned int s_sides[4][2] = {{0u, 12u}, {20u, 0u}, {WEBP_SIDE + 1u, 12u}, {20u, WEBP_SIDE + 1u}};
    WebpCfg webp = good;
    for (unsigned int row = 0u; row < 4u; row += 1u)
    {
        webp.width = s_sides[row][0];
        webp.height = s_sides[row][1];
        TEST_ASSERT_EQUAL_UINT64(0ULL, webp_bound(&webp));
        TEST_ASSERT_EQUAL_UINT(WEBP_RANGE, webp_written(&webp));
        TEST_ASSERT_EQUAL_UINT(WEBP_RANGE, webp_frame(&webp));
        TEST_ASSERT_EQUAL_UINT(WEBP_RANGE, webp_head(&webp));
    }
    webp = good;
    webp.effort = WEBP_EFFORT_MOST + 1u;
    TEST_ASSERT_EQUAL_UINT(WEBP_RANGE, webp_written(&webp));
    webp = good;
    webp.quality = WEBP_QUALITY_MOST + 1u;
    TEST_ASSERT_EQUAL_UINT(WEBP_RANGE, webp_written(&webp));
    webp = good;
    webp.delay = WEBP_DELAY_MAX + 1u;
    TEST_ASSERT_EQUAL_UINT(WEBP_RANGE, webp_frame(&webp));
    webp = good;
    webp.room = WEBP_HEAD_BYTES - 1u;
    TEST_ASSERT_EQUAL_UINT(WEBP_LARGE, webp_head(&webp));
    webp = good;
    webp.bytes = 0xffffffffULL;
    TEST_ASSERT_EQUAL_UINT(WEBP_LARGE, webp_head(&webp));
    TEST_ASSERT_EQUAL_UINT64(0ULL, size);
    // Each room below the file, and the room of the file itself. First a lossless image, then a lossy one with an
    // alpha. Then lossy ones with no alpha at a few qualities, whose chunks have an odd count and an even one
    for (unsigned int kind = 0u; kind < 8u; kind += 1u)
    {
        webp = good;
        webp.lossy = (kind != 0u) ? 1 : 0;
        webp.quality = 40u + (5u * kind);
        for (unsigned int at = 0u; (kind == 2u) && (at < 240u); at += 1u)
        {
            s_pixels[at] |= 0xff000000u;
        }
        TEST_ASSERT_EQUAL_UINT(WEBP_WRITTEN, webp_written(&webp));
        const unsigned long long whole = size;
        for (unsigned long long room = 0ULL; room < whole; room += 1ULL)
        {
            webp.room = room;
            TEST_ASSERT_EQUAL_UINT(WEBP_LARGE, webp_written(&webp));
        }
        webp.room = whole;
        TEST_ASSERT_EQUAL_UINT(WEBP_WRITTEN, webp_written(&webp));
        TEST_ASSERT_EQUAL_UINT64(whole, size);
    }
}

void test_an_image_of_one_row_or_one_column_comes_back_at_each_effort(void)
{
    static const unsigned int s_shapes[5][2] = {{1u, 1u}, {1u, 60u}, {60u, 1u}, {33u, 17u}, {10u, 9u}};
    for (unsigned int shape = 0u; shape < 5u; shape += 1u)
    {
        const unsigned int width = s_shapes[shape][0];
        const unsigned int count = width * s_shapes[shape][1];
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            s_pixels[at] = (random_next() << 8u) ^ random_next();
        }
        const Raster source = {.width = width, .height = s_shapes[shape][1], .pixels = s_pixels};
        for (unsigned int effort = 0u; effort <= WEBP_EFFORT_MOST; effort += 1u)
        {
            unsigned long long size = 0ULL;
            TEST_ASSERT_EQUAL_UINT(WEBP_WRITTEN, webp_written(&(WebpCfg){.width = width,
                                                                         .height = s_shapes[shape][1],
                                                                         .raster = &source,
                                                                         .effort = effort,
                                                                         .out = s_file,
                                                                         .room = FILE_BYTES,
                                                                         .size_out = &size,
                                                                         .owner = g_checks_owner}));
            TEST_ASSERT_EQUAL_UINT(WEBP_READ, file_read(s_file, size, PIXELS));
            TEST_ASSERT_TRUE(pixels_same(count));
        }
    }
}

// the pixels of a case larger than the others, and those that come back
#define LARGE_PIXELS (16383u * 33u)
static Color s_large[LARGE_PIXELS];
static Color s_large_read[LARGE_PIXELS];

static void large_checked(unsigned int width, unsigned int height, unsigned int effort)
{
    const Raster source = {.width = width, .height = height, .pixels = s_large};
    Raster back = {.pixels = s_large_read};
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_UINT(WEBP_WRITTEN, webp_written(&(WebpCfg){.width = width,
                                                                 .height = height,
                                                                 .raster = &source,
                                                                 .effort = effort,
                                                                 .out = s_file,
                                                                 .room = FILE_BYTES,
                                                                 .size_out = &size,
                                                                 .owner = g_checks_owner}));
    TEST_ASSERT_EQUAL_UINT(
        WEBP_READ,
        webp_read(&(WebpCfg){
            .file = s_file, .file_bytes = size, .picture = &back, .capacity = LARGE_PIXELS, .owner = g_checks_owner}));
    TEST_ASSERT_TRUE(memor.cmp(&(MemoriaCfg){.src = s_large,
                                             .other = s_large_read,
                                             .bytes = (embed_word)width * height * sizeof(Color)}) == 0);
}

void test_a_large_image_comes_back_with_each_pixel(void)
{
    // pixels of chance past the window of the copies, whose keys come again from before it
    for (unsigned int at = 0u; at < (1100u * 130u); at += 1u)
    {
        s_large[at] = 0xff000000u | (random_next() & 0x003f3f3fu);
    }
    large_checked(1100u, 130u, 2u);
    // a long image with more blocks than the least side of a block gives
    for (unsigned int at = 0u; at < LARGE_PIXELS; at += 1u)
    {
        s_large[at] = 0xff000000u | ((at % 16383u) / 100u) | (((at / 16383u) * 5u) << 8u);
    }
    large_checked(16383u, 33u, 2u);
}

void test_a_block_that_has_one_copy_alone_comes_back(void)
{
    // Two columns with colors of their own, and then the same rows again. The second half is one copy, and a group of
    // blocks has its one symbol alone
    const unsigned int half = 64u * 64u;
    for (unsigned int at = 0u; at < half; at += 1u)
    {
        const unsigned int gray = (((at % 64u) < 32u) ? 0u : 100u) + (random_next() % 16u);
        s_large[at] = RGBA(gray, gray, gray, 255u);
        s_large[half + at] = s_large[at];
    }
    for (unsigned int effort = 2u; effort <= WEBP_EFFORT_MOST; effort += 1u)
    {
        large_checked(64u, 128u, effort);
    }
}

#if defined(__linux__)
// each file of this suite read once, where the read has each cell or none of them
static int swept_read(void)
{
    static const struct
    {
        const unsigned char *file;
        unsigned int bytes;
    } s_files[] = {{s_lossless, sizeof(s_lossless)},
                   {s_palette, sizeof(s_palette)},
                   {s_lossy, sizeof(s_lossy)},
                   {s_frame, sizeof(s_frame)}};
    for (unsigned int at = 0u; at < (sizeof(s_files) / sizeof(s_files[0])); at += 1u)
    {
        const unsigned int answer = file_read(s_files[at].file, s_files[at].bytes, PIXELS);
        if ((answer != WEBP_READ) && (answer != WEBP_NO_CELL))
        {
            return 1;
        }
    }
    const unsigned int framed = made_read();
    if ((framed != WEBP_READ) && (framed != WEBP_NO_CELL))
    {
        return 2;
    }
    const unsigned int grouped = webp_lossless_read(&(WebpLosslessReadCfg){
        .bytes = s_file, .size = s_bits.at, .width = 12u, .height = 8u, .pixels = s_read, .owner = g_checks_owner});
    return ((grouped == WEBP_READ) || (grouped == WEBP_NO_CELL)) ? 0 : 3;
}
#endif

void test_each_cell_of_a_read_that_the_pool_refuses(void)
{
#if defined(__linux__)
    animation_made(6u, 10u, 60u, 50u);
    groups_put(3u, 5u);
    webp_bits_ended(&s_bits);
    cli_unity_takes_swept(g_checks_owner, swept_read);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}
