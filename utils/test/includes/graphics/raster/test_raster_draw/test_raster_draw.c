// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_raster_draw.c: the cases of what the code draws into a raster (includes/graphics/raster/includes_raster.c). Each case
// holds a picture to the definition of its call, one pixel at a time. A notch and an outline have one more rule. The turn or
// the mirror of a scene gives the turn or the mirror of its picture
#include "base/arith/arith.h"
#include "graphics/raster/raster.h"
#include "utils/test/support/suite.h"

#define SIDE 48
#define PIXELS ((unsigned int)(SIDE * SIDE))
#define TILE 5u
#define ROUNDS 300u
#define GROUND 0xff305070u

static Color s_out[SIDE * SIDE];
static Color s_was[SIDE * SIDE];
static Color s_first[SIDE * SIDE];
static unsigned char s_bytes[SIDE * SIDE];
static Raster s_raster;
static unsigned int s_seed;

static unsigned int next_of(unsigned int most)
{
    // the low bits of the state have short periods, and thus the answer takes the high ones
    s_seed = (s_seed * 1664525u) + 1013904223u;
    return (s_seed >> 8u) % most;
}

static Color color_of(void)
{
    static const unsigned int s_alphas[] = {0u, 1u, 128u, 254u, 255u};
    const unsigned int way = next_of(8u);
    return RGBA(next_of(256u), next_of(256u), next_of(256u), (way < 5u) ? s_alphas[way] : next_of(256u));
}

static Rect rect_of(void)
{
    return (Rect){(int)next_of(SIDE + 16u) - 12, (int)next_of(SIDE + 16u) - 12, (int)next_of(SIDE), (int)next_of(SIDE)};
}

// the raster with a pixel of its own at each place, its clip empty or a rectangle, and a copy of its pixels
static void scene_begun(int clipped)
{
    s_raster = (Raster){.width = SIDE, .height = SIDE, .pixels = s_out};
    if (clipped)
    {
        s_raster.clip = (Rect){(int)next_of(20u), (int)next_of(20u), (int)next_of(30u), (int)next_of(30u)};
    }
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        s_out[at] = 0xff000000u | (next_of(4096u) << 12u) | next_of(4096u);
        s_was[at] = s_out[at];
    }
}

static int in(Rect rect, int x, int y)
{
    return (x >= rect.x) && (x < (rect.x + rect.width)) && (y >= rect.y) && (y < (rect.y + rect.height));
}

// 1 where the frame can write the pixel at x, y
static int writes(int x, int y)
{
    return (s_raster.clip.width <= 0) || (s_raster.clip.height <= 0) || in(s_raster.clip, x, y);
}

static unsigned int channel_of(unsigned int ground, unsigned int color, unsigned int share)
{
    return ((color * share) + (ground * (255u - share)) + 127u) / 255u;
}

static Color blend_of(Color ground, Color color, unsigned int share)
{
    return RGBA(channel_of(RED_OF(ground), RED_OF(color), share), channel_of(GREEN_OF(ground), GREEN_OF(color), share),
                channel_of(BLUE_OF(ground), BLUE_OF(color), share), 255u);
}

// the share `one` of the share `other`, both of 255
static unsigned int share_of(unsigned int one, unsigned int other)
{
    return ((one * other) + 127u) / 255u;
}

// the share of the pixel at x, y inside `rect` with its corners round by `radius`, by the shares of an arc
static unsigned int corner_of(Rect rect, unsigned int radius, int x, int y)
{
    const int side = (int)radius;
    const int left = rect.x + side;
    const int right = rect.x + rect.width - side;
    const int top = rect.y + side;
    const int foot = rect.y + rect.height - side;
    const int across = (x < left) ? (left - x - 1) : ((x >= right) ? (x - right) : -1);
    const int down = (y < top) ? (top - y - 1) : ((y >= foot) ? (y - foot) : -1);
    return ((across < 0) || (down < 0))
               ? 255u
               : raster_arc_cover(&(RasterReachCfg){.reach = radius, .across = (unsigned int)across, .down = (unsigned int)down});
}

// the pixel at x, y is what it was with `color` over it by `share`, or what it was where the share is 0
static void pixel_is(int x, int y, Color color, unsigned int share)
{
    const Color was = s_was[(y * SIDE) + x];
    TEST_ASSERT_EQUAL_HEX32((share == 0u) ? was : blend_of(was, color, share), s_out[(y * SIDE) + x]);
}

void setUp(void)
{
    s_seed = 7u;
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        s_bytes[at] = (unsigned char)((next_of(3u) == 0u) ? 0u : next_of(256u));
    }
}

void tearDown(void)
{
}

void test_rectangles_meet_hold_and_are_empty(void)
{
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        const Rect one = rect_of();
        const Rect other = rect_of();
        const Rect met = platform_rect_intersect(&(RasterOneCfg){.one = one, .other = other});
        unsigned int held = 0u;
        for (int at = 0; at < (80 * 80); at += 1)
        {
            const int x = (at % 80) - 14;
            const int y = (at / 80) - 14;
            TEST_ASSERT_EQUAL_INT(in(one, x, y), raster_rect_holds(&(RasterRectCfg){.rect = one, .x = x, .y = y}));
            TEST_ASSERT_EQUAL_INT(in(one, x, y) && in(other, x, y), in(met, x, y));
            held += in(met, x, y) ? 1u : 0u;
        }
        // each rectangle that is not empty lies inside the places above, or reaches past them
        TEST_ASSERT_TRUE((held == 0u) || !raster_rect_empty(&(RasterRectCfg){.rect = met}));
        TEST_ASSERT_EQUAL_INT((met.width <= 0) || (met.height <= 0), raster_rect_empty(&(RasterRectCfg){.rect = met}));
    }
}

