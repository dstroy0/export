// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webp.c: the file of a WebP image, a RIFF file as section 2 of RFC 9649 gives it. A still image is one
// chunk. A lossy one with an alpha has the chunk VP8X, then the alpha and the colors in a chunk each. An animation has
// the chunks VP8X and ANIM, then a chunk ANMF for each frame with the chunks of its image
#include "webp.h"

#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "../vp8/vp8.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "webp_internal.h"

// the bytes of the head of a chunk, of the head of the file, and of a frame before its image
#define WEBP_CHUNK_BYTES 8ULL
#define WEBP_RIFF_BYTES 12ULL
#define WEBP_FRAME_BYTES 16ULL
// the bytes of the chunks VP8X and ANIM with no head
#define WEBP_EXTENDED_BYTES 10u
#define WEBP_ANIM_BYTES 6u
_Static_assert((WEBP_RIFF_BYTES + (2ULL * WEBP_CHUNK_BYTES) + WEBP_EXTENDED_BYTES + WEBP_ANIM_BYTES) == WEBP_HEAD_BYTES,
               "webp.c: the head of an animation must have the bytes that webp.h gives");
// the flags of the chunk VP8X, and the flag of a frame that covers the frame before it with no blend
#define WEBP_FLAG_ALPHA 0x10u
#define WEBP_FLAG_ANIMATED 0x02u
#define WEBP_FLAG_COVERS 0x02u
// the most bytes that the head of a RIFF file can give, which is even
#define WEBP_FILE_MOST 0xfffffff6ULL
// webp_bound gives below nine bytes for each pixel of the largest image
_Static_assert((9ULL * (WEBP_SIDE + 1ULL) * (WEBP_SIDE + 1ULL)) < WEBP_FILE_MOST,
               "webp.c: the chunks of each image must fit the head of a file");

_Static_assert((WEBP_SIDE == VP8_SIDE) && (WEBP_QUALITY_MOST == VP8_QUALITY_MOST) &&
                   (WEBP_EFFORT_MOST == VP8_EFFORT_MOST),
               "webp.c: each image and each setting of a lossy file must be one that VP8 takes");
_Static_assert((WEBP_WRITTEN == VP8_WRITTEN) && (WEBP_RANGE == VP8_RANGE) && (WEBP_LARGE == VP8_LARGE) &&
                   (WEBP_NO_CELL == VP8_NO_CELL),
               "webp.c: the answers of the two writers must have the same numbers");
// the first byte of the chunk of an alpha: a lossless image, with no filter
#define WEBP_ALPHA_LOSSLESS 1u

// `value` put at `out` in 32 bits, the low byte first
static void webp_long_put(unsigned char *out, unsigned int value)
{
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out, .val = value, .width = MMGR_ENDIAN_32);
}

// `value` put at `out` in 24 bits, the low byte first
static void webp_three_put(unsigned char *out, unsigned int value)
{
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out, .val = value & 0xffffu, .width = MMGR_ENDIAN_16);
    // the value is below 2^24
    out[2] = (unsigned char)(value >> 16u);
}

// the head of a chunk put at `out`: its four letters and the count of its bytes
static void webp_chunk_put(unsigned char *out, const char *letters, unsigned int bytes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = letters, .bytes = 4u);
    webp_long_put(out + 4u, bytes);
}

unsigned long long webp_bound(const WebpCfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > WEBP_SIDE) || (args->height > WEBP_SIDE))
    {
        return 0ULL;
    }
    const unsigned long long lossless =
        EMBED_CALL(webp_lossless_bound, WebpLosslessCfg, .width = args->width, .height = args->height);
    const unsigned long long colors =
        args->lossy ? EMBED_CALL(vp8_bound, Vp8Cfg, .width = args->width, .height = args->height) : 0ULL;
    // the head of the file with its chunk VP8X, or that of a frame, then the heads of two chunks with an odd byte each
    return lossless + colors + WEBP_RIFF_BYTES + (4ULL * WEBP_CHUNK_BYTES) + WEBP_FRAME_BYTES + 3ULL;
}

// The head of the chunk `letters` put at `at` of the room, over the `bytes` bytes that stand after it. The answer is
// the bytes of the chunk, an even count, or 0 where the room does not hold them
static unsigned long long webp_chunk_closed(const WebpCfg *args, unsigned long long at, const char *letters,
                                            unsigned long long bytes)
{
    const unsigned long long end = at + WEBP_CHUNK_BYTES + bytes;
    const unsigned long long odd = bytes & 1ULL;
    if ((end + odd) > args->room)
    {
        return 0ULL;
    }
    // the count of the bytes is below 2^32
    webp_chunk_put(args->out + at, letters, (unsigned int)bytes);
    if (odd != 0ULL)
    {
        args->out[end] = 0u;
    }
    return WEBP_CHUNK_BYTES + bytes + odd;
}

