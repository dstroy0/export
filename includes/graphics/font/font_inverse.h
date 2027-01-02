// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_inverse.h: the inverse-mapped matrix rasterizer of the fonts. Each curve keeps its Bezier form and its matrix.
// For each pixel, the draw maps the pixel's center back through the inverse of the matrix into the curve's units.
// There it finds the curve's nearest point and the winding of the outline, and gives the pixel its share.
//
// A fill draws closed outlines of lines, quadratic curves and cubic curves by the nonzero rule (font_outline.c). A
// stroke draws the path of a pen of a width along the same curves (font_bake.c). The draw cuts no curve into lines
// (font_inverse.c)
#ifndef FONT_INVERSE_H
#define FONT_INVERSE_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct FontInverseCfg FontInverseCfg;

// the matrices of one draw at most
#define FONT_INVERSE_MATRICES 64u

// Each number of a draw is whole. A point counts the 64 parts of a unit of its source. A half width of the pen counts
// 65536 parts of a unit, and a share of a path FONT_INVERSE_WHOLE parts of it
#define FONT_INVERSE_UNIT 64
#define FONT_INVERSE_WHOLE (1 << 24)

// A matrix of whole numbers over one whole number above 0, for x and y in units. It gives pixels with y up:
// x' = (a x + c y + e) / over, and y' = (b x + d y + f) / over
typedef struct
{
    embed_i64 a;
    embed_i64 b;
    embed_i64 c;
    embed_i64 d;
    embed_i64 e;
    embed_i64 f;
    embed_i64 over;
} FontMatrix;

// The matrix that does `inner` and then `outer`, into `joined`, with its common factors out. The return is 1, or 0
// where a number of it is past 2 to the power 60
int font_matrix_joined(const FontMatrix *outer, const FontMatrix *inner, FontMatrix *joined);
// The place in pixels of the point (x, y), which counts FONT_INVERSE_UNIT parts of a unit. `place` gets x and y rounded
// down to 65536 parts of a pixel, and then the two rounded up. The return is 1, or 0 where a number is past 2 to the
// power 60
int font_matrix_place(const FontMatrix *matrix, embed_i64 x, embed_i64 y, embed_i64 place[4]);
// The length in pixels of the way (x, y) by the matrix, whose move does not count. The way counts `parts` parts of a
// unit, and the length 2 to the power 20 parts of a pixel, rounded down
embed_i64 font_matrix_length(const FontMatrix *matrix, embed_i64 x, embed_i64 y, embed_i64 parts);

// One curve in the units of its source. `degree` is 1 for a line, 2 for a quadratic curve and 3 for a cubic curve.
// The curve uses the first degree + 1 points. `matrix` names the matrix that puts the curve into pixels.
//
// A stroke gives the half width of its pen at the start and at the end, in the units of the curve. The pen draws the
// path from its start to `end`, a share of FONT_INVERSE_WHOLE. Where `sweep` is 1, the width goes down to nothing over
// the last quarter of the path. A fill uses none of these four.
//
// Where `outline` is 1, the curve is an edge of a closed outline in a draw of strokes. A run of edges with one matrix
// is one shape, and each shape fills by the nonzero rule on its own. The cover is the greatest of the shapes and of the
// strokes.
//
// The draw fills the members from `split` on. `split` has the extrema of the pixel y of the curve, in their order along
// the curve, with FONT_INVERSE_WHOLE after the last one. A quadratic curve has one at most, and a cubic curve two.
// `place_x` and `place_y` have the points in the parts of a unit that its matrix works in. `pen_from` and `pen_to` have
// the half widths in pixels.
//
// `box` has the pixel box of the curve. `frame` and `span` have a second box, along the line from the first point of
// the curve to its last point. `frame` has the first point in pixels and the unit way of that line. `span` has the
// bounds of the box along the way and across it
typedef struct
{
    embed_i32 x[4];
    embed_i32 y[4];
    unsigned int degree;
    unsigned int matrix;
    embed_i64 half_from;
    embed_i64 half_to;
    embed_i32 end;
    unsigned int sweep;
    unsigned int outline;
    embed_i32 split[3];
    int drawn;
    embed_i64 place_x[4];
    embed_i64 place_y[4];
    embed_i64 pen_from;
    embed_i64 pen_to;
    embed_i64 box[4];
    embed_i64 frame[4];
    embed_i64 span[4];
} FontInverseCurve;

// The `count` curves in `curves`, and the `matrices` matrices of `matrix`. A curve draws nothing where its matrix has
// no inverse, and where it goes past 32768 pixels. It draws nothing too at a scale of 4096 pixels a unit or more, or of
// less than one pixel for 16384 units.
//
// The pixel (c, r) of the cover has its center at (origin_x + c + 0.5, origin_y - r - 0.5). `cover` takes `width` by
// `height` shares, row after row, each a share of 255 rounded to the nearest. A half goes up.
//
// Where `fill` is 1, the curves close outlines, and the nonzero rule gives the inside of each shape. Where it is 0,
// each curve is a stroke, and the cover is the union of the strokes. `reach` moves each edge away from the ink, in
// 65536 parts of a pixel
typedef struct
{
    void (*draw)(const FontInverseCfg *args);
} FontInverseNs;

struct FontInverseCfg
{
    FontInverseCurve *curves;
    unsigned int count;
    const FontMatrix *matrix;
    unsigned int matrices;
    int fill;
    embed_i32 reach;
    int origin_x;
    int origin_y;
    unsigned char *cover;
    unsigned long long width;
    unsigned long long height;
};

void font_inverse_draw(const FontInverseCfg *args);

EMBED_TABLE_LAYOUT(FontInverseNs, draw);
EMBED_TABLE_STORAGE FontInverseNs font_inverse EMBED_UNUSED = {
    .draw = font_inverse_draw,
};

#endif
