// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_raster_pane.c: the cases of the pane of a raster. The source:
// deps/export/includes/graphics/raster/includes_raster.c
//
// A pane is the pixel of its ground, with the ink over it and the grain over that. The painter goes a row at a time,
// and each case holds its pixels to that rule at one pixel at a time
#include "base/callback_cfg/callback_cfg.h"
#include "graphics/raster/raster.h"
#include "utils/test/support/suite.h"

#define SIDE 96u
#define TILE 7u
#define ROUNDS 400u

static Color s_out[SIDE * SIDE];
static Color s_other[SIDE * SIDE];
static Color s_under[SIDE * SIDE];
static unsigned char s_grain[TILE * TILE];
static unsigned int s_seed;

// a number from 0 up to `most`, the next of a fixed row of numbers
static unsigned int next_of(unsigned int most)
{
    s_seed = (s_seed * 1664525u) + 1013904223u;
    return (s_seed >> 8u) % most;
}

static Color color_of(unsigned int alpha)
{
    return RGBA(next_of(256u), next_of(256u), next_of(256u), alpha);
}

void setUp(void)
{
    s_seed = 1u;
    for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
    {
        s_under[at] = color_of(next_of(256u));
    }
    for (unsigned int at = 0u; at < (TILE * TILE); at += 1u)
    {
        s_grain[at] = (unsigned char)next_of(256u);
    }
}

void tearDown(void)
{
}

// the share `share` of 255 of `color` over `ground`, each channel divided by 255 and rounded
static unsigned int channel_of(unsigned int ground, unsigned int color, unsigned int share)
{
    return ((color * share) + (ground * (255u - share)) + 127u) / 255u;
}

static Color blend_of(Color ground, Color color, unsigned int share)
{
    return RGBA(channel_of(RED_OF(ground), RED_OF(color), share), channel_of(GREEN_OF(ground), GREEN_OF(color), share),
                channel_of(BLUE_OF(ground), BLUE_OF(color), share), 255u);
}

// the pixel of a pane with no round corner at x, y
static Color pane_of(const Under *ground, Color ink, unsigned int x, unsigned int y)
{
    const int held = (ground->raster != EMBED_NULL) && (x < ground->raster->width) && (y < ground->raster->height);
    const Color under = held ? ground->raster->pixels[(y * ground->raster->width) + x] : ground->color;
    const Color tinted = blend_of(under, ink, ALPHA_OF(ink));
    const unsigned int grain = (ground->grain != EMBED_NULL) ? ground->grain[((y % TILE) * TILE) + (x % TILE)] : 0u;
    return blend_of(tinted, ground->grain_color, ((grain * ALPHA_OF(ground->grain_color)) + 127u) / 255u);
}

static Raster raster_of(Color *pixels)
{
    for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
    {
        pixels[at] = 0x12345678u;
    }
    return (Raster){.width = SIDE, .height = SIDE, .pixels = pixels};
}

// a ground of each kind in turn: a raster, a smaller raster, or a color, each with a grain and with none
static Under ground_of(unsigned int round, Raster *under)
{
    *under = (Raster){.width = SIDE, .height = ((round % 3u) == 1u) ? (SIDE / 2u) : SIDE, .pixels = s_under};
    return (Under){.raster = ((round % 3u) == 2u) ? EMBED_NULL : under,
                   .over = color_of(next_of(256u)),
                   .grain = ((round % 2u) == 0u) ? s_grain : EMBED_NULL,
                   .tile = TILE,
                   .color = color_of(255u),
                   .grain_color = color_of(next_of(256u))};
}

static Rect rect_of(void)
{
    // a place can start before the raster on each axis, and a side can go past it
    return (Rect){(int)next_of(SIDE) - 20, (int)next_of(SIDE) - 20, (int)next_of(SIDE) + 1, (int)next_of(SIDE) + 1};
}

static int inside(Rect rect, unsigned int x, unsigned int y)
{
    return ((int)x >= rect.x) && ((int)x < (rect.x + rect.width)) && ((int)y >= rect.y) &&
           ((int)y < (rect.y + rect.height));
}

