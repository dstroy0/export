// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_outline.c: a glyph's outline read from glyf in font units, with its quadratic curves and the matrix of each
// glyph that it places. The inverse-mapped rasterizer (font_inverse.h) draws the outline as the glyph's mask
#include "font.h"
#include "font_inverse.h"
#include "memoria_operor/memoria_operor.h"

_Static_assert(FONT_OUTLINE_MATRICES <= FONT_INVERSE_MATRICES,
               "the rasterizer holds the inverse of each matrix of an outline");
_Static_assert(FONT_OUTLINE_MATRICES <= 256u, "a byte names the matrix of a contour");

typedef struct
{
    FontContours *out;
    const FontMatrix *matrix;
    embed_i32 x;
    embed_i32 y;
    unsigned char off_curve;
    const embed_i32 *control;
    const embed_i32 *to;
    const Font *font;
    unsigned long long at;
    unsigned int depth;
    unsigned int *parts;
    unsigned char *flags;
    unsigned int points;
    embed_i32 *xs;
    embed_i32 *ys;
    unsigned int start;
    unsigned int end;
    unsigned int place;
} FontOutlineCtx;

// a point put after the outline's, the control of a curve where `off_curve` is 1
EMBED_INLINE void outline_point(const FontOutlineCtx *args)
{
    if (args->out->points >= FONT_OUTLINE_POINTS)
    {
        args->out->refused += 1u;
        return;
    }
    args->out->x[args->out->points] = args->x;
    args->out->y[args->out->points] = args->y;
    args->out->control[args->out->points] = args->off_curve;
    args->out->points += 1u;
}

// a quadratic curve to `to`: its control point, then its end on the outline
EMBED_INLINE void outline_curve(const FontOutlineCtx *args)
{
    EMBED_CALL(outline_point, FontOutlineCtx, .out = args->out, .x = args->control[0], .y = args->control[1],
               .off_curve = 1u);
    EMBED_CALL(outline_point, FontOutlineCtx, .out = args->out, .x = args->to[0], .y = args->to[1]);
}

// A glyph made of other glyphs: each part outlined with its own matrix after the one given
EMBED_INLINE void outline_composite(const FontOutlineCtx *args)
{
    const Font *font = args->font;
    unsigned long long at = args->at;
    unsigned int depth = args->depth;
    FontContours *out = args->out;
    if (depth > 6u)
    {
        out->refused += 1u;
        return;
    }
    unsigned long long part = at + 10u;
    // the parts of the whole outline have one bound, however deep each one is
    while (*args->parts < FONT_OUTLINE_PARTS)
    {
        *args->parts += 1u;
        const unsigned int flags = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = part);
        const unsigned int child = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = part + 2u);
        part += 4u;
        int dx = 0;
        int dy = 0;
        if ((flags & 1u) != 0u)
        {
            dx = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part);
            dy = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part + 2u);
            part += 4u;
        }
        else
        {
            // each byte read as the signed byte it is
            dx = (part < font->size) ? (signed char)font->data[part] : 0;
            dy = ((part + 1u) < font->size) ? (signed char)font->data[part + 1u] : 0;
            part += 2u;
        }
        // a scale counts 16384 parts, and a part with no scale has the matrix of one whole unit
        FontMatrix own = {1, 0, 0, 1, dx, dy, 1};
        if ((flags & 0xc8u) != 0u)
        {
            own.a = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part);
            own.d = own.a;
            part += 2u;
            // the whole matrix has two entries between its first and its last, where the two scales have none
            if ((flags & 0xc8u) == 0x80u)
            {
                own.b = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part);
                own.c = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part + 2u);
                part += 4u;
            }
            if ((flags & 0x08u) == 0u)
            {
                own.d = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part);
                part += 2u;
            }
            own.e = (embed_i64)dx * 16384;
            own.f = (embed_i64)dy * 16384;
            own.over = 16384;
        }
        FontMatrix joined;
        if (font_matrix_joined(args->matrix, &own, &joined))
        {
            EMBED_CALL(font_glyph_matrix.outline, FontGlyphMatrixCfg, .font = font, .glyph = child, .matrix = &joined,
                       .depth = depth + 1u, .out = out, .parts = args->parts);
        }
        else
        {
            out->refused += 1u;
        }
        if ((flags & 0x20u) == 0u)
        {
            return;
        }
    }
    // the parts after the bound are not there
    out->refused += 1u;
}

