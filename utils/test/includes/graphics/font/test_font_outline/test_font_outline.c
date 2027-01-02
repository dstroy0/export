// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_font_outline.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/export/includes/graphics/font/font_outline.c
//
// Its cases come from the first suite test_font.
//
// test_font.c: the rasterizer covers a square fully inside and by half on its edge, and a system monospace font draws
// its glyphs
#include "graphics/font/font.h"
#include "graphics/font/font_families.h"
#include "graphics/font/font_inverse.h"
#include "utils/test/support/suite.h"

static FontContours s_contours;

static unsigned char s_cover[1u << 20u];

static FontInverseCurve s_scratch[FONT_OUTLINE_POINTS];

static char s_paths[4][PATH_MAX_LEN];

static unsigned char s_bytes[FONT_BYTES];

static unsigned int s_ranges[FONT_RANGES][3];

static Font s_font;

// a square rasterized into `mask`, its sides in parts of a unit, and a unit is a pixel
static void square_rasterized(embed_i32 left, embed_i32 bottom, embed_i32 right, embed_i32 top, FontMask *mask)
{
    s_contours.points = 4u;
    s_contours.contours = 1u;
    s_contours.matrices = 1u;
    s_contours.placed[0] = 0u;
    s_contours.matrix[0] = (FontMatrix){1, 0, 0, 1, 0, 0, 1};
    s_contours.end[0] = 4u;
    s_contours.x[0] = left;
    s_contours.y[0] = bottom;
    s_contours.x[1] = right;
    s_contours.y[1] = bottom;
    s_contours.x[2] = right;
    s_contours.y[2] = top;
    s_contours.x[3] = left;
    s_contours.y[3] = top;
    EMBED_CALL(font_contours.rasterize, FontContoursCfg, .contours = &s_contours, .mask_bits = mask, .cover = s_cover,
               .capacity = EMBED_SIZEOF(s_cover) / EMBED_SIZEOF(s_cover[0]), .scratch = s_scratch,
               .scratch_bytes = EMBED_SIZEOF(s_scratch));
}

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
    const FontMatrix matrix = {32, 0, 0, 32, 0, 0, s_font.units};
    s_contours.points = 0u;
    s_contours.contours = 0u;
    s_contours.matrices = 0u;
    EMBED_CALL(font_glyph_matrix.outline, FontGlyphMatrixCfg, .font = &s_font, .glyph = glyph, .matrix = &matrix,
               .depth = 0u, .out = &s_contours);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the triangle (0, 0), (4, 0), (0, 2) rasterized into `mask`: its slope x = 4 - 2y crosses two cells of each row
static void triangle_rasterized(FontMask *mask)
{
    s_contours.points = 3u;
    s_contours.contours = 1u;
    s_contours.matrices = 1u;
    s_contours.placed[0] = 0u;
    s_contours.matrix[0] = (FontMatrix){1, 0, 0, 1, 0, 0, 1};
    s_contours.end[0] = 3u;
    s_contours.x[0] = 0 * FONT_INVERSE_UNIT;
    s_contours.y[0] = 0 * FONT_INVERSE_UNIT;
    s_contours.x[1] = 4 * FONT_INVERSE_UNIT;
    s_contours.y[1] = 0 * FONT_INVERSE_UNIT;
    s_contours.x[2] = 0 * FONT_INVERSE_UNIT;
    s_contours.y[2] = 2 * FONT_INVERSE_UNIT;
    EMBED_CALL(font_contours.rasterize, FontContoursCfg, .contours = &s_contours, .mask_bits = mask, .cover = s_cover,
               .capacity = EMBED_SIZEOF(s_cover) / EMBED_SIZEOF(s_cover[0]), .scratch = s_scratch,
               .scratch_bytes = EMBED_SIZEOF(s_scratch));
}

void test_a_square_of_four_draws_five_by_four(void)
{
    FontMask mask;
    square_rasterized(0, 0, 4 * FONT_INVERSE_UNIT, 4 * FONT_INVERSE_UNIT, &mask);
    TEST_ASSERT_EQUAL_UINT64(5ULL, mask.width);
    TEST_ASSERT_EQUAL_UINT64(4ULL, mask.height);
}

