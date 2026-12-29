// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webm.c: the elements of a WebM file, as RFC 9559 gives them in the form of RFC 8794. An element is its ID, the count
// of its bytes and its data, and the data can be more elements. An ID is here with the bits that give its length, as it
// lies in the file.
//
// Each count of a group takes eight bytes, whatever it is. Thus the head of a file has the same size before the frames
// and after them. Each call works in the room of its caller and takes no cell
#include "webm.h"

#include "base/arith/arith.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// the most pixels of a side, and the most bytes of the three head packets of a sound
#define WEBM_SIDE 16383u
#define WEBM_SETUP_MOST 65536u
// the most bytes of the setup of a video of AV1
#define WEBM_CODED_MOST 64u
// the bytes of the head with no head packets at most
#define WEBM_HEAD_ROOM 1024u
// the count of eight bytes, whose first byte says so
#define WEBM_LONG 0x0100000000000000ULL
#define WEBM_GROUP_BYTES 8u
// The place of the data of the segment, which the places in a file count from. The kind of the file takes 43 bytes, and
// the segment 12 before its data
#define WEBM_SEGMENT 55ULL
// a tick of the file in nanoseconds, which is a millisecond
#define WEBM_TICK 1000000u
// the numbers of the tracks, and the kinds of them
#define WEBM_VIDEO 1u
#define WEBM_AUDIO 2u
// The matrix of BT.601 for VP8. For AV1, the matrix and the primaries of BT.709, and the curve of sRGB. Then the range
// of a broadcast
#define WEBM_MATRIX 6u
#define WEBM_MATRIX_WIDE 1u
#define WEBM_PRIMARIES 1u
#define WEBM_CURVE 13u
#define WEBM_RANGE_NARROW 1u
// the bit of a simple block that a player can start from
#define WEBM_KEY 0x80u

// where the next bytes go
typedef struct
{
    unsigned char *out;
    unsigned long long at;
} WebmLine;

// the low `bytes` bytes of `value`, the high one first
static void webm_number(WebmLine *line, unsigned long long value, unsigned int bytes)
{
    // a number has 1 to 8 bytes
    line->at += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + line->at, .val = value,
                           .width = (mmgr_endian_width)bytes);
}

// the ID `id`, whose first byte is not 0
static void webm_id(WebmLine *line, unsigned int id)
{
    const unsigned int bytes = (id > 0xffffffu) ? 4u : ((id > 0xffffu) ? 3u : ((id > 0xffu) ? 2u : 1u));
    webm_number(line, id, bytes);
}

// the element `id` with the whole number `value` in `bytes` bytes, 8 at most
static void webm_whole(WebmLine *line, unsigned int id, unsigned long long value, unsigned int bytes)
{
    webm_id(line, id);
    webm_number(line, 0x80u | bytes, 1u);
    webm_number(line, value, bytes);
}

// the element `id` with the text `text` of `bytes` bytes, 126 at most
static void webm_text(WebmLine *line, unsigned int id, const char *text, unsigned int bytes)
{
    webm_id(line, id);
    webm_number(line, 0x80u | bytes, 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->out + line->at, .src = text, .bytes = bytes);
    line->at += bytes;
}

// the element `id` with a count of `bytes` in eight bytes
static void webm_group(WebmLine *line, unsigned int id, unsigned long long bytes)
{
    webm_id(line, id);
    webm_number(line, WEBM_LONG | bytes, WEBM_GROUP_BYTES);
}

// the group `id` begun. The answer is the place of its data, for its end
static unsigned long long webm_begun(WebmLine *line, unsigned int id)
{
    webm_group(line, id, 0ULL);
    return line->at;
}

// the group whose data starts at `place` ended, with the count of its bytes put before it
static void webm_ended(const WebmLine *line, unsigned long long place)
{
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + place - WEBM_GROUP_BYTES,
                     .val = WEBM_LONG | (line->at - place), .width = MMGR_ENDIAN_64);
}

