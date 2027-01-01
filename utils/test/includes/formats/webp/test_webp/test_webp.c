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