void test_a_pixel_inside_is_fully_covered(void)
{
    FontMask mask;
    square_rasterized(0, 0, 4 * FONT_INVERSE_UNIT, 4 * FONT_INVERSE_UNIT, &mask);
    TEST_ASSERT_EQUAL_UINT8(255u, mask.cover[mask.width + 1u]);
}

void test_a_pixel_end_the_edge_is_not_covered(void)
{
    FontMask mask;
    square_rasterized(0, 0, 4 * FONT_INVERSE_UNIT, 4 * FONT_INVERSE_UNIT, &mask);
    TEST_ASSERT_EQUAL_UINT8(0u, mask.cover[mask.width + 4u]);
}

void test_a_pixel_halved_by_the_edge_is_half_covered(void)
{
    FontMask mask;
    square_rasterized(FONT_INVERSE_UNIT / 2, 0, 2 * FONT_INVERSE_UNIT, 2 * FONT_INVERSE_UNIT, &mask);
    TEST_ASSERT_EQUAL_UINT8(128u, mask.cover[0]);
}

void test_a_slope_across_two_cells_of_a_row_covers_each_by_its_area(void)
{
    FontMask mask;
    triangle_rasterized(&mask);
    TEST_ASSERT_EQUAL_UINT64(2ULL, mask.height);
    TEST_ASSERT_EQUAL_UINT8(255u, mask.cover[(1u * mask.width) + 1u]);
    TEST_ASSERT_EQUAL_UINT8(191u, mask.cover[(1u * mask.width) + 2u]);
    TEST_ASSERT_EQUAL_UINT8(64u, mask.cover[(1u * mask.width) + 3u]);
    TEST_ASSERT_EQUAL_UINT8(0u, mask.cover[(1u * mask.width) + 4u]);
}

void test_a_slope_in_the_top_row_covers_each_cell_by_its_area(void)
{
    FontMask mask;
    triangle_rasterized(&mask);
    TEST_ASSERT_EQUAL_UINT8(191u, mask.cover[0]);
    TEST_ASSERT_EQUAL_UINT8(64u, mask.cover[1]);
    TEST_ASSERT_EQUAL_UINT8(0u, mask.cover[2]);
}

void test_h_draws_ink_and_not_everywhere(void)
{
    system_font_read();
    outlined(EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 'H'));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(1u, s_contours.contours);
    FontMask mask;
    EMBED_CALL(font_contours.rasterize, FontContoursCfg, .contours = &s_contours, .mask_bits = &mask, .cover = s_cover,
               .capacity = EMBED_SIZEOF(s_cover) / EMBED_SIZEOF(s_cover[0]), .scratch = s_scratch,
               .scratch_bytes = EMBED_SIZEOF(s_scratch));
    unsigned long long painted = 0ULL;
    for (unsigned long long at = 0ULL; at < mask.width * mask.height; at += 1ULL)
    {
        painted += (mask.cover[at] > 127u) ? 1ULL : 0ULL;
    }
    TEST_ASSERT_GREATER_THAN_UINT64(20ULL, painted);
    TEST_ASSERT_LESS_THAN_UINT64(mask.width * mask.height, painted);
}

// the integral of a height up to `height`, times 2, with each height below 0 as 0 and each past `side` as `side`
static embed_i64 area_twice(embed_i64 height, embed_i64 side)
{
    return (height <= 0) ? 0 : ((height <= side) ? (height * height) : ((2 * height * side) - (side * side)));
}

// The cover of a pixel is `over` by `under` of 255 rounded to the nearest, with a half up. `apart` is how many steps it
// can be from that
static void cover_is(unsigned int cover, embed_i64 over, embed_i64 under, int apart, const char *what)
{
    const embed_i64 exact = ((510 * over) + under) / (2 * under);
    TEST_ASSERT_TRUE_MESSAGE(((cover - exact) <= apart) && ((exact - cover) <= apart), what);
}

