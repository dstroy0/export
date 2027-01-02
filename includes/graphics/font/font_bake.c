// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_bake.c: a font program baked into a sheet of records. Each glyph with a character gets one record, and each kern
// pair its pixels. A locale layer puts its form of a glyph and its order array in place of the base's.
//
// A frame draws one glyph. Each stroke keeps its Bezier path, and the place of its components becomes its matrix. The
// inverse-mapped rasterizer (font_inverse.h) takes each pixel back through that matrix to the path itself. The pen's
// half width there, less the distance to the path, gives the pixel's share. A start and a stop end round.
//
// The pen's width goes from the width at the start to the width at the end. A hook adds a short line from the end,
// back to the right side, that comes to a point. Each number of a draw is whole.
//
// The sheet is one movable cell of the caller's owner. The window's glyph cache (glyphs.c) keeps the masks that the
// frames draw. The curves and the matrices of a glyph are static arrays at compile-time bounds
#include "../../base/arith/arith.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "font_inverse.h"
#include "font_program.h"
#include "memoria_operor/memoria_operor.h"

// the segments of the sum that measures the length of a stroke's path
#define FONT_BAKE_STEPS 16u
// the curves of one glyph: the edges of each stroke, or its curve and its hook
#define FONT_BAKE_CURVES (FONT_PROGRAM_EDGES * FONT_PROGRAM_STROKES)

_Static_assert(FONT_PROGRAM_EDGES >= 2u, "a stroke of the pen puts its curve and its hook in the room of its edges");

_Static_assert(FONT_PROGRAM_STROKES <= FONT_INVERSE_MATRICES, "the rasterizer holds the matrix of each stroke");

// the curves of one glyph in design units, and the matrix of each stroke into pixels with y up
static FontInverseCurve s_curve[FONT_BAKE_CURVES];
static FontMatrix s_matrix[FONT_PROGRAM_STROKES];

// The counts of the curves and the matrices of one glyph as they fill. Then the number of the next stroke in the order
// of the program. `amount` holds the share of each stroke to draw, of FONT_INVERSE_WHOLE. Where `length` is there, the
// walk draws nothing and puts the length of each stroke in it, as font_matrix_length gives a length
typedef struct
{
    unsigned int curves;
    unsigned int matrices;
    unsigned int number;
    const embed_i32 *amount;
    embed_i64 *length;
} FontMade;

typedef struct
{
    const FontProgram *program;
    const FontStroke *stroke;
    const FontMatrix *place;
    FontMade *made;
    unsigned int pen;
    unsigned int glyph;
    unsigned int base;
    unsigned int layer;
    unsigned int code;
    FontSheetGlyph *record;
} FontBakeCtx;

// The point of the stroke's path at `step` of FONT_BAKE_STEPS into `point`, exact. It counts FONT_BAKE_STEPS to the
// power of the path's degree parts of a unit, which the call returns. A line takes its first two points, a quadratic
// curve three and a cubic curve four. A coordinate has 14 bits, and its parts 12 more
EMBED_INLINE embed_i64 font_path_point(const FontStroke *stroke, embed_i64 step, embed_i64 point[2])
{
    const unsigned int degree =
        (stroke->kind == FONT_STROKE_CUBIC) ? 3u : ((stroke->kind == FONT_STROKE_QUAD) ? 2u : 1u);
    embed_i64 x[4];
    embed_i64 y[4];
    embed_i64 parts = 1;
    for (unsigned int control = 0u; control < 4u; control += 1u)
    {
        x[control] = stroke->x[control];
        y[control] = stroke->y[control];
    }
    for (unsigned int level = degree; level > 0u; level -= 1u)
    {
        for (unsigned int control = 0u; control < level; control += 1u)
        {
            x[control] = (x[control] * ((embed_i64)FONT_BAKE_STEPS - step)) + (x[control + 1u] * step);
            y[control] = (y[control] * ((embed_i64)FONT_BAKE_STEPS - step)) + (y[control + 1u] * step);
        }
        parts *= (embed_i64)FONT_BAKE_STEPS;
    }
    point[0] = x[0];
    point[1] = y[0];
    return parts;
}

