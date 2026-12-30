// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_psd.c: the cases of the sources, named below. The writer makes a file, and the reader takes it back.
// The sources:
// includes/formats/psd/psd.c
// includes/formats/psd/psd_read.c
#include "codecs/deflate/deflate.h"
#include "formats/psd/psd.h"
#include "formats/psd/psd_read.h"
#include "platform/owners.h"
#include "utils/test/support/suite.h"

#define WIDTH 300u
#define HEIGHT 7u
#define PIXELS (WIDTH * HEIGHT)
#define LAYERS 4u
#define NAMES 24u
#define FILE_ROOM (1u << 18u)

// a layer as the test asks for it
typedef struct
{
    const char *name;
    // the name that the reader gives, where the bytes of `name` are not all UTF-8
    const char *read;
    unsigned int blend;
    unsigned int shown;
} LayerAsked;

static const LayerAsked s_asked[LAYERS] = {{"base", "base", PSD_NORMAL, 1u},
                                           {"glow \xc3\xa9", "glow \xc3\xa9", PSD_ADDITIVE, 0u},
                                           {"\xe2\x82\xac \xf0\x9f\x98\x80", "\xe2\x82\xac \xf0\x9f\x98\x80", PSD_MULTIPLY, 1u},
                                           {"bad \xff\xc3", "bad \xef\xbf\xbd\xef\xbf\xbd", PSD_SCREEN, 1u}};

static Color s_pixels[LAYERS][PIXELS];
static Color s_back[PIXELS];
static unsigned char s_file[FILE_ROOM];
static unsigned char s_room[FILE_ROOM];
static PsdReadLayer s_layers[LAYERS];
static unsigned int s_random;

void setUp(void)
{
    cli_unity_begun();
    s_random = 1u;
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

// The pixels of each layer: noise, one color, runs of each length, and pairs. A row then has the runs that PackBits
// takes, and those that are too short for it
static void pixels_filled(void)
{
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        s_pixels[0][at] = (random_next() << 16u) ^ random_next();
        s_pixels[1][at] = 0x80ff4020u;
    }
    for (unsigned int layer = 2u; layer < LAYERS; layer += 1u)
    {
        for (unsigned int at = 0u; at < PIXELS;)
        {
            const unsigned int length = (layer == 2u) ? (1u + (random_next() % 280u)) : (1u + (random_next() % 3u));
            const Color color = (random_next() << 16u) ^ random_next();
            for (unsigned int step = 0u; (step < length) && (at < PIXELS); step += 1u)
            {
                s_pixels[layer][at] = color;
                at += 1u;
            }
        }
    }
}

static Raster layer_raster(unsigned int layer)
{
    return (Raster){.width = WIDTH, .height = HEIGHT, .pixels = s_pixels[layer]};
}

