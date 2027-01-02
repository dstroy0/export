// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webp_lossless_read.c: a lossless WebP image read, as section 3 of RFC 9649 gives it. The transforms come first, then
// the pixels under their codes. The inverse transforms then go over the pixels, the last one first (webp_back.c).
//
// An image has groups of five codes: green with the lengths and the cache, red, blue, alpha, and the distances. A small
// image of its own says which group each block of pixels has. A code reads through a table of its first bits. A longer
// code goes on a bit at a time, as only rare symbols have one.
//
// An image comes from outside the program. Each code must be whole. Each copy must start inside the pixels before
// it and end inside the image. A read past the last byte is a refusal
#include "webp_internal.h"

#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"
#include "webp.h"

// The codes of a group, and the place of each in it
#define WEBP_CODES 5u
#define WEBP_CODE_GREEN 0u
#define WEBP_CODE_RED 1u
#define WEBP_CODE_BLUE 2u
#define WEBP_CODE_ALPHA 3u
#define WEBP_CODE_DISTANCE 4u
// the symbols of a literal, of the lengths, of the distances, and of the lengths of the codes
#define WEBP_LITERALS 256u
#define WEBP_LENGTHS 24u
#define WEBP_DISTANCES 40u
#define WEBP_LENGTH_CODES 19u
// the most bits of a cache of colors, and the most symbols of a code with that cache
#define WEBP_CACHE_MOST 11u
#define WEBP_SYMBOLS_MOST (WEBP_LITERALS + WEBP_LENGTHS + (1u << WEBP_CACHE_MOST))
// the most bits of a code, those that its table reads at once, and the bits of a length in a place of the table
#define WEBP_LENGTH_MOST 15u
#define WEBP_ROOT_BITS 8u
#define WEBP_ROOT (1u << WEBP_ROOT_BITS)
#define WEBP_LENGTH_BITS 4u
// the multiplier of the hash of the cache
#define WEBP_CACHE_MULTIPLIER 0x1e35a7bdu
// the distance codes that name a pixel near the one in work
#define WEBP_NEAR 120u
// the byte that a lossless image starts with
#define WEBP_LOSSLESS_MARK 0x2fu

// The reader of the bits of an image, the low bit of a byte first. `value` has the `count` bits that wait. `at` counts
// the bytes that went into it, those past the end too, which are 0
typedef struct
{
    const unsigned char *in;
    unsigned long long size;
    unsigned long long at;
    unsigned long long value;
    unsigned int count;
} WebpReader;

// One code. A place of `root` has the symbol of the code that starts with the bits of the place, over the four bits of
// its length. It is 0 for a code that is longer than the root. `starts` is the first code of each length, and `places`
// the place of its symbol in `symbols`. `counts` is the count of the codes of each length. `only` is 1 for a code of
// one symbol, which has no bits
typedef struct
{
    unsigned short root[WEBP_ROOT];
    unsigned short counts[WEBP_LENGTH_MOST + 1u];
    unsigned short places[WEBP_LENGTH_MOST + 1u];
    unsigned int starts[WEBP_LENGTH_MOST + 1u];
    unsigned short *symbols;
    unsigned int only;
} WebpCode;

// An image stream in work: its reader and its size, then its cache of colors with the bits of its place, 0 for none
typedef struct
{
    WebpReader *reader;
    unsigned int width;
    unsigned int height;
    unsigned int cache_bits;
    Color *cache;
    const CellOwner *owner;
} WebpStream;

// the codes of an image: its groups, and the image that says the group of each block of `1 << bits` pixels a side.
// `blocks` is EMBED_NULL for an image of one group
typedef struct
{
    WebpCode *codes;
    Color *blocks;
    unsigned int bits;
    unsigned int across;
    unsigned int groups;
} WebpGroups;

// at least 32 bits put into the reader, with zeros past the last byte
EMBED_INLINE void webp_reader_filled(WebpReader *reader)
{
    if (reader->count >= 32u)
    {
        return;
    }
    if ((reader->size >= 4ULL) && (reader->at <= (reader->size - 4ULL)))
    {
        reader->value |= (unsigned long long)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = reader->in + reader->at,
                                                        .width = MMGR_ENDIAN_32)
                         << reader->count;
        reader->at += 4ULL;
        reader->count += 32u;
        return;
    }
    while (reader->count < 32u)
    {
        const unsigned long long byte = (reader->at < reader->size) ? reader->in[reader->at] : 0ULL;
        reader->value |= byte << reader->count;
        reader->at += 1ULL;
        reader->count += 8u;
    }
}

