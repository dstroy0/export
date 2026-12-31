// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vorbis_write.c: the packets of a Vorbis stream from samples. A block goes through these steps:
// - A window takes the samples round the middle of the block, and the cosine transform gives its lines.
// - The mean energy round each line says how large an error there can be with no one to hear it. Noise hides more than
//   a tone does. The floor goes through the steps that give this error.
// - Each line over its step of the floor is a whole number. Two channels become a magnitude and an angle.
// - Each part of the lines takes the class whose books cost the fewest bits.
//
// A long block spreads the error of its lines over all its samples. A sharp sound after silence has short blocks round
// its start, and thus no noise comes before it.
//
// The writer reads its own setup through the reader, and has the codes, the floors and the curves from there
#include "vorbis_write.h"

#include "../../base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "vorbis_write_internal.h"

// the samples before the middle of a block that stay, and those after it that a choice of the next block reads
#define VORBIS_WRITE_BACK 2048u
#define VORBIS_WRITE_AHEAD 2048u
#define VORBIS_WRITE_BUFFER 12288u
// the bytes of the tables of the reader for the setup of the writer
#define VORBIS_WRITE_TABLES 131072u
// The samples of a slice, and the slices before one that give its mean. A slice is sharp where it has this many times
// that mean, and at least this much energy
#define VORBIS_WRITE_SLICE 128u
#define VORBIS_WRITE_SLICES 4u
#define VORBIS_WRITE_SHARP 10.0f
#define VORBIS_WRITE_QUIET 2.0e-4f
// the lines over the largest line that a stream codes, by its quality, in hertz
#define VORBIS_WRITE_BAND 15000u
#define VORBIS_WRITE_BAND_MORE 600u
// a line below this share of a step is 0
#define VORBIS_WRITE_LEAST 0.6f
// a height of a floor that is this near its line stays on it
#define VORBIS_WRITE_NEAR 1
// the most level that no one hears. The curve goes far over this in the highest tones, which loud sounds still have
#define VORBIS_WRITE_DEAF 20.0
// how many decibels less a tone hides than noise does, and one over the share of the two means where noise starts
#define VORBIS_WRITE_TONE 10.0
#define VORBIS_WRITE_FLAT 4.0
// the natural logarithm of all the steps of a floor together (vorbis_block.c)
#define VORBIS_WRITE_SPAN 16.05513372
#define VORBIS_WRITE_DECIBEL 0.11512925464970229

// What a size of a block has for each line. `share` is the part of the energy round it that the error can have, and
// `least` the least energy that one can hear. `side` is the lines on each side that the mean takes. `lines` is the
// lines that the stream codes. `reach` has for each place of the floor the line of the place before it, and the one
// after the place that follows it
typedef struct
{
    unsigned int lines;
    float share[VORBIS_WRITE_LONG / 2u];
    float least[VORBIS_WRITE_LONG / 2u];
    unsigned short side[VORBIS_WRITE_LONG / 2u];
    unsigned short reach[VORBIS_FLOOR_PLACES][2];
} VorbisHearing;

// The stream. `samples` has the samples round the block in work, and the first of them has the number `start` less
// VORBIS_WRITE_BACK. `filled` is their count, and `middle` the place of the middle of the next block. `before` is 1
// where the block before was a long one, and `own` the same for the next block. `ended` is the last sample that the
// packets so far give
typedef struct
{
    unsigned int channels;
    unsigned int first;
    unsigned int before;
    unsigned int own;
    unsigned int filled;
    unsigned int middle;
    unsigned long long start;
    unsigned long long given;
    unsigned long long ended;
    int done;
    float samples[VORBIS_WRITE_CHANNELS][VORBIS_WRITE_BUFFER];
    float lines[VORBIS_WRITE_CHANNELS][VORBIS_WRITE_LONG / 2u];
    float curve[VORBIS_WRITE_LONG / 2u];
    float window[VORBIS_WRITE_LONG];
    double sums[(VORBIS_WRITE_LONG / 2u) + 1u];
    double logs[(VORBIS_WRITE_LONG / 2u) + 1u];
    int whole[VORBIS_WRITE_CHANNELS][VORBIS_WRITE_LONG / 2u];
    int joined[VORBIS_WRITE_CHANNELS * (VORBIS_WRITE_LONG / 2u)];
    unsigned char classes[VORBIS_WRITE_CHANNELS * (VORBIS_WRITE_LONG / 2u)];
    int values[VORBIS_WRITE_CHANNELS][VORBIS_FLOOR_PLACES];
    unsigned int codes[VORBIS_WRITE_BOOKS][VORBIS_WRITE_ENTRIES];
    unsigned char lengths[VORBIS_WRITE_BOOKS][VORBIS_WRITE_ENTRIES];
    VorbisHearing hearing[2];
    VorbisSetup setup;
    VorbisWork work;
    double tables[VORBIS_WRITE_TABLES / 8u];
} VorbisStream;