// The length of a stroke's path in parts of a pixel, by the matrix of its place, along FONT_BAKE_STEPS segments. A dot
// is as long as its width goes across
EMBED_INLINE embed_i64 font_length_of(const FontStroke *stroke, const FontMatrix *place)
{
    if (stroke->kind == FONT_STROKE_DOT)
    {
        return font_matrix_length(place, stroke->width_from, 0, 1);
    }
    embed_i64 length = 0;
    embed_i64 before[2];
    embed_i64 point[2];
    const embed_i64 parts = font_path_point(stroke, 0, before);
    for (embed_i64 step = 1; step <= (embed_i64)FONT_BAKE_STEPS; step += 1)
    {
        (void)font_path_point(stroke, step, point);
        length += font_matrix_length(place, point[0] - before[0], point[1] - before[1], parts);
        before[0] = point[0];
        before[1] = point[1];
    }
    return length;
}

// The hook at the end of a whole stroke into `curve`. It is a line from the end back to the right side, three half
// widths across and one back. The pen's width goes down to nothing along it. A path with no way at its end goes to the
// right
EMBED_INLINE void font_hook_made(const FontStroke *stroke, embed_i64 half, FontInverseCurve *curve)
{
    const unsigned int last = (stroke->kind == FONT_STROKE_CUBIC) ? 3u : ((stroke->kind == FONT_STROKE_QUAD) ? 2u : 1u);
    // the way at the end of a Bezier path goes from its last control to its last point. A step has 15 bits, and 14 more
    // keep the length below 32
    const embed_i64 across = ((embed_i64)stroke->x[last] - stroke->x[last - 1u]) * 16384;
    const embed_i64 down = ((embed_i64)stroke->y[last] - stroke->y[last - 1u]) * 16384;
    // Explicit casts read a sum of squares as a number with no sign, and its root, below 2^32, as one with a sign
    const embed_i64 length = (embed_i64)arith_root_whole((embed_u64)((across * across) + (down * down)));
    const embed_i64 way_x = (length > 0) ? ((across * 65536) / length) : 65536;
    const embed_i64 way_y = (length > 0) ? ((down * 65536) / length) : 0;
    // a half width and a way have 16 bits of fraction each, and a point has 6
    const embed_i64 back_x = ((half * way_x) - (3 * half * way_y)) / (1LL << 26u);
    const embed_i64 back_y = ((half * way_y) + (3 * half * way_x)) / (1LL << 26u);
    curve->degree = 1u;
    curve->x[0] = stroke->x[last] * FONT_INVERSE_UNIT;
    curve->y[0] = stroke->y[last] * FONT_INVERSE_UNIT;
    // the hook is 4 widths of 4 times FONT_PROGRAM_EM_MAX at most from its point, far inside an int
    curve->x[1] = curve->x[0] - (embed_i32)back_x;
    curve->y[1] = curve->y[0] - (embed_i32)back_y;
    curve->half_from = half;
    curve->half_to = 0;
    curve->end = FONT_INVERSE_WHOLE;
}

// half the pen at the width `width`, in 65536 parts of a unit, with the pen in percent
EMBED_INLINE embed_i64 font_pen_half(int width, unsigned int pen)
{
    return ((embed_i64)width * pen * 65536) / 200;
}