// the next `count` bits, 32 at most
static unsigned int webp_bits_read(WebpReader *reader, unsigned int count)
{
    webp_reader_filled(reader);
    // the mask leaves 32 bits
    const unsigned int value = (unsigned int)(reader->value & ((1ULL << count) - 1ULL));
    reader->value >>= count;
    reader->count -= count;
    return value;
}

// whether the reader took more bits than its bytes have
static int webp_reader_past(const WebpReader *reader)
{
    return ((reader->at * 8ULL) - reader->count) > (reader->size * 8ULL);
}

// the low `count` bits of `value` in the other order
static unsigned int webp_turned(unsigned int value, unsigned int count)
{
    unsigned int turned = 0u;
    for (unsigned int bit = 0u; bit < count; bit += 1u)
    {
        turned |= ((value >> bit) & 1u) << (count - 1u - bit);
    }
    return turned;
}

// The code of the `count` lengths `lengths` made into `code`, whose symbols go to the room `code->symbols`. 1, or 0 for
// lengths that leave a code with no symbol or give one code to two
static int webp_code_made(WebpCode *code, const unsigned char *lengths, unsigned int count)
{
    unsigned int used = 0u;
    unsigned int last = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = code->counts, .val = 0u, .bytes = EMBED_SIZEOF(code->counts));
    for (unsigned int symbol = 0u; symbol < count; symbol += 1u)
    {
        code->counts[lengths[symbol]] += 1u;
        used += (lengths[symbol] != 0u) ? 1u : 0u;
        last = (lengths[symbol] != 0u) ? symbol : last;
    }
    code->counts[0] = 0u;
    code->only = (used <= 1u) ? 1u : 0u;
    if (used <= 1u)
    {
        // a code of no symbol reads as one of the symbol 0. A symbol is below 2^12
        code->symbols[0] = (unsigned short)last;
        return 1;
    }
    unsigned int next[WEBP_LENGTH_MOST + 1u];
    unsigned int start = 0u;
    unsigned int place = 0u;
    // the codes that stay free at the length in work
    long long left = 1LL;
    for (unsigned int length = 1u; length <= WEBP_LENGTH_MOST; length += 1u)
    {
        left = (left * 2LL) - (long long)code->counts[length];
        start = (start + code->counts[length - 1u]) << 1u;
        code->starts[length] = start;
        // a place is below WEBP_SYMBOLS_MOST
        code->places[length] = (unsigned short)place;
        next[length] = place;
        place += code->counts[length];
        if (left < 0LL)
        {
            return 0;
        }
    }
    if (left != 0LL)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = code->root, .val = 0u, .bytes = EMBED_SIZEOF(code->root));
    for (unsigned int symbol = 0u; symbol < count; symbol += 1u)
    {
        const unsigned int length = lengths[symbol];
        if (length == 0u)
        {
            continue;
        }
        const unsigned int own = code->starts[length] + (next[length] - code->places[length]);
        code->symbols[next[length]] = (unsigned short)symbol;
        next[length] += 1u;
        // the bits of a code come with the high one first, and the reader takes the low bit first
        for (unsigned int at = webp_turned(own, length); (length <= WEBP_ROOT_BITS) && (at < WEBP_ROOT);
             at += 1u << length)
        {
            // a symbol is below 2^12, and a length below 2^4
            code->root[at] = (unsigned short)((symbol << WEBP_LENGTH_BITS) | length);
        }
    }
    return 1;
}

// The symbol of a code longer than the root, a bit at a time. webp_code_made takes whole codes alone. Thus one length
// up to WEBP_LENGTH_MOST has the symbol, and the bits are not before the first code of each length up to it
static unsigned int webp_long_symbol(WebpReader *reader, const WebpCode *code)
{
    unsigned int length = 1u;
    unsigned int own = (unsigned int)(reader->value & 1ULL);
    while ((own - code->starts[length]) >= code->counts[length])
    {
        // the bit is 0 or 1
        own = (own << 1u) | (unsigned int)((reader->value >> length) & 1ULL);
        length += 1u;
    }
    reader->value >>= length;
    reader->count -= length;
    return code->symbols[code->places[length] + (own - code->starts[length])];
}