void test_a_raster_begins_clear(void)
{
    scene_begun(1);
    TEST_ASSERT_EQUAL_INT(1, raster_init(&(RasterWidthXCfg){.raster = &s_raster, .width = 6u, .height = 7u, .pixels = s_out}));
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        TEST_ASSERT_EQUAL_HEX32((at < 42u) ? 0u : s_was[at], s_out[at]);
    }
    TEST_ASSERT_EQUAL_INT(0, s_raster.clip.width);
    TEST_ASSERT_EQUAL_INT(0, raster_init(&(RasterWidthXCfg){.raster = &s_raster, .width = 0u, .height = 7u, .pixels = s_out}));
    TEST_ASSERT_NULL(s_raster.pixels);
    TEST_ASSERT_EQUAL_INT(0, raster_init(&(RasterWidthXCfg){.raster = &s_raster, .width = 6u, .height = 7u, .pixels = EMBED_NULL}));
    TEST_ASSERT_EQUAL_UINT(0u, raster_pitch(&(RasterWidthCfg){.width = 0u}));
    TEST_ASSERT_EQUAL_UINT(64u, raster_pitch(&(RasterWidthCfg){.width = 1u}));
    TEST_ASSERT_EQUAL_UINT(64u, raster_pitch(&(RasterWidthCfg){.width = 64u}));
    TEST_ASSERT_EQUAL_UINT(128u, raster_pitch(&(RasterWidthCfg){.width = 65u}));
}

void test_a_blend_is_exact_for_each_share(void)
{
    for (unsigned int share = 0u; share < 256u; share += 1u)
    {
        for (unsigned int each = 0u; each < 64u; each += 1u)
        {
            const Color ground = 0xff000000u | (next_of(4096u) << 12u) | next_of(4096u);
            const Color color = (share << 24u) | (next_of(4096u) << 12u) | next_of(4096u);
            TEST_ASSERT_EQUAL_HEX32(blend_of(ground, color, share), color_over(&(RasterCfg){.background_color = ground, .color = color}));
        }
    }
}

void test_the_share_of_a_pixel_in_an_arc_is_a_ramp_at_its_edge(void)
{
    // the reaches with a table, asked for two times, and one with none
    static const unsigned int s_reaches[] = {0u, 1u, 2u, 7u, 7u, 47u, 48u, 60u};
    for (unsigned int each = 0u; each < (sizeof(s_reaches) / sizeof(s_reaches[0])); each += 1u)
    {
        const unsigned int reach = s_reaches[each];
        for (unsigned int at = 0u; at < (64u * 64u); at += 1u)
        {
            const unsigned int across = at % 64u;
            const unsigned int down = at / 64u;
            const double distance = arith_root((((double)across + 0.5) * ((double)across + 0.5)) + (((double)down + 0.5) * ((double)down + 0.5)));
            const double ramp = (double)reach + 0.5 - distance;
            const double share = 255.0 * ((ramp < 0.0) ? 0.0 : ((ramp > 1.0) ? 1.0 : ramp));
            const double given = (double)raster_arc_cover(&(RasterReachCfg){.reach = reach, .across = across, .down = down});
            TEST_ASSERT_TRUE(((given - share) < 0.51) && ((share - given) < 0.51));
        }
    }
}

void test_a_fill_blends_each_pixel_of_its_rectangle(void)
{
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun((int)(round & 1u));
        const Rect rect = rect_of();
        const Color color = color_of();
        raster_fill(&(RasterRectColorCfg){.raster = &s_raster, .rect = rect, .color = color});
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            pixel_is(x, y, color, (in(rect, x, y) && writes(x, y)) ? ALPHA_OF(color) : 0u);
        }
    }
}

void test_a_round_fill_blends_by_the_share_inside_its_arcs(void)
{
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun((int)(round & 1u));
        const unsigned int radius = next_of(9u);
        const Rect rect = {(int)next_of(30u) - 4, (int)next_of(30u) - 4, 18 + (int)next_of(20u), 18 + (int)next_of(20u)};
        const unsigned int corners = next_of(16u);
        const Color color = color_of();
        raster_round(&(RasterRectColorCfg){.raster = &s_raster, .rect = rect, .color = color, .radius = radius, .corners = corners});
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            const int left = x < (rect.x + (rect.width / 2));
            const int top = y < (rect.y + (rect.height / 2));
            const unsigned int bit = top ? (left ? RASTER_CORNER_TOP_LEFT : RASTER_CORNER_TOP_RIGHT)
                                         : (left ? RASTER_CORNER_BOTTOM_LEFT : RASTER_CORNER_BOTTOM_RIGHT);
            const unsigned int cover = ((corners != 0u) && ((corners & bit) == 0u)) ? 255u : corner_of(rect, radius, x, y);
            pixel_is(x, y, color, (in(rect, x, y) && writes(x, y)) ? share_of(ALPHA_OF(color), cover) : 0u);
        }
    }
}

void test_a_stroke_is_the_outer_shape_less_the_inner_one(void)
{
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun((int)(round & 1u));
        const unsigned int radius = next_of(9u);
        const int stroke = 1 + (int)next_of(4u);
        const Rect rect = {(int)next_of(20u) - 4, (int)next_of(20u) - 4, 18 + (int)next_of(20u), 18 + (int)next_of(20u)};
        // all corners, or the two at the head, at the left, at the right or at the foot
        static const unsigned int s_corners[5] = {0u, RASTER_CORNER_TOP_LEFT | RASTER_CORNER_TOP_RIGHT,
                                                  RASTER_CORNER_TOP_LEFT | RASTER_CORNER_BOTTOM_LEFT,
                                                  RASTER_CORNER_TOP_RIGHT | RASTER_CORNER_BOTTOM_RIGHT,
                                                  RASTER_CORNER_BOTTOM_LEFT | RASTER_CORNER_BOTTOM_RIGHT};
        const unsigned int way = round % 5u;
        const unsigned int corners = s_corners[way];
        const Color color = color_of();
        raster_round(&(RasterRectColorCfg){.raster = &s_raster, .rect = rect, .color = color, .radius = radius, .corners = corners, .stroke = stroke});
        // the edge with no round corner has no line, and its shape goes on past it there
        const int foot = (way == 1u) ? 0 : stroke;
        const int right = (way == 2u) ? 0 : stroke;
        const int left = (way == 3u) ? 0 : stroke;
        const int head = (way == 4u) ? 0 : stroke;
        const Rect inner = {rect.x + left, rect.y + head, rect.width - left - right, rect.height - head - foot};
        const unsigned int inner_radius = ((int)radius > stroke) ? (radius - (unsigned int)stroke) : 0u;
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            const int in_foot = y >= (rect.y + rect.height - (int)radius);
            const int in_right = x >= (rect.x + rect.width - (int)radius);
            const int in_left = x < (rect.x + (int)radius);
            const int in_head = y < (rect.y + (int)radius);
            const int square = ((way == 1u) && in_foot) || ((way == 2u) && in_right) || ((way == 3u) && in_left) ||
                               ((way == 4u) && in_head);
            const unsigned int outer_cover = square ? 255u : corner_of(rect, radius, x, y);
            const unsigned int inner_cover = !in(inner, x, y) ? 0u : (square ? 255u : corner_of(inner, inner_radius, x, y));
            const unsigned int cover = (outer_cover > inner_cover) ? (outer_cover - inner_cover) : 0u;
            pixel_is(x, y, color, (in(rect, x, y) && writes(x, y)) ? share_of(ALPHA_OF(color), cover) : 0u);
        }
    }
}