// One stroke as one curve, put after the glyph's curves with the matrix of its place. A whole stroke with a hook puts
// its hook after it. A whole stroke with an outline puts its edges in place of its curve, and the pen does not change
// them. A part of a stroke draws with its pen.
//
// The stroke takes the next number of the order of the program. A walk that measures puts the stroke's length at its
// number, and draws nothing. The read holds the strokes of a glyph to FONT_PROGRAM_STROKES, and each number is below
// it
EMBED_INLINE void font_stroke_made(const FontBakeCtx *args)
{
    FontMade *const made = args->made;
    const unsigned int number = made->number;
    made->number += 1u;
    if (made->length != EMBED_NULL)
    {
        made->length[number] = font_length_of(args->stroke, args->place);
        return;
    }
    const FontStroke *const stroke = args->stroke;
    const embed_i32 share = (stroke->kind == FONT_STROKE_DOT) ? FONT_INVERSE_WHOLE : made->amount[number];
    if (made->amount[number] <= 0)
    {
        return;
    }
    s_matrix[made->matrices] = *args->place;
    if ((share >= FONT_INVERSE_WHOLE) && (stroke->edges > 0u))
    {
        for (unsigned int at = 0u; at < stroke->edges; at += 1u)
        {
            const FontEdge *const edge = &args->program->edge[stroke->edge_first + at];
            FontInverseCurve *const outline = &s_curve[made->curves];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = outline, .val = 0, .bytes = EMBED_SIZEOF(*outline));
            outline->degree = (edge->kind == FONT_STROKE_CUBIC) ? 3u : ((edge->kind == FONT_STROKE_QUAD) ? 2u : 1u);
            for (unsigned int control = 0u; control < 4u; control += 1u)
            {
                // a coordinate is within twice FONT_PROGRAM_EM_MAX of 0
                outline->x[control] = edge->x[control] * FONT_INVERSE_UNIT;
                outline->y[control] = edge->y[control] * FONT_INVERSE_UNIT;
            }
            outline->end = FONT_INVERSE_WHOLE;
            outline->outline = 1u;
            outline->matrix = made->matrices;
            made->curves += 1u;
        }
        made->matrices += 1u;
        return;
    }
    FontInverseCurve *const curve = &s_curve[made->curves];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = curve, .val = 0, .bytes = EMBED_SIZEOF(*curve));
    curve->degree = (stroke->kind == FONT_STROKE_CUBIC) ? 3u : ((stroke->kind == FONT_STROKE_QUAD) ? 2u : 1u);
    for (unsigned int control = 0u; control < 4u; control += 1u)
    {
        // a coordinate is within twice FONT_PROGRAM_EM_MAX of 0
        curve->x[control] = stroke->x[(stroke->kind == FONT_STROKE_DOT) ? 0u : control] * FONT_INVERSE_UNIT;
        curve->y[control] = stroke->y[(stroke->kind == FONT_STROKE_DOT) ? 0u : control] * FONT_INVERSE_UNIT;
    }
    curve->half_from = font_pen_half(stroke->width_from, args->pen);
    curve->half_to =
        font_pen_half((stroke->kind == FONT_STROKE_DOT) ? stroke->width_from : stroke->width_to, args->pen);
    curve->sweep = (stroke->kind != FONT_STROKE_DOT) && (stroke->tip == FONT_TIP_SWEEP);
    curve->end = share;
    curve->matrix = made->matrices;
    made->curves += 1u;
    if ((share >= FONT_INVERSE_WHOLE) && (stroke->kind != FONT_STROKE_DOT) && (stroke->tip == FONT_TIP_HOOK))
    {
        FontInverseCurve *const hook = &s_curve[made->curves];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = hook, .val = 0, .bytes = EMBED_SIZEOF(*hook));
        font_hook_made(stroke, curve->half_to, hook);
        hook->matrix = made->matrices;
        made->curves += 1u;
    }
    made->matrices += 1u;
}

// The strokes of the glyph `glyph` in their order, with its components at their places. The read holds the depth of
// components to FONT_PROGRAM_DEPTH, and a component comes before each glyph that uses it. The walk passes over a
// component with no stroke. Each one that it takes has a stroke, and a glyph has at most FONT_PROGRAM_STROKES of them
static void font_glyph_made(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    const FontGlyph *const glyph = &program->glyph[args->glyph];
    unsigned int use = glyph->use_first;
    const unsigned int uses_end = glyph->use_first + glyph->use_count;
    for (unsigned int own = 0u; own <= glyph->stroke_count; own += 1u)
    {
        for (; (use < uses_end) && (program->use[use].at == own); use += 1u)
        {
            const FontUse *const component = &program->use[use];
            if (program->glyph[component->component].strokes == 0u)
            {
                continue;
            }
            // The scales of a component are in percent. Where the numbers of the two places do not fit 64 bits, the
            // component has the place of no size. Its strokes then draw nothing, and they keep their numbers
            const FontMatrix own_place = {component->scale_x,
                                          0,
                                          0,
                                          component->scale_y,
                                          (embed_i64)component->dx * 100,
                                          (embed_i64)component->dy * 100,
                                          100};
            FontMatrix place = {0, 0, 0, 0, 0, 0, 1};
            (void)font_matrix_joined(args->place, &own_place, &place);
            font_glyph_made(&(FontBakeCtx){.program = program,
                                           .glyph = component->component,
                                           .place = &place,
                                           .made = args->made,
                                           .pen = args->pen});
        }
        if (own < glyph->stroke_count)
        {
            EMBED_CALL(font_stroke_made, FontBakeCtx, .program = program,
                       .stroke = &program->stroke[glyph->stroke_first + own], .made = args->made, .place = args->place,
                       .pen = args->pen);
        }
    }
}