// the flags of a simple glyph's `points` points read from `at` into `flags`, a flag's repeats with it: where its
// coordinates start
EMBED_INLINE unsigned long long outline_flags_read(const FontOutlineCtx *args)
{
    const Font *font = args->font;
    unsigned long long cursor = args->at;
    unsigned int flag_count = 0u;
    while (flag_count < args->points)
    {
        const unsigned char flag = (cursor < font->size) ? font->data[cursor] : 0u;
        cursor += 1ULL;
        args->flags[flag_count] = flag;
        flag_count += 1u;
        if ((flag & 8u) == 0u)
        {
            continue;
        }
        const unsigned int repeats = (cursor < font->size) ? font->data[cursor] : 0u;
        cursor += 1ULL;
        // the flag repeated, as many times as the outline has points left for
        const unsigned int room = args->points - flag_count;
        const unsigned int each = (repeats < room) ? repeats : room;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->flags + flag_count, .val = flag, .bytes = each);
        flag_count += each;
    }
    return cursor;
}

// The x's of the points of a simple glyph read from `at`, then the y's. A short one is a byte, with its sign from the
// flag. Else it is a word, or the one before where the flag gives the same. The return is 1, or 0 where a place is past
// 16 bits, which no font has
EMBED_INLINE int outline_coords_read(const FontOutlineCtx *args)
{
    const Font *font = args->font;
    unsigned long long cursor = args->at;
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const unsigned char short_flag = (axis == 0u) ? 0x02u : 0x04u;
        const unsigned char same_flag = (axis == 0u) ? 0x10u : 0x20u;
        embed_i32 *const values = (axis == 0u) ? args->xs : args->ys;
        int value = 0;
        for (unsigned int index = 0u; index < args->points; index += 1u)
        {
            const unsigned char flag = args->flags[index];
            if ((flag & short_flag) != 0u)
            {
                const int delta = (cursor < font->size) ? font->data[cursor] : 0;
                cursor += 1ULL;
                value += ((flag & same_flag) != 0u) ? delta : -delta;
            }
            else if ((flag & same_flag) == 0u)
            {
                value += EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = cursor);
                cursor += 2ULL;
            }
            if ((value < -32768) || (value > 32767))
            {
                return 0;
            }
            values[index] = value * FONT_INVERSE_UNIT;
        }
    }
    return 1;
}

// the contour of the points from `start` to `end` put after the outline's, with its curves, placed by the matrix
// `place`. It starts at a point on the outline: the first that is, or the middle of the first two
EMBED_INLINE void outline_contour(const FontOutlineCtx *args)
{
    const unsigned int start = args->start;
    const unsigned int ring = args->end - start + 1u;
    unsigned int first_on = 0u;
    while ((first_on < ring) && ((args->flags[start + first_on] & 1u) == 0u))
    {
        first_on += 1u;
    }
    const unsigned int second = start + ((ring > 1u) ? 1u : 0u);
    const embed_i32 *const xs = args->xs;
    const embed_i32 *const ys = args->ys;
    // a point is a whole unit, and the middle of two is a whole count of its parts
    const embed_i32 begin[2] = {(first_on < ring) ? xs[start + first_on] : ((xs[start] + xs[second]) / 2),
                                (first_on < ring) ? ys[start + first_on] : ((ys[start] + ys[second]) / 2)};
    const unsigned int shift = (first_on < ring) ? first_on : 0u;
    EMBED_CALL(outline_point, FontOutlineCtx, .out = args->out, .x = begin[0], .y = begin[1]);
    int controlled = 0;
    embed_i32 control[2] = {0, 0};
    for (unsigned int step = 1u; step <= ring; step += 1u)
    {
        const unsigned int index = start + ((shift + step) % ring);
        const embed_i32 point[2] = {xs[index], ys[index]};
        const int on_curve = (args->flags[index] & 1u) != 0u;
        if (on_curve && controlled)
        {
            EMBED_CALL(outline_curve, FontOutlineCtx, .out = args->out, .control = control, .to = point);
        }
        else if (on_curve)
        {
            EMBED_CALL(outline_point, FontOutlineCtx, .out = args->out, .x = point[0], .y = point[1]);
        }
        else if (controlled)
        {
            const embed_i32 middle[2] = {(control[0] + point[0]) / 2, (control[1] + point[1]) / 2};
            EMBED_CALL(outline_curve, FontOutlineCtx, .out = args->out, .control = control, .to = middle);
        }
        control[0] = on_curve ? control[0] : point[0];
        control[1] = on_curve ? control[1] : point[1];
        controlled = !on_curve;
    }
    if (controlled)
    {
        EMBED_CALL(outline_curve, FontOutlineCtx, .out = args->out, .control = control, .to = begin);
    }
    if (args->out->contours < FONT_OUTLINE_CONTOURS)
    {
        args->out->end[args->out->contours] = args->out->points;
        // the place is below FONT_OUTLINE_MATRICES, inside a byte
        args->out->placed[args->out->contours] = (unsigned char)args->place;
        args->out->contours += 1u;
        return;
    }
    args->out->refused += 1u;
}