// the place `place` of the group `id` in the index of the head
static void webm_sought(WebmLine *line, unsigned int id, unsigned long long place)
{
    const unsigned long long seek = webm_begun(line, 0x4dbbu);
    webm_whole(line, 0x53abu, id, 4u);
    webm_whole(line, 0x53acu, place, 8u);
    webm_ended(line, seek);
}

// what each track says first: its number, its kind, and its codec
static void webm_track(WebmLine *line, unsigned int number, const char *codec, unsigned int bytes)
{
    webm_whole(line, 0xd7u, number, 1u);
    webm_whole(line, 0x73c5u, number, 1u);
    // no frame shares a block with another one
    webm_whole(line, 0x9cu, 0u, 1u);
    // a sound and a picture have no language
    webm_text(line, 0x22b59cu, "und", 3u);
    webm_text(line, 0x86u, codec, bytes);
    webm_whole(line, 0x83u, number, 1u);
}

static void webm_video_track(WebmLine *line, const WebmCfg *args)
{
    const unsigned long long track = webm_begun(line, 0xaeu);
    // both names have five letters
    const int coded = args->coded_bytes != 0u;
    webm_track(line, WEBM_VIDEO, coded ? "V_AV1" : "V_VP8", 5u);
    if (coded)
    {
        const unsigned long long setup = webm_begun(line, 0x63a2u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->out + line->at, .src = args->coded, .bytes = args->coded_bytes);
        line->at += args->coded_bytes;
        webm_ended(line, setup);
    }
    if (args->alpha != 0u)
    {
        // each block can have one addition, and its number is 1
        webm_whole(line, 0x55eeu, 1u, 1u);
    }
    const unsigned long long video = webm_begun(line, 0xe0u);
    webm_whole(line, 0xb0u, args->width, 2u);
    webm_whole(line, 0xbau, args->height, 2u);
    if (args->alpha != 0u)
    {
        webm_whole(line, 0x53c0u, 1u, 1u);
    }
    const unsigned long long color = webm_begun(line, 0x55b0u);
    webm_whole(line, 0x55b1u, coded ? WEBM_MATRIX_WIDE : WEBM_MATRIX, 1u);
    webm_whole(line, 0x55b9u, WEBM_RANGE_NARROW, 1u);
    if (coded)
    {
        webm_whole(line, 0x55bau, WEBM_CURVE, 1u);
        webm_whole(line, 0x55bbu, WEBM_PRIMARIES, 1u);
    }
    webm_ended(line, color);
    webm_ended(line, video);
    webm_ended(line, track);
}

static void webm_audio_track(WebmLine *line, const WebmCfg *args)
{
    const unsigned long long track = webm_begun(line, 0xaeu);
    webm_track(line, WEBM_AUDIO, "A_VORBIS", 8u);
    const unsigned long long setup = webm_begun(line, 0x63a2u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->out + line->at, .src = args->setup, .bytes = args->setup_bytes);
    line->at += args->setup_bytes;
    webm_ended(line, setup);
    const unsigned long long audio = webm_begun(line, 0xe1u);
    webm_whole(line, 0xb5u, arith_bits((double)args->sound_rate), 8u);
    webm_whole(line, 0x9fu, args->channels, 1u);
    webm_ended(line, audio);
    webm_ended(line, track);
}