// the ground at x, y: its raster or its color, its color over that, and its grain over both
static Color ground_of(const Under *ground, int x, int y)
{
    const Color under = (ground->raster != EMBED_NULL) ? ground->raster->pixels[(y * SIDE) + x] : ground->color;
    const Color tinted = blend_of(under, ground->over, ALPHA_OF(ground->over));
    const unsigned int grain = (ground->grain != EMBED_NULL) ? ground->grain[(((unsigned int)y % TILE) * TILE) + ((unsigned int)x % TILE)] : 0u;
    return blend_of(tinted, ground->grain_color, share_of(grain, ALPHA_OF(ground->grain_color)));
}

void test_cut_corners_and_a_hole_inside_lay_the_ground_bare(void)
{
    static const Raster s_under = {.width = SIDE, .height = SIDE, .pixels = s_first};
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        s_first[at] = 0xff000000u | (next_of(4096u) << 12u) | next_of(4096u);
    }
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun((int)(round & 1u));
        const unsigned int radius = next_of(8u);
        const Rect rect = {(int)next_of(20u) - 3, (int)next_of(20u) - 3, 16 + (int)next_of(20u), 16 + (int)next_of(20u)};
        const Under ground = {.raster = ((round & 2u) != 0u) ? &s_under : EMBED_NULL,
                              .color = color_of() | 0xff000000u,
                              .over = color_of(),
                              .grain = ((round & 4u) != 0u) ? s_bytes : EMBED_NULL,
                              .tile = TILE,
                              .grain_color = color_of()};
        const int hole = (round & 8u) != 0u;
        if (hole)
        {
            const Rect work = {rect.x - 2, rect.y - 2, rect.width + 4, rect.height + 4};
            raster_notch(&(RasterRadiusBackgroundCfg){.raster = &s_raster, .work = work, .notch = rect, .radius = radius, .background_fill = ground});
        }
        else
        {
            raster_corners_cut(&(RasterRectRadiusBackgroundCfg){.raster = &s_raster, .rect = rect, .radius = radius, .background_fill = ground});
        }
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            const unsigned int cover = corner_of(rect, radius, x, y);
            pixel_is(x, y, ground_of(&ground, x, y), (in(rect, x, y) && writes(x, y)) ? (hole ? cover : (255u - cover)) : 0u);
        }
    }
}

// the place x, y in the way `way`: mirrored across, mirrored down, and turned over its diagonal, a bit each
static int turned(int x, int y, unsigned int way)
{
    const int across = ((way & 1u) != 0u) ? (SIDE - 1 - x) : x;
    const int down = ((way & 2u) != 0u) ? (SIDE - 1 - y) : y;
    return ((way & 4u) != 0u) ? ((across * SIDE) + down) : ((down * SIDE) + across);
}

static Rect rect_turned(Rect rect, unsigned int way)
{
    const int x = ((way & 1u) != 0u) ? (SIDE - rect.x - rect.width) : rect.x;
    const int y = ((way & 2u) != 0u) ? (SIDE - rect.y - rect.height) : rect.y;
    return ((way & 4u) != 0u) ? (Rect){y, x, rect.height, rect.width} : (Rect){x, y, rect.width, rect.height};
}

static void ground_put(void)
{
    s_raster = (Raster){.width = SIDE, .height = SIDE, .pixels = s_out};
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        s_out[at] = GROUND;
    }
}

// the picture of the first way stays in s_first, and each other way must give the same pixels
static void same_when_turned(unsigned int way)
{
    for (int at = 0; at < (SIDE * SIDE); at += 1)
    {
        const int x = at % SIDE;
        const int y = at / SIDE;
        if (way == 0u)
        {
            s_first[at] = s_out[at];
        }
        TEST_ASSERT_EQUAL_HEX32(s_first[at], s_out[turned(x, y, way)]);
    }
}