unsigned long long vorbis_write_bytes(const VorbisWriteCfg *args)
{
    (void)args;
    return EMBED_SIZEOF(VorbisStream);
}

// The level below which no one hears a tone of `hertz`, in decibels below a full one. It is the curve of Terhardt with
// a full tone at 96 decibels
static double vorbis_quiet(double hertz)
{
    const double at = arith_max(hertz, 20.0) / 1000.0;
    const double middle = at - 3.3;
    const double squares = at * at;
    const double level =
        (3.64 * arith_pow(at, -0.8)) - (6.5 * arith_exp(-0.6 * middle * middle)) + (0.001 * squares * squares);
    return arith_min(level, VORBIS_WRITE_DEAF) - 96.0;
}

// what the ear hears of the lines of a block of `count` lines, with `quality`
static void vorbis_hearing_made(VorbisHearing *hearing, unsigned int count, unsigned int rate, unsigned int quality)
{
    const double width = (double)rate / (2.0 * (double)count);
    // the band is at most 21000 hertz, and the lines at most the count
    const double band = (double)(VORBIS_WRITE_BAND + (VORBIS_WRITE_BAND_MORE * quality)) / width;
    const unsigned int lines = (band < (double)count) ? (unsigned int)band : count;
    // whole parts of a residue
    hearing->lines = lines - (lines % 32u);
    for (unsigned int line = 0u; line < count; line += 1u)
    {
        const double hertz = ((double)line + 0.5) * width;
        // the error can be nearer to the sound in the high tones
        const double over = arith_clamp((hertz - 4000.0) / 12000.0, 0.0, 1.0);
        const double below = 11.0 + (1.3 * (double)quality) - (5.0 * over);
        hearing->share[line] = (float)arith_exp(-2.0 * below * VORBIS_WRITE_DECIBEL);
        hearing->least[line] = (float)arith_exp(2.0 * vorbis_quiet(hertz) * VORBIS_WRITE_DECIBEL);
        // the ear takes tones together that are about a tenth of their height apart
        const double side = arith_max(60.0, hertz * 0.09) / width;
        // the sides are at most a tenth of the lines
        hearing->side[line] = (unsigned short)arith_max(1.0, side);
    }
}

