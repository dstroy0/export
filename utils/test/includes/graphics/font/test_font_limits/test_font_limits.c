// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_font_limits.c: the counts and the places of a font that go past what a font can have (font.c, font_outline.c).
// Each case makes the bytes of a small font of its own, and the read of it ends inside its bounds
#include "graphics/font/font.h"
#include "graphics/font/font_inverse.h"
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
    s_contours.refused = 0u;
    static const FontMatrix s_unit = {1, 0, 0, 1, 0, 0, 1};
    EMBED_CALL(font_glyph_matrix.outline, FontGlyphMatrixCfg, .font = &s_font, .glyph = glyph, .matrix = &s_unit,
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

static unsigned char s_cover[(64u * 64u) + 4u];
static FontInverseCurve s_scratch[256];
static FontMask s_mask;

// the outline at hand drawn into a room of 64 by 64 pixels
static void rasterized(unsigned long long capacity, void *scratch, unsigned long long scratch_bytes)
{
    s_mask = (FontMask){.width = 9ULL};
    font_rasterize(&(FontContoursCfg){.contours = &s_contours,
                                      .mask_bits = &s_mask,
                                      .cover = s_cover,
                                      .capacity = capacity,
                                      .scratch = scratch,
                                      .scratch_bytes = scratch_bytes});
}

static void drawn(void)
{
    rasterized(sizeof(s_cover) / sizeof(s_cover[0]), s_scratch, sizeof(s_scratch));
}

static void outlined_by(unsigned int glyph, const FontMatrix *matrix)
{
    s_contours.points = 0u;
    s_contours.contours = 0u;
    s_contours.matrices = 0u;
    s_contours.refused = 0u;
    font_outline(&(FontGlyphMatrixCfg){.font = &s_font, .glyph = glyph, .matrix = matrix, .out = &s_contours});
}

// `count` bytes put on the end of the font as the glyph `glyph`
static void glyph_put(unsigned int loca, unsigned int glyf, unsigned int glyph, const unsigned char *bytes,
                      unsigned int count)
{
    u32_put(loca + (4u * glyph), s_end - glyf);
    memor.cpy(&(MemoriaCfg){.dst = &s_bytes[s_end], .src = bytes, .bytes = count});
    s_end += (count + 3u) & ~3u;
    u32_put(loca + (4u * (glyph + 1u)), s_end - glyf);
}

void test_a_glyph_with_more_contours_than_the_room_draws_none(void)
{
    const unsigned int loca = font_begun(1u, 1000u);
    map_put();
    const unsigned int glyf = table_put("glyf", 0u);
    // each contour has one point, and the bytes after the contours are the instructions, the flags and the places
    const unsigned int contours = FONT_OUTLINE_CONTOURS + 1u;
    u16_put(s_end, contours);
    for (unsigned int contour = 0u; contour < contours; contour += 1u)
    {
        u16_put(s_end + 10u + (2u * contour), contour);
    }
    s_end += 12u + (2u * contours) + (5u * contours);
    u32_put(loca + 4u, s_end - glyf);
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    outlined(0u);
    TEST_ASSERT_EQUAL_UINT(0u, s_contours.contours);
    TEST_ASSERT_EQUAL_UINT(0u, s_contours.points);
}

void test_a_glyph_past_what_a_place_can_be_draws_none(void)
{
    const unsigned int loca = font_begun(1u, 1000u);
    map_put();
    triangle_put(loca, table_put("glyf", 0u), 0u);
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    static const embed_i64 s_scales[5][2] = {
        {1000000000, 1000000000}, {-1000000000, 1}, {1, -1000000000}, {1, 1LL << 59u}, {10000000, 10000000}};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        const FontMatrix matrix = {s_scales[at][0], 0, 0, s_scales[at][1], 0, 0, 1};
        outlined_by(0u, &matrix);
        TEST_ASSERT_EQUAL_UINT(1u, s_contours.contours);
        drawn();
        TEST_ASSERT_EQUAL_UINT64(0ULL, s_mask.width);
        TEST_ASSERT_EQUAL_UINT64(0ULL, s_mask.height);
    }
}

