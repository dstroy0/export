// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_mp4.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/formats/mp4/mp4.c
// The boxes of a head must fill the ones round them, and the places in them must be those of the call
#include "endian/endian.h"
#include "formats/flac/flac.h"
#include "formats/mp4/mp4.h"
#include "memoria_operor/memoria_operor.h"
#include "utils/test/support/suite.h"

#define FRAMES 3u
#define KEYS 2u
#define PACKETS 2u
#define SOUND_RATE 48000u
#define SETUP_BYTES 17u
// the samples of the last packet
#define LAST 704u
// the bytes of the box of the data before the data
#define DATA_HEAD 16u

static unsigned char s_head[4096];
static unsigned long long s_size;
static unsigned int s_lasts[FRAMES];
static unsigned long long s_places[FRAMES];
static unsigned long long s_packet_places[PACKETS];
static unsigned char s_sound_setup[FLAC_SETUP];

void setUp(void)
{
    cli_unity_begun();
    s_size = 7ULL;
    s_lasts[0] = 1u;
    s_lasts[1] = 1u;
    s_lasts[2] = 90u;
}

void tearDown(void)
{
}

// the call for a file of three frames, with `packets` packets of sound and `more` bytes that the head does not need
static Mp4Cfg call_of(unsigned int packets, unsigned long long more)
{
    static const unsigned int s_sizes[FRAMES] = {500u, 40u, 60u};
    static const unsigned int s_keys[KEYS] = {0u, 2u};
    static const unsigned int s_packet_sizes[PACKETS] = {300u, 200u};
    static const unsigned char s_setup[SETUP_BYTES] = {0x81u, 1u, 2u, 3u};
    Mp4Cfg call = {.width = 320u,
                   .height = 180u,
                   .rate = 30u,
                   .frames = FRAMES,
                   .sizes = s_sizes,
                   .places = s_places,
                   .lasts = s_lasts,
                   .keys = s_keys,
                   .keys_count = KEYS,
                   .setup = s_setup,
                   .setup_bytes = SETUP_BYTES,
                   .packets = packets,
                   .packet_sizes = s_packet_sizes,
                   .packet_places = s_packet_places,
                   .packet_samples = FLAC_BLOCK,
                   .samples = (packets == 0u) ? 0ULL : (((packets - 1ULL) * FLAC_BLOCK) + LAST),
                   .sound_rate = SOUND_RATE,
                   .channels = 2u,
                   .sound_setup = s_sound_setup,
                   .sound_setup_bytes = FLAC_SETUP,
                   .bytes = 1100ULL,
                   .out = s_head,
                   .room = EMBED_SIZEOF(s_head),
                   .size_out = &s_size};
    call.head = formats_mp4.head_bytes(&call) + more;
    for (unsigned int at = 0u; at < FRAMES; at += 1u)
    {
        s_places[at] = call.head + (at * 0x100000001ULL);
    }
    s_packet_places[0] = call.head + 500ULL;
    s_packet_places[1] = call.head + 800ULL;
    return call;
}

static unsigned int word_at(unsigned long long at)
{
    // the read of 32 bits fits a word
    return (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = s_head + at, .width = MMGR_ENDIAN_32);
}

static unsigned int half_at(unsigned long long at)
{
    // the read of 16 bits fits a word
    return (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = s_head + at, .width = MMGR_ENDIAN_16);
}

static unsigned long long long_at(unsigned long long at)
{
    return ((unsigned long long)word_at(at) << 32u) | word_at(at + 4ULL);
}

// The box `name` between `from` and `end`, the one `skip` places after the first of them. Each box there must end where
// the next one starts. The answer is its place, or 0 where it is not there
static unsigned long long box_found(unsigned long long from, unsigned long long end, const char *name,
                                    unsigned int skip)
{
    unsigned long long found = 0ULL;
    unsigned int left = skip + 1u;
    while (from < end)
    {
        const unsigned long long bytes = word_at(from);
        TEST_ASSERT_TRUE((bytes >= 8ULL) && ((from + bytes) <= end));
        if (memor.cmp(&(MemoriaCfg){.src = s_head + from + 4ULL, .other = name, .bytes = 4u}) == 0)
        {
            left -= (left != 0u) ? 1u : 0u;
            found = ((left == 0u) && (found == 0ULL)) ? from : found;
        }
        from += bytes;
    }
    TEST_ASSERT_TRUE(from == end);
    return found;
}

