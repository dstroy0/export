// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webp_read.c: the file of a WebP image read, a RIFF file as section 2 of RFC 9649 gives it. The walk goes over the
// chunks once and keeps the places of those that make the picture. They are the alpha, and the colors in one of the two
// forms.
// An animation has them in the chunk of each frame, and the walk takes its first frame.
//
// The colors of a lossy image and its alpha are two images, and the alpha goes over the colors last. A chunk that no
// part of the picture needs, such as a profile of colors, stays unread
#include "webp.h"

#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "../vp8/vp8.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "webp_internal.h"

// the bytes of the head of a chunk, of the head of the file, of the chunk VP8X, and of a frame before its image
#define WEBP_CHUNK_BYTES 8ULL
#define WEBP_RIFF_BYTES 12ULL
#define WEBP_EXTENDED_BYTES 10ULL
#define WEBP_FRAME_BYTES 16ULL
// the flag of the chunk VP8X that the file is an animation
#define WEBP_FLAG_ANIMATED 0x02u
// the ways that the alpha has its bytes, and the filters of its rows
#define WEBP_ALPHA_PLAIN 0u
#define WEBP_ALPHA_LOSSLESS 1u
#define WEBP_FILTER_ACROSS 1u
#define WEBP_FILTER_DOWN 2u
#define WEBP_FILTER_BOTH 3u

_Static_assert((WEBP_READ == VP8_READ) && (WEBP_UNREAD == VP8_UNREAD) && (WEBP_LARGE == VP8_LARGE) &&
                   (WEBP_NO_CELL == VP8_NO_CELL),
               "webp_read.c: the answers of the two readers must have the same numbers");

// a run of bytes of the file, EMBED_NULL where the file does not have it
typedef struct
{
    const unsigned char *at;
    unsigned long long size;
} WebpBytes;

// The parts of a file. `width` and `height` are the sides of the picture, and `animated` is 1 where it is an animation.
// Then come the bytes of the alpha, of the lossy colors and of the lossless image. The frame has its own sides, and its
// place in the picture
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int animated;
    unsigned int frames;
    WebpBytes alpha;
    WebpBytes lossy;
    WebpBytes lossless;
    unsigned int frame_width;
    unsigned int frame_height;
    unsigned int left;
    unsigned int top;
} WebpParts;

// the number of the three bytes at `at`, the low byte first
static unsigned int webp_three_read(const unsigned char *at)
{
    // each byte widens before its shift
    return (unsigned int)at[0] | ((unsigned int)at[1] << 8u) | ((unsigned int)at[2] << 16u);
}

// whether the four letters at `at` are `letters`
static int webp_letters(const unsigned char *at, const char *letters)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = at, .other = letters, .bytes = 4u) == 0;
}

// The chunk at `*at` of `bytes`, its four letters into `letters` and its bytes into `chunk`. `*at` goes past it. 1, or
// 0 where no whole chunk is there
static int webp_chunk_taken(const WebpBytes *bytes, unsigned long long *at, const unsigned char **letters,
                            WebpBytes *chunk)
{
    if ((*at > bytes->size) || ((bytes->size - *at) < WEBP_CHUNK_BYTES))
    {
        return 0;
    }
    const unsigned char *const head = bytes->at + *at;
    const unsigned long long size =
        (unsigned long long)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 4u, .width = MMGR_ENDIAN_32);
    if (size > (bytes->size - *at - WEBP_CHUNK_BYTES))
    {
        return 0;
    }
    *letters = head;
    *chunk = (WebpBytes){head + WEBP_CHUNK_BYTES, size};
    // a chunk of an odd count has a byte after it
    *at += WEBP_CHUNK_BYTES + size + (size & 1ULL);
    return 1;
}

