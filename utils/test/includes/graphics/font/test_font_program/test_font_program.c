// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_font_program.c: the read of a font program. A program with a component, an order, a locale layer and the
// facts of its characters reads whole. Each check refuses a program that breaks it, with the line
#include "graphics/font/font_program.h"
#include "platform/owners.h"
#include "utils/test/support/suite.h"

static FontProgram s_program;

// a program with two glyphs, a component, an order, a layer, the categories of characters and a kern pair
static const char s_whole[] = "; a remark\n"
                              "font sample\n"
                              "em 1000\n"
                              "baseline 800\n"
                              "pen 90\n"
                              "category wide U+4E00..U+9FFF\n"
                              "width 2\n"
                              "end\n"
                              "category letter.hebrew U+05D0..U+05EA\n"
                              "step w\n"
                              "end\n"
                              "category mark U+0300..U+0302\n"
                              "onto w\n"
                              "end\n"
                              "category mark.above U+0303..U+036F\n"
                              "end\n"
                              "category letter.arabic.dual U+0628\n"
                              "step w\n"
                              "joins e w\n"
                              "end\n"
                              "kern U+0041 U+0056 -60\n"
                              "glyph dot-top\n"
                              "dot 250 200 w 120\n"
                              "end\n"
                              "glyph i U+0069\n"
                              "use dot-top 0 0\n"
                              "line 250 400 250 800 w 90 60 tip sweep\n"
                              "order 2 1\n"
                              "end\n"
                              "glyph ten U+5341\n"
                              "line 100 450 900 450\n"
                              "line 500 100 500 900 tip hook\n"
                              "end\n"
                              "rule last dot-top\n"
                              "layer ja-JP\n"
                              "step s w\n"
                              "order ten 2 1\n"
                              "form i\n"
                              "line 250 400 250 800\n"
                              "end\n"
                              "end\n";

// the program at `text` read into s_program: the answer, with its line into `line`
static unsigned int read_text(const char *text, unsigned int *line)
{
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 1u << 16u);
    return EMBED_CALL(font_program.read, FontProgramCfg, .text = text, .size = size, .owner = g_checks_owner,
                      .program_out = &s_program, .line_out = line);
}

void setUp(void)
{
}

void tearDown(void)
{
    EMBED_CALL(font_program.release, FontProgramCfg, .program = &s_program);
}

void test_a_whole_program_reads_with_its_head_and_tables(void)
{
    unsigned int line = 99u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    TEST_ASSERT_EQUAL_UINT(0u, line);
    TEST_ASSERT_EQUAL_STRING("sample", s_program.name);
    TEST_ASSERT_EQUAL_INT(1000, s_program.em);
    TEST_ASSERT_EQUAL_INT(90, s_program.pen);
    TEST_ASSERT_EQUAL_UINT(4u, s_program.glyphs);
    TEST_ASSERT_EQUAL_UINT(5u, s_program.strokes);
    TEST_ASSERT_EQUAL_UINT(1u, s_program.uses);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.orders);
    TEST_ASSERT_EQUAL_UINT(5u, s_program.ranges);
    TEST_ASSERT_EQUAL_UINT(1u, s_program.kerns);
    TEST_ASSERT_EQUAL_UINT(1u, s_program.layers);
    TEST_ASSERT_EQUAL_UINT(1u, s_program.rules);
    TEST_ASSERT_EQUAL_UINT(5u, s_program.categories);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_E, s_program.step);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_S, s_program.line);
}

void test_a_glyph_holds_its_strokes_after_its_components(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    const FontGlyph *const glyph = &s_program.glyph[1];
    TEST_ASSERT_EQUAL_STRING("i", glyph->name);
    TEST_ASSERT_EQUAL_UINT(0x69u, glyph->code);
    TEST_ASSERT_EQUAL_UINT(1u, glyph->stroke_count);
    TEST_ASSERT_EQUAL_UINT(2u, glyph->strokes);
    TEST_ASSERT_EQUAL_UINT(1u, glyph->depth);
    const FontStroke *const stroke = &s_program.stroke[glyph->stroke_first];
    TEST_ASSERT_EQUAL_UINT(FONT_STROKE_LINE, stroke->kind);
    TEST_ASSERT_EQUAL_INT(90, stroke->width_from);
    TEST_ASSERT_EQUAL_INT(60, stroke->width_to);
    TEST_ASSERT_EQUAL_UINT(FONT_TIP_SWEEP, stroke->tip);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.use[glyph->use_first].component);
}

void test_an_order_and_a_layer_keep_their_pieces_and_steps(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    TEST_ASSERT_EQUAL_UINT(1u, s_program.order[0].glyph);
    TEST_ASSERT_EQUAL_UINT(FONT_BASE, s_program.order[0].layer);
    TEST_ASSERT_EQUAL_UINT8(2u, s_program.order[0].piece[0]);
    TEST_ASSERT_EQUAL_STRING("ja-JP", s_program.layer[0].tag);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_S, s_program.layer[0].step);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_W, s_program.layer[0].line);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.order[1].glyph);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.order[1].layer);
    const FontGlyph *const form = &s_program.glyph[3];
    TEST_ASSERT_EQUAL_UINT(1u, form->base);
    TEST_ASSERT_EQUAL_UINT(0u, form->layer);
    TEST_ASSERT_EQUAL_UINT(0x69u, form->code);
}

void test_the_glyphs_go_by_character_and_the_ranges_by_first(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    TEST_ASSERT_EQUAL_UINT(2u, s_program.coded);
    TEST_ASSERT_EQUAL_UINT(2u, font_program_coded(&s_program, 0x5341u));
    TEST_ASSERT_EQUAL_UINT(FONT_BASE, font_program_coded(&s_program, 0x41u));
    TEST_ASSERT_EQUAL_UINT(0x300u, s_program.range[0].first);
    TEST_ASSERT_EQUAL_UINT(0x4E00u, s_program.range[4].first);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.category[s_program.range[4].category].width);
}

void test_a_category_takes_the_facts_it_leaves_out_from_its_chain(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    const FontCategory *const above = &s_program.category[s_program.range[1].category];
    TEST_ASSERT_EQUAL_STRING("mark.above", above->name);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_W, above->onto);
    TEST_ASSERT_EQUAL_UINT(1u, above->width);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_NONE, above->step);
    const FontCategory *const dual = &s_program.category[s_program.range[3].category];
    TEST_ASSERT_EQUAL_UINT((1u << FONT_DIRECTION_E) | (1u << FONT_DIRECTION_W), dual->joins);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_W, dual->step);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\ncategory a.b.c U+41\nend\ncategory a\nwidth 2\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(2u, s_program.category[s_program.range[0].category].width);
}

void test_a_broken_chain_a_fact_twice_and_a_step_on_one_axis_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\ncategory a..b\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\ncategory a.\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\ncategory A\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\ncategory a\nwidth 1\nwidth 2\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(4u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\ncategory a\nend\ncategory a\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\ncategory a\nstep up\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, read_text("font a\nstep e w\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, read_text("font a\nstep ne ne\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nstep ne se\ncompose hangul\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_NE, s_program.step);
    TEST_ASSERT_EQUAL_INT(1, s_program.hangul);
}