// the box `name` right inside the box at `parent`
static unsigned long long box_in(unsigned long long parent, const char *name)
{
    const unsigned long long found = box_found(parent + 8ULL, parent + word_at(parent), name, 0u);
    TEST_ASSERT_TRUE_MESSAGE(found != 0ULL, name);
    return found;
}

// the movie of the head, which comes right after the kind of the file
static unsigned long long movie_of(void)
{
    const unsigned long long movie = box_found(0ULL, s_size - DATA_HEAD, "moov", 0u);
    TEST_ASSERT_EQUAL_UINT64(28ULL, movie);
    return movie;
}

// the track `index` of the movie, or 0
static unsigned long long track_of(unsigned int index)
{
    const unsigned long long movie = movie_of();
    return box_found(movie + 8ULL, movie + word_at(movie), "trak", index);
}

// the table of the track at `track`
static unsigned long long table_of(unsigned long long track)
{
    TEST_ASSERT_TRUE(track != 0ULL);
    return box_in(box_in(box_in(track, "mdia"), "minf"), "stbl");
}

// the head of `call` written, with each byte that the caller left for it
static void head_put(const Mp4Cfg *call)
{
    TEST_ASSERT_EQUAL_UINT(MP4_WRITTEN, formats_mp4.head(call));
    TEST_ASSERT_EQUAL_UINT64(call->head, s_size);
}

void test_the_head_takes_the_bytes_that_the_caller_left_for_it(void)
{
    for (unsigned int packets = 0u; packets <= PACKETS; packets += 1u)
    {
        // each frame has a time of its own, thus the head needs all of its bytes
        s_lasts[1] = 2u;
        for (unsigned int more = 0u; more < 60u; more += 50u)
        {
            const Mp4Cfg call = call_of(packets, more);
            head_put(&call);
            const unsigned long long data = s_size - DATA_HEAD;
            const unsigned long long empty = box_found(0ULL, data, "free", 0u);
            TEST_ASSERT_TRUE((empty != 0ULL) && ((empty + word_at(empty)) == data));
            TEST_ASSERT_EQUAL_UINT(1u, word_at(data));
            TEST_ASSERT_EQUAL_CHAR_ARRAY("mdat", s_head + data + 4u, 4u);
            TEST_ASSERT_EQUAL_UINT64(1100ULL + DATA_HEAD, long_at(data + 8ULL));
        }
        // with the most of each count, the empty box has its own head alone
        const unsigned long long empty = box_found(0ULL, s_size - DATA_HEAD, "free", 0u);
        TEST_ASSERT_LESS_OR_EQUAL_UINT(50u + 8u + 8u, word_at(empty));
    }
}

void test_the_file_names_its_kind(void)
{
    const Mp4Cfg call = call_of(0u, 0ULL);
    head_put(&call);
    TEST_ASSERT_EQUAL_UINT(28u, word_at(0ULL));
    TEST_ASSERT_EQUAL_CHAR_ARRAY("ftypiso6", s_head + 4u, 8u);
    TEST_ASSERT_EQUAL_CHAR_ARRAY("iso6av01mp41", s_head + 16u, 12u);
}

void test_the_image_has_its_size_its_setup_and_its_colors(void)
{
    const Mp4Cfg call = call_of(0u, 0ULL);
    head_put(&call);
    const unsigned long long image = box_in(table_of(track_of(0u)), "stsd") + 16ULL;
    const unsigned long long end = image + word_at(image);
    TEST_ASSERT_EQUAL_CHAR_ARRAY("av01", s_head + image + 4u, 4u);
    TEST_ASSERT_EQUAL_UINT(320u, half_at(image + 32ULL));
    TEST_ASSERT_EQUAL_UINT(180u, half_at(image + 34ULL));
    const unsigned long long setup = box_found(image + 86ULL, end, "av1C", 0u);
    TEST_ASSERT_EQUAL_UINT(8u + SETUP_BYTES, word_at(setup));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(call.setup, s_head + setup + 8u, SETUP_BYTES);
    const unsigned long long colors = box_found(image + 86ULL, end, "colr", 0u);
    TEST_ASSERT_EQUAL_CHAR_ARRAY("nclx", s_head + colors + 8u, 4u);
}