// 1 where a rule puts the strokes of the component `glyph` last
EMBED_INLINE int font_rule_last(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    for (unsigned int rule = 0u; rule < program->rules; rule += 1u)
    {
        // each rule has the form FONT_RULE_LAST
        if (program->rule[rule].component == args->glyph)
        {
            return 1;
        }
    }
    return 0;
}

// The order array of the glyph `glyph` where no order names it. The strokes go in the order of the program, and the
// strokes of a component that a rule puts last go after the rest
EMBED_INLINE void font_order_made(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    const FontGlyph *const glyph = &program->glyph[args->glyph];
    FontSheetGlyph *const record = args->record;
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        unsigned int number = 1u;
        unsigned int use = glyph->use_first;
        const unsigned int uses_end = glyph->use_first + glyph->use_count;
        for (unsigned int own = 0u; own <= glyph->stroke_count; own += 1u)
        {
            for (; (use < uses_end) && (program->use[use].at == own); use += 1u)
            {
                const unsigned int component = program->use[use].component;
                const unsigned int strokes = program->glyph[component].strokes;
                const int last = EMBED_CALL(font_rule_last, FontBakeCtx, .program = program, .glyph = component);
                for (unsigned int stroke = 0u; (stroke < strokes) && (last == (int)pass); stroke += 1u)
                {
                    // a stroke's number is at most FONT_PROGRAM_STROKES, inside a byte
                    record->piece[record->pieces] = (unsigned char)(number + stroke);
                    record->pieces += 1u;
                }
                number += strokes;
            }
            if ((own < glyph->stroke_count) && (pass == 0u))
            {
                record->piece[record->pieces] = (unsigned char)number;
                record->pieces += 1u;
            }
            number += (own < glyph->stroke_count) ? 1u : 0u;
        }
    }
}

// The order array of the glyph `glyph` into the record. An order of the layer comes first, then an order of the base,
// then the order of the program
EMBED_INLINE void font_order_put(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    FontSheetGlyph *const record = args->record;
    const FontOrder *found = EMBED_NULL;
    for (unsigned int at = 0u; at < program->orders; at += 1u)
    {
        const FontOrder *const order = &program->order[at];
        const int ours = order->glyph == args->glyph;
        found = (ours && (order->layer == args->layer) && (args->layer != FONT_BASE)) ? order : found;
        found = (ours && (order->layer == FONT_BASE) && (found == EMBED_NULL)) ? order : found;
    }
    record->pieces = 0u;
    if (found == EMBED_NULL)
    {
        EMBED_CALL(font_order_made, FontBakeCtx, .program = program, .glyph = args->glyph, .record = record);
        return;
    }
    record->pieces = found->count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record->piece, .src = found->piece, .bytes = found->count);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record->joined, .src = found->joined, .bytes = found->count);
}

// The facts of the category of the character `code` into the record: its width, its step, its joins and the neighbor
// that it draws onto. A character in no category is 1 cell wide, steps as the font steps, joins nothing and takes a
// cell of its own
EMBED_INLINE void font_facts_put(const FontBakeCtx *args)
{
    FontSheetGlyph *const record = args->record;
    const FontCategory *const category = font_program_category(args->program, args->code);
    record->width = (category != EMBED_NULL) ? category->width : 1u;
    record->step = (category != EMBED_NULL) ? category->step : FONT_DIRECTION_NONE;
    record->joins = (category != EMBED_NULL) ? category->joins : 0u;
    record->onto = (category != EMBED_NULL) ? category->onto : FONT_DIRECTION_NONE;
}

// the form of the glyph of the base `base` in the layer `layer`, or `base` where the layer has none
EMBED_INLINE unsigned int font_form_of(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    for (unsigned int glyph = 0u; (args->layer != FONT_BASE) && (glyph < program->glyphs); glyph += 1u)
    {
        if ((program->glyph[glyph].layer == args->layer) && (program->glyph[glyph].base == args->base))
        {
            return glyph;
        }
    }
    return args->base;
}