void test_a_program_with_no_head_is_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_NO_HEAD, read_text("em 1000\nfont late\n", &line));
    TEST_ASSERT_EQUAL_UINT(1u, line);
    TEST_ASSERT_NULL(s_program.cell);
}

void test_an_unknown_statement_is_refused_at_its_line(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\n\nspin 3\n", &line));
    TEST_ASSERT_EQUAL_UINT(3u, line);
}

void test_an_order_that_is_no_permutation_is_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_ORDER,
                           read_text("font a\nglyph x\nline 0 0 1 1\nline 1 1 2 2\norder 1 1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(2u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_ORDER, read_text("font a\nglyph x\nline 0 0 1 1\norder 1 2\nend\n", &line));
}

void test_a_join_of_two_pieces_is_one_stroke_of_the_order(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           read_text("font a\nglyph x\nline 0 0 1 1\nline 1 1 2 2\norder 2+1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(2u, s_program.order[0].count);
    TEST_ASSERT_EQUAL_UINT8(0u, s_program.order[0].joined[0]);
    TEST_ASSERT_EQUAL_UINT8(1u, s_program.order[0].joined[1]);
}

void test_a_component_after_its_glyph_is_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_LATER, read_text("font a\nglyph x\nuse y 0 0\nend\nglyph y\ndot 0 0\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(3u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_NAME_UNKNOWN, read_text("font a\nglyph x\nuse z 0 0\nend\n", &line));
}

void test_a_component_takes_one_scale_for_both_or_a_scale_across_and_a_scale_down(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nglyph y\ndot 0 0\nend\nglyph x\nuse y 10 20 50 200\nend\n"
                                                "glyph z\nuse y 0 0 40\nend\nglyph w\nuse y 0 0\nend\n",
                                                &line));
    TEST_ASSERT_EQUAL_INT(10, s_program.use[0].dx);
    TEST_ASSERT_EQUAL_INT(20, s_program.use[0].dy);
    TEST_ASSERT_EQUAL_INT(50, s_program.use[0].scale_x);
    TEST_ASSERT_EQUAL_INT(200, s_program.use[0].scale_y);
    TEST_ASSERT_EQUAL_INT(40, s_program.use[1].scale_x);
    TEST_ASSERT_EQUAL_INT(40, s_program.use[1].scale_y);
    TEST_ASSERT_EQUAL_INT(100, s_program.use[2].scale_x);
    TEST_ASSERT_EQUAL_INT(100, s_program.use[2].scale_y);
    TEST_ASSERT_EQUAL_UINT(FONT_WORDS,
                           read_text("font a\nglyph y\ndot 0 0\nend\nglyph x\nuse y 0 0 50 50 50\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE,
                           read_text("font a\nglyph y\ndot 0 0\nend\nglyph x\nuse y 0 0 50 0\nend\n", &line));
}

void test_the_edges_after_a_stroke_are_its_outline(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nglyph x\nline 0 0 9 0\nline 0 5 9 5\n"
                                                "edge line 0 4 9 4\nedge quad 9 4 12 5 9 6\n"
                                                "edge cubic 9 6 6 7 3 7 0 6\nedge line 0 6 0 4\nend\n",
                                                &line));
    TEST_ASSERT_EQUAL_UINT(4u, s_program.edges);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.stroke[0].edges);
    TEST_ASSERT_EQUAL_UINT(4u, s_program.stroke[1].edges);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.stroke[1].edge_first);
    TEST_ASSERT_EQUAL_UINT(FONT_STROKE_QUAD, s_program.edge[1].kind);
    TEST_ASSERT_EQUAL_INT(12, s_program.edge[1].x[1]);
    TEST_ASSERT_EQUAL_UINT(FONT_STROKE_CUBIC, s_program.edge[2].kind);
    TEST_ASSERT_EQUAL_INT(7, s_program.edge[2].y[2]);
}

// the edge of one line, eight times
#define TEST_EDGES_EIGHT                                                                                               \
    "edge line 0 0 1 1\nedge line 0 0 1 1\nedge line 0 0 1 1\nedge line 0 0 1 1\nedge line 0 0 1 1\n"                  \
    "edge line 0 0 1 1\nedge line 0 0 1 1\nedge line 0 0 1 1\n"

void test_an_edge_with_no_stroke_an_unknown_edge_and_too_many_edges_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_EDGE_ALONE, read_text("font a\nglyph x\nedge line 0 0 1 1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(3u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\nglyph x\nline 0 0 9 9\nedge arc 0 0 1 1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_WORDS, read_text("font a\nglyph x\nline 0 0 9 9\nedge quad 0 0 1 1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(
        FONT_STROKES_MANY,
        read_text("font a\nglyph x\nline 0 0 9 9\n" TEST_EDGES_EIGHT TEST_EDGES_EIGHT TEST_EDGES_EIGHT TEST_EDGES_EIGHT
                  "edge line 0 0 1 1\nend\n",
                  &line));
}

void test_two_glyphs_of_one_name_or_one_character_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\nglyph x\nend\nglyph x\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\nglyph x U+41\nend\nglyph y U+41\nend\n", &line));
}

void test_two_ranges_that_overlap_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE,
                           read_text("font a\ncategory one U+4E00..U+4E10\nend\ncategory two U+4E10\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(4u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           read_text("font a\ncategory one U+4E00..U+4E10\nend\ncategory two U+4E11\nend\n", &line));
}

void test_a_layer_replaces_only_what_the_base_has(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_LAYER_ONLY, read_text("font a\nlayer zh-TW\nform q\nend\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(3u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_LAYER_ONLY, read_text("font a\nlayer zh-TW\norder q 1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\nlayer zh-TW\nend\nlayer zh-TW\nend\n", &line));
}

void test_a_text_past_its_bound_and_a_number_past_its_range_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_TEXT_LONG,
                           read_text("font a\nglyph a-name-past-the-bound-of-thirty-two-bytes\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(2u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, read_text("font a\nem 8\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_NUMBER, read_text("font a\nem ten\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, read_text("font a\nkern U+110000 U+41 3\n", &line));
}

void test_a_block_left_open_or_an_end_at_the_top_is_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_BLOCK, read_text("font a\nglyph x\ndot 0 0\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_BLOCK, read_text("font a\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(2u, line);
}

// the program s_whole baked at 32 pixels for the locale `tag` into s_sheet: the answer
static FontSheet s_sheet;
static unsigned int bake_whole(const char *tag, unsigned long long budget)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    return EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &s_program, .pixels = 32u, .tag = tag,
                      .budget = budget, .owner = g_checks_owner, .sheet_out = &s_sheet);
}

// one frame of `code` from the program at 32 pixels for `tag` into s_frame, with the pen at `pen` percent and
// `room_bytes` of room: the answer
static unsigned char s_frame[32u * 32u];
static unsigned char s_room[1u << 20u];
static FontSheetGlyph s_frame_glyph;
static unsigned int frame_drawn(unsigned int code, const char *tag, unsigned int stroke, unsigned int share,
                                unsigned int pen, unsigned long long room_bytes)
{
    return EMBED_CALL(font_bake_table.frame, FontBakeCfg, .program = &s_program, .pixels = 32u, .tag = tag, .pen = pen,
                      .code = code, .stroke = stroke, .share = share, .glyph_out = &s_frame_glyph, .cover_out = s_frame,
                      .room = s_room, .room_bytes = room_bytes);
}
static unsigned int frame_of(unsigned int code, const char *tag, unsigned int stroke, unsigned int share)
{
    return frame_drawn(code, tag, stroke, share, 100u, EMBED_SIZEOF(s_room));
}