unsigned int vorbis_write_begun(const VorbisWriteCfg *args)
{
    if ((args->channels == 0u) || (args->channels > VORBIS_WRITE_CHANNELS) || (args->rate < VORBIS_WRITE_RATE_LEAST) ||
        (args->rate > VORBIS_WRITE_RATE_MOST) || (args->quality > VORBIS_WRITE_QUALITY_MOST))
    {
        return VORBIS_RANGE;
    }
    VorbisStream *const stream = (VorbisStream *)args->cell;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .val = 0, .bytes = EMBED_SIZEOF(VorbisStream));
    stream->channels = args->channels;
    stream->first = 1u;
    stream->filled = VORBIS_WRITE_BACK;
    stream->middle = VORBIS_WRITE_BACK;
    vorbis_hearing_made(&stream->hearing[0], VORBIS_WRITE_SHORT / 2u, args->rate, args->quality);
    vorbis_hearing_made(&stream->hearing[1], VORBIS_WRITE_LONG / 2u, args->rate, args->quality);
    const unsigned int lines[2] = {stream->hearing[0].lines, stream->hearing[1].lines};
    // the reader takes zeros past the end of a packet
    if ((args->room < VORBIS_PAST) || (vorbis_heads_put(args, lines) != VORBIS_WRITTEN))
    {
        return VORBIS_LARGE;
    }
    const unsigned long long bytes = (unsigned long long)args->packets[0] + args->packets[1] + args->packets[2];
    if ((bytes + VORBIS_PAST) > args->room)
    {
        return VORBIS_LARGE;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->out + bytes, .val = 0, .bytes = VORBIS_PAST);
    const unsigned char *const third = args->out + args->packets[0] + args->packets[1];
    if ((vorbis_begun(args->out, args->packets[0], &stream->setup) != OGG_READ) ||
        (vorbis_setup_read(third, args->packets[2], &stream->setup) != OGG_READ) ||
        (stream->setup.tables > VORBIS_WRITE_TABLES) ||
        (vorbis_tables_made(third, args->packets[2], &stream->setup, stream->tables) != OGG_READ))
    {
        return VORBIS_RANGE;
    }
    vorbis_work_begun(&stream->setup, &stream->work);
    for (unsigned int own = 0u; own < 2u; own += 1u)
    {
        const VorbisFloor *const floor = &stream->setup.floor[own];
        const unsigned int count = stream->setup.block[own] / 2u;
        for (unsigned int at = 0u; at < floor->count; at += 1u)
        {
            const unsigned int after = (at < (floor->count - 1u)) ? floor->place[floor->order[at + 1u]] : count;
            unsigned short *const reach = stream->hearing[own].reach[floor->order[at]];
            reach[0] = (at != 0u) ? floor->place[floor->order[at - 1u]] : 0u;
            // a line is below 1024
            reach[1] = (unsigned short)((after < count) ? (after + 1u) : count);
        }
    }
    for (unsigned int own = 0u; own < VORBIS_WRITE_BOOKS; own += 1u)
    {
        const VorbisBook *const book = &stream->setup.book[own];
        for (unsigned int at = 0u; at < book->used; at += 1u)
        {
            const unsigned int entry = book->codes[at].entry >> 8u;
            // a length is at most 32
            stream->lengths[own][entry] = (unsigned char)(book->codes[at].entry & 255u);
            // a packet has the first bit of a code lowest
            stream->codes[own][entry] = vorbis_reversed(book->codes[at].code);
        }
    }
    *args->size_out = bytes;
    return VORBIS_WRITTEN;
}

unsigned int vorbis_write_put(const VorbisWriteCfg *args)
{
    VorbisStream *const stream = (VorbisStream *)args->cell;
    if ((args->count > VORBIS_WRITE_RUN) || ((stream->filled + args->count) > VORBIS_WRITE_BUFFER))
    {
        return VORBIS_LARGE;
    }
    for (unsigned int channel = 0u; channel < stream->channels; channel += 1u)
    {
        float *const to = &stream->samples[channel][stream->filled];
        const embed_i16 *const from = &args->samples[channel];
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            to[at] = (float)from[(embed_word)at * stream->channels] / 32768.0f;
        }
    }
    stream->filled += args->count;
    stream->given += args->count;
    return VORBIS_WRITTEN;
}

// the most energy of the slice from the place `from` on in a channel, of the steps between its samples
static float vorbis_slice(const VorbisStream *stream, unsigned int from)
{
    float most = 0.0f;
    for (unsigned int channel = 0u; channel < stream->channels; channel += 1u)
    {
        const float *const samples = &stream->samples[channel][from];
        float sum = 0.0f;
        for (unsigned int at = 0u; at < VORBIS_WRITE_SLICE; at += 1u)
        {
            const float step = samples[at] - samples[(int)at - 1];
            sum += step * step;
        }
        most = (sum > most) ? sum : most;
    }
    return most;
}

// 1 where a sound starts under a long block round the place `middle`
static int vorbis_starts(const VorbisStream *stream, unsigned int middle)
{
    const unsigned int half = VORBIS_WRITE_LONG / 2u;
    // the place of the first slice, and the ones before it that give its mean
    const unsigned int first = (middle - half) - ((middle - half) % VORBIS_WRITE_SLICE);
    float energy[VORBIS_WRITE_SLICES];
    float sum = 0.0f;
    for (unsigned int at = 0u; at < VORBIS_WRITE_SLICES; at += 1u)
    {
        energy[at] = vorbis_slice(stream, first - ((VORBIS_WRITE_SLICES - at) * VORBIS_WRITE_SLICE));
        sum += energy[at];
    }
    int starts = 0;
    for (unsigned int at = 0u; !starts && (at < (VORBIS_WRITE_LONG / VORBIS_WRITE_SLICE)); at += 1u)
    {
        const float own = vorbis_slice(stream, first + (at * VORBIS_WRITE_SLICE));
        starts = own > (VORBIS_WRITE_QUIET + (sum * (VORBIS_WRITE_SHARP / (float)VORBIS_WRITE_SLICES)));
        sum += own - energy[at % VORBIS_WRITE_SLICES];
        energy[at % VORBIS_WRITE_SLICES] = own;
    }
    return starts;
}