// the next symbol of `code`. The reader has 15 bits or more
EMBED_INLINE unsigned int webp_symbol_taken(WebpReader *reader, const WebpCode *code)
{
    if (code->only != 0u)
    {
        return code->symbols[0];
    }
    const unsigned int place = code->root[reader->value & (WEBP_ROOT - 1u)];
    if (place == 0u)
    {
        return webp_long_symbol(reader, code);
    }
    const unsigned int length = place & ((1u << WEBP_LENGTH_BITS) - 1u);
    reader->value >>= length;
    reader->count -= length;
    return place >> WEBP_LENGTH_BITS;
}

// The lengths of a code of `count` symbols into `lengths`, where the image gives them through a code of their own. 1,
// or 0 where they are not valid
static int webp_lengths_read(WebpReader *reader, unsigned char *lengths, unsigned int count)
{
    unsigned char own[WEBP_LENGTH_CODES] = {0u};
    unsigned short symbols[WEBP_LENGTH_CODES];
    WebpCode code = {.symbols = symbols};
    const unsigned int given = 4u + webp_bits_read(reader, 4u);
    for (unsigned int at = 0u; at < given; at += 1u)
    {
        // a length of a code of lengths has three bits
        own[webp_length_order[at]] = (unsigned char)webp_bits_read(reader, 3u);
    }
    if (!webp_code_made(&code, own, WEBP_LENGTH_CODES))
    {
        return 0;
    }
    unsigned int most = count;
    if (webp_bits_read(reader, 1u) != 0u)
    {
        const unsigned int bits = 2u + (2u * webp_bits_read(reader, 3u));
        most = 2u + webp_bits_read(reader, bits);
        if (most > count)
        {
            return 0;
        }
    }
    unsigned int before = 8u;
    unsigned int symbol = 0u;
    for (unsigned int turn = 0u; (turn < most) && (symbol < count); turn += 1u)
    {
        webp_reader_filled(reader);
        const unsigned int length = webp_symbol_taken(reader, &code);
        if (length <= WEBP_LENGTH_MOST)
        {
            // a length is at most 15
            lengths[symbol] = (unsigned char)length;
            before = (length != 0u) ? length : before;
            symbol += 1u;
            continue;
        }
        // 16 is the last length again, 17 a few zeros and 18 many of them
        static const unsigned char s_bits[3] = {2u, 3u, 7u};
        static const unsigned char s_least[3] = {3u, 3u, 11u};
        const unsigned int kind = length - 16u;
        const unsigned int times = s_least[kind] + webp_bits_read(reader, s_bits[kind]);
        if (times > (count - symbol))
        {
            return 0;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &lengths[symbol], .val = (embed_u8)((kind == 0u) ? before : 0u),
                   .bytes = times);
        symbol += times;
    }
    return 1;
}

// The code `code` of `count` symbols read. 1, or 0 where it is not valid
static int webp_code_read(WebpReader *reader, WebpCode *code, unsigned int count)
{
    unsigned char lengths[WEBP_SYMBOLS_MOST];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lengths, .val = 0u, .bytes = count);
    if (webp_bits_read(reader, 1u) == 0u)
    {
        return webp_lengths_read(reader, lengths, count) && webp_code_made(code, lengths, count);
    }
    const unsigned int two = webp_bits_read(reader, 1u);
    const unsigned int first = webp_bits_read(reader, (webp_bits_read(reader, 1u) != 0u) ? 8u : 1u);
    const unsigned int second = (two != 0u) ? webp_bits_read(reader, 8u) : first;
    if ((first >= count) || (second >= count))
    {
        return 0;
    }
    lengths[first] = 1u;
    lengths[second] = 1u;
    return webp_code_made(code, lengths, count);
}

// The place of a pixel in the cache of `bits` bits
EMBED_INLINE unsigned int webp_cache_place(Color color, unsigned int bits)
{
    return (color * WEBP_CACHE_MULTIPLIER) >> (32u - bits);
}

// The number that the prefix `prefix` and the bits after it give: a length, or the code of a distance
EMBED_INLINE unsigned int webp_number_taken(WebpReader *reader, unsigned int prefix)
{
    if (prefix < 4u)
    {
        return prefix + 1u;
    }
    const unsigned int bits = (prefix - 2u) >> 1u;
    return ((2u + (prefix & 1u)) << bits) + webp_bits_read(reader, bits) + 1u;
}

// the pixels back of the distance code `code` in an image of `width` pixels across
EMBED_INLINE unsigned long long webp_distance_of(unsigned int code, unsigned int width)
{
    if (code > WEBP_NEAR)
    {
        return code - WEBP_NEAR;
    }
    // the columns are -7 to 8, and the rows 0 to 7
    const long long back = (long long)webp_near[code - 1u][0] + ((long long)webp_near[code - 1u][1] * (long long)width);
    // a place that is not before the pixel is the pixel before it
    return (back < 1LL) ? 1ULL : (unsigned long long)back;
}