// `raster` put as a lossless image at `at` of the room, with its bytes into `size`
static unsigned int webp_lossless_at(const WebpCfg *args, const Raster *raster, unsigned long long at, int headed,
                                     unsigned long long *size)
{
    if (args->room <= at)
    {
        return WEBP_LARGE;
    }
    WebpBits writer = {.out = args->out + at, .room = args->room - at};
    const unsigned int answer =
        EMBED_CALL(webp_lossless_put, WebpLosslessCfg, .width = args->width, .height = args->height, .raster = raster,
                   .effort = args->effort, .headed = headed, .writer = &writer, .owner = args->owner);
    *size = writer.at;
    return answer;
}

// The alpha of the raster in the green of `out`. The answer is 1 where a pixel is not opaque
static unsigned int webp_alpha_read(const WebpCfg *args, Color *out)
{
    unsigned int least = 255u;
    for (unsigned int y = 0u; y < args->height; y += 1u)
    {
        const Color *const row = &args->raster->pixels[(unsigned long long)y * args->raster->width];
        Color *const to = &out[(unsigned long long)y * args->width];
        for (unsigned int x = 0u; x < args->width; x += 1u)
        {
            const unsigned int alpha = ALPHA_OF(row[x]);
            to[x] = WEBP_BLACK | (alpha << 8u);
            least = (alpha < least) ? alpha : least;
        }
    }
    return (least != 255u) ? 1u : 0u;
}

// The colors of the raster into `out`. A clear pixel takes the color of the pixel before it in its row. In a row with
// none before, it takes that of the row above. Thus the edge of a shape has its own color on both sides, and codes in
// fewer bits. Where the colors carry their alpha, a clear pixel is black, and it stays so
static void webp_colors_filled(const WebpCfg *args, Color *out)
{
    for (unsigned int y = 0u; y < args->height; y += 1u)
    {
        const Color *const row = &args->raster->pixels[(unsigned long long)y * args->raster->width];
        Color *const to = &out[(unsigned long long)y * args->width];
        const Color *const above = (y != 0u) ? (to - args->width) : EMBED_NULL;
        Color before = 0u;
        for (unsigned int x = 0u; x < args->width; x += 1u)
        {
            const int clear = (ALPHA_OF(row[x]) == 0u) && !args->multiplied;
            const Color over = (above != EMBED_NULL) ? above[x] : 0u;
            before = clear ? ((before != 0u) ? before : over) : row[x];
            to[x] = before;
            before = (clear && (before == over)) ? 0u : before;
        }
    }
}

// The chunks of the lossy image of `args` put at `at` of the room, with their bytes into `size`. `alpha_out` is 1 where
// the first of them is an alpha
static unsigned int webp_lossy_chunks(const WebpCfg *args, unsigned long long at, unsigned long long *size,
                                      unsigned int *alpha_out)
{
    // both sides are at most 16383, and the bytes fit a size
    const embed_word bytes = (embed_word)args->width * args->height * EMBED_SIZEOF(Color);
    Color *const pixels = (Color *)(void *)g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (pixels == EMBED_NULL)
    {
        return WEBP_NO_CELL;
    }
    const Raster raster = {.width = args->width, .height = args->height, .pixels = pixels};
    unsigned long long done = 0ULL;
    unsigned int answer = WEBP_WRITTEN;
    *alpha_out = webp_alpha_read(args, pixels);
    if (*alpha_out != 0u)
    {
        unsigned long long coded = 0ULL;
        const unsigned long long data = at + WEBP_CHUNK_BYTES;
        answer = webp_lossless_at(args, &raster, data + 1ULL, 0, &coded);
        if (answer == WEBP_WRITTEN)
        {
            args->out[data] = WEBP_ALPHA_LOSSLESS;
            done = webp_chunk_closed(args, at, "ALPH", coded + 1ULL);
            answer = (done != 0ULL) ? WEBP_WRITTEN : WEBP_LARGE;
        }
    }
    const unsigned long long next = at + done + WEBP_CHUNK_BYTES;
    if ((answer == WEBP_WRITTEN) && (args->room <= next))
    {
        answer = WEBP_LARGE;
    }
    if (answer == WEBP_WRITTEN)
    {
        unsigned long long coded = 0ULL;
        webp_colors_filled(args, pixels);
        answer = EMBED_CALL(vp8_frame, Vp8Cfg, .width = args->width, .height = args->height, .raster = &raster,
                            .quality = args->quality, .effort = args->effort, .out = args->out + next,
                            .room = args->room - next, .size_out = &coded, .owner = args->owner);
        const unsigned long long closed =
            (answer == VP8_WRITTEN) ? webp_chunk_closed(args, at + done, "VP8 ", coded) : 0ULL;
        answer = ((answer == VP8_WRITTEN) && (closed == 0ULL)) ? WEBP_LARGE : answer;
        done += closed;
    }
    g_platform_guard->buf_release(pixels, args->owner);
    *size = done;
    return answer;
}