// The lines of the channel `channel` of the block round the middle, whose neighbor after it is long where `after` is 1
static void vorbis_lines_made(VorbisStream *stream, unsigned int channel, unsigned int after)
{
    const unsigned int size = stream->setup.block[stream->own];
    const unsigned int count = size / 2u;
    const unsigned int half = count / 2u;
    const float *const from = &stream->samples[channel][stream->middle - count];
    float *const window = stream->window;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = window, .src = from, .bytes = (embed_word)size * EMBED_SIZEOF(float));
    // each slope is that of the smaller of the two blocks that meet there
    const unsigned int sides[2] = {stream->own & stream->before, stream->own & after};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const unsigned int slope = stream->setup.block[sides[side]] / 2u;
        const unsigned int first = half - (slope / 2u);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const float by = (at < first)             ? 0.0f
                             : (at < (first + slope)) ? stream->work.slope[sides[side]][at - first]
                                                      : 1.0f;
            window[(side == 0u) ? at : (size - 1u - at)] *= by;
        }
    }
    // the samples of the block fold into its count of lines, as the reader unfolds them
    float *const lines = stream->lines[channel];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float own = (at >= half) ? window[at - half] : -window[count + half + at];
        lines[at] = (own - window[count + half - 1u - at]) * (2.0f / (float)count);
    }
    vorbis_cosines(&stream->work, lines, stream->own, count, lines);
}

// The height of the floor for its place `place`, from the sums of the energy. The mean goes to the places on both sides
// at least. Thus a tone between two places raises both, and no line is far over the floor
static int vorbis_height_wanted(const VorbisStream *stream, unsigned int place, unsigned int count)
{
    const VorbisHearing *const hearing = &stream->hearing[stream->own];
    const unsigned int line = stream->setup.floor[stream->own].place[place];
    const unsigned int last = (count != 0u) ? (count - 1u) : 0u;
    const unsigned int own = (line < last) ? line : last;
    const unsigned int side = hearing->side[own];
    const unsigned int low = (own > side) ? (own - side) : 0u;
    const unsigned int high = ((own + side + 1u) < count) ? (own + side + 1u) : count;
    const unsigned int from = (low < hearing->reach[place][0]) ? low : hearing->reach[place][0];
    const unsigned int to = (high > hearing->reach[place][1]) ? high : hearing->reach[place][1];
    const double mean = (stream->sums[to] - stream->sums[from]) / (double)(to - from);
    // The mean of the logarithms is near that of the energy for noise, and far below it for a tone. A tone hides less
    const double flat = arith_exp((stream->logs[to] - stream->logs[from]) / (double)(to - from)) / (mean + 1.0e-20);
    const double tone = arith_clamp(1.0 - (flat * VORBIS_WRITE_FLAT), 0.0, 1.0);
    const double hidden =
        (double)hearing->share[own] * arith_exp(-2.0 * VORBIS_WRITE_TONE * tone * VORBIS_WRITE_DECIBEL);
    const double error = arith_max(mean * hidden, (double)hearing->least[own]);
    // the error of a step is its square over 12. The heights are half of the 256 steps, and the last one is 1
    const double step = 0.5 * arith_log(12.0 * error);
    const double height = 127.5 + (step * (127.5 / VORBIS_WRITE_SPAN));
    // the two bounds keep it a height
    return (int)arith_clamp(arith_round(height), 0.0, (double)(VORBIS_WRITE_RANGE - 1));
}

// The value that a packet has for the height `height` where the line of the floor gives `line`. It counts to both sides
// of the line in turn, and past the smaller side on alone
static int vorbis_height_coded(int height, int line)
{
    const int over = VORBIS_WRITE_RANGE - line;
    const int room = (over < line) ? over : line;
    const int apart = height - line;
    if (apart < 0)
    {
        return (apart < -room) ? (room - apart - 1) : ((-2 * apart) - 1);
    }
    return (apart >= room) ? (apart + room) : (2 * apart);
}