void font_outline(const FontGlyphMatrixCfg *args)
{
    static unsigned int s_ends[FONT_OUTLINE_CONTOURS];
    static unsigned char s_flags[FONT_OUTLINE_POINTS];
    static embed_i32 s_xs[FONT_OUTLINE_POINTS];
    static embed_i32 s_ys[FONT_OUTLINE_POINTS];
    unsigned long long at = 0ULL;
    unsigned long long to = 0ULL;
    if (!EMBED_CALL(font_glyph_table.glyph_range, FontGlyphCfg, .font = args->font, .glyph = args->glyph, .from = &at,
                    .to = &to))
    {
        return;
    }
    const int contours = EMBED_CALL(font_at.i16, FontAtCfg, .font = args->font, .at = at);
    if (contours < 0)
    {
        unsigned int parts = 0u;
        EMBED_CALL(outline_composite, FontOutlineCtx, .font = args->font, .at = at, .matrix = args->matrix,
                   .depth = args->depth, .out = args->out, .parts = (args->parts != EMBED_NULL) ? args->parts : &parts);
        return;
    }
    // the contours' count is not negative here
    const unsigned int count = (unsigned int)contours;
    if (count > FONT_OUTLINE_CONTOURS)
    {
        args->out->refused += 1u;
        return;
    }
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        s_ends[index] = EMBED_CALL(font_at.u16, FontAtCfg, .font = args->font, .at = at + 10u + (index * 2ULL));
    }
    const unsigned int points = (count != 0u) ? (s_ends[count - 1u] + 1u) : 0u;
    FontContours *const out = args->out;
    if ((points > FONT_OUTLINE_POINTS) || (out->matrices >= FONT_OUTLINE_MATRICES))
    {
        out->refused += 1u;
        return;
    }
    const unsigned int instructions =
        EMBED_CALL(font_at.u16, FontAtCfg, .font = args->font, .at = at + 10u + (count * 2ULL));
    const unsigned long long coords =
        EMBED_CALL(outline_flags_read, FontOutlineCtx, .font = args->font,
                   .at = at + 12u + (count * 2ULL) + instructions, .flags = s_flags, .points = points);
    if (!EMBED_CALL(outline_coords_read, FontOutlineCtx, .font = args->font, .at = coords, .flags = s_flags,
                    .points = points, .xs = s_xs, .ys = s_ys))
    {
        out->refused += 1u;
        return;
    }
    const unsigned int place = out->matrices;
    out->matrix[place] = *args->matrix;
    out->matrices += 1u;
    unsigned int start = 0u;
    for (unsigned int contour = 0u; contour < count; contour += 1u)
    {
        const unsigned int end = s_ends[contour];
        if ((end < start) || (end >= points))
        {
            break;
        }
        EMBED_CALL(outline_contour, FontOutlineCtx, .out = out, .flags = s_flags, .xs = s_xs, .ys = s_ys,
                   .start = start, .end = end, .place = place);
        start = end + 1u;
    }
}

unsigned long long font_rasterize_bytes(const FontContoursCfg *args)
{
    return (unsigned long long)args->contours->points * EMBED_SIZEOF(FontInverseCurve);
}

