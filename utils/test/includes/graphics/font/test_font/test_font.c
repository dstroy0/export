// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_font.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/graphics/font/font.c
//
// Its cases come from the first suite test_font.
//
// test_font.c: the rasterizer covers a square fully inside and by half on its edge, and a system monospace font draws
// its glyphs
//
// A collection made of two copies of that font, the second one marked bold, gives each by its style. A system whose
// fonts are collections gives a different font for each of the four styles
#include "graphics/font/font.h"
#include "graphics/font/font_families.h"
#include "utils/test/support/suite.h"

static FontContours s_contours;

static char s_paths[4][PATH_MAX_LEN];

static unsigned char s_bytes[FONT_BYTES];

static unsigned int s_ranges[FONT_RANGES][3];

static Font s_font;

// the system's monospace font read into s_font, the test ignored where the system has none
static void system_font_read(void)
{
    EMBED_CALL(font_families.monospace, FontFamiliesCfg, .paths = s_paths);
    if (s_paths[0][0] == '\0')
    {
        TEST_IGNORE_MESSAGE("the system has no monospace font");
    }
    const unsigned long long size = platform_file_sized_read(s_paths[0], s_bytes, EMBED_SIZEOF(s_bytes));
    TEST_ASSERT_NOT_EQUAL(PLATFORM_UNREAD, size);
    TEST_ASSERT_TRUE(EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_font, .data = s_bytes, .size = size,
                                .ranges = s_ranges));
}

// the outline of `glyph` at 32 pixels into the contours
static void outlined(unsigned int glyph)
{
    const float scale = 32.0f / s_font.units;
    const float matrix[6] = {scale, 0.0f, 0.0f, scale, 0.0f, 0.0f};
    s_contours.points = 0u;
    s_contours.contours = 0u;
    s_contours.matrices = 0u;
    EMBED_CALL(font_glyph_matrix.outline, FontGlyphMatrixCfg, .font = &s_font, .glyph = glyph, .matrix = matrix,
               .depth = 0u, .out = &s_contours);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_system_font_has_a_glyph_for_h(void)
{
    system_font_read();
    TEST_ASSERT_GREATER_THAN_UINT(0u, EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 'H'));
}

void test_the_system_font_is_monospace(void)
{
    system_font_read();
    TEST_ASSERT_EQUAL_FLOAT(
        EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = &s_font,
                   .glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 'H')),
        EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = &s_font,
                   .glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 'i')));
}

void test_a_character_the_font_lacks_has_no_glyph(void)
{
    system_font_read();
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 0x10FFFFu));
}

void test_an_accented_character_has_an_outline(void)
{
    system_font_read();
    outlined(EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 0xE9u));
    TEST_ASSERT_GREATER_THAN_UINT(0u, s_contours.contours);
}

static unsigned char s_collection[2u * FONT_BYTES];

static void u32_put(unsigned char *at, unsigned long long value)
{
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        at[byte] = (unsigned char)(value >> (24u - (byte * 8u)));
    }
}

static unsigned long long u32_at(const unsigned char *at)
{
    return ((unsigned long long)at[0] << 24u) | ((unsigned long long)at[1] << 16u) | ((unsigned long long)at[2] << 8u) |
           (unsigned long long)at[3];
}

// a copy of the `size` bytes of s_bytes at `base` of the collection, its tables placed from the start of the
// collection and its style `style`
static void collection_font_put(unsigned long long base, unsigned long long size, unsigned int style)
{
    unsigned char *const font = s_collection + base;
    memor.cpy(&(MemoriaCfg){.dst = font, .src = s_bytes, .bytes = size});
    const unsigned int tables = ((unsigned int)font[4] << 8u) | font[5];
    for (unsigned int table = 0u; table < tables; table += 1u)
    {
        unsigned char *const row = font + 12u + (table * 16u);
        const unsigned long long place = u32_at(row + 8u);
        if (memor.cmp(&(MemoriaCfg){.src = row, .other = "head", .bytes = 4u}) == 0)
        {
            font[place + 45u] = (unsigned char)style;
        }
        u32_put(row + 8u, base + place);
    }
}