void test_a_notch_is_the_same_at_each_edge(void)
{
    // at the head, at a corner of the work, across the whole work, and past its edge, each at two radii
    static const Rect s_work = {4, 4, 40, 40};
    static const Rect s_notches[] = {{16, 4, 14, 12}, {4, 4, 10, 9}, {4, 18, 40, 9}, {30, 0, 30, 14}};
    static const Color s_cut = 0xffe0a010u;
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        const Rect notch = s_notches[each % 4u];
        const unsigned int radius = (each < 4u) ? 4u : 40u;
        static const unsigned int s_fillets[] = {2u, 1u, 0u, 1u};
        for (unsigned int way = 0u; way < 8u; way += 1u)
        {
            ground_put();
            const RasterRadiusBackgroundCfg call = {.raster = &s_raster, .work = rect_turned(s_work, way), .notch = rect_turned(notch, way),
                                                    .radius = radius, .background_fill = {.color = s_cut}};
            raster_notch(&call);
            same_when_turned(way);
            Rect squares[4];
            const unsigned int count = raster_notch_fillets(&(RasterRadiusCfg){.work = call.work, .notch = call.notch, .radius = radius, .squares = squares});
            TEST_ASSERT_EQUAL_UINT(s_fillets[each % 4u], count);
            for (unsigned int at = 0u; at < count; at += 1u)
            {
                TEST_ASSERT_TRUE(in(call.notch, squares[at].x, squares[at].y));
                TEST_ASSERT_EQUAL_INT(squares[at].width, squares[at].height);
            }
        }
        // the middle of the notch is bare, and the middle of the work and all outside it are as they were
        const int x = (notch.x + ((notch.x + notch.width > 44) ? 44 : (notch.x + notch.width))) / 2;
        const int y = (((notch.y < 4) ? 4 : notch.y) + notch.y + notch.height) / 2;
        TEST_ASSERT_EQUAL_HEX32(s_cut, s_first[(y * SIDE) + x]);
        TEST_ASSERT_EQUAL_HEX32(GROUND, s_first[(34 * SIDE) + 24]);
        TEST_ASSERT_EQUAL_HEX32(GROUND, s_first[(2 * SIDE) + 2]);
        TEST_ASSERT_EQUAL_HEX32(GROUND, s_first[(46 * SIDE) + 46]);
    }
    // the turns out at the head: the work beside the notch goes away there, less with each pixel from the notch
    ground_put();
    raster_notch(&(RasterRadiusBackgroundCfg){.raster = &s_raster, .work = s_work, .notch = s_notches[0], .radius = 6u, .background_fill = {.color = s_cut}});
    for (int x = 10; x < 15; x += 1)
    {
        TEST_ASSERT_TRUE(RED_OF(s_out[(4 * SIDE) + x]) <= RED_OF(s_out[(4 * SIDE) + x + 1]));
    }
    TEST_ASSERT_EQUAL_HEX32(GROUND, s_out[(4 * SIDE) + 9]);
    TEST_ASSERT_TRUE(RED_OF(s_out[(4 * SIDE) + 15]) > 0xb0u);
    // a notch beside the work, and one with no radius
    scene_begun(0);
    raster_notch(&(RasterRadiusBackgroundCfg){.raster = &s_raster, .work = s_work, .notch = {44, 0, 4, 4}, .radius = 3u, .background_fill = {.color = s_cut}});
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_was, s_out, PIXELS);
    Rect squares[4];
    TEST_ASSERT_EQUAL_UINT(0u, raster_notch_fillets(&(RasterRadiusCfg){.work = s_work, .notch = {44, 0, 4, 4}, .radius = 3u, .squares = squares}));
    TEST_ASSERT_EQUAL_UINT(0u, raster_notch_fillets(&(RasterRadiusCfg){.work = s_work, .notch = s_notches[0], .radius = 0u, .squares = squares}));
    raster_notch(&(RasterRadiusBackgroundCfg){.raster = &s_raster, .work = s_work, .notch = s_notches[0], .radius = 0u, .background_fill = {.color = s_cut}});
    for (int at = 0; at < (SIDE * SIDE); at += 1)
    {
        pixel_is(at % SIDE, at / SIDE, s_cut, in(s_notches[0], at % SIDE, at / SIDE) ? 255u : 0u);
    }
}

void test_an_outline_is_the_same_at_each_edge(void)
{
    static const Rect s_work = {4, 4, 40, 40};
    static const Color s_line = 0xffffffffu;
    static const Color s_table = 0xff00ff00u;
    static const Color s_clear = 0xff0000ffu;
    // no hole, one at the head, one at a corner, one inside, and one at the head with one at the left
    static const Rect s_holes[][2] = {{{0, 0, 0, 0}, {0, 0, 0, 0}},   {{16, 4, 14, 12}, {0, 0, 0, 0}}, {{4, 4, 12, 10}, {0, 0, 0, 0}},
                                      {{16, 16, 15, 13}, {0, 0, 0, 0}}, {{18, 4, 14, 9}, {4, 22, 8, 11}}};
    static const unsigned int s_counts[] = {0u, 1u, 1u, 1u, 2u};
    for (unsigned int each = 0u; each < 20u; each += 1u)
    {
        const unsigned int scene = each % 5u;
        const unsigned int radius = (each < 10u) ? 5u : ((each < 15u) ? 0u : 2u);
        const int width = ((each % 10u) < 5u) ? 1 : 2;
        const RasterOutline lines = {s_line, s_line, s_line, s_line, width, width, width, width};
        for (unsigned int way = 0u; way < 8u; way += 1u)
        {
            ground_put();
            const Rect work = rect_turned(s_work, way);
            const Rect holes[2] = {rect_turned(s_holes[scene][0], way), rect_turned(s_holes[scene][1], way)};
            raster_outline(&(RasterRadiusWorkCfg){.raster = &s_raster, .work = work, .radius = radius,
                                                  .inside = {work.x + width, work.y + width, work.width - (2 * width), work.height - (2 * width)},
                                                  .lines = &lines, .holes = holes, .count = s_counts[scene],
                                                  .table = {.color = s_table}, .clear = {.color = s_clear}});
            same_when_turned(way);
        }
        // the foot and the right have a line of the width, and the inside of it and all outside the work stay
        for (int at = 0; at < 4; at += 1)
        {
            TEST_ASSERT_EQUAL_HEX32((at < width) ? s_line : GROUND, s_first[((43 - at) * SIDE) + 30]);
            TEST_ASSERT_EQUAL_HEX32((at < width) ? s_line : GROUND, s_first[(36 * SIDE) + 43 - at]);
            TEST_ASSERT_EQUAL_HEX32(GROUND, s_first[((44 + at) * SIDE) + 30]);
        }
        // the corner of the work at the foot is the table where it is round
        TEST_ASSERT_EQUAL_HEX32((radius == 5u) ? s_table : s_line, ((radius == 2u) ? s_line : s_first[(43 * SIDE) + 43]));
    }
    // the head with the hole: no line across it, and a line at its sides and at its foot
    ground_put();
    const RasterOutline lines = {s_line, s_line, s_line, s_line, 1, 1, 1, 1};
    raster_outline(&(RasterRadiusWorkCfg){.raster = &s_raster, .work = s_work, .radius = 3u, .inside = {5, 5, 38, 38}, .lines = &lines,
                                          .holes = s_holes[1], .count = 1u, .table = {.color = s_table}, .clear = {.color = s_clear}});
    TEST_ASSERT_EQUAL_HEX32(GROUND, s_out[(4 * SIDE) + 22]);
    TEST_ASSERT_EQUAL_HEX32(s_line, s_out[(4 * SIDE) + 10]);
    TEST_ASSERT_EQUAL_HEX32(s_line, s_out[(9 * SIDE) + 15]);
    TEST_ASSERT_EQUAL_HEX32(s_line, s_out[(9 * SIDE) + 30]);
    TEST_ASSERT_EQUAL_HEX32(s_line, s_out[(16 * SIDE) + 22]);
    TEST_ASSERT_EQUAL_HEX32(GROUND, s_out[(17 * SIDE) + 22]);
}