#define PANE 16

// The cover of the shape in s_contours in a pane of PANE pixels, by `matrix` and `reach`
static unsigned char s_pane[PANE * PANE];
static void pane_drawn(const FontMatrix *matrix, unsigned int count, const embed_i32 points[][2],
                       const unsigned char *controls, embed_i32 reach)
{
    static FontInverseCurve s_curves[8];
    unsigned int made = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (controls[at] != 0u)
        {
            continue;
        }
        const unsigned int next = (at + 1u) % count;
        const int curved = controls[next] != 0u;
        const unsigned int last = curved ? ((at + 2u) % count) : next;
        s_curves[made] = (FontInverseCurve){.x = {points[at][0], points[next][0], points[last][0]},
                                            .y = {points[at][1], points[next][1], points[last][1]},
                                            .degree = curved ? 2u : 1u,
                                            .end = FONT_INVERSE_WHOLE};
        made += 1u;
    }
    font_inverse_draw(&(FontInverseCfg){.curves = s_curves,
                                        .count = made,
                                        .matrix = matrix,
                                        .matrices = 1u,
                                        .fill = 1,
                                        .reach = reach,
                                        .origin_y = PANE,
                                        .cover = s_pane,
                                        .width = PANE,
                                        .height = PANE});
}

// A shape below one straight edge, whose other edges lie far from the pane. The edge goes up by `up_by` for each
// `on_by` and passes `start` parts of a unit above the left foot of the pane. A unit has 1 by `units` of a pixel. Each
// byte is one step at most from the exact area
static void slope_checked(embed_i64 up_by, embed_i64 on_by, embed_i64 start, embed_i64 units, int turned, int reached)
{
    static const unsigned char s_lines[4] = {0u, 0u, 0u, 0u};
    // the ends of the edge are 64 runs to each side, and a run is some pixels long
    const embed_i64 side = FONT_INVERSE_UNIT * units;
    const embed_i64 rise = up_by * side;
    const embed_i64 run = on_by * side;
    const embed_i64 far = 64 * run;
    const embed_i32 points[4][2] = {{(embed_i32)-far, (embed_i32)(start - (64 * rise))},
                                    {(embed_i32)far, (embed_i32)(start + (64 * rise))},
                                    {(embed_i32)far, (embed_i32)-far * 2},
                                    {(embed_i32)-far, (embed_i32)-far * 2}};
    // the turn over the diagonal swaps the axes, and the matrix then has its entries beside the diagonal
    const FontMatrix matrix = turned ? (FontMatrix){0, 1, 1, 0, 0, 0, units} : (FontMatrix){1, 0, 0, 1, 0, 0, units};
    // the reach of half a pixel moves the edge up by its length on a slope of 3 by 4, which is 5 by 8 of a pixel
    pane_drawn(&matrix, 4u, points, s_lines, reached ? 32768 : 0);
    // a share at the middle of two bytes can round to each of them
    const int apart = 1;
    const embed_i64 up = reached ? ((side * 5) / 8) : 0;
    for (embed_i64 row = 0; row < PANE; row += 1)
    {
        for (embed_i64 column = 0; column < PANE; column += 1)
        {
            // the heights of the edge over the foot of the pixel at its two sides, times `on_by`
            const embed_i64 foot = (start + up - (row * side)) * on_by;
            const embed_i64 left = foot + (column * side * up_by);
            const embed_i64 right = left + (side * up_by);
            const embed_i64 whole = side * on_by;
            const unsigned int cover =
                turned ? s_pane[((PANE - 1 - column) * PANE) + row] : s_pane[((PANE - 1 - row) * PANE) + column];
            if (rise == 0)
            {
                const embed_i64 held = (left < 0) ? 0 : ((left > whole) ? whole : left);
                cover_is(cover, held, whole, apart, "a level edge");
                continue;
            }
            // the mean of the height over the pixel, a share of its side, over a number above 0
            const embed_i64 way = (up_by < 0) ? -1 : 1;
            const embed_i64 over = way * (area_twice(right, whole) - area_twice(left, whole));
            const embed_i64 under = way * 2 * (right - left) * whole;
            cover_is(cover, over, under, apart, "a slope");
        }
    }
}