void test_a_collection_gives_the_font_of_a_style(void)
{
    system_font_read();
    if (memor.cmp(&(MemoriaCfg){.src = s_bytes, .other = "ttcf", .bytes = 4u}) == 0)
    {
        TEST_IGNORE_MESSAGE("the font of the system is a collection already");
    }
    const unsigned long long size = s_font.size;
    const unsigned long long first = 20ULL;
    const unsigned long long second = first + ((size + 3ULL) & ~3ULL);
    memor.cpy(&(MemoriaCfg){.dst = s_collection, .src = "ttcf", .bytes = 4u});
    u32_put(s_collection + 4u, 0x00010000ULL);
    u32_put(s_collection + 8u, 2ULL);
    u32_put(s_collection + 12u, first);
    u32_put(s_collection + 16u, second);
    collection_font_put(first, size, FONT_STYLE_REGULAR);
    collection_font_put(second, size, FONT_STYLE_BOLD);
    const unsigned long long bytes = second + size;
    TEST_ASSERT_TRUE(EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_font, .data = s_collection, .size = bytes,
                                .ranges = s_ranges));
    TEST_ASSERT_TRUE(s_font.table[0] < second);
    TEST_ASSERT_TRUE(EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_font, .data = s_collection, .size = bytes,
                                .ranges = s_ranges, .style = FONT_STYLE_BOLD));
    TEST_ASSERT_TRUE(s_font.table[0] >= second);
    TEST_ASSERT_GREATER_THAN_UINT(0u, EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 'H'));
    // a style that the collection lacks reads as no font, and so does a collection cut short in its list of fonts
    TEST_ASSERT_FALSE(EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_font, .data = s_collection, .size = bytes,
                                 .ranges = s_ranges, .style = FONT_STYLE_ITALIC));
    TEST_ASSERT_FALSE(EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_font, .data = s_collection, .size = 18u,
                                 .ranges = s_ranges, .style = FONT_STYLE_BOLD));
}

void test_a_file_of_one_font_has_no_other_style(void)
{
    system_font_read();
    if (memor.cmp(&(MemoriaCfg){.src = s_bytes, .other = "ttcf", .bytes = 4u}) == 0)
    {
        TEST_IGNORE_MESSAGE("the font of the system is a collection");
    }
    const unsigned long long table = s_font.table[0];
    TEST_ASSERT_TRUE(EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_font, .data = s_bytes, .size = s_font.size,
                                .ranges = s_ranges, .style = FONT_STYLE_BOLD));
    TEST_ASSERT_TRUE(s_font.table[0] == table);
}

// the four styles of the collection at `path` are four fonts
static void system_collection_checked(const char *path)
{
    const unsigned long long size = platform_file_sized_read(path, s_bytes, EMBED_SIZEOF(s_bytes));
    TEST_ASSERT_NOT_EQUAL(PLATFORM_UNREAD, size);
    unsigned long long head[4];
    for (unsigned int style = 0u; style < 4u; style += 1u)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_font, .data = s_bytes, .size = size,
                                    .ranges = s_ranges, .style = style));
        head[style] = 0ULL;
        for (unsigned int table = 0u; table < s_font.tables; table += 1u)
        {
            if (memor.cmp(&(MemoriaCfg){.src = s_font.tag[table], .other = "head", .bytes = 4u}) == 0)
            {
                head[style] = s_font.table[table];
            }
        }
        for (unsigned int before = 0u; before < style; before += 1u)
        {
            TEST_ASSERT_TRUE(head[before] != head[style]);
        }
    }
}

void test_a_collection_of_the_system_has_four_styles(void)
{
    static char s_sans[4][PATH_MAX_LEN];
    EMBED_CALL(font_families.monospace, FontFamiliesCfg, .paths = s_paths);
    EMBED_CALL(font_families.sans, FontFamiliesCfg, .paths = s_sans);
    const char *const paths[2] = {s_paths[0], s_sans[0]};
    unsigned int collections = 0u;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = paths[at], .cap = PATH_MAX_LEN});
        if ((length > 4u) &&
            cellul.eq(&(CatenaFinitaCfg){.src = paths[at] + length - 4u, .other = ".ttc", .cap = 5u, .ci = 1}))
        {
            system_collection_checked(paths[at]);
            collections += 1u;
        }
    }
    if (collections == 0u)
    {
        TEST_IGNORE_MESSAGE("the system has its fonts in a file each");
    }
}