// the chunk `chunk` of the letters `letters` kept in `parts` where it is a part of the picture, and the first of it
static void webp_part_kept(WebpParts *parts, const unsigned char *letters, WebpBytes chunk)
{
    const int done = (parts->lossy.at != EMBED_NULL) || (parts->lossless.at != EMBED_NULL);
    if (done)
    {
        return;
    }
    if (webp_letters(letters, "ALPH"))
    {
        parts->alpha = chunk;
    }
    else if (webp_letters(letters, "VP8 "))
    {
        parts->lossy = chunk;
    }
    else if (webp_letters(letters, "VP8L"))
    {
        parts->lossless = chunk;
    }
}

// the frame of the chunk `chunk` of an animation into `parts`. 1, or 0 where the chunk is too small
static int webp_frame_kept(WebpParts *parts, WebpBytes chunk)
{
    if (chunk.size < WEBP_FRAME_BYTES)
    {
        return 0;
    }
    parts->left = webp_three_read(chunk.at) * 2u;
    parts->top = webp_three_read(chunk.at + 3u) * 2u;
    parts->frame_width = webp_three_read(chunk.at + 6u) + 1u;
    parts->frame_height = webp_three_read(chunk.at + 9u) + 1u;
    const WebpBytes image = {chunk.at + WEBP_FRAME_BYTES, chunk.size - WEBP_FRAME_BYTES};
    unsigned long long at = 0ULL;
    const unsigned char *letters = EMBED_NULL;
    WebpBytes inner;
    while (webp_chunk_taken(&image, &at, &letters, &inner))
    {
        webp_part_kept(parts, letters, inner);
    }
    return 1;
}

// the sides of the image of `parts` as its own bytes give them. The answer is WEBP_READ or WEBP_UNREAD
static unsigned int webp_image_sized(const WebpParts *parts, unsigned int *width, unsigned int *height)
{
    if (parts->lossless.at != EMBED_NULL)
    {
        return EMBED_CALL(webp_lossless_sized, WebpLosslessReadCfg, .bytes = parts->lossless.at,
                          .size = parts->lossless.size, .width_out = width, .height_out = height);
    }
    return (parts->lossy.at == EMBED_NULL)
               ? WEBP_UNREAD
               : EMBED_CALL(formats_vp8.sized, Vp8Cfg, .coded = parts->lossy.at, .coded_bytes = parts->lossy.size,
                            .width_out = width, .height_out = height);
}

// The parts of the file of `args` into `parts`. The answer is WEBP_READ, or WEBP_UNREAD for a file that is not whole up
// to its first picture
static unsigned int webp_parts_found(const WebpCfg *args, WebpParts *parts)
{
    const unsigned char *const file = args->file;
    *parts = (WebpParts){0};
    if ((file == EMBED_NULL) || (args->file_bytes < WEBP_RIFF_BYTES) || !webp_letters(file, "RIFF") ||
        !webp_letters(file + 8u, "WEBP"))
    {
        return WEBP_UNREAD;
    }
    // the count of the head can be less than the bytes of the file, and the rest is no part of it
    const unsigned long long given =
        (unsigned long long)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = file + 4u, .width = MMGR_ENDIAN_32) +
        WEBP_CHUNK_BYTES;
    const WebpBytes bytes = {file, (given < args->file_bytes) ? given : args->file_bytes};
    unsigned long long at = WEBP_RIFF_BYTES;
    const unsigned char *letters = EMBED_NULL;
    WebpBytes chunk;
    while (webp_chunk_taken(&bytes, &at, &letters, &chunk))
    {
        if (webp_letters(letters, "VP8X") && (chunk.size >= WEBP_EXTENDED_BYTES))
        {
            parts->animated = ((chunk.at[0] & WEBP_FLAG_ANIMATED) != 0u) ? 1u : 0u;
            parts->width = webp_three_read(chunk.at + 4u) + 1u;
            parts->height = webp_three_read(chunk.at + 7u) + 1u;
        }
        else if (webp_letters(letters, "ANMF"))
        {
            if ((parts->frames == 0u) && !webp_frame_kept(parts, chunk))
            {
                return WEBP_UNREAD;
            }
            parts->frames += 1u;
        }
        else if (parts->animated == 0u)
        {
            webp_part_kept(parts, letters, chunk);
        }
    }
    unsigned int width = 0u;
    unsigned int height = 0u;
    if (webp_image_sized(parts, &width, &height) != WEBP_READ)
    {
        return WEBP_UNREAD;
    }
    if (parts->frames == 0u)
    {
        // a still image is the whole picture
        parts->frame_width = width;
        parts->frame_height = height;
        parts->width = (parts->width == 0u) ? width : parts->width;
        parts->height = (parts->height == 0u) ? height : parts->height;
        parts->frames = 1u;
        const int covers = (parts->width == width) && (parts->height == height);
        return covers ? WEBP_READ : WEBP_UNREAD;
    }
    // the sides and the place of a frame are below 2^25
    const int inside = (parts->frame_width == width) && (parts->frame_height == height) &&
                       ((parts->left + width) <= parts->width) && ((parts->top + height) <= parts->height);
    return inside ? WEBP_READ : WEBP_UNREAD;
}