void test_an_outline_leaves_out_each_hole_and_has_a_line_for_each_edge(void)
{
    // six holes at the head, out of their order, and the four edges with a color and a width of their own
    static const Rect s_work = {0, 0, 48, 48};
    static const Rect s_holes[] = {{34, 0, 3, 3}, {2, 0, 3, 3}, {42, 0, 3, 3}, {10, 0, 3, 3}, {26, 0, 3, 3}, {18, 0, 3, 3}};
    static const RasterOutline s_lines = {0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xffffff00u, 1, 2, 3, 4};
    ground_put();
    raster_outline(&(RasterRadiusWorkCfg){.raster = &s_raster, .work = s_work, .radius = 0u, .inside = {4, 1, 42, 44}, .lines = &s_lines,
                                          .holes = s_holes, .count = 6u, .table = {.color = 1u}, .clear = {.color = 2u}});
    for (int x = 6; x < 46; x += 1)
    {
        int held = 0;
        for (unsigned int hole = 0u; hole < 6u; hole += 1u)
        {
            held = held || in(s_holes[hole], x, 0);
        }
        TEST_ASSERT_EQUAL_HEX32(held ? GROUND : s_lines.top, s_out[x]);
        TEST_ASSERT_EQUAL_HEX32(s_lines.bottom, s_out[(45 * SIDE) + 10]);
        TEST_ASSERT_EQUAL_HEX32(GROUND, s_out[(44 * SIDE) + x - 1]);
    }
    TEST_ASSERT_EQUAL_HEX32(s_lines.left, s_out[(20 * SIDE) + 3]);
    TEST_ASSERT_EQUAL_HEX32(GROUND, s_out[(20 * SIDE) + 4]);
    TEST_ASSERT_EQUAL_HEX32(s_lines.right, s_out[(20 * SIDE) + 46]);
    TEST_ASSERT_EQUAL_HEX32(GROUND, s_out[(20 * SIDE) + 45]);
    // a work beside the raster draws nothing
    scene_begun(0);
    raster_outline(&(RasterRadiusWorkCfg){.raster = &s_raster, .work = {60, 0, 9, 9}, .radius = 2u, .lines = &s_lines});
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_was, s_out, PIXELS);
}

void test_a_line_joins_its_ends(void)
{
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun((int)(round & 1u));
        const int x0 = (int)next_of(70u) - 10;
        const int y0 = (int)next_of(70u) - 10;
        const int x1 = ((round % 7u) == 0u) ? x0 : ((int)next_of(70u) - 10);
        const int y1 = ((round % 11u) == 0u) ? y0 : ((int)next_of(70u) - 10);
        const Rect clip = ((round & 2u) != 0u) ? rect_of() : (Rect){0, 0, 0, 0};
        const Color color = color_of() | 0x01000000u;
        raster_line(&(RasterColorX0Cfg){.raster = &s_raster, .color = color, .x0 = x0, .y0 = y0, .x1 = x1, .y1 = y1, .clip = clip});
        const int wide = (x1 > x0) ? (x1 - x0) : (x0 - x1);
        const int high = (y1 > y0) ? (y1 - y0) : (y0 - y1);
        const int most = (wide > high) ? wide : high;
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            // a pixel of the line is within half a pixel of it on the shorter side, one for each step of the longer side
            const int along = (wide > high) ? ((x1 > x0) ? (x - x0) : (x0 - x)) : ((y1 > y0) ? (y - y0) : (y0 - y));
            const int off = (wide > high) ? ((y1 > y0) ? (y - y0) : (y0 - y)) : ((x1 > x0) ? (x - x0) : (x0 - x));
            const int apart = (2 * off * most) - (2 * along * ((wide > high) ? high : wide));
            const int shown = writes(x, y) && ((clip.width <= 0) || (clip.height <= 0) || in(clip, x, y));
            const int near = shown && ((most != 0) || (off == 0)) && (along >= 0) && (along <= most) && (apart <= most) && (apart >= -most);
            const int half = near && ((apart == most) || (apart == -most)) && (most != 0);
            // at a half the line takes one of two pixels
            if (!half || (s_out[at] == s_was[at]))
            {
                pixel_is(x, y, color, (near && !half) ? ALPHA_OF(color) : 0u);
            }
            else
            {
                pixel_is(x, y, color, ALPHA_OF(color));
            }
        }
    }
}

void test_a_mask_blends_by_its_cover(void)
{
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun((int)(round & 1u));
        const RasterMask mask = {.width = 1u + next_of(20u), .height = 1u + next_of(20u), .cover = s_bytes};
        const int x0 = (int)next_of(60u) - 10;
        const int y0 = (int)next_of(60u) - 10;
        const Rect clip = rect_of();
        const Color color = color_of();
        raster_mask(&(RasterXYColorCfg){.raster = &s_raster, .x = x0, .y = y0, .color = color, .mask_bits = &mask, .clip = clip});
        const Rect placed = {x0, y0, (int)mask.width, (int)mask.height};
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            const int shown = in(placed, x, y) && in(clip, x, y) && writes(x, y);
            pixel_is(x, y, color, shown ? share_of(s_bytes[((unsigned int)(y - y0) * mask.width) + (unsigned int)(x - x0)], ALPHA_OF(color)) : 0u);
        }
    }
}