void test_a_bake_keeps_a_record_for_each_character(void)
{
    TEST_ASSERT_EQUAL_UINT(FONT_READ, bake_whole("", 1ULL << 20u));
    TEST_ASSERT_EQUAL_UINT(2u, s_sheet.glyphs);
    TEST_ASSERT_EQUAL_UINT(32u, s_sheet.height);
    TEST_ASSERT_EQUAL_UINT(16u, s_sheet.column);
    TEST_ASSERT_EQUAL_UINT(26u, s_sheet.baseline);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_E, s_sheet.step);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_S, s_sheet.line);
    FontSheetGlyph glyph;
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x5341u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(2u, glyph.width);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_NONE, glyph.step);
    TEST_ASSERT_EQUAL_UINT(0u, glyph.joins);
    TEST_ASSERT_EQUAL_UINT(2u, glyph.pieces);
    TEST_ASSERT_EQUAL_INT(
        0, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x41u, .glyph = &glyph));
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
    TEST_ASSERT_NULL(s_sheet.cell);
}

void test_a_bake_keeps_the_kern_pairs_in_pixels(void)
{
    TEST_ASSERT_EQUAL_UINT(FONT_READ, bake_whole("", 1ULL << 20u));
    TEST_ASSERT_EQUAL_INT(-2,
                          EMBED_CALL(font_sheet.kern, FontSheetCfg, .sheet = &s_sheet, .code = 0x41u, .right = 0x56u));
    TEST_ASSERT_EQUAL_INT(0,
                          EMBED_CALL(font_sheet.kern, FontSheetCfg, .sheet = &s_sheet, .code = 0x56u, .right = 0x41u));
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
}

void test_a_layer_gives_its_forms_its_orders_and_its_step(void)
{
    TEST_ASSERT_EQUAL_UINT(FONT_READ, bake_whole("ja-JP", 1ULL << 20u));
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_S, s_sheet.step);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_W, s_sheet.line);
    FontSheetGlyph glyph;
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x5341u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT8(2u, glyph.piece[0]);
    TEST_ASSERT_EQUAL_UINT8(1u, glyph.piece[1]);
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x69u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(1u, glyph.pieces);
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, bake_whole("xx-XX", 1ULL << 20u));
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_E, s_sheet.step);
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x69u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(2u, glyph.pieces);
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
}

void test_a_frame_draws_the_strokes_before_it_and_part_of_its_own(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    // the base order of ten: the bar, then the stem
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", 0u, 0u));
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(14u * 32u) + 8u]);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", 0u, 500u));
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(14u * 32u) + 8u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(14u * 32u) + 24u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(24u * 32u) + 16u]);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", 1u, 0u));
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(14u * 32u) + 24u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(24u * 32u) + 16u]);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", 1u, 1000u));
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(24u * 32u) + 16u]);
    // the order of the layer: the stem, then the bar
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "ja-JP", 0u, 1000u));
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(24u * 32u) + 16u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(14u * 32u) + 8u]);
    TEST_ASSERT_EQUAL_UINT(FONT_NAME_UNKNOWN, frame_of(0x41u, "", 0u, 0u));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, frame_of(0x5341u, "", 0u, 1001u));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, frame_drawn(0x5341u, "", 0u, 0u, 0u, EMBED_SIZEOF(s_room)));
    const unsigned long long needed =
        EMBED_CALL(font_bake_table.frame_bytes, FontBakeCfg, .program = &s_program, .pixels = 32u);
    TEST_ASSERT_EQUAL_UINT(FONT_NO_CELL, frame_drawn(0x5341u, "", 0u, 0u, 100u, needed - 1ULL));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_drawn(0x5341u, "", 0u, 0u, 100u, needed));
}

// the pixels of s_frame with at least half their cover, and the pixels with all of it
static unsigned int frame_covered(unsigned char least)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_frame); at += 1u)
    {
        count += (s_frame[at] >= least) ? 1u : 0u;
    }
    return count;
}

void test_a_whole_stroke_with_an_outline_fills_its_exact_shape_and_a_part_draws_its_pen(void)
{
    unsigned int line = 0u;
    // a square of 16 pixels at 32 pixels, its corners sharp, on a stroke of a thin pen
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           read_text("font a\nem 1000\nbaseline 1000\ncategory wide U+4E00..U+9FFF\nwidth 2\nend\n"
                                     "glyph box U+53E3\nline 250 500 750 500 w 10\nedge line 250 250 750 250\n"
                                     "edge line 750 250 750 750\nedge line 750 750 250 750\n"
                                     "edge line 250 750 250 250\nend\n",
                                     &line));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_frame, .val = 0, .bytes = EMBED_SIZEOF(s_frame));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x53e3u, "", FONT_PROGRAM_STROKES, 0u));
    TEST_ASSERT_UINT_WITHIN(16u, 256u, frame_covered(128u));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(196u, frame_covered(255u));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_frame, .val = 0, .bytes = EMBED_SIZEOF(s_frame));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x53e3u, "", 0u, 500u));
    TEST_ASSERT_LESS_THAN_UINT(16u, frame_covered(128u));
}

void test_the_edge_of_one_outline_inside_another_leaves_no_seam(void)
{
    unsigned int line = 0u;
    // the square of 16 pixels, and a bar whose left edge runs through the centers of column 16 inside the square
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           read_text("font a\nem 1000\nbaseline 1000\ncategory wide U+4E00..U+9FFF\nwidth 2\nend\n"
                                     "glyph box U+53E3\nline 250 500 750 500 w 10\nedge line 250 250 750 250\n"
                                     "edge line 750 250 750 750\nedge line 750 750 250 750\n"
                                     "edge line 250 750 250 250\nline 516 500 875 500 w 10\n"
                                     "edge line 516 375 875 375\nedge line 875 375 875 625\n"
                                     "edge line 875 625 516 625\nedge line 516 625 516 375\nend\n",
                                     &line));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_frame, .val = 0, .bytes = EMBED_SIZEOF(s_frame));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x53e3u, "", FONT_PROGRAM_STROKES, 0u));
    for (unsigned int row = 9u; row < 23u; row += 1u)
    {
        for (unsigned int column = 9u; column < 23u; column += 1u)
        {
            TEST_ASSERT_EQUAL_UINT8(255u, s_frame[(row * 32u) + column]);
        }
    }
    // the bar past the square
    TEST_ASSERT_EQUAL_UINT8(255u, s_frame[(16u * 32u) + 26u]);
}