void test_an_outline_draws_where_its_room_is_enough(void)
{
    const unsigned int loca = font_begun(1u, 1000u);
    map_put();
    triangle_put(loca, table_put("glyf", 0u), 0u);
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    outlined(0u);
    TEST_ASSERT_EQUAL_UINT(3u + 1u, s_contours.points);
    // the measure alone, then the same size with the cover
    font_rasterize(&(FontContoursCfg){.contours = &s_contours, .mask_bits = &s_mask});
    const FontMask measured = s_mask;
    TEST_ASSERT_TRUE((measured.width == 21ULL) && (measured.height == 15ULL) && (measured.top == 15));
    drawn();
    TEST_ASSERT_EQUAL_UINT64(measured.width, s_mask.width);
    TEST_ASSERT_EQUAL_UINT64(measured.height, s_mask.height);
    unsigned int ink = 0u;
    for (unsigned int at = 0u; at < (s_mask.width * s_mask.height); at += 1u)
    {
        ink += s_cover[at];
    }
    // the corners are (0, 0), (10, 10) and (20, 15)
    TEST_ASSERT_UINT_WITHIN(2u * 255u, 25u * 255u, ink);
    // a room of one pixel less, no scratch and a scratch of one byte less draw none
    rasterized((measured.width * measured.height) + 3ULL, s_scratch, sizeof(s_scratch));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_mask.width);
    rasterized(sizeof(s_cover) / sizeof(s_cover[0]), EMBED_NULL, sizeof(s_scratch));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_mask.width);
    rasterized(sizeof(s_cover) / sizeof(s_cover[0]), s_scratch,
               font_rasterize_bytes(&(FontContoursCfg){.contours = &s_contours}) - 1ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_mask.width);
    // a glyph past the font and one with no bytes have no outline
    outlined(1u);
    drawn();
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_mask.width);
}

void test_a_contour_with_controls_alone_starts_between_two_of_them(void)
{
    // four controls at the corners of a square of 20 make a round shape. Then one control alone, and a point whose
    // flag repeats more times than the glyph has points
    static const unsigned char s_round[] = {0u, 1u,    0u,    0u,    0u,    0u, 0u,  0u, 0u,  0u, 0u, 3u,  0u,
                                            0u, 0x36u, 0x36u, 0x36u, 0x26u, 0u, 20u, 0u, 20u, 0u, 0u, 20u, 0u};
    static const unsigned char s_one[] = {0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0x36u, 5u, 5u};
    static const unsigned char s_repeats[] = {0u, 1u, 0u, 0u,    0u,   0u, 0u,  0u, 0u, 0u, 0u,
                                              2u, 0u, 0u, 0x3fu, 200u, 0u, 10u, 0u, 0u, 0u, 10u};
    static const unsigned char s_last[] = {0u, 1u, 0u,    0u,    0u,    0u, 0u,  0u, 0u, 0u, 0u, 2u,
                                           0u, 0u, 0x37u, 0x37u, 0x36u, 0u, 10u, 0u, 0u, 0u, 10u};
    static const unsigned char s_wrong[] = {0u, 2u, 0u, 0u, 0u, 0u,    0u,    0u, 0u, 0u, 0u,
                                            5u, 0u, 1u, 0u, 0u, 0x37u, 0x37u, 0u, 1u, 0u, 1u};
    const unsigned int loca = font_begun(5u, 1000u);
    map_put();
    const unsigned int glyf = table_put("glyf", 0u);
    glyph_put(loca, glyf, 0u, s_round, sizeof(s_round));
    glyph_put(loca, glyf, 1u, s_one, sizeof(s_one));
    glyph_put(loca, glyf, 2u, s_repeats, sizeof(s_repeats));
    glyph_put(loca, glyf, 3u, s_last, sizeof(s_last));
    glyph_put(loca, glyf, 4u, s_wrong, sizeof(s_wrong));
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    outlined(0u);
    TEST_ASSERT_EQUAL_UINT(1u, s_contours.contours);
    drawn();
    unsigned int ink = 0u;
    for (unsigned int at = 0u; at < (s_mask.width * s_mask.height); at += 1u)
    {
        ink += s_cover[at];
    }
    // the four curves leave five sixths of the square
    TEST_ASSERT_UINT_WITHIN(8u * 255u, 333u * 255u, ink);
    for (unsigned int glyph = 1u; glyph < 4u; glyph += 1u)
    {
        outlined(glyph);
        TEST_ASSERT_EQUAL_UINT(1u, s_contours.contours);
        drawn();
    }
    // the ends of the contours go down, and the contours from there on are not there
    outlined(4u);
    TEST_ASSERT_EQUAL_UINT(0u, s_contours.contours);
}