void test_the_lanes_of_a_picture_blend_as_its_pixels_do(void)
{
    static unsigned int s_red_blue[400];
    static unsigned int s_green[400];
    static unsigned int s_rest[400];
    static Color s_colors[400];
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun((int)(round & 1u));
        const unsigned int width = 1u + next_of(20u);
        const unsigned int height = 1u + next_of(20u);
        for (unsigned int at = 0u; at < (width * height); at += 1u)
        {
            const Color color = color_of();
            const unsigned int share = ALPHA_OF(color);
            s_colors[at] = color;
            s_red_blue[at] = ((color & 0x00ff00ffu) * share) + 0x00800080u;
            s_green[at] = (GREEN_OF(color) * share) + 0x80u;
            s_rest[at] = 255u - share;
        }
        const int x0 = (int)next_of(60u) - 10;
        const int y0 = (int)next_of(60u) - 10;
        const Rect clip = rect_of();
        raster_lanes_layout(&(RasterWidthXCfg){.raster = &s_raster, .x = x0, .y = y0, .width = width, .height = height, .clip = clip,
                                               .red_blue = s_red_blue, .green = s_green, .rest = s_rest});
        const Rect placed = {x0, y0, (int)width, (int)height};
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            if (in(placed, x, y) && in(clip, x, y) && writes(x, y))
            {
                const Color color = s_colors[((unsigned int)(y - y0) * width) + (unsigned int)(x - x0)];
                TEST_ASSERT_EQUAL_HEX32(blend_of(s_was[at], color, ALPHA_OF(color)), s_out[at]);
            }
            else
            {
                TEST_ASSERT_EQUAL_HEX32(s_was[at], s_out[at]);
            }
        }
    }
}

void test_a_row_of_cover_stretches_to_the_mean_of_its_part(void)
{
    for (unsigned int round = 0u; round < (4u * ROUNDS); round += 1u)
    {
        const unsigned int width = 1u + next_of(30u);
        const int left = (int)next_of(40u * 65536u) - (12 * 65536);
        const int right = left + (int)next_of(((round & 1u) != 0u) ? (40u * 65536u) : 65536u);
        unsigned char out[64];
        int x = -1;
        RasterWidthCfg call = {.width = width, .cover = s_bytes, .left = left, .right = right, .raster_width = 30u, .out = EMBED_NULL, .x_pointer = &x};
        const unsigned int count = raster_row_cover(&call);
        call.out = out;
        TEST_ASSERT_EQUAL_UINT(count, raster_row_cover(&call));
        TEST_ASSERT_TRUE((count == 0u) || ((x >= 0) && ((x + (int)count) <= 30)));
        const double span = (double)right - (double)left;
        for (unsigned int pixel = 0u; pixel < count; pixel += 1u)
        {
            // each byte of the row covers its part of the span
            double area = 0.0;
            const double from = (double)(x + (int)pixel) * 65536.0;
            for (unsigned int at = 0u; at < width; at += 1u)
            {
                const double begin = (double)left + ((span * (double)at) / (double)width);
                const double end = (double)left + ((span * (double)(at + 1u)) / (double)width);
                const double low = (begin > from) ? begin : from;
                const double high = (end < (from + 65536.0)) ? end : (from + 65536.0);
                area += (high > low) ? ((high - low) * (double)s_bytes[at]) : 0.0;
            }
            const double mean = area / 65536.0;
            TEST_ASSERT_TRUE(((double)out[pixel] < (mean + 1.0)) && ((double)out[pixel] > (mean - 1.0)));
        }
    }
    int x = 9;
    TEST_ASSERT_EQUAL_UINT(0u, raster_row_cover(&(RasterWidthCfg){.width = 0u, .left = 0, .right = 65536, .raster_width = 30u, .x_pointer = &x}));
    TEST_ASSERT_EQUAL_INT(0, x);
    TEST_ASSERT_EQUAL_UINT(0u, raster_row_cover(&(RasterWidthCfg){.width = 3u, .left = 40 * 65536, .right = 41 * 65536, .raster_width = 30u, .x_pointer = &x}));
}

void test_a_span_and_the_pictures_with_an_alpha_blend_by_their_shares(void)
{
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun(0);
        const Color color = color_of();
        const int row = (int)next_of(SIDE + 8u) - 4;
        raster_span_layout(&(RasterXYColorCountCfg){.raster = &s_raster, .x = 7, .y = row, .color = color, .count = 30u, .cover = s_bytes});
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int own = ((at / SIDE) == row) && (x >= 7) && (x < 37);
            pixel_is(x, at / SIDE, color, own ? share_of(s_bytes[x - 7], ALPHA_OF(color)) : 0u);
        }
        // a picture of its own alpha over the raster
        scene_begun((int)(round & 1u));
        const Raster picture = {.width = 20u, .height = 15u, .pixels = s_first};
        for (unsigned int at = 0u; at < 300u; at += 1u)
        {
            s_first[at] = color_of();
        }
        const int x0 = (int)next_of(60u) - 10;
        const int y0 = (int)next_of(60u) - 10;
        const unsigned int opacity = ((round % 5u) == 0u) ? 0u : next_of(256u);
        raster_picture_layout(&(RasterXCfg){.raster = &s_raster, .picture_read = &picture, .x = x0, .y = y0, .opacity = opacity});
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            const int shown = in((Rect){x0, y0, 20, 15}, x, y) && writes(x, y);
            const Color own = shown ? s_first[((y - y0) * 20) + x - x0] : 0u;
            pixel_is(x, y, own, share_of(ALPHA_OF(own), opacity));
        }
    }
}