void test_a_frame_past_the_last_stroke_draws_the_whole_glyph(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    static unsigned char s_last[EMBED_SIZEOF(s_frame)];
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", 1u, 1000u));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_last, .src = s_frame, .bytes = EMBED_SIZEOF(s_frame));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", FONT_PROGRAM_STROKES, 0u));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_last, s_frame, EMBED_SIZEOF(s_frame));
    // the cross of ten, two columns wide: its bar at row 14, its stem at column 16, and nothing at the corner
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(14u * 32u) + 8u]);
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(24u * 32u) + 16u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(30u * 32u) + 1u]);
}

void test_pieces_that_the_order_joins_sweep_as_one_stroke(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nglyph l U+6C\nline 100 200 100 600\nline 100 600 400 600\n"
                                                "order 1+2\nend\n",
                                                &line));
    // the two pieces are 400 and 300 units long: half of 700 is 350 units along the first, and the second has not
    // begun. The glyph is one column wide, 16 pixels a row
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x6Cu, "", 0u, 500u));
    TEST_ASSERT_EQUAL_UINT(2u, s_frame_glyph.pieces);
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(15u * 16u) + 3u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(19u * 16u) + 10u]);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x6Cu, "", 0u, 1000u));
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(19u * 16u) + 10u]);
}

void test_each_neighbor_moves_one_cell_and_none_moves_nothing(void)
{
    static const int s_across[FONT_DIRECTIONS] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int s_down[FONT_DIRECTIONS] = {-1, -1, 0, 1, 1, 1, 0, -1};
    int across = 9;
    int down = 9;
    for (unsigned int direction = 0u; direction < FONT_DIRECTIONS; direction += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(font_sheet.move, FontSheetCfg, .direction = direction,
                                            .across_out = &across, .down_out = &down));
        TEST_ASSERT_EQUAL_INT(s_across[direction], across);
        TEST_ASSERT_EQUAL_INT(s_down[direction], down);
    }
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(font_sheet.move, FontSheetCfg, .direction = FONT_DIRECTION_NONE,
                                        .across_out = &across, .down_out = &down));
    TEST_ASSERT_EQUAL_INT(0, across);
    TEST_ASSERT_EQUAL_INT(0, down);
}

void test_a_component_that_a_rule_puts_last_goes_last_in_the_order(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nglyph dot\ndot 0 0\nend\nglyph j U+6A\nuse dot 0 0\n"
                                                "line 0 0 0 9\nline 0 9 5 9\nend\nrule last j\nrule last dot\n",
                                                &line));
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &s_program, .pixels = 16u,
                                      .budget = 1ULL << 20u, .owner = g_checks_owner, .sheet_out = &s_sheet));
    FontSheetGlyph glyph;
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x6Au, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(3u, glyph.pieces);
    TEST_ASSERT_EQUAL_UINT8(2u, glyph.piece[0]);
    TEST_ASSERT_EQUAL_UINT8(3u, glyph.piece[1]);
    TEST_ASSERT_EQUAL_UINT8(1u, glyph.piece[2]);
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
}

void test_a_bake_past_its_budget_or_its_size_is_refused(void)
{
    TEST_ASSERT_EQUAL_UINT(FONT_BUDGET, bake_whole("", 64ULL));
    TEST_ASSERT_NULL(s_sheet.cell);
    TEST_ASSERT_EQUAL_UINT(FONT_PIXELS,
                           EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &s_program, .pixels = 3u,
                                      .budget = 1ULL << 20u, .owner = g_checks_owner, .sheet_out = &s_sheet));
}

void test_components_with_no_stroke_take_no_time_in_a_frame(void)
{
    // seven glyphs with no stroke, each of 60 of the one before it, and a glyph with one dot over them
    static char s_text[1u << 14u];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_put(&line, "font a\nglyph g0\nend\n");
    for (unsigned int glyph = 1u; glyph <= 7u; glyph += 1u)
    {
        mmgr_line_put(&line, "glyph g");
        mmgr_line_decimal(&line, glyph, 1u);
        mmgr_line_put(&line, (glyph == 7u) ? " U+0041\n" : "\n");
        for (unsigned int use = 0u; use < 60u; use += 1u)
        {
            mmgr_line_put(&line, "use g");
            mmgr_line_decimal(&line, glyph - 1u, 1u);
            mmgr_line_put(&line, " 0 0\n");
        }
        mmgr_line_put(&line, (glyph == 7u) ? "dot 300 300\nend\n" : "end\n");
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    unsigned int at = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_text, &at));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of('A', "", 0u, 1000u));
    TEST_ASSERT_EQUAL_UINT(1u, s_frame_glyph.pieces);
    // the dot is in the frame
    TEST_ASSERT_TRUE(EMBED_CALL(memor.run, MemoriaCfg, .src = s_frame, .val = 0u, .bytes = EMBED_SIZEOF(s_frame)) <
                     EMBED_SIZEOF(s_frame));
}

void test_strokes_past_the_bound_of_a_glyph_are_refused(void)
{
    static char s_many[4096];
    VerbaLinea text = {s_many, EMBED_SIZEOF(s_many), 0ULL};
    mmgr_line_put(&text, "font a\nglyph x\n");
    for (unsigned int stroke = 0u; stroke <= FONT_PROGRAM_STROKES; stroke += 1u)
    {
        mmgr_line_put(&text, "dot 0 0\n");
    }
    mmgr_line_put(&text, "end\n");
    (void)mmgr_line_finish(&text);
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_STROKES_MANY, read_text(s_many, &line));
    TEST_ASSERT_EQUAL_UINT(3u + FONT_PROGRAM_STROKES, line);
}