// the file of the four layers in the encoding `encoding`: its bytes
static unsigned long long file_made(unsigned int encoding)
{
    PsdCfg call = {.width = WIDTH,
                   .height = HEIGHT,
                   .layers = LAYERS,
                   .names = NAMES,
                   .encoding = encoding,
                   .level = 6u};
    unsigned long long at = formats_psd.start(&call);
    TEST_ASSERT_TRUE(at > PSD_HEAD_BYTES);
    unsigned long long bytes = 0ULL;
    for (unsigned int layer = 0u; layer < LAYERS; layer += 1u)
    {
        const Raster raster = layer_raster(layer);
        unsigned int sizes[PSD_CHANNELS] = {0u};
        unsigned long long size = 0ULL;
        call.raster = &raster;
        call.sizes = sizes;
        call.size_out = &size;
        call.out = s_file + at;
        call.room = formats_psd.layer_bound(&call);
        TEST_ASSERT_TRUE((at + call.room) < FILE_ROOM);
        TEST_ASSERT_EQUAL_UINT(PSD_WRITTEN, formats_psd.layer(&call));
        TEST_ASSERT_EQUAL_UINT64(size, (unsigned long long)sizes[0] + sizes[1] + sizes[2] + sizes[3]);
        at += size;
        bytes += size;
        call.layer = layer;
        call.name = s_asked[layer].name;
        call.blend = s_asked[layer].blend;
        call.shown = s_asked[layer].shown;
        call.out = s_file + formats_psd.place(&call);
        call.room = PSD_RECORD_BYTES;
        TEST_ASSERT_EQUAL_UINT(PSD_WRITTEN, formats_psd.record(&call));
    }
    unsigned long long size = 0ULL;
    call.size_out = &size;
    call.bytes = bytes;
    call.out = s_file + at;
    call.room = PSD_END_BYTES;
    TEST_ASSERT_EQUAL_UINT(PSD_WRITTEN, formats_psd.end(&call));
    at += size;
    call.out = s_file + at;
    const Raster under = layer_raster(0u);
    call.raster = &under;
    call.room = formats_psd.merged_bound(&call);
    TEST_ASSERT_TRUE((at + call.room) < FILE_ROOM);
    TEST_ASSERT_EQUAL_UINT(PSD_WRITTEN, formats_psd.merged(&call));
    at += size;
    call.out = s_file;
    call.room = PSD_HEAD_BYTES;
    TEST_ASSERT_EQUAL_UINT(PSD_WRITTEN, formats_psd.head(&call));
    TEST_ASSERT_EQUAL_UINT64(PSD_HEAD_BYTES, size);
    return at;
}

// the pixels of the layer `layer` of `file` read into s_back
static unsigned int pixels_read(const PsdReadFile *file, const PsdReadLayer *layer)
{
    Raster raster = {.width = layer->place.width, .height = layer->place.height, .pixels = s_back};
    PsdReadCfg call = {.file_read = file, .layer_read = layer, .raster = &raster, .room = s_room};
    call.room_bytes = psd_read.room(&call);
    if (((unsigned long long)raster.width * raster.height > PIXELS) || (call.room_bytes > FILE_ROOM))
    {
        return PSD_READ_DAMAGED;
    }
    return psd_read.pixels(&call);
}

void test_a_file_in_each_encoding_reads_back(void)
{
    pixels_filled();
    for (unsigned int encoding = PSD_RAW; encoding <= PSD_ZLIB; encoding += 1u)
    {
        const unsigned long long bytes = file_made(encoding);
        PsdReadFile file = {0};
        TEST_ASSERT_EQUAL_UINT(PSD_READ_WHOLE,
                               psd_read.opened(&(PsdReadCfg){.bytes = s_file, .size = bytes, .file = &file}));
        TEST_ASSERT_EQUAL_UINT(WIDTH, file.width);
        TEST_ASSERT_EQUAL_UINT(HEIGHT, file.height);
        TEST_ASSERT_EQUAL_UINT(LAYERS, file.layers);
        TEST_ASSERT_EQUAL_UINT(0u, file.large);
        TEST_ASSERT_EQUAL_UINT(0u, file.gray);
        TEST_ASSERT_EQUAL_UINT(PSD_READ_WHOLE, psd_read.layers(&(PsdReadCfg){.file_read = &file, .layers = s_layers}));
        for (unsigned int layer = 0u; layer < LAYERS; layer += 1u)
        {
            const PsdReadLayer *const read = &s_layers[layer];
            TEST_ASSERT_EQUAL_STRING(s_asked[layer].read, read->name);
            TEST_ASSERT_EQUAL_UINT(PSD_READ_LAYER, read->kind);
            TEST_ASSERT_EQUAL_UINT(s_asked[layer].blend, read->blend);
            TEST_ASSERT_EQUAL_UINT(s_asked[layer].shown, read->shown);
            TEST_ASSERT_EQUAL_UINT(255u, read->opacity);
            TEST_ASSERT_EQUAL_UINT(0u, read->masked);
            TEST_ASSERT_EQUAL_UINT(WIDTH, read->place.width);
            TEST_ASSERT_EQUAL_UINT(HEIGHT, read->place.height);
            TEST_ASSERT_EQUAL_UINT(PSD_READ_WHOLE, pixels_read(&file, read));
            TEST_ASSERT_EQUAL_MEMORY(s_pixels[layer], s_back, sizeof(s_back));
        }
    }
}

