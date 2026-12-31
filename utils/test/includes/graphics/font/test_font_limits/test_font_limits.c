// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_font_limits.c: the counts and the places of a font that go past what a font can have (font.c, font_outline.c).
// Each case makes the bytes of a small font of its own, and the read of it ends inside its bounds
#include "graphics/font/font.h"
#include "utils/test/support/suite.h"

#define FONT_ROOM (1u << 21u)

static unsigned char s_bytes[FONT_ROOM];
static unsigned int s_ranges[FONT_RANGES][3];
static Font s_font;
static FontContours s_contours;
// the end of the bytes of the font, and the count of its tables
static unsigned int s_end;
static unsigned int s_tables;

// the most tables that a case puts, and the place of the first one after their directory
#define TABLES_MOST 12u
#define TABLES_START (12u + (16u * TABLES_MOST))

static void u16_put(unsigned int at, unsigned int value)
{
    s_bytes[at] = (unsigned char)(value >> 8u);
    s_bytes[at + 1u] = (unsigned char)value;
}

static void u32_put(unsigned int at, unsigned int value)
{
    u16_put(at, value >> 16u);
    u16_put(at + 2u, value & 0xffffu);
}

// a table of `bytes` bytes at 0 with the tag `tag` put on the end of the font: its place
static unsigned int table_put(const char *tag, unsigned int bytes)
{
    const unsigned int record = 12u + (16u * s_tables);
    const unsigned int place = s_end;
    memor.cpy(&(MemoriaCfg){.dst = &s_bytes[record], .src = tag, .bytes = 4u});
    u32_put(record + 8u, place);
    u32_put(record + 12u, bytes);
    s_tables += 1u;
    u16_put(4u, s_tables);
    s_end += (bytes + 3u) & ~3u;
    return place;
}

// a font of `glyphs` glyphs with no outline and no map: the place of its loca table, of the long form
static unsigned int font_begun(unsigned int glyphs, unsigned int units)
{
    memor.set(&(MemoriaCfg){.dst = s_bytes, .val = 0, .bytes = EMBED_SIZEOF(s_bytes)});
    s_end = TABLES_START;
    s_tables = 0u;
    u32_put(0u, 0x00010000u);
    const unsigned int head = table_put("head", 54u);
    u16_put(head + 18u, units);
    u16_put(head + 50u, 1u);
    const unsigned int hhea = table_put("hhea", 36u);
    u16_put(hhea + 34u, 1u);
    u16_put(table_put("maxp", 32u) + 4u, glyphs);
    return table_put("loca", 4u * (glyphs + 1u));
}

// a map with the one character `A` as the glyph 1
static void map_put(void)
{
    const unsigned int cmap = table_put("cmap", 40u);
    u16_put(cmap + 2u, 1u);
    u16_put(cmap + 4u, 3u);
    u16_put(cmap + 6u, 10u);
    u32_put(cmap + 8u, 12u);
    u16_put(cmap + 12u, 12u);
    u32_put(cmap + 24u, 1u);
    u32_put(cmap + 28u, 'A');
    u32_put(cmap + 32u, 'A');
    u32_put(cmap + 36u, 1u);
}

static int font_taken(unsigned int size, unsigned int style)
{
    return EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_font, .data = s_bytes, .size = size,
                      .ranges = s_ranges, .style = style);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_small_font_reads(void)
{
    (void)font_begun(2u, 1000u);
    (void)table_put("glyf", 4u);
    map_put();
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 'A'));
}

void test_an_em_of_no_units_is_no_font(void)
{
    (void)font_begun(2u, 0u);
    (void)table_put("glyf", 4u);
    map_put();
    TEST_ASSERT_EQUAL_INT(0, font_taken(s_end, FONT_STYLE_REGULAR));
}

void test_a_required_feature_past_the_end_of_the_font_is_none(void)
{
    (void)font_begun(2u, 1000u);
    (void)table_put("glyf", 4u);
    map_put();
    // The script latn asks for the feature 1000, whose record is past the end of the font. The bytes there have the tag
    // of kern, and a read of them gives the lookup 0
    const unsigned int gpos = table_put("GPOS", 128u);
    const unsigned int scripts = gpos + 16u;
    const unsigned int features = gpos + 64u;
    const unsigned int lookups = gpos + 80u;
    u16_put(gpos + 4u, 16u);
    u16_put(gpos + 6u, 64u);
    u16_put(gpos + 8u, 80u);
    u16_put(scripts, 1u);
    memor.cpy(&(MemoriaCfg){.dst = &s_bytes[scripts + 2u], .src = "latn", .bytes = 4u});
    u16_put(scripts + 6u, 8u);
    // the default language of the script, and its required feature
    u16_put(scripts + 8u, 4u);
    u16_put(scripts + 14u, 1000u);
    u16_put(features + 2u, 1u);
    // the lookup 0 with one subtable of pairs
    u16_put(lookups, 1u);
    u16_put(lookups + 2u, 4u);
    u16_put(lookups + 4u, 2u);
    u16_put(lookups + 8u, 1u);
    u16_put(lookups + 10u, 8u);
    const unsigned int size = s_end;
    const unsigned int record = features + 2u + (1000u * 6u);
    TEST_ASSERT_TRUE(record > size);
    memor.cpy(&(MemoriaCfg){.dst = &s_bytes[record], .src = "kern", .bytes = 4u});
    TEST_ASSERT_EQUAL_INT(1, font_taken(size, FONT_STYLE_REGULAR));
    TEST_ASSERT_EQUAL_UINT(0u, s_font.kern.count);
    // the same feature inside the font is there
    TEST_ASSERT_EQUAL_INT(1, font_taken(record + 6u, FONT_STYLE_REGULAR));
    TEST_ASSERT_EQUAL_UINT(1u, s_font.kern.count);
}