void test_each_statement_out_of_its_form_is_refused_at_its_line(void)
{
    static const struct
    {
        const char *text;
        unsigned int answer;
        unsigned int line;
    } s_refused[] = {
        {"", FONT_NO_HEAD, 0u},
        {"; a remark alone\n", FONT_NO_HEAD, 1u},
        {"font a b\n", FONT_WORDS, 1u},
        {"font \"a\n", FONT_WORDS, 1u},
        {"font a-name-past-the-bound-of-thirty-two-bytes\n", FONT_TEXT_LONG, 1u},
        {"font a\nfont b\n", FONT_TWICE, 2u},
        {"font a\nem 1000 2\n", FONT_WORDS, 2u},
        {"font a\nem \"\"\n", FONT_NUMBER, 2u},
        {"font a\nem -\n", FONT_NUMBER, 2u},
        {"font a\nem 1234567890\n", FONT_NUMBER, 2u},
        {"font a\nbaseline 900\nem 800\n", FONT_RANGE, 3u},
        {"font a\ncompose latin\n", FONT_UNKNOWN, 2u},
        {"font a\nglyph 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24\n", FONT_WORDS, 2u},
        {"font a\nkern U+41 U+42\n", FONT_WORDS, 2u},
        {"font a\nkern U+0 U+42 1\n", FONT_RANGE, 2u},
        {"font a\nkern X+41 U+42 1\n", FONT_NUMBER, 2u},
        {"font a\nkern U-41 U+42 1\n", FONT_NUMBER, 2u},
        {"font a\nkern U+ U+42 1\n", FONT_NUMBER, 2u},
        {"font a\nkern U+1234567 U+42 1\n", FONT_NUMBER, 2u},
        {"font a\nkern U+4G U+42 1\n", FONT_NUMBER, 2u},
        {"font a\nkern U+41 U+4G 1\n", FONT_NUMBER, 2u},
        {"font a\nkern U+41 U+42 x\n", FONT_NUMBER, 2u},
        {"font a\nkern U+41 U+42 1\nkern U+41 U+42 2\n", FONT_TWICE, 0u},
        {"font a\ncategory\n", FONT_WORDS, 2u},
        {"font a\ncategory \"\"\n", FONT_UNKNOWN, 2u},
        {"font a\ncategory a-name-past-the-bound-of-thirty-two-bytes\n", FONT_TEXT_LONG, 2u},
        {"font a\ncategory a U+42..U+41\nend\n", FONT_RANGE, 2u},
        {"font a\ncategory a U+41..X\nend\n", FONT_NUMBER, 2u},
        {"font a\ncategory a U+41..U+42 x\nend\n", FONT_NUMBER, 2u},
        {"font a\ncategory a\nspin 1\nend\n", FONT_UNKNOWN, 3u},
        {"font a\ncategory a\njoins\nend\n", FONT_WORDS, 3u},
        {"font a\ncategory a\nwidth 1 2\nend\n", FONT_WORDS, 3u},
        {"font a\ncategory a\nwidth 3\nend\n", FONT_RANGE, 3u},
        {"font a\nglyph x\nline 0 0 1\nend\n", FONT_WORDS, 3u},
        {"font a\nglyph x\nline z 0 1 1\nend\n", FONT_NUMBER, 3u},
        {"font a\nglyph x\nline 0 0 1 z\nend\n", FONT_NUMBER, 3u},
        {"font a\nglyph x\nline 0 0 1 1 w\nend\n", FONT_WORDS, 3u},
        {"font a\nglyph x\nline 0 0 1 1 q 1\nend\n", FONT_WORDS, 3u},
        {"font a\nglyph x\nline 0 0 1 1 tip round\nend\n", FONT_UNKNOWN, 3u},
        {"font a\nglyph x\nline 0 0 1 1 w x\nend\n", FONT_NUMBER, 3u},
        {"font a\nglyph x\nline 0 0 1 1 w 1 99999\nend\n", FONT_RANGE, 3u},
        {"font a\nglyph x\ndot 0 0\nedge\nend\n", FONT_WORDS, 4u},
        {"font a\nglyph x\ndot 0 0\nedge line z 0 1 1\nend\n", FONT_NUMBER, 4u},
        {"font a\nglyph x\ndot 0 0\nedge line 0 0 1 z\nend\n", FONT_NUMBER, 4u},
        {"font a\nglyph\n", FONT_WORDS, 2u},
        {"font a\nglyph x U+41 z\n", FONT_WORDS, 2u},
        {"font a\nglyph x 41\nend\n", FONT_NUMBER, 2u},
        {"font a\nglyph x\nspin 1\nend\n", FONT_UNKNOWN, 3u},
        {"font a\nglyph x\nend now\n", FONT_BLOCK, 3u},
        {"font a\nglyph x\nuse y 0\nend\n", FONT_WORDS, 3u},
        {"font a\nglyph x\nuse y z 0\nend\n", FONT_NUMBER, 3u},
        {"font a\nglyph x\nuse y 0 z\nend\n", FONT_NUMBER, 3u},
        {"font a\nglyph x\nuse a-name-past-the-bound-of-thirty-two-bytes 0 0\nend\n", FONT_NAME_UNKNOWN, 3u},
        {"font a\nglyph x\ndot 0 0\norder\nend\n", FONT_WORDS, 4u},
        {"font a\nglyph x\ndot 0 0\norder z\nend\n", FONT_NUMBER, 4u},
        {"font a\nglyph x\ndot 0 0\norder 1+\nend\n", FONT_NUMBER, 4u},
        {"font a\nglyph x\ndot 0 0\norder 65\nend\n", FONT_RANGE, 4u},
        {"font a\nglyph x\ndot 0 0\nend\nlayer b\norder x\nend\n", FONT_WORDS, 6u},
        {"font a\nlayer\n", FONT_WORDS, 2u},
        {"font a\nlayer \"\"\n", FONT_UNKNOWN, 2u},
        {"font a\nlayer a_b\nend\n", FONT_UNKNOWN, 2u},
        {"font a\nlayer abcdefghijklmnopq\nend\n", FONT_TEXT_LONG, 2u},
        {"font a\nlayer b\nspin\nend\n", FONT_UNKNOWN, 3u},
        {"font a\nlayer b\nform\nend\nend\n", FONT_WORDS, 3u},
        {"font a\nglyph x\nend\nlayer b\nform x\nend\nform x\nend\nend\n", FONT_TWICE, 7u},
        {"font a\nforms U+41 - - -\n", FONT_WORDS, 2u},
        {"font a\nforms x - - - -\n", FONT_NUMBER, 2u},
        {"font a\nforms U+41 - - - x\n", FONT_NUMBER, 2u},
        {"font a\nforms U+41 - - - -\n", FONT_NAME_UNKNOWN, 0u},
        {"font a\nglyph x U+41\nend\nforms U+41 - U+42 - -\n", FONT_NAME_UNKNOWN, 0u},
        {"font a\nrule last\n", FONT_WORDS, 2u},
        {"font a\nrule first x\n", FONT_WORDS, 2u},
        {"font a\nrule last x\n", FONT_NAME_UNKNOWN, 2u},
        {"font a\nstep e\n", FONT_WORDS, 2u},
        {"font a\nstep up e\n", FONT_UNKNOWN, 2u},
        {"font a\nstep e up\n", FONT_UNKNOWN, 2u},
        {"font a\ninput\n", FONT_WORDS, 2u},
        {"font a\ninput a b c\n", FONT_WORDS, 2u},
        {"font a\ninput A\nend\n", FONT_UNKNOWN, 2u},
        {"font a\ninput \"\"\nend\n", FONT_UNKNOWN, 2u},
        {"font a\ninput a b_c\nend\n", FONT_UNKNOWN, 2u},
        {"font a\ninput a-name-past-the-bound-of-thirty-two-bytes\nend\n", FONT_TEXT_LONG, 2u},
        {"font a\ninput a abcdefghijklmnopq\nend\n", FONT_TEXT_LONG, 2u},
        {"font a\ninput a\nend\ninput a\nend\n", FONT_TWICE, 4u},
        {"font a\ninput a\n", FONT_BLOCK, 2u},
        {"font a\ninput a\nspin\nend\n", FONT_UNKNOWN, 3u},
        {"font a\ninput a\ncompose\nend\n", FONT_WORDS, 3u},
        {"font a\ninput a\ncompose latin\nend\n", FONT_UNKNOWN, 3u},
        {"font a\ninput a\nkey k\nend\n", FONT_WORDS, 3u},
        {"font a\ninput a\nkey k U+41 U+42 U+43 U+44 U+45\nend\n", FONT_WORDS, 3u},
        {"font a\ninput a\nkey \"k k\" U+41\nend\n", FONT_UNKNOWN, 3u},
        {"font a\ninput a\nkey abcdefgh U+41\nend\n", FONT_TEXT_LONG, 3u},
        {"font a\ninput a\nkey k x\nend\n", FONT_NUMBER, 3u},
        {"font a\ninput a\nkey k U+41\nkey k U+42\nend\n", FONT_TWICE, 0u},
        {"font a\ninput a\npair U+41 U+42\nend\n", FONT_WORDS, 3u},
        {"font a\ninput a\npair x U+42 U+43\nend\n", FONT_NUMBER, 3u},
        {"font a\ninput a\npair U+41 x U+43\nend\n", FONT_NUMBER, 3u},
        {"font a\ninput a\npair U+41 U+42 x\nend\n", FONT_NUMBER, 3u},
        {"font a\ninput a\npair U+41 U+42 U+43\npair U+41 U+42 U+44\nend\n", FONT_TWICE, 0u},
    };
    for (unsigned int at = 0u; at < (sizeof(s_refused) / sizeof(s_refused[0])); at += 1u)
    {
        unsigned int line = 99u;
        TEST_ASSERT_EQUAL_UINT_MESSAGE(s_refused[at].answer, read_text(s_refused[at].text, &line), s_refused[at].text);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(s_refused[at].line, line, s_refused[at].text);
        TEST_ASSERT_NULL(s_program.cell);
    }
}