// The chunks of the image of `args` put at `at` of the room, with their bytes into `size`. They are an even count
static unsigned int webp_image_chunks(const WebpCfg *args, unsigned long long at, unsigned long long *size,
                                      unsigned int *alpha_out)
{
    *alpha_out = 0u;
    if ((webp_bound(args) == 0ULL) || (args->effort > WEBP_EFFORT_MOST) || (args->quality > WEBP_QUALITY_MOST))
    {
        return WEBP_RANGE;
    }
    if (args->lossy)
    {
        return webp_lossy_chunks(args, at, size, alpha_out);
    }
    unsigned long long coded = 0ULL;
    const unsigned int answer = webp_lossless_at(args, args->raster, at + WEBP_CHUNK_BYTES, 1, &coded);
    if (answer != WEBP_WRITTEN)
    {
        return answer;
    }
    *size = webp_chunk_closed(args, at, "VP8L", coded);
    return (*size != 0ULL) ? WEBP_WRITTEN : WEBP_LARGE;
}

// the head of a RIFF file put at `out`, whose chunks have `bytes` bytes
static void webp_riff_put(unsigned char *out, unsigned long long bytes)
{
    // the caller holds the count below 2^32
    webp_chunk_put(out, "RIFF", (unsigned int)(bytes + 4ULL));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + 8u, .src = "WEBP", .bytes = 4u);
}

// the chunk VP8X of an image of `args` with the flags `flags` put at `out`
static void webp_extended_put(const WebpCfg *args, unsigned char *out, unsigned int flags)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .val = 0, .bytes = WEBP_CHUNK_BYTES + WEBP_EXTENDED_BYTES);
    webp_chunk_put(out, "VP8X", WEBP_EXTENDED_BYTES);
    // the flags fit a byte
    out[8] = (unsigned char)flags;
    webp_three_put(out + 12u, args->width - 1u);
    webp_three_put(out + 15u, args->height - 1u);
}

unsigned int webp_written(const WebpCfg *args)
{
    unsigned long long size = 0ULL;
    unsigned int alpha = 0u;
    // a lossy image leaves the room of the chunk VP8X, which it needs for its alpha
    const unsigned long long extended = args->lossy ? (WEBP_CHUNK_BYTES + WEBP_EXTENDED_BYTES) : 0ULL;
    const unsigned int answer = webp_image_chunks(args, WEBP_RIFF_BYTES + extended, &size, &alpha);
    if (answer != WEBP_WRITTEN)
    {
        return answer;
    }
    if (args->lossy)
    {
        webp_extended_put(args, args->out + WEBP_RIFF_BYTES, (alpha != 0u) ? WEBP_FLAG_ALPHA : 0u);
    }
    webp_riff_put(args->out, extended + size);
    *args->size_out = WEBP_RIFF_BYTES + extended + size;
    return WEBP_WRITTEN;
}

unsigned int webp_frame(const WebpCfg *args)
{
    if (args->delay > WEBP_DELAY_MAX)
    {
        return WEBP_RANGE;
    }
    unsigned long long size = 0ULL;
    unsigned int alpha = 0u;
    const unsigned int answer = webp_image_chunks(args, WEBP_CHUNK_BYTES + WEBP_FRAME_BYTES, &size, &alpha);
    if (answer != WEBP_WRITTEN)
    {
        return answer;
    }
    unsigned char *const data = args->out + WEBP_CHUNK_BYTES;
    // the image chunk is below 2^32 with the bytes of its frame
    webp_chunk_put(args->out, "ANMF", (unsigned int)(WEBP_FRAME_BYTES + size));
    webp_three_put(data, 0u);
    webp_three_put(data + 3u, 0u);
    webp_three_put(data + 6u, args->width - 1u);
    webp_three_put(data + 9u, args->height - 1u);
    webp_three_put(data + 12u, args->delay);
    data[15] = WEBP_FLAG_COVERS;
    *args->size_out = WEBP_CHUNK_BYTES + WEBP_FRAME_BYTES + size;
    return WEBP_WRITTEN;
}

unsigned int webp_head(const WebpCfg *args)
{
    if (webp_bound(args) == 0ULL)
    {
        return WEBP_RANGE;
    }
    if ((args->room < WEBP_HEAD_BYTES) || (args->bytes > (WEBP_FILE_MOST - WEBP_HEAD_BYTES)))
    {
        return WEBP_LARGE;
    }
    unsigned char *const out = args->out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .val = 0, .bytes = WEBP_HEAD_BYTES);
    webp_riff_put(out, (WEBP_HEAD_BYTES - WEBP_RIFF_BYTES) + args->bytes);
    unsigned char *const extended = out + WEBP_RIFF_BYTES;
    webp_extended_put(args, extended, WEBP_FLAG_ANIMATED | (args->alpha ? WEBP_FLAG_ALPHA : 0u));
    unsigned char *const animated = extended + WEBP_CHUNK_BYTES + WEBP_EXTENDED_BYTES;
    webp_chunk_put(animated, "ANIM", WEBP_ANIM_BYTES);
    // the ground is clear, and a count of 0 repeats with no end
    animated[12] = args->forever ? 0u : 1u;
    *args->size_out = WEBP_HEAD_BYTES;
    return WEBP_WRITTEN;
}