// The pixels of the stream `stream` read into `out` through the codes `groups`. 1, or 0 where a copy leaves the pixels
static int webp_pixels_read(const WebpStream *stream, const WebpGroups *groups, Color *out)
{
    WebpReader *const reader = stream->reader;
    const unsigned long long count = (unsigned long long)stream->width * stream->height;
    const unsigned int mask = (1u << groups->bits) - 1u;
    const WebpCode *codes = groups->codes;
    unsigned long long at = 0ULL;
    unsigned int x = 0u;
    unsigned int y = 0u;
    while (at < count)
    {
        if ((groups->blocks != EMBED_NULL) && ((x & mask) == 0u))
        {
            const Color block =
                groups->blocks[((unsigned long long)(y >> groups->bits) * groups->across) + (x >> groups->bits)];
            codes = &groups->codes[(unsigned long long)((block >> 8u) & 0xffffu) * WEBP_CODES];
        }
        webp_reader_filled(reader);
        const unsigned int green = webp_symbol_taken(reader, &codes[WEBP_CODE_GREEN]);
        unsigned int length = 1u;
        if (green < WEBP_LITERALS)
        {
            // two codes have 30 bits at most, and the reader has 32 after each fill
            webp_reader_filled(reader);
            const unsigned int red = webp_symbol_taken(reader, &codes[WEBP_CODE_RED]);
            const unsigned int blue = webp_symbol_taken(reader, &codes[WEBP_CODE_BLUE]);
            webp_reader_filled(reader);
            const unsigned int alpha = webp_symbol_taken(reader, &codes[WEBP_CODE_ALPHA]);
            out[at] = RGBA(red, green, blue, alpha);
        }
        else if (green < (WEBP_LITERALS + WEBP_LENGTHS))
        {
            length = webp_number_taken(reader, green - WEBP_LITERALS);
            webp_reader_filled(reader);
            const unsigned int prefix = webp_symbol_taken(reader, &codes[WEBP_CODE_DISTANCE]);
            const unsigned long long back = webp_distance_of(webp_number_taken(reader, prefix), stream->width);
            if ((back > at) || (length > (count - at)))
            {
                return 0;
            }
            for (unsigned int copied = 0u; copied < length; copied += 1u)
            {
                // a copy can read the pixels that it put
                out[at + copied] = out[at + copied - back];
            }
        }
        else
        {
            const unsigned int place = green - WEBP_LITERALS - WEBP_LENGTHS;
            // a code has the symbols of its cache alone
            out[at] = stream->cache[place];
        }
        for (unsigned int put = 0u; (stream->cache_bits != 0u) && (put < length); put += 1u)
        {
            const Color color = out[at + put];
            stream->cache[webp_cache_place(color, stream->cache_bits)] = color;
        }
        at += length;
        x += length;
        while (x >= stream->width)
        {
            x -= stream->width;
            y += 1u;
        }
        if (webp_reader_past(reader))
        {
            return 0;
        }
        if ((length > 1u) && (groups->blocks != EMBED_NULL) && ((x & mask) != 0u))
        {
            // A copy can end inside a block of another group. The end of the image is at the start of a row, and it
            // does not come here
            const Color block =
                groups->blocks[((unsigned long long)(y >> groups->bits) * groups->across) + (x >> groups->bits)];
            codes = &groups->codes[(unsigned long long)((block >> 8u) & 0xffffu) * WEBP_CODES];
        }
    }
    return 1;
}

// The bits of the cache of a stream, and its cell where it has one. The answer is WEBP_READ, WEBP_UNREAD or
// WEBP_NO_CELL
static unsigned int webp_cache_begun(WebpStream *stream)
{
    stream->cache_bits = 0u;
    stream->cache = EMBED_NULL;
    if (webp_bits_read(stream->reader, 1u) == 0u)
    {
        return WEBP_READ;
    }
    stream->cache_bits = webp_bits_read(stream->reader, 4u);
    if ((stream->cache_bits == 0u) || (stream->cache_bits > WEBP_CACHE_MOST))
    {
        return WEBP_UNREAD;
    }
    const embed_word bytes = ((embed_word)1u << stream->cache_bits) * EMBED_SIZEOF(Color);
    stream->cache = (Color *)(void *)g_platform_guard->temporary_buf_alloc(bytes, stream->owner);
    if (stream->cache == EMBED_NULL)
    {
        return WEBP_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream->cache, .val = 0u, .bytes = bytes);
    return WEBP_READ;
}