void test_each_frame_has_its_time_its_size_and_its_place(void)
{
    const Mp4Cfg call = call_of(0u, 0ULL);
    head_put(&call);
    const unsigned long long table = table_of(track_of(0u));
    const unsigned long long lasts = box_in(table, "stts");
    // two frames of one unit, and one of 90
    static const unsigned int s_wanted[5] = {2u, 2u, 1u, 1u, 90u};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_wanted[at], word_at(lasts + 12ULL + (4ULL * at)));
    }
    TEST_ASSERT_EQUAL_UINT(92u, word_at(box_in(movie_of(), "mvhd") + 24ULL));
    TEST_ASSERT_EQUAL_UINT(92u, word_at(box_in(track_of(0u), "tkhd") + 28ULL));
    TEST_ASSERT_EQUAL_UINT(92u, word_at(box_in(box_in(track_of(0u), "mdia"), "mdhd") + 24ULL));
    const unsigned long long keys = box_in(table, "stss");
    TEST_ASSERT_EQUAL_UINT(KEYS, word_at(keys + 12ULL));
    TEST_ASSERT_EQUAL_UINT(1u, word_at(keys + 16ULL));
    TEST_ASSERT_EQUAL_UINT(3u, word_at(keys + 20ULL));
    const unsigned long long sizes = box_in(table, "stsz");
    const unsigned long long starts = box_in(table, "co64");
    TEST_ASSERT_EQUAL_UINT(FRAMES, word_at(sizes + 16ULL));
    TEST_ASSERT_EQUAL_UINT(FRAMES, word_at(starts + 12ULL));
    for (unsigned int at = 0u; at < FRAMES; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(call.sizes[at], word_at(sizes + 20ULL + (4ULL * at)));
        TEST_ASSERT_EQUAL_UINT64(s_places[at], long_at(starts + 16ULL + (8ULL * at)));
    }
}

void test_a_file_with_sound_has_a_second_track(void)
{
    Mp4Cfg call = call_of(0u, 0ULL);
    head_put(&call);
    TEST_ASSERT_TRUE(track_of(1u) == 0ULL);
    for (unsigned int packets = 1u; packets <= PACKETS; packets += 1u)
    {
        call = call_of(packets, 0ULL);
        head_put(&call);
        const unsigned long long track = track_of(1u);
        const unsigned long long table = table_of(track);
        TEST_ASSERT_EQUAL_UINT(2u, word_at(box_in(track, "tkhd") + 20ULL));
        const unsigned long long times = box_in(box_in(track, "mdia"), "mdhd");
        TEST_ASSERT_EQUAL_UINT(SOUND_RATE, word_at(times + 20ULL));
        TEST_ASSERT_EQUAL_UINT((unsigned int)call.samples, word_at(times + 24ULL));
        // the last packet lasts the rest of the samples
        const unsigned long long lasts = box_in(table, "stts");
        TEST_ASSERT_EQUAL_UINT(packets, word_at(lasts + 12ULL));
        TEST_ASSERT_EQUAL_UINT(1u, word_at(lasts + 8ULL + (8ULL * packets)));
        TEST_ASSERT_EQUAL_UINT(LAST, word_at(lasts + 12ULL + (8ULL * packets)));
        const unsigned long long form = box_in(table, "stsd") + 16ULL;
        TEST_ASSERT_EQUAL_CHAR_ARRAY("fLaC", s_head + form + 4u, 4u);
        TEST_ASSERT_EQUAL_UINT(SOUND_RATE, half_at(form + 32ULL));
        const unsigned long long setup = box_found(form + 36ULL, form + word_at(form), "dfLa", 0u);
        TEST_ASSERT_EQUAL_UINT(12u + FLAC_SETUP, word_at(setup));
        TEST_ASSERT_EQUAL_UINT64(s_packet_places[0], long_at(box_in(table, "co64") + 16ULL));
    }
}