void test_each_form_of_a_part_has_its_own_matrix(void)
{
    // a move in words, one scale, a scale across and one down, and a whole matrix. 0x4000 is 1, and 0x2000 a half
    static const struct
    {
        unsigned char part[24];
        unsigned int count;
        FontMatrix matrix;
    } s_parts[] = {{{0xffu, 0xffu, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 0u, 0u, 0xffu, 0xfeu, 0u, 7u},
                    18u,
                    {1, 0, 0, 1, -2, 7, 1}},
                   {{0xffu, 0xffu, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0x0au, 0u, 0u, 0xfeu, 7u, 0x20u, 0u},
                    18u,
                    {1, 0, 0, 1, -4, 14, 2}},
                   {{0xffu, 0xffu, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0x42u, 0u, 0u, 1u, 2u, 0x20u, 0u, 0xc0u, 0u},
                    20u,
                    {1, 0, 0, -2, 2, 4, 2}},
                   {{0xffu, 0xffu, 0u, 0u, 0u, 0u, 0u,    0u, 0u,    0u, 0u, 0x82u,
                     0u,    0u,    0u, 0u, 0u, 0u, 0x40u, 0u, 0xc0u, 0u, 0u, 0u},
                    24u,
                    {0, 1, -1, 0, 0, 0, 1}}};
    const unsigned int loca = font_begun(5u, 1000u);
    map_put();
    const unsigned int glyf = table_put("glyf", 0u);
    triangle_put(loca, glyf, 0u);
    for (unsigned int part = 0u; part < 4u; part += 1u)
    {
        glyph_put(loca, glyf, part + 1u, s_parts[part].part, s_parts[part].count);
    }
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    for (unsigned int part = 0u; part < 4u; part += 1u)
    {
        outlined(part + 1u);
        TEST_ASSERT_EQUAL_UINT(1u, s_contours.matrices);
        TEST_ASSERT_EQUAL_UINT(0u, s_contours.refused);
        TEST_ASSERT_EQUAL_INT64_ARRAY(&s_parts[part].matrix.a, &s_contours.matrix[0].a, 7u);
    }
    // a part that is the glyph itself ends at its depth
    u16_put(glyf + 24u + 12u, 1u);
    outlined(1u);
    TEST_ASSERT_EQUAL_UINT(0u, s_contours.contours);
    TEST_ASSERT_TRUE(s_contours.refused != 0u);
}

void test_a_font_with_a_table_of_the_short_form_and_a_width_reads(void)
{
    const unsigned int loca = font_begun(3u, 1000u);
    map_put();
    u16_put(TABLES_START + 50u, 0u);
    const unsigned int glyf = table_put("glyf", 0u);
    triangle_put(loca, glyf, 0u);
    // the short form has half of each place
    u32_put(loca, 0u);
    u16_put(loca + 2u, 12u);
    u16_put(loca + 4u, 12u);
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    outlined(0u);
    TEST_ASSERT_EQUAL_UINT(1u, s_contours.contours);
    outlined(1u);
    TEST_ASSERT_EQUAL_UINT(0u, s_contours.contours);
    // with no widths each glyph is half an em wide, and else the last width goes for each glyph after it
    TEST_ASSERT_EQUAL_UINT(500u, font_advance(&(FontGlyphCfg){.font = &s_font, .glyph = 0u}));
    const unsigned int hmtx = table_put("hmtx", 8u);
    u16_put(hmtx, 600u);
    u16_put(hmtx + 4u, 700u);
    for (unsigned int metrics = 0u; metrics < 3u; metrics += 1u)
    {
        s_bytes[TABLES_START + 56u + 35u] = (unsigned char)metrics;
        TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
        TEST_ASSERT_EQUAL_UINT(600u, font_advance(&(FontGlyphCfg){.font = &s_font, .glyph = 0u}));
        TEST_ASSERT_EQUAL_UINT((metrics == 2u) ? 700u : 600u,
                               font_advance(&(FontGlyphCfg){.font = &s_font, .glyph = 2u}));
    }
}

