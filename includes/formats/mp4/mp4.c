// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mp4.c: the boxes of an MP4 file. The file is its kind, the movie with its tracks, and one box with all the data. Each
// frame and each packet of sound is a run of its own, whose place the track has in 64 bits
#include "mp4.h"

#include "../mov/mov_atoms.h"

// the bytes of the kind of the file, and those before the data
#define MP4_KIND_BYTES 28ULL
#define MP4_DATA_BYTES 16ULL
// The bytes of the movie with a track of frames and no frame in it, and what a track of sound adds. The setups are not
// among them. The box after the movie that has nothing in it takes 8 at least
#define MP4_MOVIE_BYTES 586ULL
#define MP4_EMPTY_BYTES 8ULL
#define MP4_SOUND_BYTES 401ULL
// What each packet adds: its size and its place. A frame adds its time too, where the one before it has another
#define MP4_EACH_BYTES 12ULL
#define MP4_TIME_BYTES 8ULL
// the language of a track that has none, as three letters of 5 bits
#define MP4_LANGUAGE 0x55c4u
// the colors, the curve and the matrix of the frames, as the head of a video of AV1 names them (av1_heads.c)
#define MP4_PRIMARIES 1u
#define MP4_CURVE 13u
#define MP4_MATRIX 1u

// `count` bytes from `from`
static void mp4_copied(MovLine *line, const void *from, unsigned int count)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->out + line->at, .src = from, .bytes = count);
    line->at += count;
}

// the box `name` begun with its version 0 and its flags
static unsigned long long mp4_begun(MovLine *line, const char *name, unsigned int flags)
{
    const unsigned long long place = mov_begun(line, name);
    mov_word(line, flags);
    return place;
}

// the kind of the file: the binding of AV1 asks for the brand av01, and for one that names the structure of the file
static void mp4_kind(MovLine *line)
{
    const unsigned long long kind = mov_begun(line, "ftyp");
    mov_name(line, "iso6");
    mov_word(line, 0u);
    mov_name(line, "iso6");
    mov_name(line, "av01");
    mov_name(line, "mp41");
    mov_ended(line, kind);
}

// The image of a frame: the file that holds it, its size and its density. Then come its frames in a sample, the name of
// its encoder and its depth. The configuration of the reader and the colors follow
static void mp4_image(MovLine *line, const Mp4Cfg *args)
{
    const unsigned long long image = mov_begun(line, "av01");
    mov_zeros(line, 6u);
    mov_half(line, 1u);
    mov_zeros(line, 16u);
    mov_half(line, args->width);
    mov_half(line, args->height);
    mov_word(line, MOV_DENSITY);
    mov_word(line, MOV_DENSITY);
    mov_word(line, 0u);
    mov_half(line, 1u);
    // the name that the binding of AV1 gives, after the count of its letters
    mp4_copied(line, "\012AOM Coding", 11u);
    mov_zeros(line, 21u);
    mov_half(line, 24u);
    mov_half(line, 0xffffu);
    const unsigned long long setup = mov_begun(line, "av1C");
    mp4_copied(line, args->setup, args->setup_bytes);
    mov_ended(line, setup);
    const unsigned long long colors = mov_begun(line, "colr");
    mov_name(line, "nclx");
    mov_half(line, MP4_PRIMARIES);
    mov_half(line, MP4_CURVE);
    mov_half(line, MP4_MATRIX);
    // the luma goes from 16 to 235, thus the bit of the full range is 0
    mov_zeros(line, 1u);
    mov_ended(line, colors);
    mov_ended(line, image);
}

// the form of the sound: the file that holds it, its channels, the bits of a sample, its rate, and the setup of FLAC
static void mp4_form(MovLine *line, const Mp4Cfg *args)
{
    const unsigned long long form = mov_begun(line, "fLaC");
    mov_zeros(line, 6u);
    mov_half(line, 1u);
    mov_zeros(line, 8u);
    mov_half(line, args->channels);
    mov_half(line, 16u);
    mov_zeros(line, 4u);
    mov_word(line, args->sound_rate * MOV_ONE);
    const unsigned long long setup = mp4_begun(line, "dfLa", 0u);
    mp4_copied(line, args->sound_setup, args->sound_setup_bytes);
    mov_ended(line, setup);
    mov_ended(line, form);
}

// the units that all the frames last
static unsigned long long mp4_length(const Mp4Cfg *args)
{
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < args->frames; at += 1u)
    {
        sum += args->lasts[at];
    }
    return sum;
}

// the units that the sound lasts, where a part of a unit counts as one. A file with no sound has none
static unsigned long long mp4_sound_length(const Mp4Cfg *args)
{
    return (args->packets == 0u) ? 0ULL : (((args->samples * args->rate) + args->sound_rate - 1ULL) / args->sound_rate);
}