void test_an_input_keeps_its_keys_and_its_pairs_in_order(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font \"a b\"\n"
                                                "input hangul ko-KR\n"
                                                "compose hangul\n"
                                                "key k U+314F\n"
                                                "key K U+3151 U+3152\n"
                                                "pair U+3157 U+3150 U+3159\n"
                                                "pair U+3157 U+314F U+3158\n"
                                                "pair U+3131 U+3145 U+3133\n"
                                                "end\n"
                                                "input plain\n"
                                                "key z U+7A\n"
                                                "end\n",
                                                &line));
    TEST_ASSERT_EQUAL_STRING("a b", s_program.name);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.inputs);
    TEST_ASSERT_EQUAL_UINT(3u, s_program.keys);
    TEST_ASSERT_EQUAL_UINT(3u, s_program.pairs);
    const FontInput *const hangul = &s_program.input[0];
    TEST_ASSERT_EQUAL_STRING("hangul", hangul->name);
    TEST_ASSERT_EQUAL_STRING("ko-KR", hangul->tag);
    TEST_ASSERT_EQUAL_INT(1, hangul->hangul);
    TEST_ASSERT_EQUAL_UINT(2u, hangul->keys);
    TEST_ASSERT_EQUAL_UINT(3u, hangul->pairs);
    // the keys go by their bytes, and the pairs by their two signs
    TEST_ASSERT_EQUAL_STRING("K", s_program.key[hangul->key_first].keys);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.key[hangul->key_first].codes);
    TEST_ASSERT_EQUAL_UINT(0x3152u, s_program.key[hangul->key_first].code[1]);
    TEST_ASSERT_EQUAL_STRING("k", s_program.key[hangul->key_first + 1u].keys);
    TEST_ASSERT_EQUAL_UINT(0x3133u, s_program.pair[hangul->pair_first].joined);
    TEST_ASSERT_EQUAL_UINT(0x3158u, s_program.pair[hangul->pair_first + 1u].joined);
    TEST_ASSERT_EQUAL_UINT(0x3159u, s_program.pair[hangul->pair_first + 2u].joined);
    const FontInput *const plain = &s_program.input[1];
    TEST_ASSERT_EQUAL_STRING("", plain->tag);
    TEST_ASSERT_EQUAL_INT(0, plain->hangul);
    TEST_ASSERT_EQUAL_UINT(1u, plain->keys);
    TEST_ASSERT_EQUAL_UINT(0u, plain->pairs);
    TEST_ASSERT_EQUAL_UINT(1u, s_program.key[plain->key_first].input);
    TEST_ASSERT_EQUAL_UINT(0x7Au, s_program.key[plain->key_first].code[0]);
}

void test_a_letter_keeps_its_forms_and_the_kern_pairs_go_in_order(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\n"
                                                "glyph ba U+628\nend\n"
                                                "glyph alone U+FE8F\nend\n"
                                                "forms U+628 U+FE8F - - -\n"
                                                "kern U+41 U+56 -60\n"
                                                "kern U+41 U+42 5\n"
                                                "category one U+41..U+43\nend\n",
                                                &line));
    TEST_ASSERT_EQUAL_UINT(1u, s_program.forms_count);
    TEST_ASSERT_EQUAL_UINT(0x628u, s_program.forms[0].code);
    TEST_ASSERT_EQUAL_UINT(0xFE8Fu, s_program.forms[0].form[0]);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.forms[0].form[3]);
    TEST_ASSERT_EQUAL_UINT(0x42u, s_program.kern[0].right);
    TEST_ASSERT_EQUAL_INT(-60, s_program.kern[1].units);
    // a character before each range, one in it, and one past it
    TEST_ASSERT_NULL(font_program_category(&s_program, 0x40u));
    TEST_ASSERT_EQUAL_PTR(&s_program.category[0], font_program_category(&s_program, 0x43u));
    TEST_ASSERT_NULL(font_program_category(&s_program, 0x44u));
}

void test_components_past_their_depth_or_past_the_strokes_are_refused(void)
{
    static char s_deep[4096];
    VerbaLinea text = {s_deep, EMBED_SIZEOF(s_deep), 0ULL};
    mmgr_line_put(&text, "font a\nglyph g0\ndot 0 0\nend\n");
    for (unsigned int glyph = 1u; glyph <= (FONT_PROGRAM_DEPTH + 1u); glyph += 1u)
    {
        mmgr_line_put(&text, "glyph g");
        mmgr_line_decimal(&text, glyph, 1u);
        mmgr_line_put(&text, "\nuse g");
        mmgr_line_decimal(&text, glyph - 1u, 1u);
        mmgr_line_put(&text, " 0 0\nend\n");
    }
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&text));
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_DEEP, read_text(s_deep, &line));
    TEST_ASSERT_EQUAL_UINT(6u + (3u * FONT_PROGRAM_DEPTH), line);
    // a glyph of more than half the strokes, two times in another
    text = (VerbaLinea){s_deep, EMBED_SIZEOF(s_deep), 0ULL};
    mmgr_line_put(&text, "font a\nglyph half\n");
    for (unsigned int stroke = 0u; stroke <= (FONT_PROGRAM_STROKES / 2u); stroke += 1u)
    {
        mmgr_line_put(&text, "dot 0 0\n");
    }
    mmgr_line_put(&text, "end\nglyph whole\nuse half 0 0\nuse half 0 0\nend\n");
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&text));
    TEST_ASSERT_EQUAL_UINT(FONT_STROKES_MANY, read_text(s_deep, &line));
    TEST_ASSERT_EQUAL_UINT(7u + (FONT_PROGRAM_STROKES / 2u), line);
    // an order of more pieces than a glyph can have strokes
    text = (VerbaLinea){s_deep, EMBED_SIZEOF(s_deep), 0ULL};
    mmgr_line_put(&text, "font a\nglyph x\ndot 0 0\norder 1");
    for (unsigned int piece = 0u; piece < FONT_PROGRAM_STROKES; piece += 1u)
    {
        mmgr_line_put(&text, "+1");
    }
    mmgr_line_put(&text, "\nend\n");
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&text));
    TEST_ASSERT_EQUAL_UINT(FONT_STROKES_MANY, read_text(s_deep, &line));
    TEST_ASSERT_EQUAL_UINT(4u, line);
    // a statement of more bytes than any
    text = (VerbaLinea){s_deep, EMBED_SIZEOF(s_deep), 0ULL};
    mmgr_line_put(&text, "font a\n;");
    for (unsigned int byte = 0u; byte < FONT_PROGRAM_STATEMENT; byte += 1u)
    {
        mmgr_line_ch(&text, ' ');
    }
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&text));
    TEST_ASSERT_EQUAL_UINT(FONT_TEXT_LONG, read_text(s_deep, &line));
    TEST_ASSERT_EQUAL_UINT(2u, line);
}