// The floor of the channel `channel` for its lines. The values of the packet go into `values`, and the step of each
// line into `curve`
static void vorbis_floor_made(VorbisStream *stream, unsigned int channel, unsigned int count)
{
    const VorbisFloor *const floor = &stream->setup.floor[stream->own];
    const float *const lines = stream->lines[channel];
    int *const values = stream->values[channel];
    stream->sums[0] = 0.0;
    stream->logs[0] = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const double energy = (double)lines[at] * (double)lines[at];
        stream->sums[at + 1u] = stream->sums[at] + energy;
        stream->logs[at + 1u] = stream->logs[at] + arith_log(energy + 1.0e-20);
        stream->curve[at] = 1.0f;
    }
    int heights[VORBIS_FLOOR_PLACES];
    unsigned char moved[VORBIS_FLOOR_PLACES] = {1u, 1u};
    for (unsigned int place = 0u; place < floor->count; place += 1u)
    {
        const int wanted = vorbis_height_wanted(stream, place, count);
        if (place < 2u)
        {
            heights[place] = wanted;
            values[place] = wanted;
            continue;
        }
        const unsigned int below = floor->below[place];
        const unsigned int above = floor->above[place];
        const int line = vorbis_height(floor, heights, below, above, floor->place[place]);
        const int apart = (wanted > line) ? (wanted - line) : (line - wanted);
        const int stays = apart <= VORBIS_WRITE_NEAR;
        heights[place] = stays ? line : wanted;
        values[place] = stays ? 0 : vorbis_height_coded(wanted, line);
        moved[place] = stays ? 0u : 1u;
        moved[below] = stays ? moved[below] : 1u;
        moved[above] = stays ? moved[above] : 1u;
    }
    for (unsigned int place = 0u; place < floor->count; place += 1u)
    {
        heights[place] = (moved[place] != 0u) ? heights[place] : -1;
    }
    vorbis_curve_put(&stream->work, floor, heights, stream->curve, count);
}

// The lines of the channel `channel` as whole numbers of steps of the floor. The answer is 1 where one is not 0
static unsigned int vorbis_lines_rounded(VorbisStream *stream, unsigned int channel, unsigned int count)
{
    const unsigned int coded = stream->hearing[stream->own].lines;
    unsigned int any = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float steps = stream->lines[channel][at] / stream->curve[at];
        const float size = (steps < 0.0f) ? -steps : steps;
        // half of the most size, as the angle of two channels has up to twice the size of one
        const float kept = (size > (float)(VORBIS_WRITE_LINE_MOST / 2)) ? (float)(VORBIS_WRITE_LINE_MOST / 2) : size;
        const int whole = ((at < coded) && (kept >= VORBIS_WRITE_LEAST)) ? (int)(kept + 0.5f) : 0;
        stream->whole[channel][at] = (steps < 0.0f) ? -whole : whole;
        any |= (whole != 0) ? 1u : 0u;
    }
    return any;
}

// the entry `entry` of the book `own`
static void vorbis_code_put(const VorbisStream *stream, VorbisLine *line, unsigned int own, unsigned int entry)
{
    vorbis_bits_put(line, stream->codes[own][entry], stream->lengths[own][entry]);
}

static void vorbis_floor_put(const VorbisStream *stream, VorbisLine *line, unsigned int channel)
{
    const VorbisFloor *const floor = &stream->setup.floor[stream->own];
    const int *const values = stream->values[channel];
    // a value is from 0 to 127
    vorbis_bits_put(line, (unsigned int)values[0], VORBIS_WRITE_RANGE_BITS);
    vorbis_bits_put(line, (unsigned int)values[1], VORBIS_WRITE_RANGE_BITS);
    for (unsigned int from = 2u; from < floor->count; from += VORBIS_WRITE_PLACES)
    {
        unsigned int choices[VORBIS_WRITE_PLACES];
        unsigned int code = 0u;
        for (unsigned int at = 0u; at < VORBIS_WRITE_PLACES; at += 1u)
        {
            const int value = values[from + at];
            choices[at] = (value == 0) ? 0u : ((value < 8) ? 1u : ((value < 32) ? 2u : 3u));
            code |= choices[at] << (2u * at);
        }
        vorbis_code_put(stream, line, VORBIS_WRITE_CHOICE, code);
        for (unsigned int at = 0u; at < VORBIS_WRITE_PLACES; at += 1u)
        {
            if (choices[at] != 0u)
            {
                vorbis_code_put(stream, line, VORBIS_WRITE_HEIGHTS + choices[at] - 1u, (unsigned int)values[from + at]);
            }
        }
    }
}