void test_a_font_with_no_table_that_it_needs_is_none(void)
{
    static const char *const s_needed[6] = {"head", "hhea", "maxp", "loca", "glyf", "cmap"};
    for (unsigned int lost = 0u; lost < 6u; lost += 1u)
    {
        (void)font_begun(2u, 1000u);
        (void)table_put("glyf", 4u);
        map_put();
        TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
        for (unsigned int table = 0u; table < s_tables; table += 1u)
        {
            unsigned char *const tag = &s_bytes[12u + (16u * table)];
            if (memor.cmp(&(MemoriaCfg){.src = tag, .other = s_needed[lost], .bytes = 4u}) == 0)
            {
                tag[0] = 'x';
            }
        }
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, font_taken(s_end, FONT_STYLE_REGULAR), s_needed[lost]);
    }
    // more tables than a font can have, a directory past the end, and no byte at all
    (void)font_begun(2u, 1000u);
    u16_put(4u, FONT_TABLES + 1u);
    TEST_ASSERT_EQUAL_INT(0, font_taken(FONT_ROOM, FONT_STYLE_REGULAR));
    u16_put(4u, 20u);
    TEST_ASSERT_EQUAL_INT(0, font_taken(100u, FONT_STYLE_REGULAR));
    TEST_ASSERT_EQUAL_INT(0, font_taken(0u, FONT_STYLE_REGULAR));
}

// a map of the form 4 for the platform `platform`, with two segments: one by its difference, and one by its table
static void segments_put(unsigned int platform, unsigned int encoding)
{
    const unsigned int cmap = table_put("cmap", 64u);
    u16_put(cmap + 2u, 2u);
    // a record of no form that the read knows, then the map
    u16_put(cmap + 4u, 1u);
    u32_put(cmap + 8u, 60u);
    u16_put(cmap + 12u, platform);
    u16_put(cmap + 14u, encoding);
    u32_put(cmap + 16u, 20u);
    const unsigned int map = cmap + 20u;
    u16_put(map, 4u);
    u16_put(map + 6u, 4u);
    u16_put(map + 14u, 'C');
    u16_put(map + 16u, 0xffffu);
    u16_put(map + 20u, 'A');
    u16_put(map + 22u, 0xffffu);
    // the difference, and the table right after the two offsets, whose second glyph is none
    u16_put(map + 24u, 1u);
    u16_put(map + 26u, 1u);
    u16_put(map + 28u, 4u);
    u16_put(map + 32u, 5u);
    u16_put(map + 34u, 0u);
    u16_put(map + 36u, 7u);
}

void test_a_map_of_segments_takes_each_glyph_from_its_table(void)
{
    static const unsigned int s_platforms[2][2] = {{3u, 1u}, {0u, 3u}};
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        (void)font_begun(9u, 1000u);
        (void)table_put("glyf", 4u);
        segments_put(s_platforms[each][0], s_platforms[each][1]);
        TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
        TEST_ASSERT_EQUAL_UINT(6u, font_glyph(&(FontCfg){.font = &s_font, .character = 'A'}));
        TEST_ASSERT_EQUAL_UINT(0u, font_glyph(&(FontCfg){.font = &s_font, .character = 'B'}));
        TEST_ASSERT_EQUAL_UINT(8u, font_glyph(&(FontCfg){.font = &s_font, .character = 'C'}));
        TEST_ASSERT_EQUAL_UINT(0u, font_glyph(&(FontCfg){.font = &s_font, .character = 'D'}));
        TEST_ASSERT_EQUAL_UINT(0u, font_glyph(&(FontCfg){.font = &s_font, .character = '@'}));
    }
    // a map for another system alone is none
    (void)font_begun(9u, 1000u);
    (void)table_put("glyf", 4u);
    segments_put(3u, 0u);
    TEST_ASSERT_EQUAL_INT(0, font_taken(s_end, FONT_STYLE_REGULAR));
}