void test_a_mask_makes_a_picture_and_goes_over_one(void)
{
    const RasterMask mask = {.width = 9u, .height = 8u, .cover = s_bytes};
    scene_begun(0);
    Raster small = {.width = 9u, .height = 8u, .pixels = s_out};
    raster_stencil(&(RasterXYColorCfg){.raster = &small, .mask_bits = &mask, .color = 0x55abcdefu});
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        TEST_ASSERT_EQUAL_HEX32((at < 72u) ? (((Color)s_bytes[at] << 24u) | 0x00abcdefu) : s_was[at], s_out[at]);
    }
    // the raster and the mask of another size: the smaller count of the two
    small.height = 5u;
    raster_stencil(&(RasterXYColorCfg){.raster = &small, .mask_bits = &mask, .color = 0x00111111u});
    TEST_ASSERT_EQUAL_HEX32(((Color)s_bytes[44] << 24u) | 0x00111111u, s_out[44]);
    TEST_ASSERT_EQUAL_HEX32(((Color)s_bytes[45] << 24u) | 0x00abcdefu, s_out[45]);
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun(0);
        const Color color = color_of();
        const int x0 = (int)next_of(60u) - 8;
        const int y0 = (int)next_of(60u) - 8;
        for (unsigned int at = 0u; at < PIXELS; at += 1u)
        {
            s_out[at] = color_of();
            s_was[at] = s_out[at];
        }
        raster_stenciled_over(&(RasterXYCfg){.picture = &s_raster, .mask_bits = &mask, .x = x0, .y = y0, .color = color});
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            const unsigned int share = in((Rect){x0, y0, 9, 8}, x, y) ? share_of(s_bytes[((y - y0) * 9) + x - x0], ALPHA_OF(color)) : 0u;
            const Color was = s_was[at];
            const unsigned int rest = share_of(ALPHA_OF(was), 255u - share);
            const unsigned int whole = share + rest;
            for (unsigned int shift = 0u; shift < 24u; shift += 8u)
            {
                const unsigned int one = (((color >> shift) & 255u) * share) + (((was >> shift) & 255u) * rest);
                TEST_ASSERT_EQUAL_UINT((share == 0u) ? ((was >> shift) & 255u) : ((one + (whole / 2u)) / whole), (s_out[at] >> shift) & 255u);
            }
            TEST_ASSERT_EQUAL_UINT((share == 0u) ? ALPHA_OF(was) : whole, ALPHA_OF(s_out[at]));
        }
    }
}

void test_a_grain_blends_by_its_tile_inside_the_round_corners(void)
{
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun((int)(round & 1u));
        const unsigned int radius = next_of(8u);
        const Rect rect = {(int)next_of(30u) - 4, (int)next_of(30u) - 4, 18 + (int)next_of(20u), 18 + (int)next_of(20u)};
        const Color color = color_of();
        raster_grain(&(RasterRectRadiusCfg){.raster = &s_raster, .rect = rect, .radius = radius, .alpha = s_bytes, .tile = TILE, .color = color});
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            const unsigned int grain = s_bytes[(((unsigned int)y % TILE) * TILE) + ((unsigned int)x % TILE)];
            const unsigned int held = share_of(grain, corner_of(rect, radius, x, y));
            if (in(rect, x, y) && writes(x, y) && (held != 0u))
            {
                // the blend leaves the pixel opaque, at a share of 0 too
                TEST_ASSERT_EQUAL_HEX32(blend_of(s_was[at], color, share_of(held, ALPHA_OF(color))), s_out[at]);
            }
            else
            {
                TEST_ASSERT_EQUAL_HEX32(s_was[at], s_out[at]);
            }
        }
    }
    scene_begun(0);
    raster_grain(&(RasterRectRadiusCfg){.raster = &s_raster, .rect = {0, 0, 9, 9}, .alpha = s_bytes, .tile = 0u, .color = 0xffffffffu});
    raster_grain(&(RasterRectRadiusCfg){.raster = &s_raster, .rect = {50, 0, 9, 9}, .alpha = s_bytes, .tile = TILE, .color = 0xffffffffu});
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_was, s_out, PIXELS);
}

// one channel of a dot by its definition: the share, the threshold of the place, and what stays of the ground
static double level_of(unsigned int color, unsigned int ground, double share, int x, int y)
{
    static const unsigned int s_order[4][4] = {{0u, 8u, 2u, 10u}, {4u, 12u, 6u, 14u}, {1u, 9u, 3u, 11u}, {5u, 13u, 7u, 15u}};
    const double threshold = ((double)s_order[y & 3][x & 3] - 7.5) / 16.0;
    const double alpha = ((255.0 * share) + threshold) / 255.0;
    const double held = (alpha < 0.0) ? 0.0 : ((alpha > 1.0) ? 1.0 : alpha);
    const double own = ((double)color * share) + threshold;
    const double put = ((own < 0.0) ? 0.0 : ((own > 255.0) ? 255.0 : own)) + ((double)ground * (1.0 - held));
    return (put > 255.0) ? 255.0 : put;
}