// `value` between 0 and 255
EMBED_INLINE unsigned int webp_alpha_held(int value)
{
    // the value is 0 to 255 after the two tests
    return (unsigned int)((value < 0) ? 0 : ((value > 255) ? 255 : value));
}

// The filter `filter` taken off the `width` by `height` bytes at `alpha`. A byte is its difference from the one to its
// left or the one above it. The last filter takes the sum of the two less the one across the corner
static void webp_alpha_joined(unsigned char *alpha, unsigned int width, unsigned int height, unsigned int filter)
{
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        unsigned char *const row = alpha + ((unsigned long long)y * width);
        const unsigned char *const above = (y != 0u) ? (row - width) : EMBED_NULL;
        // the first byte of a row takes the one above it, and that of the first row takes 0
        unsigned int before = (above != EMBED_NULL) ? above[0] : 0u;
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            const int inside = (x != 0u) && (above != EMBED_NULL);
            unsigned int guess = before;
            if (inside && (filter == WEBP_FILTER_DOWN))
            {
                guess = above[x];
            }
            else if (inside && (filter == WEBP_FILTER_BOTH))
            {
                // three bytes
                guess = webp_alpha_held((int)before + (int)above[x] - (int)above[x - 1u]);
            }
            before = (row[x] + guess) & 0xffu;
            // the mask leaves a byte
            row[x] = (unsigned char)before;
        }
    }
}

// The alpha of `parts` read into `alpha`, a byte for each pixel of the frame. `room` holds a color for each of them.
// The answer is WEBP_READ, WEBP_UNREAD or WEBP_NO_CELL
static unsigned int webp_alpha_put(const WebpCfg *args, const WebpParts *parts, unsigned char *alpha, Color *room)
{
    const unsigned long long count = (unsigned long long)parts->frame_width * parts->frame_height;
    if (parts->alpha.size < 1ULL)
    {
        return WEBP_UNREAD;
    }
    const unsigned int head = parts->alpha.at[0];
    const unsigned int way = head & 3u;
    const unsigned char *const bytes = parts->alpha.at + 1u;
    const unsigned long long size = parts->alpha.size - 1ULL;
    if (way == WEBP_ALPHA_PLAIN)
    {
        if (size < count)
        {
            return WEBP_UNREAD;
        }
        // the count is that of the pixels of a frame, which fits a size
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = alpha, .src = bytes, .bytes = (embed_word)count);
    }
    else
    {
        const unsigned int answer =
            (way != WEBP_ALPHA_LOSSLESS)
                ? WEBP_UNREAD
                : EMBED_CALL(webp_lossless_read, WebpLosslessReadCfg, .bytes = bytes, .size = size,
                             .width = parts->frame_width, .height = parts->frame_height, .headed = 0, .pixels = room,
                             .owner = args->owner);
        if (answer != WEBP_READ)
        {
            return answer;
        }
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            // green is a byte
            alpha[at] = (unsigned char)GREEN_OF(room[at]);
        }
    }
    const unsigned int filter = (head >> 2u) & 3u;
    if (filter != 0u)
    {
        webp_alpha_joined(alpha, parts->frame_width, parts->frame_height, filter);
    }
    return WEBP_READ;
}