void test_a_map_with_more_ranges_than_the_room_ends_at_the_room(void)
{
    // the form 12, with the largest count of groups
    (void)font_begun(2u, 1000u);
    (void)table_put("glyf", 4u);
    map_put();
    const unsigned int groups = s_end - 16u;
    u32_put(groups, 0xffffffffu);
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    TEST_ASSERT_EQUAL_UINT(1u, s_font.ranges);
    // the form 4, with each segment over each character
    (void)font_begun(2u, 1000u);
    (void)table_put("glyf", 4u);
    const unsigned int segments = 32767u;
    const unsigned int cmap = table_put("cmap", 32u + (8u * segments));
    u16_put(cmap + 2u, 1u);
    u16_put(cmap + 4u, 3u);
    u16_put(cmap + 6u, 1u);
    u32_put(cmap + 8u, 12u);
    u16_put(cmap + 12u, 4u);
    u16_put(cmap + 18u, 2u * segments);
    memor.set(&(MemoriaCfg){.dst = &s_bytes[cmap + 26u], .val = 0xffu, .bytes = 2u * segments});
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGES, s_font.ranges);
}

void test_a_collection_of_more_fonts_than_one_can_have_has_no_style(void)
{
    // each font of the collection has the same directory, with the most tables and none of them a head
    memor.set(&(MemoriaCfg){.dst = s_bytes, .val = 0, .bytes = EMBED_SIZEOF(s_bytes)});
    memor.cpy(&(MemoriaCfg){.dst = s_bytes, .src = "ttcf", .bytes = 4u});
    u32_put(8u, 0xffffffffu);
    const unsigned int directory = FONT_ROOM / 2u;
    for (unsigned int at = 12u; (at + 4u) <= directory; at += 4u)
    {
        u32_put(at, directory);
    }
    u16_put(directory + 4u, 0xffffu);
    TEST_ASSERT_EQUAL_INT(0, font_taken(FONT_ROOM, FONT_STYLE_BOLD));
}

// the glyph `glyph` as `parts` parts of the glyph `child` put on the end of glyf, whose table starts at `glyf`
static void parts_put(unsigned int loca, unsigned int glyf, unsigned int glyph, unsigned int child, unsigned int parts)
{
    u32_put(loca + (4u * glyph), s_end - glyf);
    u16_put(s_end, 0xffffu);
    for (unsigned int part = 0u; part < parts; part += 1u)
    {
        const unsigned int at = s_end + 10u + (6u * part);
        // two bytes of the place, and one more part after each but the last
        u16_put(at, ((part + 1u) < parts) ? 0x22u : 0x02u);
        u16_put(at + 2u, child);
        s_bytes[at + 4u] = (unsigned char)part;
    }
    s_end += (10u + (6u * parts) + 3u) & ~3u;
    u32_put(loca + (4u * (glyph + 1u)), s_end - glyf);
}

// the glyph `glyph` as a triangle put on the end of glyf
static void triangle_put(unsigned int loca, unsigned int glyf, unsigned int glyph)
{
    u32_put(loca + (4u * glyph), s_end - glyf);
    u16_put(s_end, 1u);
    u16_put(s_end + 10u, 2u);
    // three points on the outline, each step a byte above 0
    static const unsigned char s_points[9] = {0x37u, 0x37u, 0x37u, 0u, 10u, 10u, 0u, 10u, 5u};
    memor.cpy(&(MemoriaCfg){.dst = &s_bytes[s_end + 14u], .src = s_points, .bytes = 9u});
    s_end += 24u;
    u32_put(loca + (4u * (glyph + 1u)), s_end - glyf);
}

static void outlined(unsigned int glyph)
{
    s_contours.points = 0u;
    s_contours.contours = 0u;
    s_contours.matrices = 0u;
    static const float s_unit[6] = {1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
    EMBED_CALL(font_glyph_matrix.outline, FontGlyphMatrixCfg, .font = &s_font, .glyph = glyph, .matrix = s_unit,
               .out = &s_contours);
}

void test_the_parts_of_a_glyph_have_a_bound(void)
{
    // the glyph 0 has a triangle, the glyph 1 has 60 of them, and each glyph from 3 on has 50 of the one before it
    const unsigned int loca = font_begun(9u, 1000u);
    map_put();
    const unsigned int glyf = table_put("glyf", 0u);
    triangle_put(loca, glyf, 0u);
    parts_put(loca, glyf, 1u, 0u, 60u);
    // the glyph 2 has no outline
    u32_put(loca + 12u, s_end - glyf);
    for (unsigned int glyph = 3u; glyph < 9u; glyph += 1u)
    {
        parts_put(loca, glyf, glyph, glyph - 1u, 50u);
    }
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    outlined(1u);
    TEST_ASSERT_EQUAL_UINT(60u, s_contours.contours);
    TEST_ASSERT_EQUAL_UINT(60u, s_contours.matrices);
    outlined(8u);
    TEST_ASSERT_EQUAL_UINT(0u, s_contours.contours);
    // the bound is of one outline, and the next one has all of its parts again
    outlined(1u);
    TEST_ASSERT_EQUAL_UINT(60u, s_contours.contours);
}