void test_a_dot_and_its_stamp_have_the_levels_of_the_definition(void)
{
    static RasterStampPixel s_pixels[400];
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        scene_begun((int)(round & 1u));
        const float x0 = ((float)next_of(60u * 64u) / 64.0f) - 6.0f;
        const float y0 = ((float)next_of(60u * 64u) / 64.0f) - 6.0f;
        const float radius = (float)(1u + next_of(6u * 64u)) / 64.0f;
        const Rect clip = ((round % 4u) == 2u) ? rect_of() : (Rect){0, 0, 0, 0};
        const Color color = color_of();
        raster_dot(&(RasterColorCfg){.raster = &s_raster, .color = color, .x_f32 = x0, .y_f32 = y0, .radius_f32 = radius, .clip = clip});
        for (int at = 0; at < (SIDE * SIDE); at += 1)
        {
            const int x = at % SIDE;
            const int y = at / SIDE;
            const double across = (double)x + 0.5 - (double)x0;
            const double down = (double)y + 0.5 - (double)y0;
            const double ramp = (double)radius + 0.5 - arith_root((across * across) + (down * down));
            const int shown = writes(x, y) && ((clip.width <= 0) || (clip.height <= 0) || in(clip, x, y));
            if (!shown || (ramp <= 0.0) || (ALPHA_OF(color) == 0u))
            {
                TEST_ASSERT_EQUAL_HEX32(s_was[at], s_out[at]);
                continue;
            }
            const double share = ((ramp > 1.0) ? 1.0 : ramp) * ((double)ALPHA_OF(color) / 255.0);
            for (unsigned int shift = 0u; shift < 24u; shift += 8u)
            {
                const double apart = (double)((s_out[at] >> shift) & 255u) - level_of((color >> shift) & 255u, (s_was[at] >> shift) & 255u, share, x, y);
                // the round, and the distance to 2^-16 of a pixel
                TEST_ASSERT_TRUE((apart < 0.51) && (apart > -0.51));
            }
        }
        // the stamp of the same dot gives the same pixels, for the dot with no clip of its own
        if (clip.width > 0)
        {
            continue;
        }
        for (unsigned int at = 0u; at < PIXELS; at += 1u)
        {
            s_first[at] = s_out[at];
            s_out[at] = s_was[at];
        }
        const int column = (int)arith_floor_f32(x0);
        const int row = (int)arith_floor_f32(y0);
        const RasterStampCfg made = {.x_f32 = x0 - (float)column, .y_f32 = y0 - (float)row, .radius_f32 = radius, .pixels_out = s_pixels, .capacity = 400u};
        const unsigned int count = raster_stamp_made(&made);
        TEST_ASSERT_TRUE(count <= 400u);
        raster_stamp(&(RasterStampCfg){.raster = &s_raster, .color = color, .column = column, .row = row, .radius_f32 = radius, .pixels = s_pixels, .count = count});
        TEST_ASSERT_EQUAL_HEX32_ARRAY(s_first, s_out, PIXELS);
        // a dot can lie between the middles of the pixels, and its stamp then has none
        if (count == 0u)
        {
            continue;
        }
        // a stamp with less room says how much it takes, and writes no pixel past its room
        s_pixels[count - 1u].distance = 7u;
        RasterStampCfg less = made;
        less.capacity = count - 1u;
        TEST_ASSERT_EQUAL_UINT(count, raster_stamp_made(&less));
        TEST_ASSERT_EQUAL_UINT(7u, s_pixels[count - 1u].distance);
    }
}

void test_a_ground_with_no_pixels_and_a_grain_with_no_tile_are_none(void)
{
    static const Raster s_bare = {.width = SIDE, .height = SIDE};
    const Under color = {.color = 0xff203040u, .over = 0x40ffffffu};
    Under none = color;
    none.raster = &s_bare;
    none.grain = s_bytes;
    none.grain_color = 0xffffffffu;
    ground_put();
    raster_corners_cut(&(RasterRectRadiusBackgroundCfg){
        .raster = &s_raster, .rect = {4, 4, 30, 30}, .radius = 7u, .background_fill = color});
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        s_first[at] = s_out[at];
    }
    ground_put();
    raster_corners_cut(&(RasterRectRadiusBackgroundCfg){
        .raster = &s_raster, .rect = {4, 4, 30, 30}, .radius = 7u, .background_fill = none});
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_first, s_out, PIXELS);
}

void test_an_outline_with_a_hole_two_times_or_beside_it_is_the_same(void)
{
    static const Rect s_holes[3] = {{0, 0, 9, 9}, {0, 0, 9, 9}, {60, 60, 9, 9}};
    static const RasterOutline s_lines = {0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xffffff00u, 1, 1, 1, 1};
    RasterRadiusWorkCfg outline = {.raster = &s_raster,
                                   .work = {0, 0, 48, 48},
                                   .radius = 4u,
                                   .inside = {1, 1, 46, 46},
                                   .lines = &s_lines,
                                   .holes = s_holes,
                                   .count = 1u,
                                   .table = {.color = 0xff111111u},
                                   .clear = {.color = 0xff222222u}};
    ground_put();
    raster_outline(&outline);
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        s_first[at] = s_out[at];
    }
    outline.count = 3u;
    ground_put();
    raster_outline(&outline);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_first, s_out, PIXELS);
}

void test_a_stamp_drawn_at_a_smaller_radius_is_the_smaller_dot(void)
{
    static RasterStampPixel s_pixels[400];
    const unsigned int count = raster_stamp_made(
        &(RasterStampCfg){.x_f32 = 0.25f, .y_f32 = 0.5f, .radius_f32 = 5.0f, .pixels_out = s_pixels, .capacity = 400u});
    TEST_ASSERT_TRUE((count != 0u) && (count <= 400u));
    ground_put();
    raster_dot(&(RasterColorCfg){
        .raster = &s_raster, .color = 0xffffffffu, .x_f32 = 20.25f, .y_f32 = 20.5f, .radius_f32 = 2.0f});
    for (unsigned int at = 0u; at < PIXELS; at += 1u)
    {
        s_first[at] = s_out[at];
    }
    ground_put();
    raster_stamp(&(RasterStampCfg){.raster = &s_raster,
                                   .color = 0xffffffffu,
                                   .column = 20,
                                   .row = 20,
                                   .radius_f32 = 2.0f,
                                   .pixels = s_pixels,
                                   .count = count});
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_first, s_out, PIXELS);
    // a dot with its edge before its middle has no pixel
    scene_begun(0);
    raster_dot(&(RasterColorCfg){
        .raster = &s_raster, .color = 0xffffffffu, .x_f32 = 20.5f, .y_f32 = 20.5f, .radius_f32 = -1.0f});
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_was, s_out, PIXELS);
}

void test_a_row_with_no_cover_has_no_pixel(void)
{
    int x = 7;
    TEST_ASSERT_EQUAL_UINT(
        0u, raster_row_cover(&(RasterWidthCfg){
                .width = 0u, .cover = s_bytes, .left = 0, .right = 4 << 16, .raster_width = SIDE, .x_pointer = &x}));
    TEST_ASSERT_EQUAL_INT(0, x);
}