void test_the_movie_lasts_as_long_as_its_longest_track(void)
{
    // the frames last 3 units of 30 in a second, and the sound lasts 4800 samples, which are 3 units too
    s_lasts[2] = 1u;
    Mp4Cfg call = call_of(PACKETS, 0ULL);
    head_put(&call);
    TEST_ASSERT_EQUAL_UINT(3u, word_at(box_in(track_of(1u), "tkhd") + 28ULL));
    TEST_ASSERT_EQUAL_UINT(3u, word_at(box_in(movie_of(), "mvhd") + 24ULL));
    // at 8000 samples in a second the sound lasts 18 units
    call.sound_rate = 8000u;
    head_put(&call);
    TEST_ASSERT_EQUAL_UINT(3u, word_at(box_in(track_of(0u), "tkhd") + 28ULL));
    TEST_ASSERT_EQUAL_UINT(18u, word_at(box_in(track_of(1u), "tkhd") + 28ULL));
    TEST_ASSERT_EQUAL_UINT(18u, word_at(box_in(movie_of(), "mvhd") + 24ULL));
    // a sound that is shorter than the frames has its own length, and a part of a unit counts as one
    call = call_of(1u, 0ULL);
    head_put(&call);
    TEST_ASSERT_EQUAL_UINT(1u, word_at(box_in(track_of(1u), "tkhd") + 28ULL));
    TEST_ASSERT_EQUAL_UINT(3u, word_at(box_in(movie_of(), "mvhd") + 24ULL));
}

void test_a_value_outside_its_range_and_a_small_room_refuse(void)
{
    const Mp4Cfg call = call_of(PACKETS, 0ULL);
    Mp4Cfg wrong = call;
    wrong.width = 0u;
    TEST_ASSERT_EQUAL_UINT(MP4_RANGE, formats_mp4.head(&wrong));
    wrong.width = MP4_SIDE + 1u;
    TEST_ASSERT_EQUAL_UINT(MP4_RANGE, formats_mp4.head(&wrong));
    wrong = call;
    wrong.rate = MP4_RATE + 1u;
    TEST_ASSERT_EQUAL_UINT(MP4_RANGE, formats_mp4.head(&wrong));
    wrong = call;
    wrong.frames = 0u;
    TEST_ASSERT_EQUAL_UINT(MP4_RANGE, formats_mp4.head(&wrong));
    wrong = call;
    wrong.keys_count = 0u;
    TEST_ASSERT_EQUAL_UINT(MP4_RANGE, formats_mp4.head(&wrong));
    wrong = call;
    wrong.sound_rate = 0u;
    TEST_ASSERT_EQUAL_UINT(MP4_RANGE, formats_mp4.head(&wrong));
    wrong = call;
    // the last packet has one sample at least, and the samples of a whole packet at most
    wrong.samples = FLAC_BLOCK;
    TEST_ASSERT_EQUAL_UINT(MP4_RANGE, formats_mp4.head(&wrong));
    wrong.samples = ((unsigned long long)PACKETS * FLAC_BLOCK) + 1ULL;
    TEST_ASSERT_EQUAL_UINT(MP4_RANGE, formats_mp4.head(&wrong));
    wrong = call;
    // a sound whose units pass 32 bits
    wrong.packet_samples = 0x7fffffffu;
    wrong.samples = 0xf0000000ULL;
    wrong.sound_rate = 1u;
    TEST_ASSERT_EQUAL_UINT(MP4_RANGE, formats_mp4.head(&wrong));
    wrong = call;
    wrong.room = call.head - 1ULL;
    TEST_ASSERT_EQUAL_UINT(MP4_LARGE, formats_mp4.head(&wrong));
    wrong = call;
    wrong.head = call.head - 1ULL;
    TEST_ASSERT_EQUAL_UINT(MP4_LARGE, formats_mp4.head(&wrong));
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_size);
}