// The layer whose tag is `tag`, or FONT_BASE where the tag is empty or no layer has it
EMBED_INLINE unsigned int font_layer_of(const FontBakeCfg *args)
{
    const FontProgram *const program = args->program;
    const embed_word length = (args->tag != EMBED_NULL)
                                  ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->tag, .cap = FONT_PROGRAM_TAG)
                                  : 0u;
    for (unsigned int layer = 0u; (length != 0u) && (length < FONT_PROGRAM_TAG) && (layer < program->layers);
         layer += 1u)
    {
        if ((program->layer[layer].tag[length] == '\0') &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = program->layer[layer].tag, .other = args->tag, .bytes = length) ==
             0))
        {
            return layer;
        }
    }
    return FONT_BASE;
}

unsigned long long font_bake_bytes(const FontBakeCfg *args)
{
    if ((args->pixels < FONT_PROGRAM_PIXELS_MIN) || (args->pixels > FONT_PROGRAM_PIXELS_MAX))
    {
        return 0ULL;
    }
    const FontProgram *const program = args->program;
    return ((unsigned long long)program->coded * EMBED_SIZEOF(FontSheetGlyph)) +
           ((unsigned long long)program->kerns * EMBED_SIZEOF(FontKern));
}

// A design length in pixels, rounded to the nearest. A half goes away from 0
EMBED_INLINE int font_pixels_of(int units, unsigned int pixels, int em)
{
    // a length is within FONT_PROGRAM_EM_MAX of 0 and the scale at most 16 pixels a unit, inside an int
    const int twice = 2 * units * (int)pixels;
    return ((twice < 0) ? (twice - em) : (twice + em)) / (2 * em);
}

// the place of a glyph with no component around it: design units into pixels, with y up
EMBED_INLINE FontMatrix font_cell_place(const FontProgram *program, unsigned int pixels)
{
    return (FontMatrix){(embed_i64)pixels, 0, 0, -(embed_i64)pixels, 0, 0, program->em};
}

// The cell of the glyph `glyph`, `width` cells wide, drawn into `bytes_out` at a byte a pixel, `width` columns a row.
// The share of each stroke comes from `amount`
typedef struct
{
    const FontProgram *program;
    unsigned int glyph;
    unsigned int width;
    unsigned int pixels;
    unsigned int column;
    unsigned int pen;
    const embed_i32 *amount;
    unsigned char *bytes_out;
} FontCoverCtx;
EMBED_INLINE void font_cover_drawn(const FontCoverCtx *args)
{
    FontMade made = {0u, 0u, 0u, args->amount, EMBED_NULL};
    const FontMatrix place = font_cell_place(args->program, args->pixels);
    font_glyph_made(&(FontBakeCtx){
        .program = args->program, .glyph = args->glyph, .place = &place, .made = &made, .pen = args->pen});
    // each pixel goes back through its stroke's matrix to the path, the cell's top left corner at (0, 0)
    EMBED_CALL(font_inverse.draw, FontInverseCfg, .curves = s_curve, .count = made.curves, .matrix = s_matrix,
               .matrices = made.matrices, .fill = 0, .cover = args->bytes_out, .width = args->width * args->column,
               .height = args->pixels);
}

// The record of each glyph with a character, and each kern pair in pixels, into the sheet. The cell of the sheet has
// the size of all of them, and each write is inside it
typedef struct
{
    const FontBakeCfg *bake;
    FontSheet *sheet;
    unsigned int layer;
} FontSheetFillCtx;
EMBED_INLINE void font_sheet_filled(const FontSheetFillCtx *args)
{
    const FontProgram *const program = args->bake->program;
    const FontSheet *const sheet = args->sheet;
    static FontSheetGlyph s_record;
    for (unsigned int at = 0u; at < program->coded; at += 1u)
    {
        const unsigned int base = program->by_code[at].glyph;
        const unsigned int code = program->by_code[at].code;
        const unsigned int drawn =
            EMBED_CALL(font_form_of, FontBakeCtx, .program = program, .layer = args->layer, .base = base);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_record, .val = 0, .bytes = EMBED_SIZEOF(s_record));
        s_record.code = code;
        EMBED_CALL(font_facts_put, FontBakeCtx, .program = program, .code = code, .record = &s_record);
        EMBED_CALL(font_order_put, FontBakeCtx, .program = program, .glyph = drawn, .layer = args->layer,
                   .record = &s_record);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = sheet->cell,
                                                                      .offset = at * EMBED_SIZEOF(FontSheetGlyph),
                                                                      .src = &s_record,
                                                                      .bytes = EMBED_SIZEOF(FontSheetGlyph)});
    }
    for (unsigned int at = 0u; at < program->kerns; at += 1u)
    {
        const FontKern *const kern = &program->kern[at];
        const FontKern pixels_kern = {kern->left, kern->right,
                                      font_pixels_of(kern->units, args->bake->pixels, program->em)};
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = sheet->cell,
                                .offset = sheet->kern_at + (at * EMBED_SIZEOF(FontKern)),
                                .src = &pixels_kern,
                                .bytes = EMBED_SIZEOF(FontKern)});
    }
}