void test_each_pixel_is_its_ground_with_the_ink_and_the_grain(void)
{
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        Raster under;
        const Under ground = ground_of(round, &under);
        Raster raster = raster_of(s_out);
        const Rect rect = rect_of();
        const Rect clip = rect_of();
        const Color ink = color_of(((round % 5u) == 0u) ? 255u : next_of(256u));
        raster.clip = ((round % 4u) == 0u) ? clip : (Rect){0, 0, 0, 0};
        const int cuts = (round % 4u) == 0u;
        EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = &raster,
                   .background_fill = ground, .rect = rect, .radius = 0u, .inner = ink);
        for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
        {
            const unsigned int x = at % SIDE;
            const unsigned int y = at / SIDE;
            const int drawn = inside(rect, x, y) && (!cuts || inside(clip, x, y));
            TEST_ASSERT_EQUAL_HEX32(drawn ? pane_of(&ground, ink, x, y) : 0x12345678u, s_out[at]);
        }
    }
}

void test_round_corners_change_the_squares_of_the_corners_alone(void)
{
    for (unsigned int round = 0u; round < ROUNDS; round += 1u)
    {
        Raster under;
        const Under ground = ground_of(round, &under);
        Raster raster = raster_of(s_out);
        Raster square = raster_of(s_other);
        const Rect rect = rect_of();
        const Color ink = color_of(next_of(256u));
        // the squares of the corners can meet, and can go past the middle
        const unsigned int radius = next_of(30u);
        const int side = (int)radius;
        EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = &raster,
                   .background_fill = ground, .rect = rect, .radius = radius, .inner = ink);
        EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = &square,
                   .background_fill = ground, .rect = rect, .radius = 0u, .inner = ink);
        for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
        {
            const int x = (int)(at % SIDE);
            const int y = (int)(at / SIDE);
            const int across = (x < (rect.x + side)) || (x >= (rect.x + rect.width - side));
            const int down = (y < (rect.y + side)) || (y >= (rect.y + rect.height - side));
            if (!(across && down && inside(rect, (unsigned int)x, (unsigned int)y)))
            {
                TEST_ASSERT_EQUAL_HEX32(s_other[at], s_out[at]);
            }
        }
    }
}

void test_a_pane_of_corners_alone_leaves_each_other_pixel(void)
{
    const Under ground = {.color = 0xff102030u};
    Raster raster = raster_of(s_out);
    Raster whole = raster_of(s_other);
    const Rect rect = {4, 4, 60, 50};
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = &raster,
               .background_fill = ground, .rect = rect, .radius = 9u, .inner = 0xff405060u, .corners_only = 1);
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = &whole,
               .background_fill = ground, .rect = rect, .radius = 9u, .inner = 0xff405060u);
    for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
    {
        const int x = (int)(at % SIDE);
        const int y = (int)(at / SIDE);
        const int corner =
            inside(rect, (unsigned int)x, (unsigned int)y) && ((x < 13) || (x >= 55)) && ((y < 13) || (y >= 45));
        TEST_ASSERT_EQUAL_HEX32(corner ? s_other[at] : 0x12345678u, s_out[at]);
    }
}

void test_a_ground_raster_gives_the_pixels_of_its_clip_alone(void)
{
    static const Rect s_clips[4] = {{9, 0, 20, SIDE}, {0, 0, 30, SIDE}, {0, 9, SIDE, 20}, {9, 9, 20, 20}};
    for (unsigned int way = 0u; way < 4u; way += 1u)
    {
        const Rect held = s_clips[way];
        const Raster under = {.width = SIDE, .height = SIDE, .pixels = s_under, .clip = held};
        const Under ground = {.raster = &under, .color = 0xff102030u};
        const Under bare = {.color = 0xff102030u};
        const Under whole = {.raster = &(const Raster){.width = SIDE, .height = SIDE, .pixels = s_under}, .color = 0u};
        Raster raster = raster_of(s_out);
        const Color ink = 0x80405060u;
        raster_pane(&(RasterRectRadiusBackgroundCfg){
            .raster = &raster, .background_fill = ground, .rect = {0, 0, SIDE, SIDE}, .inner = ink});
        for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
        {
            const unsigned int x = at % SIDE;
            const unsigned int y = at / SIDE;
            TEST_ASSERT_EQUAL_HEX32(pane_of(inside(held, x, y) ? &whole : &bare, ink, x, y), s_out[at]);
        }
    }
}

void test_a_grain_with_no_tile_is_none(void)
{
    const Under ground = {.color = 0xff102030u, .grain = s_grain, .grain_color = 0xffffffffu};
    const Under bare = {.color = 0xff102030u};
    Raster raster = raster_of(s_out);
    raster_pane(&(RasterRectRadiusBackgroundCfg){
        .raster = &raster, .background_fill = ground, .rect = {0, 0, SIDE, SIDE}, .inner = 0x80405060u});
    TEST_ASSERT_EQUAL_HEX32(pane_of(&bare, 0x80405060u, 3u, 3u), s_out[(3u * SIDE) + 3u]);
}