// The codes of each of the groups of a stream read into one cell. The answer is as for the cache
static unsigned int webp_groups_read(const WebpStream *stream, WebpGroups *groups)
{
    const unsigned int symbols[WEBP_CODES] = {WEBP_LITERALS + WEBP_LENGTHS +
                                                  ((stream->cache_bits != 0u) ? (1u << stream->cache_bits) : 0u),
                                              WEBP_LITERALS, WEBP_LITERALS, WEBP_LITERALS, WEBP_DISTANCES};
    unsigned int all = 0u;
    for (unsigned int code = 0u; code < WEBP_CODES; code += 1u)
    {
        all += symbols[code];
    }
    // the groups are at most 65536, and the bytes of each are below 2^15
    const embed_word codes = (embed_word)groups->groups * WEBP_CODES * EMBED_SIZEOF(WebpCode);
    const embed_word bytes = codes + ((embed_word)groups->groups * all * EMBED_SIZEOF(unsigned short));
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, stream->owner);
    groups->codes = (WebpCode *)(void *)cell;
    if (cell == EMBED_NULL)
    {
        return WEBP_NO_CELL;
    }
    unsigned short *next = (unsigned short *)(void *)(cell + codes);
    for (unsigned int group = 0u; group < groups->groups; group += 1u)
    {
        for (unsigned int code = 0u; code < WEBP_CODES; code += 1u)
        {
            WebpCode *const own = &groups->codes[((unsigned long long)group * WEBP_CODES) + code];
            own->symbols = next;
            next += symbols[code];
            if (!webp_code_read(stream->reader, own, symbols[code]) || webp_reader_past(stream->reader))
            {
                return WEBP_UNREAD;
            }
        }
    }
    return WEBP_READ;
}

static unsigned int webp_stream_read(const WebpStream *of, int whole, Color *out);

// The image of the groups of a stream read into a cell, and the count of its groups. The answer is as for the cache
static unsigned int webp_blocks_read(const WebpStream *stream, WebpGroups *groups)
{
    if (webp_bits_read(stream->reader, 1u) == 0u)
    {
        return WEBP_READ;
    }
    groups->bits = webp_bits_read(stream->reader, 3u) + 2u;
    groups->across = webp_parts(stream->width, groups->bits);
    const WebpStream small = {.reader = stream->reader,
                              .width = groups->across,
                              .height = webp_parts(stream->height, groups->bits),
                              .owner = stream->owner};
    const unsigned long long count = (unsigned long long)small.width * small.height;
    // a block has four pixels a side at least, and the bytes fit a size
    groups->blocks =
        (Color *)(void *)g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(Color), stream->owner);
    if (groups->blocks == EMBED_NULL)
    {
        return WEBP_NO_CELL;
    }
    const unsigned int answer = webp_stream_read(&small, 0, groups->blocks);
    unsigned int most = 0u;
    for (unsigned long long at = 0ULL; (answer == WEBP_READ) && (at < count); at += 1ULL)
    {
        const unsigned int group = (groups->blocks[at] >> 8u) & 0xffffu;
        most = (group > most) ? group : most;
    }
    groups->groups = most + 1u;
    return answer;
}

// The pixels of the image `of` read into `out`. Where `whole` is 1, it is the image of the file, which can have more
// than one group. The answer is WEBP_READ, WEBP_UNREAD or WEBP_NO_CELL
static unsigned int webp_stream_read(const WebpStream *of, int whole, Color *out)
{
    WebpStream stream = *of;
    WebpGroups groups = {.groups = 1u};
    unsigned int answer = webp_cache_begun(&stream);
    answer = ((answer == WEBP_READ) && whole) ? webp_blocks_read(&stream, &groups) : answer;
    answer = (answer == WEBP_READ) ? webp_groups_read(&stream, &groups) : answer;
    if (answer == WEBP_READ)
    {
        answer = webp_pixels_read(&stream, &groups, out) ? WEBP_READ : WEBP_UNREAD;
    }
    // the cells go back in the reverse order of their takes
    if (groups.codes != EMBED_NULL)
    {
        g_platform_guard->buf_release(groups.codes, of->owner);
    }
    if (groups.blocks != EMBED_NULL)
    {
        g_platform_guard->buf_release(groups.blocks, of->owner);
    }
    if (stream.cache != EMBED_NULL)
    {
        g_platform_guard->buf_release(stream.cache, of->owner);
    }
    return answer;
}