// The numbers of two channels as a magnitude and an angle, which the reader turns back
static void vorbis_couple_made(int *magnitude, int *angle, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int one = magnitude[at];
        const int other = angle[at];
        const int one_size = (one < 0) ? -one : one;
        const int other_size = (other < 0) ? -other : other;
        const int larger = (one_size > other_size) ? one : other;
        // the angle is above 0 where the first channel is the larger one
        magnitude[at] = larger;
        angle[at] = (larger > 0) ? (one - other) : (other - one);
    }
}

// the entry of `book` for the values at `values`, which are digits of the class `own` where that has some passes
static unsigned int vorbis_entry(const VorbisWriteBook *book, unsigned int own, const int *values)
{
    const unsigned int base = (2u * book->numbers) + 1u;
    unsigned int entry = 0u;
    for (unsigned int at = book->dimensions; at > 0u; at -= 1u)
    {
        const int value = values[at - 1u];
        // the sum is not below 0, as no value passes the most size
        const unsigned int up = (unsigned int)(value + VORBIS_WRITE_LINE_MOST);
        const unsigned int digit =
            (vorbis_write_passes[own][1] != 0u) ? ((up / book->step) % 9u) : (unsigned int)(value + (int)book->numbers);
        entry = (entry * base) + digit;
    }
    return entry;
}

// The part of `count` values at `values` in the pass `pass` of the class `own`. The bits go into `line` where that is
// there. The answer is their count
static unsigned int vorbis_part_put(const VorbisStream *stream, VorbisLine *line, unsigned int own, unsigned int pass,
                                    const int *values, unsigned int count)
{
    if (vorbis_write_passes[own][pass] == 0u)
    {
        return 0u;
    }
    const unsigned int number = vorbis_write_passes[own][pass] - 1u;
    const VorbisWriteBook *const book = &vorbis_write_books[number];
    unsigned int bits = 0u;
    for (unsigned int at = 0u; at < count; at += book->dimensions)
    {
        const unsigned int entry = vorbis_entry(book, own, &values[at]);
        bits += stream->lengths[number][entry];
        if (line != EMBED_NULL)
        {
            vorbis_code_put(stream, line, number, entry);
        }
    }
    return bits;
}

// the class of the part at `values` that takes the fewest bits
static unsigned int vorbis_class_found(const VorbisStream *stream, const int *values, unsigned int count)
{
    int most = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int size = (values[at] < 0) ? -values[at] : values[at];
        most = (size > most) ? size : most;
    }
    unsigned int best = 0u;
    unsigned int least = ~0u;
    for (unsigned int own = 0u; own < VORBIS_WRITE_CLASSES; own += 1u)
    {
        if (vorbis_write_sizes[own] < most)
        {
            continue;
        }
        unsigned int bits = 0u;
        for (unsigned int pass = 0u; pass < 3u; pass += 1u)
        {
            bits += vorbis_part_put(stream, EMBED_NULL, own, pass, values, count);
        }
        best = (bits < least) ? own : best;
        least = (bits < least) ? bits : least;
    }
    return best;
}

// the lines of all channels, side by side in stream->joined, through their classes and their books
static void vorbis_residue_coded(VorbisStream *stream, VorbisLine *line)
{
    const VorbisResidue *const residue = &stream->setup.residue[stream->own];
    const unsigned int parts = residue->end / residue->part;
    for (unsigned int part = 0u; part < parts; part += 1u)
    {
        // a class is below VORBIS_WRITE_CLASSES
        stream->classes[part] =
            (unsigned char)vorbis_class_found(stream, &stream->joined[part * residue->part], residue->part);
    }
    stream->classes[parts] = 0u;
    for (unsigned int pass = 0u; pass < 3u; pass += 1u)
    {
        for (unsigned int part = 0u; part < parts; part += 1u)
        {
            if ((pass == 0u) && ((part % VORBIS_WRITE_WORDS) == 0u))
            {
                const unsigned int code = (stream->classes[part] * VORBIS_WRITE_CLASSES) + stream->classes[part + 1u];
                vorbis_code_put(stream, line, VORBIS_WRITE_CLASS, code);
            }
            (void)vorbis_part_put(stream, line, stream->classes[part], pass, &stream->joined[part * residue->part],
                                  residue->part);
        }
    }
}