// the lossy image of `parts` read into `pixels` with its alpha. The answer is WEBP_READ or a refusal
static unsigned int webp_lossy_read(const WebpCfg *args, const WebpParts *parts, Color *pixels)
{
    const Raster raster = {.width = parts->frame_width, .height = parts->frame_height, .pixels = pixels};
    const unsigned long long count = (unsigned long long)raster.width * raster.height;
    unsigned char *alpha = EMBED_NULL;
    unsigned int answer = WEBP_READ;
    if (parts->alpha.at != EMBED_NULL)
    {
        // a side is at most 16384, and the bytes fit a size
        alpha = g_platform_guard->temporary_buf_alloc((embed_word)count, args->owner);
        // the pixels are the room of the alpha, as the colors come after it
        answer = (alpha == EMBED_NULL) ? WEBP_NO_CELL : webp_alpha_put(args, parts, alpha, pixels);
    }
    answer = (answer == WEBP_READ)
                 ? EMBED_CALL(formats_vp8.read, Vp8Cfg, .coded = parts->lossy.at, .coded_bytes = parts->lossy.size,
                              .picture = &raster, .owner = args->owner)
                 : answer;
    for (unsigned long long at = 0ULL; (answer == WEBP_READ) && (alpha != EMBED_NULL) && (at < count); at += 1ULL)
    {
        pixels[at] = (pixels[at] & 0x00ffffffu) | ((Color)alpha[at] << 24u);
    }
    if (alpha != EMBED_NULL)
    {
        g_platform_guard->buf_release(alpha, args->owner);
    }
    return answer;
}

unsigned int webp_sized(const WebpCfg *args)
{
    WebpParts parts;
    const unsigned int answer = webp_parts_found(args, &parts);
    if (answer == WEBP_READ)
    {
        *args->image = (WebpPicture){.width = parts.width, .height = parts.height, .frames = parts.frames};
    }
    return answer;
}

unsigned int webp_read(const WebpCfg *args)
{
    WebpParts parts;
    if (webp_parts_found(args, &parts) != WEBP_READ)
    {
        return WEBP_UNREAD;
    }
    // the sides are at most 2^24
    const unsigned long long count = (unsigned long long)parts.width * parts.height;
    if (count > args->capacity)
    {
        return WEBP_LARGE;
    }
    Raster *const picture = args->picture;
    const int covers = (parts.frame_width == parts.width) && (parts.frame_height == parts.height);
    // the pixels are in the memory of the caller, and their bytes fit a size
    const embed_word bytes = (embed_word)parts.frame_width * parts.frame_height * EMBED_SIZEOF(Color);
    // a frame smaller than the picture reads into a cell of its own
    Color *const pixels =
        covers ? picture->pixels : (Color *)(void *)g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (pixels == EMBED_NULL)
    {
        return WEBP_NO_CELL;
    }
    const unsigned int answer =
        (parts.lossless.at != EMBED_NULL)
            ? EMBED_CALL(webp_lossless_read, WebpLosslessReadCfg, .bytes = parts.lossless.at,
                         .size = parts.lossless.size, .width = parts.frame_width, .height = parts.frame_height,
                         .headed = 1, .pixels = pixels, .owner = args->owner)
            : webp_lossy_read(args, &parts, pixels);
    if (!covers && (answer == WEBP_READ))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = picture->pixels, .val = 0u,
                   .bytes = (embed_word)count * EMBED_SIZEOF(Color));
        for (unsigned int y = 0u; y < parts.frame_height; y += 1u)
        {
            Color *const to = picture->pixels + (((unsigned long long)parts.top + y) * parts.width) + parts.left;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = pixels + ((unsigned long long)y * parts.frame_width),
                       .bytes = (embed_word)parts.frame_width * EMBED_SIZEOF(Color));
        }
    }
    if (!covers)
    {
        g_platform_guard->buf_release(pixels, args->owner);
    }
    if (answer == WEBP_READ)
    {
        picture->width = parts.width;
        picture->height = parts.height;
    }
    return answer;
}