// The next transform read into `back`, for an image `*width` pixels across. A palette of few colors puts more than one
// pixel into one, and `*width` then gets smaller. The answer is WEBP_READ, WEBP_UNREAD or WEBP_NO_CELL
static unsigned int webp_transform_read(const WebpStream *stream, WebpBack *back, unsigned int *width)
{
    WebpReader *const reader = stream->reader;
    back->width = *width;
    if (back->kind == WEBP_BACK_GREEN)
    {
        return WEBP_READ;
    }
    WebpStream small = {.reader = reader, .owner = stream->owner};
    if (back->kind == WEBP_BACK_PALETTE)
    {
        small.width = webp_bits_read(reader, 8u) + 1u;
        small.height = 1u;
        back->bits = webp_palette_bits(small.width);
        *width = webp_parts(*width, back->bits);
    }
    else
    {
        back->bits = webp_bits_read(reader, 3u) + 2u;
        small.width = webp_parts(*width, back->bits);
        small.height = webp_parts(stream->height, back->bits);
    }
    // the cell of a palette has each place that a byte can name, and those past its colors are clear
    const unsigned long long count = (back->kind == WEBP_BACK_PALETTE)
                                         ? (unsigned long long)WEBP_COLORS
                                         : ((unsigned long long)small.width * small.height);
    // a tile has four pixels a side at least, and the bytes fit a size
    const embed_word bytes = (embed_word)count * EMBED_SIZEOF(Color);
    back->data = (Color *)(void *)g_platform_guard->temporary_buf_alloc(bytes, stream->owner);
    if (back->data == EMBED_NULL)
    {
        return WEBP_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = back->data, .val = 0u, .bytes = bytes);
    const unsigned int answer = webp_stream_read(&small, 0, back->data);
    for (unsigned int at = 1u; (back->kind == WEBP_BACK_PALETTE) && (at < small.width); at += 1u)
    {
        // each color is the difference from the one before it
        back->data[at] = webp_joined(back->data[at], back->data[at - 1u]);
    }
    return answer;
}

unsigned int webp_lossless_sized(const WebpLosslessReadCfg *args)
{
    if ((args->size < 5ULL) || (args->bytes[0] != WEBP_LOSSLESS_MARK))
    {
        return WEBP_UNREAD;
    }
    // the read gives 32 bits
    const unsigned int head =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = args->bytes + 1u, .width = MMGR_ENDIAN_32);
    *args->width_out = (head & 0x3fffu) + 1u;
    *args->height_out = ((head >> 14u) & 0x3fffu) + 1u;
    // the bit that an image has an alpha is a hint, and the three over it are the version, which is 0
    return ((head >> 29u) == 0u) ? WEBP_READ : WEBP_UNREAD;
}

unsigned int webp_lossless_read(const WebpLosslessReadCfg *args)
{
    WebpReader reader = {.in = args->bytes, .size = args->size};
    if (args->headed)
    {
        (void)webp_bits_read(&reader, 8u);
        (void)webp_bits_read(&reader, 32u);
    }
    WebpStream stream = {.reader = &reader, .width = args->width, .height = args->height, .owner = args->owner};
    WebpBack backs[WEBP_BACKS] = {{0}};
    unsigned int count = 0u;
    unsigned int seen = 0u;
    unsigned int answer = WEBP_READ;
    while ((answer == WEBP_READ) && (webp_bits_read(&reader, 1u) != 0u))
    {
        const unsigned int kind = webp_bits_read(&reader, 2u);
        // an image has each transform once at most
        if (((seen >> kind) & 1u) != 0u)
        {
            answer = WEBP_UNREAD;
            break;
        }
        seen |= 1u << kind;
        backs[count].kind = kind;
        answer = webp_transform_read(&stream, &backs[count], &stream.width);
        count += 1u;
    }
    answer = (answer == WEBP_READ) ? webp_stream_read(&stream, 1, args->pixels) : answer;
    for (unsigned int left = count; left > 0u; left -= 1u)
    {
        if (answer == WEBP_READ)
        {
            webp_back_put(&backs[left - 1u], args->pixels, args->height);
        }
        if (backs[left - 1u].data != EMBED_NULL)
        {
            g_platform_guard->buf_release(backs[left - 1u].data, args->owner);
        }
    }
    return answer;
}