void test_bytes_that_are_no_text_and_a_full_pool_are_refused(void)
{
    static const char s_text[] = "font a\n";
    unsigned int line = 99u;
    FontProgramCfg read = {.text = s_text, .owner = g_checks_owner, .program_out = &s_program, .line_out = &line};
    read.size = FONT_PROGRAM_BYTES + 1ULL;
    TEST_ASSERT_EQUAL_UINT(FONT_TOO_LARGE, font_program.read(&read));
    // a size before the end of the text, and a text that ends before its size
    read.size = sizeof(s_text) - 2u;
    TEST_ASSERT_EQUAL_UINT(FONT_NOT_TEXT, font_program.read(&read));
    static const char s_ended[] = "font\0a\n";
    read.text = s_ended;
    read.size = sizeof(s_ended) - 1u;
    TEST_ASSERT_EQUAL_UINT(FONT_NOT_TEXT, font_program.read(&read));
    TEST_ASSERT_EQUAL_UINT(0u, line);
    read.text = s_text;
    read.size = sizeof(s_text) - 1u;
    cli_unity_pool_filled(g_checks_owner);
    const unsigned int full = font_program.read(&read);
    read.kept = 1;
    const unsigned int full_kept = font_program.read(&read);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_UINT(FONT_NO_CELL, full);
    TEST_ASSERT_EQUAL_UINT(FONT_NO_CELL, full_kept);
    TEST_ASSERT_NULL(s_program.cell);
    // a program that the caller keeps
    TEST_ASSERT_EQUAL_UINT(FONT_READ, font_program.read(&read));
    TEST_ASSERT_NOT_NULL(s_program.cell);
    TEST_ASSERT_EQUAL_STRING("a", s_program.name);
}

void test_a_category_is_a_chain_of_links_with_a_dot_between_two(void)
{
    static const char *const s_wrong[] = {"font a\ncategory a_b\nend\n", "font a\ncategory a..b\nend\n",
                                          "font a\ncategory a.\nend\n", "font a\ncategory .a\nend\n"};
    for (unsigned int at = 0u; at < (sizeof(s_wrong) / sizeof(s_wrong[0])); at += 1u)
    {
        unsigned int line = 0u;
        TEST_ASSERT_EQUAL_UINT_MESSAGE(FONT_UNKNOWN, read_text(s_wrong[at], &line), s_wrong[at]);
        TEST_ASSERT_EQUAL_UINT(2u, line);
    }
    // each fact that a category has itself stays, and the rest come from above. Its ranges are more than its names
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           read_text("font a\n  \ncategory m\nwidth 2\nonto w\nend\n"
                                     "category m.n U+41 U+43 U+45 U+47 U+49 U+4B U+4D U+4F U+51 U+53\nonto e\nend\n"
                                     "category m.n.o U+61 U+63 U+65 U+67 U+69 U+6B U+6D U+6F U+71 U+73  \nend\n",
                                     &line));
    const FontCategory *const category = font_program_category(&s_program, 0x63u);
    TEST_ASSERT_NOT_NULL(category);
    TEST_ASSERT_EQUAL_UINT(2u, category->width);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_E, category->onto);
    TEST_ASSERT_EQUAL_UINT(20u, s_program.ranges);
}

void test_an_order_names_each_stroke_one_time(void)
{
    static const char *const s_wrong[] = {"1 3", "1 1", "1", "1 2 2"};
    for (unsigned int at = 0u; at < (sizeof(s_wrong) / sizeof(s_wrong[0])); at += 1u)
    {
        char text[128];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&line, "font a\nglyph x\ndot 0 0\ndot 9 9\norder ");
        mmgr_line_put(&line, s_wrong[at]);
        mmgr_line_put(&line, "\nend\n");
        TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
        unsigned int number = 0u;
        TEST_ASSERT_EQUAL_UINT_MESSAGE(FONT_ORDER, read_text(text, &number), s_wrong[at]);
        TEST_ASSERT_EQUAL_UINT(2u, number);
    }
}