// the table GPOS with the pairs of kern, for the script `script`, with a lookup that holds its table further on
static unsigned int kern_put(const char *script)
{
    const unsigned int gpos = table_put("GPOS", 96u);
    u16_put(gpos + 4u, 10u);
    u16_put(gpos + 6u, 40u);
    u16_put(gpos + 8u, 56u);
    u16_put(gpos + 10u, 1u);
    memor.cpy(&(MemoriaCfg){.dst = &s_bytes[gpos + 12u], .src = script, .bytes = 4u});
    u16_put(gpos + 16u, 8u);
    // the script, its default language, no required feature, and the feature 0
    u16_put(gpos + 18u, 4u);
    u16_put(gpos + 24u, 0xffffu);
    u16_put(gpos + 26u, 1u);
    u16_put(gpos + 40u, 1u);
    memor.cpy(&(MemoriaCfg){.dst = &s_bytes[gpos + 42u], .src = "kern", .bytes = 4u});
    u16_put(gpos + 46u, 8u);
    // the feature has the lookup 1
    u16_put(gpos + 50u, 1u);
    u16_put(gpos + 52u, 1u);
    u16_put(gpos + 56u, 2u);
    u16_put(gpos + 60u, 8u);
    // the lookup 1 of the extended type, with one table of pairs 8 bytes after its head
    u16_put(gpos + 64u, 9u);
    u16_put(gpos + 68u, 1u);
    u16_put(gpos + 70u, 8u);
    u16_put(gpos + 72u, 1u);
    u16_put(gpos + 74u, 2u);
    u32_put(gpos + 76u, 8u);
    return gpos;
}

void test_a_feature_comes_by_its_script_and_by_a_further_place(void)
{
    static const char *const s_scripts[3] = {"latn", "DFLT", "cyrl"};
    for (unsigned int script = 0u; script < 3u; script += 1u)
    {
        (void)font_begun(2u, 1000u);
        (void)table_put("glyf", 4u);
        map_put();
        const unsigned int gpos = kern_put(s_scripts[script]);
        TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
        TEST_ASSERT_EQUAL_UINT((script < 2u) ? 1u : 0u, s_font.kern.count);
        if (script < 2u)
        {
            TEST_ASSERT_EQUAL_UINT64(gpos + 80ULL, s_font.kern.place[0]);
            // a table of another type is none of the pairs
            u16_put(gpos + 74u, 3u);
            TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
            TEST_ASSERT_EQUAL_UINT(0u, s_font.kern.count);
        }
        // a script with no default language, and a count of scripts past the end of the font
        u16_put(gpos + 18u, 0u);
        TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
        TEST_ASSERT_EQUAL_UINT(0u, s_font.kern.count);
        memor.cpy(&(MemoriaCfg){.dst = &s_bytes[gpos + 12u], .src = "none", .bytes = 4u});
        u16_put(gpos + 10u, 0xffffu);
        TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
        TEST_ASSERT_EQUAL_UINT(0u, s_font.kern.count);
    }
}