unsigned int font_bake(const FontBakeCfg *args)
{
    FontSheet *const sheet = args->sheet_out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sheet, .val = 0, .bytes = EMBED_SIZEOF(*sheet));
    const FontProgram *const program = args->program;
    if ((args->pixels < FONT_PROGRAM_PIXELS_MIN) || (args->pixels > FONT_PROGRAM_PIXELS_MAX))
    {
        return FONT_PIXELS;
    }
    const unsigned long long bytes = font_bake_bytes(args);
    if (bytes > args->budget)
    {
        return FONT_BUDGET;
    }
    const unsigned int layer = font_layer_of(args);
    sheet->height = args->pixels;
    sheet->column = FONT_PROGRAM_COLUMN(args->pixels);
    const int stepped = (layer != FONT_BASE) && (program->layer[layer].step != FONT_DIRECTION_NONE);
    sheet->step = stepped ? program->layer[layer].step : program->step;
    sheet->line = stepped ? program->layer[layer].line : program->line;
    // the baseline is from 0 to the em, and its pixels are from 0 to the height
    sheet->baseline = (unsigned int)font_pixels_of(program->baseline, args->pixels, program->em);
    sheet->glyphs = program->coded;
    sheet->kerns = program->kerns;
    sheet->kern_at = (unsigned long long)program->coded * EMBED_SIZEOF(FontSheetGlyph);
    sheet->owner = args->owner;
    sheet->cell = (bytes != 0ULL) ? g_platform_guard->movable_buf_alloc(bytes, args->owner) : EMBED_NULL;
    if ((sheet->cell == EMBED_NULL) && (bytes != 0ULL))
    {
        return FONT_NO_CELL;
    }
    EMBED_CALL(font_sheet_filled, FontSheetFillCtx, .bake = args, .sheet = sheet, .layer = layer);
    return FONT_READ;
}

// The share of each stroke that a frame draws, into `amount` at the strokes' numbers. The pieces of the record go in
// groups, and a piece that joins the piece before it stays in that piece's group. Each group before `stroke` is whole,
// and the frame draws no group after it. The frame draws the group `stroke` to `share` thousandths of its length, its
// pieces one after the other
typedef struct
{
    const FontSheetGlyph *record;
    const embed_i64 *length;
    embed_i32 *amount;
    unsigned int stroke;
    unsigned int share;
} FontAmountCtx;
EMBED_INLINE void font_amounts_put(const FontAmountCtx *args)
{
    const FontSheetGlyph *const record = args->record;
    embed_i64 total = 0;
    unsigned int group = 0u;
    for (unsigned int piece = 0u; piece < record->pieces; piece += 1u)
    {
        group += ((piece > 0u) && (record->joined[piece] == 0u)) ? 1u : 0u;
        total += (group == args->stroke) ? args->length[record->piece[piece] - 1u] : 0;
    }
    embed_i64 left = (total * args->share) / 1000;
    group = 0u;
    for (unsigned int piece = 0u; piece < record->pieces; piece += 1u)
    {
        group += ((piece > 0u) && (record->joined[piece] == 0u)) ? 1u : 0u;
        const unsigned int number = record->piece[piece] - 1u;
        const embed_i64 length = args->length[number];
        embed_i32 amount = (group < args->stroke) ? FONT_INVERSE_WHOLE : 0;
        if (group == args->stroke)
        {
            // a part of a stroke is below its whole length, and its share below FONT_INVERSE_WHOLE
            const int part = (left > 0) && (left < length);
            amount = (left > 0) ? FONT_INVERSE_WHOLE : 0;
            amount = part ? (embed_i32)((left * FONT_INVERSE_WHOLE) / length) : amount;
            left -= length;
        }
        args->amount[number] = amount;
    }
}