void test_a_straight_edge_covers_each_pixel_by_its_exact_area(void)
{
    static const embed_i64 s_slopes[7][2] = {{0, 1}, {1, 1}, {-1, 1}, {1, 3}, {-3, 4}, {1, 16}, {-5, 7}};
    static const embed_i64 s_units[3] = {1, 16, 125};
    for (unsigned int slope = 0u; slope < 7u; slope += 1u)
    {
        for (unsigned int scale = 0u; scale < 3u; scale += 1u)
        {
            const embed_i64 side = FONT_INVERSE_UNIT * s_units[scale];
            for (embed_i64 step = 0; step < 24; step += 1)
            {
                const embed_i64 start = (step * 7 * side) / 10;
                slope_checked(s_slopes[slope][0], s_slopes[slope][1], start, s_units[scale], (step % 2) != 0, 0);
            }
        }
    }
}

void test_a_reach_moves_a_straight_edge_by_its_exact_length(void)
{
    for (embed_i64 step = 0; step < 24; step += 1)
    {
        const embed_i64 side = FONT_INVERSE_UNIT * 16;
        slope_checked(((step % 4) < 2) ? 3 : -3, 4, (step * 7 * side) / 10, 16, (step % 2) != 0, 1);
    }
}

void test_a_quadratic_edge_covers_each_pixel_by_its_exact_area(void)
{
    // An edge from (0, y0) to (32, y2) with its control at the middle of x. Thus x goes straight along the path, and
    // the height is a whole quadratic of x. Each row has the heights at the start, at the control and at the end
    static const embed_i64 s_heights[5][3] = {{2, 2, 18}, {14, 14, 2}, {1, 9, 15}, {12, 6, 4}, {3, 10, 13}};
    static const unsigned char s_controls[5] = {0u, 1u, 0u, 0u, 0u};
    static const FontMatrix s_pixel = {1, 0, 0, 1, 0, 0, 1};
    unsigned int checked = 0u;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        const embed_i64 y0 = s_heights[at][0];
        const embed_i64 y1 = s_heights[at][1];
        const embed_i64 bend = y0 - (2 * y1) + s_heights[at][2];
        const embed_i32 points[5][2] = {{0, (embed_i32)y0 * 64},
                                        {16 * 64, (embed_i32)y1 * 64},
                                        {32 * 64, (embed_i32)s_heights[at][2] * 64},
                                        {32 * 64, -32 * 64},
                                        {0, -32 * 64}};
        pane_drawn(&s_pixel, 5u, points, s_controls, 0);
        // the left side of the shape passes along the pane, and the columns after the first two are far from it
        for (embed_i64 column = 2; column < PANE; column += 1)
        {
            // the heights times 1024 at the two sides of the column, and the area times 3072 below the edge
            const embed_i64 left = (1024 * y0) + (64 * (y1 - y0) * column) + (bend * column * column);
            const embed_i64 right =
                (1024 * y0) + (64 * (y1 - y0) * (column + 1)) + (bend * (column + 1) * (column + 1));
            const embed_i64 area = (3072 * y0) + (96 * (y1 - y0) * ((2 * column) + 1)) +
                                   (bend * ((3 * column * column) + (3 * column) + 1));
            for (embed_i64 row = 0; row < PANE; row += 1)
            {
                const embed_i64 low = (left < right) ? left : right;
                const embed_i64 high = (left < right) ? right : left;
                const unsigned int cover = s_pane[((PANE - 1 - row) * PANE) + column];
                if (high <= (row * 1024))
                {
                    cover_is(cover, 0, 1, 1, "above the curve");
                }
                else if (low >= ((row + 1) * 1024))
                {
                    cover_is(cover, 1, 1, 1, "below the curve");
                }
                else if ((low >= (row * 1024)) && (high <= ((row + 1) * 1024)))
                {
                    // the half plane is straight where the curve bends, and that moves the byte by a step or two
                    cover_is(cover, area - (row * 3072), 3072, 2, "on the curve");
                    checked += 1u;
                }
            }
        }
    }
    TEST_ASSERT_TRUE(checked > 20u);
}