// The times of the samples of a track, one row for each run of the same time. A packet lasts its samples, and the last
// one lasts the rest of the sound
static void mp4_times(MovLine *line, const Mp4Cfg *args, int sound)
{
    const unsigned long long times = mp4_begun(line, "stts", 0u);
    // the count of the rows goes over this word at the end
    const unsigned long long place = line->at;
    unsigned int rows = 0u;
    mov_word(line, 0u);
    if (sound)
    {
        const unsigned int whole = args->packets - 1u;
        if (whole != 0u)
        {
            mov_word(line, whole);
            mov_word(line, args->packet_samples);
            rows += 1u;
        }
        mov_word(line, 1u);
        // the samples of a sound fit 32 bits, and the last packet has one at least
        mov_word(line, (unsigned int)(args->samples - ((unsigned long long)whole * args->packet_samples)));
        rows += 1u;
    }
    for (unsigned int first = 0u; !sound && (first < args->frames);)
    {
        unsigned int end = first + 1u;
        while ((end < args->frames) && (args->lasts[end] == args->lasts[first]))
        {
            end += 1u;
        }
        mov_word(line, end - first);
        mov_word(line, args->lasts[first]);
        rows += 1u;
        first = end;
    }
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + place, .val = rows, .width = MMGR_ENDIAN_32);
    mov_ended(line, times);
}

// The table of a track: its form, its times and its key frames. Then come the runs with one sample in each, the size of
// each sample, and the place of each run
static void mp4_table(MovLine *line, const Mp4Cfg *args, int sound)
{
    const unsigned int count = sound ? args->packets : args->frames;
    const unsigned int *const counts = sound ? args->packet_sizes : args->sizes;
    const unsigned long long *const places = sound ? args->packet_places : args->places;
    const unsigned long long table = mov_begun(line, "stbl");
    const unsigned long long kinds = mp4_begun(line, "stsd", 0u);
    mov_word(line, 1u);
    if (sound)
    {
        mp4_form(line, args);
    }
    else
    {
        mp4_image(line, args);
    }
    mov_ended(line, kinds);
    mp4_times(line, args, sound);
    if (!sound)
    {
        // a reader can start at these frames, whose first one has the number 1
        const unsigned long long keys = mp4_begun(line, "stss", 0u);
        mov_word(line, args->keys_count);
        for (unsigned int at = 0u; at < args->keys_count; at += 1u)
        {
            mov_word(line, args->keys[at] + 1u);
        }
        mov_ended(line, keys);
    }
    const unsigned long long runs = mp4_begun(line, "stsc", 0u);
    mov_word(line, 1u);
    mov_word(line, 1u);
    mov_word(line, 1u);
    mov_word(line, 1u);
    mov_ended(line, runs);
    const unsigned long long sizes = mp4_begun(line, "stsz", 0u);
    mov_word(line, 0u);
    mov_word(line, count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mov_word(line, counts[at]);
    }
    mov_ended(line, sizes);
    const unsigned long long starts = mp4_begun(line, "co64", 0u);
    mov_word(line, count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        line->at += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + line->at, .val = places[at],
                               .width = MMGR_ENDIAN_64);
    }
    mov_ended(line, starts);
    mov_ended(line, table);
}

// the media of a track: its times, its kind, and its table with the place of its data, which is this file
static void mp4_media(MovLine *line, const Mp4Cfg *args, int sound)
{
    const unsigned long long media = mov_begun(line, "mdia");
    const unsigned long long times = mp4_begun(line, "mdhd", 0u);
    mov_zeros(line, 8u);
    mov_word(line, sound ? args->sound_rate : args->rate);
    // the samples of a sound and the units of the frames fit 32 bits
    mov_word(line, (unsigned int)(sound ? args->samples : mp4_length(args)));
    mov_half(line, MP4_LANGUAGE);
    mov_half(line, 0u);
    mov_ended(line, times);
    const unsigned long long kind = mp4_begun(line, "hdlr", 0u);
    mov_word(line, 0u);
    mov_name(line, sound ? "soun" : "vide");
    // three empty words, and an empty name with its zero
    mov_zeros(line, 13u);
    mov_ended(line, kind);
    const unsigned long long inside = mov_begun(line, "minf");
    const unsigned long long shown = mp4_begun(line, sound ? "smhd" : "vmhd", sound ? 0u : 1u);
    mov_zeros(line, sound ? 4u : 8u);
    mov_ended(line, shown);
    const unsigned long long data = mov_begun(line, "dinf");
    const unsigned long long files = mp4_begun(line, "dref", 0u);
    mov_word(line, 1u);
    const unsigned long long file = mp4_begun(line, "url ", 1u);
    mov_ended(line, file);
    mov_ended(line, files);
    mov_ended(line, data);
    mp4_table(line, args, sound);
    mov_ended(line, inside);
    mov_ended(line, media);
}