unsigned int font_bake_frame(const FontBakeCfg *args)
{
    const FontProgram *const program = args->program;
    FontSheetGlyph *const record = args->glyph_out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .val = 0, .bytes = EMBED_SIZEOF(*record));
    if ((args->pixels < FONT_PROGRAM_PIXELS_MIN) || (args->pixels > FONT_PROGRAM_PIXELS_MAX))
    {
        return FONT_PIXELS;
    }
    if ((args->pen < FONT_PROGRAM_PEN_MIN) || (args->pen > FONT_PROGRAM_PEN_MAX) || (args->share > 1000u))
    {
        return FONT_RANGE;
    }
    const unsigned int base = font_program_coded(program, args->code);
    if (base == FONT_BASE)
    {
        return FONT_NAME_UNKNOWN;
    }
    const unsigned int layer = font_layer_of(args);
    const unsigned int drawn = EMBED_CALL(font_form_of, FontBakeCtx, .program = program, .layer = layer, .base = base);
    record->code = args->code;
    EMBED_CALL(font_facts_put, FontBakeCtx, .program = program, .code = args->code, .record = record);
    EMBED_CALL(font_order_put, FontBakeCtx, .program = program, .glyph = drawn, .layer = layer, .record = record);
    static embed_i64 s_length[FONT_PROGRAM_STROKES];
    static embed_i32 s_amount[FONT_PROGRAM_STROKES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_length, .val = 0, .bytes = EMBED_SIZEOF(s_length));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_amount, .val = 0, .bytes = EMBED_SIZEOF(s_amount));
    FontMade measured = {0u, 0u, 0u, EMBED_NULL, s_length};
    const FontMatrix place = font_cell_place(program, args->pixels);
    font_glyph_made(
        &(FontBakeCtx){.program = program, .glyph = drawn, .place = &place, .made = &measured, .pen = args->pen});
    EMBED_CALL(font_amounts_put, FontAmountCtx, .record = record, .length = s_length, .amount = s_amount,
               .stroke = args->stroke, .share = args->share);
    EMBED_CALL(font_cover_drawn, FontCoverCtx, .program = program, .glyph = drawn, .width = record->width,
               .pixels = args->pixels, .column = FONT_PROGRAM_COLUMN(args->pixels), .pen = args->pen,
               .amount = s_amount, .bytes_out = args->cover_out);
    return FONT_READ;
}

int font_sheet_glyph(const FontSheetCfg *args)
{
    const FontSheet *const sheet = args->sheet;
    unsigned int low = 0u;
    unsigned int high = sheet->glyphs;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (!g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = sheet->cell,
                                                                    .offset = middle * EMBED_SIZEOF(FontSheetGlyph),
                                                                    .dst = args->glyph,
                                                                    .bytes = EMBED_SIZEOF(FontSheetGlyph)}))
        {
            return 0;
        }
        if (args->glyph->code == args->code)
        {
            return 1;
        }
        low = (args->glyph->code < args->code) ? (middle + 1u) : low;
        high = (args->glyph->code < args->code) ? high : middle;
    }
    return 0;
}

int font_sheet_kern(const FontSheetCfg *args)
{
    const FontSheet *const sheet = args->sheet;
    unsigned int low = 0u;
    unsigned int high = sheet->kerns;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        FontKern kern = {0u, 0u, 0};
        if (!g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = sheet->cell,
                                    .offset = sheet->kern_at + (middle * EMBED_SIZEOF(FontKern)),
                                    .dst = &kern,
                                    .bytes = EMBED_SIZEOF(FontKern)}))
        {
            return 0;
        }
        if ((kern.left == args->code) && (kern.right == args->right))
        {
            return kern.units;
        }
        const int before = (kern.left < args->code) || ((kern.left == args->code) && (kern.right < args->right));
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return 0;
}

int font_sheet_move(const FontSheetCfg *args)
{
    // the move across and down of each neighbor, clockwise from the cell above, with y down
    static const int s_across[FONT_DIRECTIONS] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int s_down[FONT_DIRECTIONS] = {-1, -1, 0, 1, 1, 1, 0, -1};
    const int known = args->direction < FONT_DIRECTIONS;
    *args->across_out = known ? s_across[args->direction] : 0;
    *args->down_out = known ? s_down[args->direction] : 0;
    return known;
}

void font_sheet_release(const FontSheetCfg *args)
{
    FontSheet *const sheet = args->sheet_out;
    if (sheet->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(sheet->cell, sheet->owner);
        sheet->cell = EMBED_NULL;
    }
}