// The curves of the contours into `curves`. A line goes from each point on the outline to the next, or a quadratic
// curve where a control comes between them. The result is the count of the curves
typedef struct
{
    const FontContours *contours;
    FontInverseCurve *curves;
} FontCurvesCtx;
EMBED_INLINE unsigned int outline_curves_made(const FontCurvesCtx *args)
{
    const FontContours *const contours = args->contours;
    unsigned int made = 0u;
    unsigned int first = 0u;
    for (unsigned int contour = 0u; contour < contours->contours; contour += 1u)
    {
        const unsigned int end =
            (contours->end[contour] < contours->points) ? contours->end[contour] : contours->points;
        const unsigned int count = (end > first) ? (end - first) : 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const unsigned int here = first + at;
            if (contours->control[here] != 0u)
            {
                continue;
            }
            const unsigned int next = first + ((at + 1u) % count);
            const unsigned int last = first + ((at + 2u) % count);
            const int curved = contours->control[next] != 0u;
            FontInverseCurve *const curve = &args->curves[made];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = curve, .val = 0, .bytes = EMBED_SIZEOF(*curve));
            curve->degree = curved ? 2u : 1u;
            curve->matrix = contours->placed[contour];
            curve->end = FONT_INVERSE_WHOLE;
            curve->x[0] = contours->x[here];
            curve->y[0] = contours->y[here];
            curve->x[1] = contours->x[next];
            curve->y[1] = contours->y[next];
            curve->x[2] = contours->x[last];
            curve->y[2] = contours->y[last];
            made += 1u;
        }
        first = end;
    }
    return made;
}

void font_rasterize(const FontContoursCfg *args)
{
    const FontContours *const contours = args->contours;
    unsigned char *const cover = args->cover;
    // the hull of the points in pixels holds each curve of the outline: its left and its foot, its right and its head
    embed_i64 hull[4] = {0, 0, 0, 0};
    int placed = 0;
    int whole = 1;
    unsigned int first = 0u;
    for (unsigned int contour = 0u; contour < contours->contours; contour += 1u)
    {
        const unsigned int end =
            (contours->end[contour] < contours->points) ? contours->end[contour] : contours->points;
        const unsigned int place = contours->placed[contour];
        for (unsigned int at = first; whole && (place < contours->matrices) && (at < end); at += 1u)
        {
            embed_i64 point[4];
            whole = font_matrix_place(&contours->matrix[place], contours->x[at], contours->y[at], point);
            for (unsigned int side = 0u; whole && (side < 4u); side += 1u)
            {
                const int past = (side < 2u) ? (point[side] < hull[side]) : (point[side] > hull[side]);
                hull[side] = (!placed || past) ? point[side] : hull[side];
            }
            placed = placed || whole;
        }
        first = end;
    }
    args->mask_bits->width = 0ULL;
    args->mask_bits->height = 0ULL;
    args->mask_bits->left = 0;
    args->mask_bits->top = 0;
    args->mask_bits->cover = cover;
    // the reach moves each edge out, and the mask grows to hold it
    const embed_i64 farthest = (embed_i64)FONT_MASK_PLACE * 65536;
    const int inside = ((hull[0] - args->reach) >= -farthest) && ((hull[1] - args->reach) >= -farthest) &&
                       ((hull[2] + args->reach) <= farthest) && ((hull[3] + args->reach) <= farthest);
    if (!whole || !placed || !inside)
    {
        return;
    }
    // each edge is inside what an int represents. The shift rounds down, and the two minus signs round up
    const int left = (int)((hull[0] - args->reach) >> 16u);
    const int top = (int)-(-(hull[3] + args->reach) >> 16u);
    const int span = (int)-(-(hull[2] + args->reach) >> 16u) - left;
    const int rows = top - (int)((hull[1] - args->reach) >> 16u);
    const unsigned long long width = (unsigned long long)((span > 1) ? span : 1) + 1ULL;
    const unsigned long long height = (unsigned long long)((rows > 1) ? rows : 1);
    if (cover == EMBED_NULL)
    {
        args->mask_bits->width = width;
        args->mask_bits->height = height;
        args->mask_bits->left = left;
        args->mask_bits->top = top;
        return;
    }
    if ((((width * height) + 4ULL) > args->capacity) || (args->scratch == EMBED_NULL) ||
        (args->scratch_bytes < font_rasterize_bytes(args)))
    {
        return;
    }
    FontInverseCurve *const curves = (FontInverseCurve *)args->scratch;
    const unsigned int count = EMBED_CALL(outline_curves_made, FontCurvesCtx, .contours = contours, .curves = curves);
    // each pixel goes back through the inverse of its curves' matrices, the mask's top left corner at (left, top)
    EMBED_CALL(font_inverse.draw, FontInverseCfg, .curves = curves, .count = count, .matrix = contours->matrix,
               .matrices = contours->matrices, .fill = 1, .reach = args->reach, .origin_x = left, .origin_y = top,
               .cover = cover, .width = width, .height = height);
    args->mask_bits->width = width;
    args->mask_bits->height = height;
    args->mask_bits->left = left;
    args->mask_bits->top = top;
}