// A track, which is on and in the movie: its number, its length, the strength of its sound, its matrix and its size
static void mp4_track(MovLine *line, const Mp4Cfg *args, int sound)
{
    const unsigned long long track = mov_begun(line, "trak");
    const unsigned long long head = mp4_begun(line, "tkhd", 3u);
    mov_zeros(line, 8u);
    mov_word(line, sound ? 2u : 1u);
    mov_word(line, 0u);
    // the units of a track fit 32 bits
    mov_word(line, (unsigned int)(sound ? mp4_sound_length(args) : mp4_length(args)));
    mov_zeros(line, 12u);
    mov_half(line, sound ? 0x0100u : 0u);
    mov_half(line, 0u);
    mov_matrix(line);
    mov_word(line, sound ? 0u : (args->width * MOV_ONE));
    mov_word(line, sound ? 0u : (args->height * MOV_ONE));
    mov_ended(line, head);
    mp4_media(line, args, sound);
    mov_ended(line, track);
}

// The movie: its times with the length of its longest track, its rate, its sound, its matrix and the number of its next
// track
static void mp4_movie(MovLine *line, const Mp4Cfg *args)
{
    const unsigned long long frames = mp4_length(args);
    const unsigned long long sound = mp4_sound_length(args);
    const unsigned long long movie = mov_begun(line, "moov");
    const unsigned long long head = mp4_begun(line, "mvhd", 0u);
    mov_zeros(line, 8u);
    mov_word(line, args->rate);
    // the units of a track fit 32 bits
    mov_word(line, (unsigned int)((sound > frames) ? sound : frames));
    mov_word(line, MOV_ONE);
    mov_half(line, 0x0100u);
    mov_zeros(line, 10u);
    mov_matrix(line);
    mov_zeros(line, 24u);
    mov_word(line, (args->packets != 0u) ? 3u : 2u);
    mov_ended(line, head);
    mp4_track(line, args, 0);
    if (args->packets != 0u)
    {
        mp4_track(line, args, 1);
    }
    mov_ended(line, movie);
}

unsigned long long mp4_head_bytes(const Mp4Cfg *args)
{
    const unsigned long long video =
        (args->frames * (MP4_EACH_BYTES + MP4_TIME_BYTES)) + (args->keys_count * 4ULL) + args->setup_bytes;
    const unsigned long long sound = (args->packets * MP4_EACH_BYTES) + MP4_SOUND_BYTES + args->sound_setup_bytes;
    return MP4_KIND_BYTES + MP4_MOVIE_BYTES + MP4_EMPTY_BYTES + MP4_DATA_BYTES + video +
           ((args->packets != 0u) ? sound : 0ULL);
}

// 1 where the sound of `args` is in its range, or the file has none
static int mp4_sounds(const Mp4Cfg *args)
{
    if (args->packets == 0u)
    {
        return 1;
    }
    const unsigned long long most = (unsigned long long)args->packets * args->packet_samples;
    return (args->sound_rate != 0u) && (args->sound_rate <= MP4_SOUND_RATE) && (args->channels != 0u) &&
           (args->packet_samples != 0u) && (args->samples <= most) && (args->samples > (most - args->packet_samples)) &&
           (args->samples <= 0xffffffffULL) && (mp4_sound_length(args) <= 0xffffffffULL);
}

unsigned int mp4_head(const Mp4Cfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > MP4_SIDE) || (args->height > MP4_SIDE) ||
        (args->rate == 0u) || (args->rate > MP4_RATE) || (args->frames == 0u) || (args->keys_count == 0u) ||
        (mp4_length(args) > 0xffffffffULL) || !mp4_sounds(args))
    {
        return MP4_RANGE;
    }
    if ((args->room < args->head) || (args->head < mp4_head_bytes(args)))
    {
        return MP4_LARGE;
    }
    MovLine line = {.out = args->out};
    mp4_kind(&line);
    mp4_movie(&line, args);
    // each byte of an empty box is 0, and a reader steps over it
    const unsigned long long empty = mov_begun(&line, "free");
    // the head of a file is far below 4 GiB
    mov_zeros(&line, (unsigned int)(args->head - MP4_DATA_BYTES - line.at));
    mov_ended(&line, empty);
    // a size of 1 says that the size follows the name in 64 bits
    mov_word(&line, 1u);
    mov_name(&line, "mdat");
    line.at += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line.out + line.at,
                          .val = args->bytes + MP4_DATA_BYTES, .width = MMGR_ENDIAN_64);
    *args->size_out = line.at;
    return MP4_WRITTEN;
}