void test_two_layers_have_their_own_tags_and_forms(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\nlayer ja\nend\nlayer ko\nend\nlayer ja\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(6u, line);
    // A layer comes before the glyphs here, and its order stays over the order of the base. Each of its two forms has
    // one stroke
    TEST_ASSERT_EQUAL_UINT(
        FONT_READ, read_text("font a\nlayer ja-JP\norder z 2 1\nform x\ndot 1 1\nend\nform y\ndot 2 2\nend\nend\n"
                             "layer ja-KR\nend\n"
                             "glyph x U+41\ndot 0 0\ndot 3 3\nend\nglyph y U+42\ndot 0 0\ndot 3 3\nend\n"
                             "glyph z U+43\ndot 0 0\ndot 3 3\norder 1 2\nend\n"
                             "kern U+41 U+42 100\nkern U+41 U+41 200\nkern U+41 U+43 300\nkern U+43 U+41 400\n",
                             &line));
    static const struct
    {
        const char *tag;
        unsigned int pieces;
        unsigned char first;
    } s_tags[] = {{"ja-JP", 1u, 2u}, {"ja-KR", 2u, 1u},    {"ja", 2u, 1u},
                  {"en-US", 2u, 1u}, {EMBED_NULL, 2u, 1u}, {"a-tag-past-the-bound", 2u, 1u}};
    for (unsigned int at = 0u; at < (sizeof(s_tags) / sizeof(s_tags[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(FONT_READ, font_bake(&(FontBakeCfg){.program = &s_program,
                                                                   .pixels = 20u,
                                                                   .tag = s_tags[at].tag,
                                                                   .budget = 1ULL << 20u,
                                                                   .owner = g_checks_owner,
                                                                   .sheet_out = &s_sheet}));
        FontSheetGlyph glyph;
        for (unsigned int code = 0x41u; code <= 0x43u; code += 1u)
        {
            TEST_ASSERT_EQUAL_INT(1,
                                  font_sheet_glyph(&(FontSheetCfg){.sheet = &s_sheet, .code = code, .glyph = &glyph}));
            TEST_ASSERT_EQUAL_UINT(code, glyph.code);
            TEST_ASSERT_EQUAL_UINT((code == 0x43u) ? 2u : s_tags[at].pieces, glyph.pieces);
        }
        TEST_ASSERT_EQUAL_UINT8(s_tags[at].first, glyph.piece[0]);
        TEST_ASSERT_EQUAL_INT(0, font_sheet_glyph(&(FontSheetCfg){.sheet = &s_sheet, .code = 0x44u, .glyph = &glyph}));
        static const unsigned int s_pairs[6][2] = {{0x41u, 0x41u}, {0x41u, 0x42u}, {0x41u, 0x43u},
                                                   {0x43u, 0x41u}, {0x42u, 0x41u}, {0x43u, 0x42u}};
        static const int s_kerns[6] = {4, 2, 6, 8, 0, 0};
        for (unsigned int pair = 0u; pair < 6u; pair += 1u)
        {
            TEST_ASSERT_EQUAL_INT(s_kerns[pair],
                                  font_sheet_kern(&(FontSheetCfg){
                                      .sheet = &s_sheet, .code = s_pairs[pair][0], .right = s_pairs[pair][1]}));
        }
        font_sheet_release(&(FontSheetCfg){.sheet_out = &s_sheet});
        // a sheet given back has no glyph and no kern pair
        TEST_ASSERT_EQUAL_INT(0, font_sheet_glyph(&(FontSheetCfg){.sheet = &s_sheet, .code = 0x41u, .glyph = &glyph}));
        TEST_ASSERT_EQUAL_INT(0, font_sheet_kern(&(FontSheetCfg){.sheet = &s_sheet, .code = 0x41u, .right = 0x41u}));
        font_sheet_release(&(FontSheetCfg){.sheet_out = &s_sheet});
    }
}

void test_a_bake_and_a_frame_out_of_their_ranges_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nglyph x U+41\ndot 500 500\nend\n", &line));
    static const unsigned int s_pixels[2] = {FONT_PROGRAM_PIXELS_MIN - 1u, FONT_PROGRAM_PIXELS_MAX + 1u};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        FontBakeCfg bake = {.program = &s_program,
                            .pixels = s_pixels[at],
                            .pen = 100u,
                            .code = 0x41u,
                            .share = 1u,
                            .budget = 1ULL << 20u,
                            .owner = g_checks_owner,
                            .sheet_out = &s_sheet,
                            .glyph_out = &s_frame_glyph,
                            .cover_out = s_frame,
                            .room = s_room,
                            .room_bytes = EMBED_SIZEOF(s_room)};
        TEST_ASSERT_EQUAL_UINT64(0ULL, font_bake_bytes(&bake));
        TEST_ASSERT_EQUAL_UINT64(0ULL, font_bake_frame_bytes(&bake));
        TEST_ASSERT_EQUAL_UINT(FONT_PIXELS, font_bake(&bake));
        TEST_ASSERT_EQUAL_UINT(FONT_PIXELS, font_bake_frame(&bake));
        bake.pixels = 16u;
        bake.room = EMBED_NULL;
        TEST_ASSERT_EQUAL_UINT(FONT_NO_CELL, font_bake_frame(&bake));
    }
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE,
                           frame_drawn(0x41u, "", 0u, 1000u, FONT_PROGRAM_PEN_MIN - 1u, EMBED_SIZEOF(s_room)));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE,
                           frame_drawn(0x41u, "", 0u, 1000u, FONT_PROGRAM_PEN_MAX + 1u, EMBED_SIZEOF(s_room)));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, frame_drawn(0x41u, "", 0u, 1001u, 100u, EMBED_SIZEOF(s_room)));
    TEST_ASSERT_EQUAL_UINT(FONT_NAME_UNKNOWN, frame_of(0x42u, "", 0u, 1000u));
    // a pool with no room gives no sheet, and a program with no character needs none
    const FontBakeCfg bake = {
        .program = &s_program, .pixels = 16u, .budget = 1ULL << 20u, .owner = g_checks_owner, .sheet_out = &s_sheet};
    cli_unity_pool_filled(g_checks_owner);
    const unsigned int full = font_bake(&bake);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_UINT(FONT_NO_CELL, full);
    TEST_ASSERT_NULL(s_sheet.cell);
    font_program_release(&(FontProgramCfg){.program = &s_program});
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, font_bake(&bake));
    TEST_ASSERT_NULL(s_sheet.cell);
    TEST_ASSERT_EQUAL_UINT(0u, s_sheet.glyphs);
}

void test_curves_components_and_points_draw_where_they_are(void)
{
    unsigned int line = 0u;
    // An arch of a quadratic curve, one of a cubic curve, each as a stroke, and then as the edges of an outline. Then a
    // component at half its size, and a stroke of no length with a hook before a line
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nem 1000\nbaseline 1000\n"
                                                "glyph q U+41\nquad 100 800 250 200 400 800 w 60 tip sweep\nend\n"
                                                "glyph c U+42\ncubic 100 800 100 350 400 350 400 800 w 60\nend\n"
                                                "glyph o U+43\nline 100 800 400 800 w 10\nedge quad 100 800 250 200 "
                                                "400 800\nedge line 400 800 100 800\nend\n"
                                                "glyph p U+44\nline 100 800 400 800 w 10\nedge cubic 100 800 100 350 "
                                                "400 350 400 800\nedge line 400 800 100 800\nend\n"
                                                "glyph d U+45\nuse o 200 100 50\nline 50 950 50 950 w 20 tip "
                                                "hook\nline 50 950 450 950 w 60\norder 1 2+3\nend\n",
                                                &line));
    static const struct
    {
        unsigned int code;
        unsigned int row;
        unsigned int column;
        int inked;
    } s_places[] = {{0x41u, 16u, 8u, 1},  {0x41u, 24u, 8u, 0}, {0x42u, 14u, 8u, 1}, {0x42u, 24u, 8u, 0},
                    {0x43u, 22u, 8u, 1},  {0x43u, 12u, 8u, 0}, {0x44u, 20u, 8u, 1}, {0x44u, 10u, 8u, 0},
                    {0x45u, 14u, 10u, 1}, {0x45u, 22u, 2u, 0}, {0x45u, 30u, 10u, 1}};
    for (unsigned int at = 0u; at < (sizeof(s_places) / sizeof(s_places[0])); at += 1u)
    {
        char place[32];
        VerbaLinea text = {place, EMBED_SIZEOF(place), 0ULL};
        mmgr_line_decimal(&text, at, 1u);
        (void)mmgr_line_finish(&text);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_frame, .val = 0, .bytes = EMBED_SIZEOF(s_frame));
        TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(s_places[at].code, "", FONT_PROGRAM_STROKES, 0u));
        const unsigned char pixel = s_frame[(s_places[at].row * 16u) + s_places[at].column];
        TEST_ASSERT_TRUE_MESSAGE((s_places[at].inked != 0) ? (pixel > 200u) : (pixel < 50u), place);
    }
    // the group of the two strokes: its first has no length, and its second has half of its own
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_frame, .val = 0, .bytes = EMBED_SIZEOF(s_frame));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x45u, "", 1u, 500u));
    TEST_ASSERT_TRUE(s_frame[(30u * 16u) + 5u] > 200u);
    TEST_ASSERT_TRUE(s_frame[(30u * 16u) + 13u] < 50u);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x45u, "", 1u, 0u));
    TEST_ASSERT_TRUE(s_frame[(30u * 16u) + 5u] < 50u);
}