void test_a_file_cut_at_any_byte_stays_inside_its_bytes(void)
{
    pixels_filled();
    const unsigned long long bytes = file_made(PSD_RLE);
    const unsigned long long records = PSD_HEAD_BYTES + (4ULL * PSD_RECORD_BYTES);
    for (unsigned long long cut = 0ULL; cut < bytes; cut += (cut < records) ? 1ULL : 997ULL)
    {
        PsdReadFile file = {0};
        const unsigned int opened = psd_read.opened(&(PsdReadCfg){.bytes = s_file, .size = cut, .file = &file});
        TEST_ASSERT_TRUE(opened <= PSD_READ_DAMAGED);
        if ((opened == PSD_READ_WHOLE) && (file.layers <= LAYERS))
        {
            TEST_ASSERT_TRUE(psd_read.layers(&(PsdReadCfg){.file_read = &file, .layers = s_layers}) <= PSD_READ_DAMAGED);
        }
    }
}

void test_a_damaged_file_stays_inside_its_rooms(void)
{
    pixels_filled();
    for (unsigned int encoding = PSD_RAW; encoding <= PSD_ZLIB; encoding += 1u)
    {
        const unsigned long long bytes = file_made(encoding);
        for (unsigned int turn = 0u; turn < 1500u; turn += 1u)
        {
            // the head and the records are at the start, and most of the turns go there
            const unsigned long long at = random_next() % (((turn % 4u) != 0u) ? 700ULL : bytes);
            const unsigned char was = s_file[at];
            // a byte of a random number
            s_file[at] = (unsigned char)random_next();
            PsdReadFile file = {0};
            const unsigned int opened = psd_read.opened(&(PsdReadCfg){.bytes = s_file, .size = bytes, .file = &file});
            TEST_ASSERT_TRUE(opened <= PSD_READ_DAMAGED);
            if ((opened == PSD_READ_WHOLE) && (file.layers <= LAYERS) &&
                (psd_read.layers(&(PsdReadCfg){.file_read = &file, .layers = s_layers}) == PSD_READ_WHOLE))
            {
                for (unsigned int layer = 0u; layer < file.layers; layer += 1u)
                {
                    TEST_ASSERT_TRUE(pixels_read(&file, &s_layers[layer]) <= PSD_READ_DAMAGED);
                }
            }
            s_file[at] = was;
        }
    }
}

void test_a_file_of_another_kind_gives_its_reason(void)
{
    pixels_filled();
    const unsigned long long bytes = file_made(PSD_RAW);
    PsdReadFile file = {0};
    const PsdReadCfg call = {.bytes = s_file, .size = bytes, .file = &file};
    // the bits of a channel are at 22, and the colors at 24
    s_file[23] = 16u;
    TEST_ASSERT_EQUAL_UINT(PSD_READ_DEPTH, psd_read.opened(&call));
    s_file[23] = 8u;
    s_file[25] = 4u;
    TEST_ASSERT_EQUAL_UINT(PSD_READ_COLORS, psd_read.opened(&call));
    s_file[25] = 3u;
    s_file[0] = 'x';
    TEST_ASSERT_EQUAL_UINT(PSD_READ_OTHER, psd_read.opened(&call));
    s_file[0] = '8';
    TEST_ASSERT_EQUAL_UINT(PSD_READ_WHOLE, psd_read.opened(&call));
}