void test_a_damaged_font_stays_inside_its_bytes(void)
{
    static const unsigned char s_changes[3] = {0x01u, 0x80u, 0xffu};
    static const unsigned char s_curved[] = {0u, 1u,    0u,    0u,    0u,    0u, 0u,  0u, 0u,  0u, 0u, 3u,  0u,
                                             0u, 0x36u, 0x37u, 0x36u, 0x27u, 0u, 20u, 0u, 20u, 0u, 0u, 20u, 0u};
    const unsigned int loca = font_begun(4u, 1000u);
    segments_put(3u, 1u);
    map_put();
    (void)kern_put("latn");
    (void)table_put("hmtx", 16u);
    const unsigned int glyf = table_put("glyf", 0u);
    triangle_put(loca, glyf, 0u);
    glyph_put(loca, glyf, 1u, s_curved, sizeof(s_curved));
    parts_put(loca, glyf, 2u, 1u, 2u);
    parts_put(loca, glyf, 3u, 2u, 2u);
    const unsigned int size = s_end;
    unsigned int read = 0u;
    for (unsigned int at = 0u; at < (size * 3u); at += 1u)
    {
        s_bytes[at / 3u] ^= s_changes[at % 3u];
        if (font_taken(size, (at % 7u == 0u) ? FONT_STYLE_BOLD : FONT_STYLE_REGULAR))
        {
            read += 1u;
            (void)font_glyph(&(FontCfg){.font = &s_font, .character = 'A'});
            for (unsigned int glyph = 0u; glyph < 4u; glyph += 1u)
            {
                // an advance of a font has 16 bits
                TEST_ASSERT_TRUE(font_advance(&(FontGlyphCfg){.font = &s_font, .glyph = glyph}) <= 0xffffu);
                outlined(glyph);
                TEST_ASSERT_TRUE((s_contours.points <= FONT_OUTLINE_POINTS) &&
                                 (s_contours.contours <= FONT_OUTLINE_CONTOURS));
                if (font_rasterize_bytes(&(FontContoursCfg){.contours = &s_contours}) <= sizeof(s_scratch))
                {
                    drawn();
                    TEST_ASSERT_TRUE((s_mask.width * s_mask.height) <= (64ULL * 64ULL));
                }
            }
        }
        s_bytes[at / 3u] ^= s_changes[at % 3u];
    }
    TEST_ASSERT_TRUE(read != 0u);
    // the font cut at each byte
    for (unsigned int bytes = 0u; bytes < size; bytes += 1u)
    {
        if (font_taken(bytes, FONT_STYLE_REGULAR))
        {
            outlined(3u);
        }
    }
}

void test_a_curve_with_no_matrix_or_no_inverse_draws_nothing(void)
{
    // a round stroke of the matrix 0, and the same one with a matrix past the draw, past the bound and with no inverse
    static FontMatrix s_matrices[FONT_INVERSE_MATRICES + 1u];
    for (unsigned int at = 0u; at <= FONT_INVERSE_MATRICES; at += 1u)
    {
        s_matrices[at] = (FontMatrix){(at == 1u) ? 0 : 1, 0, 0, 1, 0, 0, 1};
    }
    static const struct
    {
        unsigned int matrix;
        unsigned int matrices;
        int drawn;
    } s_rows[] = {
        {0u, 1u, 1}, {1u, 1u, 0}, {1u, 2u, 0}, {2u, 3u, 1}, {FONT_INVERSE_MATRICES, FONT_INVERSE_MATRICES + 1u, 0}};
    for (unsigned int row = 0u; row < (sizeof(s_rows) / sizeof(s_rows[0])); row += 1u)
    {
        FontInverseCurve curve = {.x = {8 * FONT_INVERSE_UNIT, 8 * FONT_INVERSE_UNIT},
                                  .y = {8 * FONT_INVERSE_UNIT, 8 * FONT_INVERSE_UNIT},
                                  .degree = 1u,
                                  .matrix = s_rows[row].matrix,
                                  .half_from = 3 * 65536,
                                  .half_to = 3 * 65536,
                                  .end = FONT_INVERSE_WHOLE};
        font_inverse_draw(&(FontInverseCfg){.curves = &curve,
                                            .count = 1u,
                                            .matrix = s_matrices,
                                            .matrices = s_rows[row].matrices,
                                            .origin_y = 16,
                                            .cover = s_cover,
                                            .width = 16ULL,
                                            .height = 16ULL});
        TEST_ASSERT_EQUAL_UINT8((s_rows[row].drawn != 0) ? 255u : 0u, s_cover[(8u * 16u) + 8u]);
        TEST_ASSERT_EQUAL_UINT8(0u, s_cover[0]);
    }
}