// the packet of the block round the middle into `line`
static void vorbis_block_put(VorbisStream *stream, VorbisLine *line, unsigned int after)
{
    const unsigned int count = stream->setup.block[stream->own] / 2u;
    // a packet of sound, the mode of its size, and the sizes of the two blocks beside a long one
    vorbis_bits_put(line, 0u, 1u);
    vorbis_bits_put(line, stream->own, 1u);
    if (stream->own != 0u)
    {
        vorbis_bits_put(line, stream->before, 1u);
        vorbis_bits_put(line, after, 1u);
    }
    unsigned int any = 0u;
    for (unsigned int channel = 0u; channel < stream->channels; channel += 1u)
    {
        vorbis_lines_made(stream, channel, after);
        vorbis_floor_made(stream, channel, count);
        const unsigned int sounds = vorbis_lines_rounded(stream, channel, count);
        vorbis_bits_put(line, sounds, 1u);
        if (sounds != 0u)
        {
            vorbis_floor_put(stream, line, channel);
        }
        any |= sounds;
    }
    if (any == 0u)
    {
        return;
    }
    if (stream->channels == 2u)
    {
        vorbis_couple_made(stream->whole[0], stream->whole[1], count);
    }
    for (unsigned int channel = 0u; channel < stream->channels; channel += 1u)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            stream->joined[(at * stream->channels) + channel] = stream->whole[channel][at];
        }
    }
    vorbis_residue_coded(stream, line);
}

// the samples that no later block reads taken out, in whole slices
static void vorbis_samples_shifted(VorbisStream *stream)
{
    const unsigned int past = stream->middle - VORBIS_WRITE_BACK;
    const unsigned int shift = past - (past % VORBIS_WRITE_SLICE);
    if (shift < VORBIS_WRITE_RUN)
    {
        return;
    }
    for (unsigned int channel = 0u; channel < stream->channels; channel += 1u)
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = stream->samples[channel],
                   .src = &stream->samples[channel][shift],
                   .bytes = (embed_word)(stream->filled - shift) * EMBED_SIZEOF(float));
    }
    stream->filled -= shift;
    stream->middle -= shift;
    stream->start += shift;
}

unsigned int vorbis_write_packet(const VorbisWriteCfg *args)
{
    VorbisStream *const stream = (VorbisStream *)args->cell;
    const unsigned int needed = stream->middle + VORBIS_WRITE_AHEAD;
    // a packet ends the samples from the middle of the block before to its own
    *args->time_out = stream->ended;
    if (stream->done || (!args->ends && (stream->filled < needed)))
    {
        return VORBIS_WAITS;
    }
    for (unsigned int channel = 0u; (stream->filled < needed) && (channel < stream->channels); channel += 1u)
    {
        // silence follows the last sample
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream->samples[channel][stream->filled], .val = 0,
                   .bytes = (embed_word)(needed - stream->filled) * EMBED_SIZEOF(float));
    }
    stream->filled = (stream->filled < needed) ? needed : stream->filled;
    if (stream->first != 0u)
    {
        stream->own = vorbis_starts(stream, stream->middle) ? 0u : 1u;
        stream->before = stream->own;
    }
    const unsigned int quarter = stream->setup.block[stream->own] / 4u;
    const unsigned int after = vorbis_starts(stream, stream->middle + quarter + (VORBIS_WRITE_LONG / 4u)) ? 0u : 1u;
    VorbisLine line = {.out = args->out, .room = args->room};
    vorbis_block_put(stream, &line, after);
    const unsigned long long bytes = vorbis_bits_ended(&line);
    if (line.over)
    {
        return VORBIS_LARGE;
    }
    *args->size_out = bytes;
    stream->ended = stream->start + (stream->middle - VORBIS_WRITE_BACK);
    stream->done = args->ends && (stream->ended >= stream->given);
    stream->middle += quarter + (stream->setup.block[after] / 4u);
    stream->before = stream->own;
    stream->own = after;
    stream->first = 0u;
    vorbis_samples_shifted(stream);
    return VORBIS_WRITTEN;
}