void test_a_value_out_of_range_refuses(void)
{
    pixels_filled();
    const Raster raster = layer_raster(0u);
    unsigned int sizes[PSD_CHANNELS] = {0u};
    unsigned long long size = 77ULL;
    const PsdCfg good = {.width = WIDTH,
                         .height = HEIGHT,
                         .layers = 1u,
                         .names = 4u,
                         .name = "name",
                         .sizes = sizes,
                         .raster = &raster,
                         .out = s_file,
                         .room = FILE_ROOM,
                         .size_out = &size};
    PsdCfg wrong[9] = {good, good, good, good, good, good, good, good, good};
    wrong[0].width = 0u;
    wrong[1].height = 0u;
    wrong[2].width = PSD_SIDE_MAX + 1u;
    wrong[3].height = PSD_SIDE_MAX + 1u;
    wrong[4].encoding = PSD_ZLIB + 1u;
    wrong[5].level = DEFLATE_LEVEL_STORED + 1u;
    wrong[6].layers = 0u;
    wrong[7].layers = PSD_LAYERS_MAX + 1u;
    wrong[8].names = PSD_NAME_MAX + 1u;
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        const unsigned int sized = at < 6u;
        TEST_ASSERT_EQUAL_UINT(PSD_RANGE, formats_psd.head(&wrong[at]));
        TEST_ASSERT_EQUAL_UINT(PSD_RANGE, formats_psd.record(&wrong[at]));
        if (sized != 0u)
        {
            TEST_ASSERT_EQUAL_UINT64(0u, formats_psd.layer_bound(&wrong[at]));
            TEST_ASSERT_EQUAL_UINT64(0u, formats_psd.merged_bound(&wrong[at]));
            TEST_ASSERT_EQUAL_UINT(PSD_RANGE, formats_psd.layer(&wrong[at]));
            TEST_ASSERT_EQUAL_UINT(PSD_RANGE, formats_psd.merged(&wrong[at]));
        }
        else
        {
            TEST_ASSERT_EQUAL_UINT64(0u, formats_psd.start(&wrong[at]));
        }
    }
    PsdCfg call = good;
    call.names = 3u;
    TEST_ASSERT_EQUAL_UINT(PSD_RANGE, formats_psd.record(&call));
    call = good;
    call.blend = PSD_SCREEN + 1u;
    TEST_ASSERT_EQUAL_UINT(PSD_RANGE, formats_psd.record(&call));
    call = good;
    call.bytes = 0xffffffffULL;
    TEST_ASSERT_EQUAL_UINT(PSD_LARGE, formats_psd.head(&call));
    call.bytes = 0ULL;
    call.room = 3ULL;
    TEST_ASSERT_EQUAL_UINT(PSD_LARGE, formats_psd.head(&call));
    TEST_ASSERT_EQUAL_UINT(PSD_LARGE, formats_psd.record(&call));
    TEST_ASSERT_EQUAL_UINT(PSD_LARGE, formats_psd.end(&call));
    TEST_ASSERT_EQUAL_UINT(PSD_LARGE, formats_psd.layer(&call));
    TEST_ASSERT_EQUAL_UINT(PSD_LARGE, formats_psd.merged(&call));
    // a refusal writes no count
    TEST_ASSERT_EQUAL_UINT64(77u, size);
}

void test_a_pool_with_no_cell_refuses_a_deflate(void)
{
    pixels_filled();
    const Raster raster = layer_raster(0u);
    unsigned int sizes[PSD_CHANNELS] = {0u};
    unsigned long long size = 77ULL;
    PsdCfg call = {.width = WIDTH,
                   .height = HEIGHT,
                   .encoding = PSD_ZLIB,
                   .level = 6u,
                   .sizes = sizes,
                   .raster = &raster,
                   .out = s_file,
                   .size_out = &size};
    call.room = formats_psd.layer_bound(&call);
    cli_unity_pool_filled(g_checks_owner);
    const unsigned int refused = formats_psd.layer(&call);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_UINT(PSD_NO_CELL, refused);
    TEST_ASSERT_EQUAL_UINT64(77u, size);
}