void test_an_outline_past_its_points_or_its_contours_keeps_the_first_ones(void)
{
    // a glyph with the most points that one can have, all of them in one contour, two times in another glyph
    const unsigned int loca = font_begun(3u, 1000u);
    map_put();
    const unsigned int glyf = table_put("glyf", 0u);
    const unsigned int most = FONT_OUTLINE_POINTS;
    u16_put(s_end, 1u);
    u16_put(s_end + 10u, most - 1u);
    // a flag with the same place as the point before, 255 repeats at most for each
    unsigned int at = s_end + 14u;
    for (unsigned int left = most; left > 0u;)
    {
        const unsigned int repeats = (left > 256u) ? 255u : (left - 1u);
        s_bytes[at] = 0x39u;
        s_bytes[at + 1u] = (unsigned char)repeats;
        at += 2u;
        left -= repeats + 1u;
    }
    s_end = (at + 3u) & ~3u;
    u32_put(loca + 4u, s_end - glyf);
    parts_put(loca, glyf, 1u, 0u, 2u);
    // a glyph of 1100 contours with a point each, two times
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    outlined(1u);
    TEST_ASSERT_EQUAL_UINT(FONT_OUTLINE_POINTS, s_contours.points);
    TEST_ASSERT_EQUAL_UINT(2u, s_contours.contours);
    const unsigned int second = font_begun(3u, 1000u);
    map_put();
    const unsigned int outlines = table_put("glyf", 0u);
    const unsigned int contours = 1100u;
    u16_put(s_end, contours);
    for (unsigned int contour = 0u; contour < contours; contour += 1u)
    {
        u16_put(s_end + 10u + (2u * contour), contour);
        s_bytes[s_end + 12u + (2u * contours) + contour] = 0x31u;
    }
    s_end += 12u + (3u * contours);
    u32_put(second + 4u, s_end - outlines);
    parts_put(second, outlines, 1u, 0u, 2u);
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    outlined(1u);
    TEST_ASSERT_EQUAL_UINT(FONT_OUTLINE_CONTOURS, s_contours.contours);
    // the places of an outline that no matrix and no point stand for draw nothing
    s_contours.contours = 2u;
    s_contours.points = 3u;
    s_contours.end[0] = 3u;
    s_contours.end[1] = 9u;
    s_contours.placed[0] = 2u;
    s_contours.placed[1] = 2u;
    drawn();
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_mask.width);
    s_contours.placed[0] = 0u;
    s_contours.placed[1] = 0u;
    drawn();
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_mask.width);
}

void test_a_cubic_edge_that_turns_two_times_fills_its_shape(void)
{
    // A cubic edge from the left side to the right side, closed by lines along the right side and the floor. The first
    // edge turns one time. The next one goes up, down and up again, and the one after it the other way around. The
    // last one has no turn
    static const embed_i32 s_rise[4][4] = {{2, 10, 12, 4}, {2, 30, -14, 14}, {14, -14, 30, 2}, {2, 6, 10, 14}};
    static const FontMatrix s_pixel = {1, 0, 0, 1, 0, 0, 1};
    for (unsigned int shape = 0u; shape < 4u; shape += 1u)
    {
        FontInverseCurve curves[4] = {{.x = {2, 6, 10, 14}, .degree = 3u},
                                      {.x = {14, 14}, .y = {s_rise[shape][3], -4}, .degree = 1u},
                                      {.x = {14, 2}, .y = {-4, -4}, .degree = 1u},
                                      {.x = {2, 2}, .y = {-4, s_rise[shape][0]}, .degree = 1u}};
        for (unsigned int point = 0u; point < 4u; point += 1u)
        {
            curves[0].y[point] = s_rise[shape][point];
            curves[point].end = FONT_INVERSE_WHOLE;
        }
        for (unsigned int point = 0u; point < 16u; point += 1u)
        {
            curves[point / 4u].x[point % 4u] *= FONT_INVERSE_UNIT;
            curves[point / 4u].y[point % 4u] *= FONT_INVERSE_UNIT;
        }
        font_inverse_draw(&(FontInverseCfg){.curves = curves,
                                            .count = 4u,
                                            .matrix = &s_pixel,
                                            .matrices = 1u,
                                            .fill = 1,
                                            .origin_y = 20,
                                            .cover = s_cover,
                                            .width = 16ULL,
                                            .height = 26ULL});
        for (unsigned int column = 2u; column < 14u; column += 1u)
        {
            // the y of the edge at the center of the column, whose x goes straight from 2 to 14. It counts 13824 parts,
            // the cube of the 24 halves of the way
            const embed_i64 at = (2 * (embed_i64)column) - 3;
            const embed_i64 back = 24 - at;
            const embed_i64 edge = (back * back * back * s_rise[shape][0]) + (3 * back * back * at * s_rise[shape][1]) +
                                   (3 * back * at * at * s_rise[shape][2]) + (at * at * at * s_rise[shape][3]);
            for (unsigned int row = 0u; row < 26u; row += 1u)
            {
                const embed_i64 y = (39 - (2 * (embed_i64)row)) * 6912;
                const unsigned int share = s_cover[(row * 16u) + column];
                if (y < (-4 * 13824))
                {
                    TEST_ASSERT_TRUE(share < 3u);
                }
                else if (y > (edge + 34560))
                {
                    TEST_ASSERT_TRUE(share < 128u);
                }
                else if ((y > (-3 * 13824)) && (y < (edge - 34560)))
                {
                    TEST_ASSERT_TRUE(share >= 128u);
                }
            }
        }
    }
}