void test_a_reach_that_grows_takes_no_ink_away(void)
{
    static const embed_i32 s_points[4][2] = {
        {3 * 64, 3 * 64}, {13 * 64, 2 * 64}, {12 * 64, 12 * 64}, {4 * 64, 11 * 64}};
    static const unsigned char s_controls[4] = {0u, 1u, 0u, 0u};
    static const FontMatrix s_pixel = {1, 0, 0, 1, 0, 0, 1};
    static unsigned char s_before[PANE * PANE];
    memor.set(&(MemoriaCfg){.dst = s_before, .val = 0, .bytes = sizeof(s_before)});
    for (embed_i32 reach = 0; reach <= 65536; reach += 4096)
    {
        pane_drawn(&s_pixel, 4u, s_points, s_controls, reach);
        for (unsigned int at = 0u; at < (PANE * PANE); at += 1u)
        {
            TEST_ASSERT_TRUE(s_pane[at] >= s_before[at]);
            s_before[at] = s_pane[at];
        }
    }
}

void test_matrices_join_with_no_round_or_say_that_they_do_not_fit(void)
{
    // a scale of 13 pixels for 1000 units, and a part at 3/4 of its size moved by (10, -20)
    static const FontMatrix s_outer = {13, 0, 0, 13, 250, 0, 1000};
    static const FontMatrix s_part = {12288, 0, 0, 12288, 10 * 16384, -20 * 16384, 16384};
    FontMatrix joined;
    TEST_ASSERT_EQUAL_INT(1, font_matrix_joined(&s_outer, &s_part, &joined));
    // 39/4000, and the moves (130 + 250)/1000 and -260/1000, over 4000
    TEST_ASSERT_EQUAL_INT64(39, joined.a);
    TEST_ASSERT_EQUAL_INT64(0, joined.b);
    TEST_ASSERT_EQUAL_INT64(0, joined.c);
    TEST_ASSERT_EQUAL_INT64(39, joined.d);
    TEST_ASSERT_EQUAL_INT64(1520, joined.e);
    TEST_ASSERT_EQUAL_INT64(-1040, joined.f);
    TEST_ASSERT_EQUAL_INT64(4000, joined.over);
    embed_i64 place[4];
    // the point (1, -1) lies at 1559/4000 and -1079/4000 of a pixel
    TEST_ASSERT_EQUAL_INT(1, font_matrix_place(&joined, FONT_INVERSE_UNIT, -FONT_INVERSE_UNIT, place));
    TEST_ASSERT_EQUAL_INT64(25542, place[0]);
    TEST_ASSERT_EQUAL_INT64(-17679, place[1]);
    TEST_ASSERT_EQUAL_INT64(25543, place[2]);
    TEST_ASSERT_EQUAL_INT64(-17678, place[3]);
    // numbers past the bound, and a matrix over no number above 0
    static const FontMatrix s_great = {1LL << 50u, 0, 0, 1LL << 50u, 0, 0, (1LL << 50u) - 1};
    static const FontMatrix s_wide = {(1LL << 50u) + 1, 0, 0, 1, 0, 0, 1};
    static const FontMatrix s_none = {1, 0, 0, 1, 0, 0, 0};
    TEST_ASSERT_EQUAL_INT(0, font_matrix_joined(&s_wide, &s_great, &joined));
    TEST_ASSERT_EQUAL_INT(0, font_matrix_joined(&s_none, &s_part, &joined));
    TEST_ASSERT_EQUAL_INT(0, font_matrix_place(&s_wide, 1LL << 20u, 0, place));
    TEST_ASSERT_EQUAL_INT(0, font_matrix_place(&s_none, 64, 64, place));
}