// the head of a file into `out`, which has room for it. The answer is the count of its bytes
static unsigned long long webm_head_put(const WebmCfg *args, unsigned char *out)
{
    WebmLine line = {.out = out};
    const unsigned long long kind = webm_begun(&line, 0x1a45dfa3u);
    webm_whole(&line, 0x4286u, 1u, 1u);
    webm_whole(&line, 0x42f7u, 1u, 1u);
    webm_whole(&line, 0x42f2u, 4u, 1u);
    webm_whole(&line, 0x42f3u, 8u, 1u);
    webm_text(&line, 0x4282u, "webm", 4u);
    // the version that has the alpha and the colors, and the one that a player must know
    webm_whole(&line, 0x4287u, 4u, 1u);
    webm_whole(&line, 0x4285u, 2u, 1u);
    webm_ended(&line, kind);
    (void)webm_begun(&line, 0x18538067u);
    // the places of the index count from the data of the segment. The groups of the head have their places last
    const unsigned long long index = line.at;
    unsigned long long places[2] = {0ULL, 0ULL};
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        line.at = index;
        const unsigned long long sought = webm_begun(&line, 0x114d9b74u);
        webm_sought(&line, 0x1549a966u, places[0] - WEBM_SEGMENT);
        webm_sought(&line, 0x1654ae6bu, places[1] - WEBM_SEGMENT);
        webm_sought(&line, 0x1c53bb6bu, args->cues_place - WEBM_SEGMENT);
        webm_ended(&line, sought);
        places[0] = line.at;
        const unsigned long long info = webm_begun(&line, 0x1549a966u);
        webm_whole(&line, 0x2ad7b1u, WEBM_TICK, 4u);
        webm_whole(&line, 0x4489u, arith_bits((double)args->time), 8u);
        webm_text(&line, 0x4d80u, "export", 6u);
        webm_text(&line, 0x5741u, "export", 6u);
        webm_ended(&line, info);
        places[1] = line.at;
    }
    const unsigned long long tracks = webm_begun(&line, 0x1654ae6bu);
    webm_video_track(&line, args);
    if (args->sound_rate != 0u)
    {
        webm_audio_track(&line, args);
    }
    webm_ended(&line, tracks);
    // the segment has all the bytes of the file after its own start
    const unsigned long long bytes = (args->file_bytes > WEBM_SEGMENT) ? (args->file_bytes - WEBM_SEGMENT) : 0ULL;
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = out + WEBM_SEGMENT - WEBM_GROUP_BYTES,
                     .val = WEBM_LONG | bytes, .width = MMGR_ENDIAN_64);
    return line.at;
}

unsigned long long webm_head_bytes(const WebmCfg *args)
{
    // the room below has the setup of a video, and a longer one has no head
    if (args->coded_bytes > WEBM_CODED_MOST)
    {
        return 0ULL;
    }
    // the head without the head packets of the sound, whose bytes do not change their count
    unsigned char room[WEBM_HEAD_ROOM];
    WebmCfg bare = *args;
    bare.setup_bytes = 0u;
    return webm_head_put(&bare, room) + ((args->sound_rate != 0u) ? args->setup_bytes : 0u);
}

unsigned int webm_head(const WebmCfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > WEBM_SIDE) || (args->height > WEBM_SIDE) ||
        (args->setup_bytes > WEBM_SETUP_MOST) || (args->coded_bytes > WEBM_CODED_MOST) ||
        ((args->coded_bytes != 0u) && (args->alpha != 0u)))
    {
        return WEBM_RANGE;
    }
    if (args->room < webm_head_bytes(args))
    {
        return WEBM_LARGE;
    }
    *args->size_out = webm_head_put(args, args->out);
    return WEBM_WRITTEN;
}

unsigned int webm_cluster(const WebmCfg *args)
{
    if (args->room < WEBM_CLUSTER_BYTES)
    {
        return WEBM_LARGE;
    }
    WebmLine line = {.out = args->out};
    // the element of the time is the first of the data, and takes 10 bytes
    webm_group(&line, 0x1f43b675u, args->bytes + 10ULL);
    webm_whole(&line, 0xe7u, args->time, 8u);
    *args->size_out = line.at;
    return WEBM_WRITTEN;
}