void test_a_map_with_all_of_its_groups_stops_at_the_room(void)
{
    (void)font_begun(2u, 1000u);
    (void)table_put("glyf", 4u);
    const unsigned int groups = FONT_RANGES + 2u;
    const unsigned int cmap = table_put("cmap", 28u + (12u * groups));
    u16_put(cmap + 2u, 1u);
    u16_put(cmap + 4u, 3u);
    u16_put(cmap + 6u, 10u);
    u32_put(cmap + 8u, 12u);
    u16_put(cmap + 12u, 12u);
    u32_put(cmap + 24u, groups);
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGES, s_font.ranges);
}

void test_a_collection_whose_tables_go_past_its_end_has_no_style(void)
{
    memor.set(&(MemoriaCfg){.dst = s_bytes, .val = 0, .bytes = 64u});
    memor.cpy(&(MemoriaCfg){.dst = s_bytes, .src = "ttcf", .bytes = 4u});
    u32_put(8u, 1u);
    u32_put(12u, 16u);
    u16_put(20u, 3u);
    TEST_ASSERT_EQUAL_INT(0, font_taken(50u, FONT_STYLE_BOLD));
}

void test_a_flag_that_repeats_at_the_end_of_the_font_repeats_no_time(void)
{
    const unsigned int loca = font_begun(1u, 1000u);
    map_put();
    const unsigned int glyf = table_put("glyf", 0u);
    u16_put(s_end, 1u);
    u16_put(s_end + 10u, 3u);
    s_bytes[s_end + 14u] = 0x39u;
    s_end += 15u;
    u32_put(loca + 4u, s_end - glyf);
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    outlined(0u);
    TEST_ASSERT_EQUAL_UINT(1u, s_contours.contours);
}

void test_an_outline_counts_what_it_lacks(void)
{
    // a triangle, a glyph with a part at 1/16384 of its size in each of 5 levels, and one with a point past 16 bits
    static const unsigned char s_far[] = {0u, 1u, 0u, 0u, 0u,    0u,    0u,    0u,    0u, 0u, 0u, 1u,
                                          0u, 0u, 1u, 1u, 0x7fu, 0xffu, 0x7fu, 0xffu, 0u, 0u, 0u, 0u};
    const unsigned int loca = font_begun(7u, 1000u);
    map_put();
    const unsigned int glyf = table_put("glyf", 0u);
    triangle_put(loca, glyf, 0u);
    for (unsigned int level = 1u; level < 6u; level += 1u)
    {
        const unsigned char part[] = {
            0xffu, 0xffu, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0x0au, 0u, (unsigned char)(level - 1u), 0u, 0u, 0u, 1u};
        glyph_put(loca, glyf, level, part, sizeof(part));
    }
    glyph_put(loca, glyf, 6u, s_far, sizeof(s_far));
    TEST_ASSERT_EQUAL_INT(1, font_taken(s_end, FONT_STYLE_REGULAR));
    outlined(4u);
    TEST_ASSERT_EQUAL_UINT(1u, s_contours.contours);
    TEST_ASSERT_EQUAL_UINT(0u, s_contours.refused);
    TEST_ASSERT_EQUAL_INT64(1LL << 56u, s_contours.matrix[0].over);
    outlined(5u);
    TEST_ASSERT_EQUAL_UINT(0u, s_contours.contours);
    TEST_ASSERT_EQUAL_UINT(1u, s_contours.refused);
    outlined(6u);
    TEST_ASSERT_EQUAL_UINT(0u, s_contours.contours);
    TEST_ASSERT_EQUAL_UINT(1u, s_contours.refused);
}