unsigned int webm_frame(const WebmCfg *args)
{
    const unsigned long long alpha = (args->alpha_bytes != 0ULL) ? (WEBM_ALPHA_BEFORE + args->alpha_bytes) : 0ULL;
    const unsigned long long whole = WEBM_FRAME_BEFORE + args->bytes + alpha;
    if ((args->time > WEBM_CLUSTER_TIME) || (args->gone > WEBM_CLUSTER_TIME) || (args->lasts > 0xffffffffULL))
    {
        return WEBM_RANGE;
    }
    if (args->room < (whole + WEBM_FRAME_AFTER))
    {
        return WEBM_LARGE;
    }
    WebmLine line = {.out = args->out};
    const unsigned long long group = webm_begun(&line, 0xa0u);
    // the track, the time and no flags stand in the block before the frame
    webm_group(&line, 0xa1u, args->bytes + 4ULL);
    webm_number(&line, 0x80u | WEBM_VIDEO, 1u);
    webm_number(&line, args->time, 2u);
    webm_number(&line, 0u, 1u);
    line.at += args->bytes;
    if (alpha != 0ULL)
    {
        webm_group(&line, 0x75a1u, alpha - 10ULL);
        webm_group(&line, 0xa6u, alpha - 19ULL);
        webm_whole(&line, 0xeeu, 1u, 1u);
        webm_group(&line, 0xa5u, args->alpha_bytes);
        line.at += args->alpha_bytes;
    }
    if (args->key == 0u)
    {
        // the frame that this one needs lies before it, and the number has its sign in two bytes
        webm_whole(&line, 0xfbu, (65536u - args->gone) & 0xffffu, 2u);
    }
    if (args->lasts != 0ULL)
    {
        webm_whole(&line, 0x9bu, args->lasts, 4u);
    }
    webm_ended(&line, group);
    *args->size_out = line.at;
    return WEBM_WRITTEN;
}

unsigned int webm_sound(const WebmCfg *args)
{
    if (args->time > WEBM_CLUSTER_TIME)
    {
        return WEBM_RANGE;
    }
    if (args->room < (WEBM_SOUND_BEFORE + args->bytes))
    {
        return WEBM_LARGE;
    }
    WebmLine line = {.out = args->out};
    webm_group(&line, 0xa3u, args->bytes + 4ULL);
    webm_number(&line, 0x80u | WEBM_AUDIO, 1u);
    webm_number(&line, args->time, 2u);
    webm_number(&line, WEBM_KEY, 1u);
    *args->size_out = line.at + args->bytes;
    return WEBM_WRITTEN;
}

unsigned int webm_cues(const WebmCfg *args)
{
    if (args->room < (WEBM_CUES_BYTES + ((unsigned long long)args->count * WEBM_CUE_BYTES)))
    {
        return WEBM_LARGE;
    }
    WebmLine line = {.out = args->out};
    const unsigned long long cues = webm_begun(&line, 0x1c53bb6bu);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned long long cue = webm_begun(&line, 0xbbu);
        webm_whole(&line, 0xb3u, args->cues[at].time, 8u);
        const unsigned long long place = webm_begun(&line, 0xb7u);
        webm_whole(&line, 0xf7u, WEBM_VIDEO, 1u);
        webm_whole(&line, 0xf1u, args->cues[at].place - WEBM_SEGMENT, 8u);
        webm_ended(&line, place);
        webm_ended(&line, cue);
    }
    webm_ended(&line, cues);
    *args->size_out = line.at;
    return WEBM_WRITTEN;
}

unsigned int webm_setup(const WebmCfg *args)
{
    // the count of the packets less one, then the sizes of the first two in runs of 255
    const unsigned long long before = 1ULL + (args->packets[0] / 255u) + 1ULL + (args->packets[1] / 255u) + 1ULL;
    const unsigned long long bytes = (unsigned long long)args->packets[0] + args->packets[1] + args->packets[2];
    if (args->room < (before + bytes))
    {
        return WEBM_LARGE;
    }
    WebmLine line = {.out = args->out};
    webm_number(&line, 2u, 1u);
    for (unsigned int packet = 0u; packet < 2u; packet += 1u)
    {
        const unsigned int runs = args->packets[packet] / 255u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = line.out + line.at, .val = 255, .bytes = runs);
        line.at += runs;
        webm_number(&line, args->packets[packet] % 255u, 1u);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line.out + line.at, .src = args->setup, .bytes = (embed_word)bytes);
    *args->size_out = line.at + bytes;
    return WEBM_WRITTEN;
}
