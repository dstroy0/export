// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// device_host_check.cpp: the host side of the device (platform_device.cu, stack.cu), on a machine with no device.
//
// The platform takes each entry point of the driver by its name from a library. The check gives that library. The
// memory of its device lies in this program, and its launches run each kernel as a loop on the processor of the host. A
// kernel here does the work that its comment in platform_device.cu says. The proofs of theory/crossing hold the order
// of the threads and the fences.
//
// `walk` runs every call of the device on right data. Then each call of the driver, each cell of the pool and each read
// of a file fails in turn. Each run ends through the hook of the close, and the next one opens the device again.
//
// `refuse` gives the host a device that lacks a part, or that answers wrongly. `toolkit` opens the compiler and the
// linker, and `cache` keeps an image and finds it again.
//
//     utils/test/includes/platform/device_host_check.sh
#include "fault_calls.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "formats/stack/stack.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"

static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

static int check_text_is(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = other,
                      .ci = EMBED_FALSE) != 0;
}

static int check_same(const void *one, const void *other, unsigned long long bytes)
{
    return (bytes == 0ULL) ||
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = (embed_word)bytes) == 0);
}

// ---- the device of the check ----

// The memory of the device. The pool of the device takes all of it, and the system gives a page of it at its first
// write
#define CHECK_MEMORY_BYTES (1ULL << 29u)
alignas(4096) static unsigned char s_memory[CHECK_MEMORY_BYTES];
// the bytes of the pool that the kernels give out, and the movable cells
#define CHECK_POOL_BYTES (64ULL << 20u)
#define CHECK_MOVABLES 64u

typedef struct
{
    unsigned char *bytes;
    unsigned long long count;
} CheckMovable;

// What the device does wrongly, and what it holds
typedef struct
{
    // the name that the driver's library does not have, and 1 where the library itself is not there
    const char *missing;
    int absent;
    // 1 where the close has no room for a hook, and the architecture that the probe gives
    int no_hook;
    unsigned int arch;
    unsigned int processors;
    // 1 where a launch succeeds and its kernel never runs
    int lost;
    // the one kernel that never runs, or EMBED_NULL for each one
    const char *lost_kernel;
    // the count of queries before the driver reaches a mark, and the error that the copy engines give
    unsigned int not_ready;
    int copy_error;
    // the error of the context, which a launch that failed leaves
    int context_error;
    // the bytes of a stack that the driver gives, and the last that the platform set
    embed_word stack;
    // 1 where the next storage kernel writes a note of the device
    int notes;
    // 1 where the device gives no LUID, and the blocks that a processor holds
    int no_luid;
    int blocks_each;
    unsigned long long pool_used;
    CheckMovable movables[CHECK_MOVABLES];
    unsigned int movable_count;
    unsigned long long clock;
    void (*hook)(void);
} CheckDevice;

static CheckDevice s_device;
static unsigned long long s_wait_ns;
static unsigned long long s_pool_bytes;

extern "C" unsigned long long device_wait_ns(void)
{
    return s_wait_ns;
}

extern "C" unsigned long long device_pool_bytes(void)
{
    return s_pool_bytes;
}

static void check_device_reset(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_device, .bytes = EMBED_SIZEOF(s_device), .val = 0);
    s_device.arch = 860u;
    s_device.processors = 46u;
    s_device.blocks_each = 4;
    s_wait_ns = 50000000ULL;
    s_pool_bytes = CHECK_POOL_BYTES;
}

// The status of a call of the driver: 0, or an error where the walk fails it. The context then holds the error
static int check_status(void)
{
    if (!fault_read_comes())
    {
        return 0;
    }
    s_device.context_error = 719;
    return 719;
}

// The arrival of a crossing, as platform_device.cu lays it
typedef struct
{
    unsigned long long base;
    unsigned long long blocks;
    unsigned long long epoch;
    embed_atomic_word *done;
} CheckArrival;

typedef struct
{
    void *cell;
    unsigned long long available;
} CheckAnswer;

// The record of the note of the device, as platform_device.cu lays it
typedef struct
{
    embed_atomic_word claim;
    embed_atomic_word ready;
    embed_atomic_word dropped;
    char text[192];
} CheckNote;

// parameter `at` of a launch, read at the address that the launch gives
template <typename Type> static Type check_given(void **args, unsigned int at)
{
    return *(Type *)args[at];
}

static void check_arrived(void **args, unsigned int at)
{
    const CheckArrival arrival = check_given<CheckArrival>(args, at);
    EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, arrival.done, (embed_word)arrival.epoch);
}

static void kernel_storage(unsigned long long, void **args)
{
    CheckNote *const note = check_given<CheckNote *>(args, 2u);
    if (s_device.notes != 0)
    {
        static const char s_text[] = "  device: a note\n";
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = note->text, .src = s_text, .bytes = EMBED_SIZEOF(s_text));
        EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, &note->dropped, (embed_word)(s_device.notes - 1));
        EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, &note->ready, (embed_word)1u);
        s_device.notes = 0;
    }
    check_arrived(args, 3u);
}

// `bytes` of the pool of the device, or EMBED_NULL where it has no room. A cell that goes back stays taken
static unsigned char *check_room(unsigned long long bytes)
{
    const unsigned long long rounded = (bytes + 63ULL) & ~63ULL;
    if ((bytes == 0ULL) || (rounded > (CHECK_POOL_BYTES - s_device.pool_used)))
    {
        return EMBED_NULL;
    }
    unsigned char *const cell = &s_memory[s_device.pool_used];
    s_device.pool_used += rounded;
    return cell;
}

static void kernel_taken(unsigned long long, void **args)
{
    CheckAnswer *const answer = check_given<CheckAnswer *>(args, 3u);
    answer->cell = check_room(check_given<unsigned long long>(args, 0u));
    answer->available = CHECK_POOL_BYTES - s_device.pool_used;
    check_arrived(args, 4u);
}

static void kernel_probe(unsigned long long, void **args)
{
    unsigned int *const probe = check_given<unsigned int *>(args, 0u);
    probe[0] = s_device.processors;
    probe[1] = s_device.arch;
    check_arrived(args, 1u);
}

static void kernel_available(unsigned long long, void **args)
{
    CheckAnswer *const answer = check_given<CheckAnswer *>(args, 0u);
    answer->cell = EMBED_NULL;
    answer->available = CHECK_POOL_BYTES - s_device.pool_used;
    check_arrived(args, 1u);
}

static void kernel_nothing(unsigned long long, void **)
{
}

template <typename Word> static void kernel_summed(unsigned long long blocks, void **args)
{
    const Word *const in = check_given<const Word *>(args, 0u);
    Word *const sums = check_given<Word *>(args, 1u);
    const unsigned long long count = check_given<unsigned long long>(args, 2u);
    const unsigned long long tile = check_given<unsigned long long>(args, 3u);
    for (unsigned long long block = 0ULL; block < blocks; block += 1ULL)
    {
        sums[block] = 0u;
        for (unsigned long long at = block * tile; (at < ((block + 1ULL) * tile)) && (at < count); at += 1ULL)
        {
            sums[block] += in[at];
        }
    }
}

template <typename Word> static void kernel_sums_scanned(unsigned long long, void **args)
{
    Word *const sums = check_given<Word *>(args, 0u);
    const unsigned long long tiles = check_given<unsigned long long>(args, 1u);
    Word running = 0u;
    for (unsigned long long at = 0ULL; at < tiles; at += 1ULL)
    {
        const Word sum = sums[at];
        sums[at] = running;
        running += sum;
    }
}

template <typename Word> static void kernel_written(unsigned long long blocks, void **args)
{
    const Word *const in = check_given<const Word *>(args, 0u);
    Word *const out = check_given<Word *>(args, 1u);
    const unsigned long long count = check_given<unsigned long long>(args, 2u);
    const unsigned long long tile = check_given<unsigned long long>(args, 3u);
    const Word *const sums = check_given<const Word *>(args, 4u);
    const int inclusive = check_given<int>(args, 5u);
    for (unsigned long long block = 0ULL; block < blocks; block += 1ULL)
    {
        Word running = sums[block];
        for (unsigned long long at = block * tile; (at < ((block + 1ULL) * tile)) && (at < count); at += 1ULL)
        {
            const Word value = in[at];
            out[at] = (inclusive != 0) ? (Word)(running + value) : running;
            running += value;
        }
    }
}

static void kernel_flags(unsigned long long, void **args)
{
    const unsigned char *const in = check_given<const unsigned char *>(args, 0u);
    unsigned int *const flags = check_given<unsigned int *>(args, 1u);
    const unsigned long long count = check_given<unsigned long long>(args, 2u);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        flags[at] = (in[at] != 0u) ? 1u : 0u;
    }
}

static void kernel_selected(unsigned long long, void **args)
{
    const unsigned char *const in = check_given<const unsigned char *>(args, 0u);
    const unsigned int *const places = check_given<const unsigned int *>(args, 1u);
    unsigned char *const out = check_given<unsigned char *>(args, 2u);
    const unsigned long long count = check_given<unsigned long long>(args, 3u);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if (in[at] != 0u)
        {
            out[places[at]] = in[at];
        }
    }
}

// the digit of a key in a pass
template <typename Key> static unsigned int check_digit(Key key, unsigned int shift)
{
    return (unsigned int)((key >> shift) & (Key)(PLATFORM_DEVICE_SORT_DIGITS - 1u));
}

template <typename Key> static void kernel_counted(unsigned long long, void **args)
{
    const Key *const keys = check_given<const Key *>(args, 0u);
    const unsigned long long count = check_given<unsigned long long>(args, 1u);
    const unsigned long long run = check_given<unsigned long long>(args, 2u);
    const unsigned int shift = check_given<unsigned int>(args, 3u);
    unsigned int *const counts = check_given<unsigned int *>(args, 4u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = counts,
               .bytes = PLATFORM_DEVICE_SORT_DIGITS * PLATFORM_DEVICE_SORT_RUNS * EMBED_SIZEOF(unsigned int), .val = 0);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        counts[(check_digit(keys[at], shift) * PLATFORM_DEVICE_SORT_RUNS) + (at / run)] += 1u;
    }
}

template <typename Key> static void kernel_placed(unsigned long long, void **args)
{
    const Key *const keys = check_given<const Key *>(args, 0u);
    const unsigned int *const values = check_given<const unsigned int *>(args, 1u);
    Key *const keys_out = check_given<Key *>(args, 2u);
    unsigned int *const values_out = check_given<unsigned int *>(args, 3u);
    const unsigned long long count = check_given<unsigned long long>(args, 4u);
    const unsigned long long run = check_given<unsigned long long>(args, 5u);
    const unsigned int shift = check_given<unsigned int>(args, 6u);
    unsigned int *const places = check_given<unsigned int *>(args, 7u);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        unsigned int *const slot = &places[(check_digit(keys[at], shift) * PLATFORM_DEVICE_SORT_RUNS) + (at / run)];
        keys_out[*slot] = keys[at];
        if (values != EMBED_NULL)
        {
            values_out[*slot] = values[at];
        }
        *slot += 1u;
    }
}

static void kernel_tiles_most(unsigned long long blocks, void **args)
{
    const int *const in = check_given<const int *>(args, 0u);
    unsigned int *const most = check_given<unsigned int *>(args, 1u);
    const unsigned long long count = check_given<unsigned long long>(args, 2u);
    const unsigned long long tile = check_given<unsigned long long>(args, 3u);
    for (unsigned long long block = 0ULL; block < blocks; block += 1ULL)
    {
        most[block] = 0u;
        for (unsigned long long at = block * tile; (at < ((block + 1ULL) * tile)) && (at < count); at += 1ULL)
        {
            const unsigned int word = ((unsigned int)in[at]) ^ 0x80000000u;
            most[block] = (word > most[block]) ? word : most[block];
        }
    }
}

static void kernel_most(unsigned long long, void **args)
{
    const unsigned int *const most = check_given<const unsigned int *>(args, 0u);
    const unsigned long long tiles = check_given<unsigned long long>(args, 1u);
    unsigned int total = 0u;
    for (unsigned long long at = 0ULL; at < tiles; at += 1ULL)
    {
        total = (most[at] > total) ? most[at] : total;
    }
    *check_given<int *>(args, 2u) = (int)(total ^ 0x80000000u);
}

static void kernel_movable_taken(unsigned long long, void **args)
{
    const unsigned long long bytes = check_given<unsigned long long>(args, 0u);
    CheckAnswer *const answer = check_given<CheckAnswer *>(args, 2u);
    unsigned char *const room = (s_device.movable_count < CHECK_MOVABLES) ? check_room(bytes) : EMBED_NULL;
    answer->cell = EMBED_NULL;
    answer->available = CHECK_POOL_BYTES - s_device.pool_used;
    if (room != EMBED_NULL)
    {
        s_device.movables[s_device.movable_count] = CheckMovable{room, bytes};
        answer->cell = &s_device.movables[s_device.movable_count];
        s_device.movable_count += 1u;
    }
    check_arrived(args, 3u);
}

static void kernel_movable_span(unsigned long long, void **args)
{
    const CheckMovable *const cell = check_given<const CheckMovable *>(args, 0u);
    const unsigned long long offset = check_given<unsigned long long>(args, 1u);
    unsigned char *const out = check_given<unsigned char *>(args, 2u);
    const unsigned char *const in = check_given<const unsigned char *>(args, 3u);
    const unsigned char value = check_given<unsigned char>(args, 4u);
    const unsigned long long count = check_given<unsigned long long>(args, 5u);
    if ((offset > cell->count) || (count > (cell->count - offset)))
    {
        *check_given<unsigned int *>(args, 7u) = 1u;
    }
    else if (out != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = cell->bytes + offset, .bytes = (embed_word)count);
    }
    else if (in != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cell->bytes + offset, .src = in, .bytes = (embed_word)count);
    }
    else
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = cell->bytes + offset, .bytes = (embed_word)count, .val = value);
    }
    check_arrived(args, 8u);
}

static void kernel_span(unsigned long long, void **args)
{
    unsigned char *const into = check_given<unsigned char *>(args, 0u);
    const unsigned char *const from = check_given<const unsigned char *>(args, 1u);
    const unsigned long long count = check_given<unsigned long long>(args, 3u);
    if ((count != 0ULL) && (from != EMBED_NULL))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)count);
    }
    else if (count != 0ULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = into, .bytes = (embed_word)count,
                   .val = check_given<unsigned char>(args, 2u));
    }
    check_arrived(args, 5u);
}

static void kernel_stamp(unsigned long long, void **args)
{
    s_device.clock += 1000ULL;
    *check_given<unsigned long long *>(args, 0u) = s_device.clock;
    check_arrived(args, 1u);
}

// the kernel of a library of the program, which adds 1 to the word that it gets
static void kernel_of_library(unsigned long long, void **args)
{
    *check_given<unsigned int *>(args, 0u) += 1u;
}

typedef struct
{
    const char *name;
    void (*run)(unsigned long long blocks, void **args);
} CheckKernel;

static const CheckKernel s_kernels[] = {
    {"platform_device_storage_kernel", kernel_storage},
    {"platform_device_taken_kernel", kernel_taken},
    {"platform_device_probe_kernel", kernel_probe},
    {"platform_device_available_kernel", kernel_available},
    {"platform_device_grid_kernel", kernel_nothing},
    {"platform_device_tiles_summed_u32_kernel", kernel_summed<unsigned int>},
    {"platform_device_tiles_summed_u64_kernel", kernel_summed<unsigned long long>},
    {"platform_device_sums_scanned_u32_kernel", kernel_sums_scanned<unsigned int>},
    {"platform_device_sums_scanned_u64_kernel", kernel_sums_scanned<unsigned long long>},
    {"platform_device_tiles_written_u32_kernel", kernel_written<unsigned int>},
    {"platform_device_tiles_written_u64_kernel", kernel_written<unsigned long long>},
    {"platform_device_flags_kernel", kernel_flags},
    {"platform_device_selected_kernel", kernel_selected},
    {"platform_device_digits_counted_u32_kernel", kernel_counted<unsigned int>},
    {"platform_device_digits_counted_u64_kernel", kernel_counted<unsigned long long>},
    {"platform_device_digits_placed_u32_kernel", kernel_placed<unsigned int>},
    {"platform_device_digits_placed_u64_kernel", kernel_placed<unsigned long long>},
    {"platform_device_tiles_most_kernel", kernel_tiles_most},
    {"platform_device_most_kernel", kernel_most},
    {"platform_device_given_kernel", kernel_nothing},
    {"platform_device_movable_taken_kernel", kernel_movable_taken},
    {"platform_device_movable_given_kernel", kernel_nothing},
    {"platform_device_movable_span_kernel", kernel_movable_span},
    {"platform_device_span_kernel", kernel_span},
    {"platform_device_stamp_kernel", kernel_stamp},
    {"library_kernel", kernel_of_library}};

// ---- the driver ----

static int driver_init(unsigned int)
{
    return check_status();
}

static int driver_device_get(int *device, int)
{
    *device = 0;
    return check_status();
}

static int driver_context_retain(void **context, int)
{
    *context = &s_device;
    return check_status();
}

static int driver_context_released(int)
{
    return check_status();
}

static int driver_context_set(void *)
{
    return check_status();
}

static int driver_module_load(void **module, const void *image)
{
    *module = (void *)&s_kernels[0];
    return (image != EMBED_NULL) ? check_status() : 200;
}

static int driver_function_get(void **kernel, void *, const char *name)
{
    *kernel = EMBED_NULL;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_kernels) / EMBED_SIZEOF(s_kernels[0])); at += 1u)
    {
        *kernel = check_text_is(name, s_kernels[at].name) ? (void *)&s_kernels[at] : *kernel;
    }
    return (*kernel != EMBED_NULL) ? check_status() : 500;
}

static int driver_module_unload(void *)
{
    return check_status();
}

static int driver_launch(void *kernel, unsigned int blocks, unsigned int, unsigned int, unsigned int, unsigned int,
                         unsigned int, unsigned int, void *, void **args, void **)
{
    const int status = check_status();
    const CheckKernel *const one = (const CheckKernel *)kernel;
    const int lost = (s_device.lost != 0) &&
                     ((s_device.lost_kernel == EMBED_NULL) || check_text_is(s_device.lost_kernel, one->name));
    if ((status == 0) && !lost)
    {
        one->run(blocks, args);
    }
    return status;
}

static int driver_attribute_set(void *, int, int)
{
    return check_status();
}

static int driver_attribute_get(int *value, int attribute, void *)
{
    *value = 10 + attribute;
    return check_status();
}

static int driver_blocks_each(int *blocks, void *, int, embed_word)
{
    *blocks = s_device.blocks_each;
    return check_status();
}

// the attributes 75 and 76 are the two numbers of the architecture, and 97 is the most shared bytes
static int driver_device_attribute(int *value, int attribute, int)
{
    *value = (attribute == 75) ? 8 : ((attribute == 76) ? 6 : ((attribute == 97) ? s_device.blocks_each : 1));
    return check_status();
}

static int driver_uuid(unsigned char *uuid, int)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = uuid, .bytes = 16u, .val = 0x5A);
    return check_status();
}

static int driver_luid(unsigned char *luid, unsigned int *mask, int)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = luid, .bytes = 8u, .val = 0x11);
    *mask = 1u;
    return (s_device.no_luid != 0) ? 801 : 0;
}

static int driver_memory_total(embed_word *bytes, int)
{
    *bytes = (embed_word)CHECK_MEMORY_BYTES;
    return check_status();
}

static int driver_synchronize(void)
{
    return check_status();
}

static int driver_error_name(int, const char **name)
{
    *name = "ERROR_OF_THE_CHECK";
    return check_status();
}

static int driver_stream_query(void *)
{
    return s_device.context_error;
}

static int driver_limit_get(embed_word *value, int)
{
    *value = s_device.stack;
    return check_status();
}

static int driver_limit_set(int, embed_word value)
{
    s_device.stack = value;
    return check_status();
}

static int driver_memory_allocated(unsigned long long *address, embed_word bytes)
{
    *address = (unsigned long long)s_memory;
    return (bytes <= CHECK_MEMORY_BYTES) ? check_status() : 2;
}

static int driver_host_registered(void *, embed_word, unsigned int)
{
    return check_status();
}

static int driver_host_pointer(unsigned long long *address, void *host, unsigned int)
{
    *address = (unsigned long long)host;
    return check_status();
}

static int driver_host_unregistered(void *)
{
    return check_status();
}

static int driver_stream_created(void **stream, unsigned int)
{
    *stream = &s_device.clock;
    return check_status();
}

static int driver_event_created(void **event, unsigned int)
{
    *event = &s_device.not_ready;
    return check_status();
}

static int driver_event_destroyed(void *)
{
    return check_status();
}

static int driver_event_recorded(void *, void *)
{
    return check_status();
}

static int driver_event_synchronized(void *)
{
    return check_status();
}

static int driver_event_queried(void *)
{
    if (s_device.copy_error != 0)
    {
        return s_device.copy_error;
    }
    if (s_device.not_ready != 0u)
    {
        s_device.not_ready -= (s_device.not_ready != 0xFFFFFFFFu) ? 1u : 0u;
        return 600;
    }
    return check_status();
}

static int driver_stream_waited(void *, void *, unsigned int)
{
    return check_status();
}

static int driver_copied_into(unsigned long long into, const void *from, embed_word bytes, void *)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = (void *)into, .src = from, .bytes = bytes);
    return check_status();
}

static int driver_copied_out(void *into, unsigned long long from, embed_word bytes, void *)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = (const void *)from, .bytes = bytes);
    return check_status();
}

// ---- the compiler and the linker, whose calls the platform takes and does not make ----

static int s_toolkit_status;

static int toolkit_version(int *major, int *minor)
{
    *major = 12;
    *minor = 6;
    return s_toolkit_status;
}

static int toolkit_call(void)
{
    return 0;
}

typedef struct
{
    const char *name;
    void *entry;
} CheckEntry;

static const CheckEntry s_entries[] = {{"cuInit", (void *)driver_init},
                                       {"cuDeviceGet", (void *)driver_device_get},
                                       {"cuDevicePrimaryCtxRetain", (void *)driver_context_retain},
                                       {"cuDevicePrimaryCtxRelease_v2", (void *)driver_context_released},
                                       {"cuCtxSetCurrent", (void *)driver_context_set},
                                       {"cuModuleLoadData", (void *)driver_module_load},
                                       {"cuModuleGetFunction", (void *)driver_function_get},
                                       {"cuModuleUnload", (void *)driver_module_unload},
                                       {"cuLaunchKernel", (void *)driver_launch},
                                       {"cuFuncSetAttribute", (void *)driver_attribute_set},
                                       {"cuFuncGetAttribute", (void *)driver_attribute_get},
                                       {"cuOccupancyMaxActiveBlocksPerMultiprocessor", (void *)driver_blocks_each},
                                       {"cuDeviceGetAttribute", (void *)driver_device_attribute},
                                       {"cuDeviceGetUuid_v2", (void *)driver_uuid},
                                       {"cuDeviceGetLuid", (void *)driver_luid},
                                       {"cuDeviceTotalMem_v2", (void *)driver_memory_total},
                                       {"cuCtxSynchronize", (void *)driver_synchronize},
                                       {"cuGetErrorName", (void *)driver_error_name},
                                       {"cuStreamQuery", (void *)driver_stream_query},
                                       {"cuCtxGetLimit", (void *)driver_limit_get},
                                       {"cuCtxSetLimit", (void *)driver_limit_set},
                                       {"cuMemAlloc_v2", (void *)driver_memory_allocated},
                                       {"cuMemHostRegister_v2", (void *)driver_host_registered},
                                       {"cuMemHostGetDevicePointer_v2", (void *)driver_host_pointer},
                                       {"cuMemHostUnregister", (void *)driver_host_unregistered},
                                       {"cuStreamCreate", (void *)driver_stream_created},
                                       {"cuEventCreate", (void *)driver_event_created},
                                       {"cuEventDestroy_v2", (void *)driver_event_destroyed},
                                       {"cuEventRecord", (void *)driver_event_recorded},
                                       {"cuEventSynchronize", (void *)driver_event_synchronized},
                                       {"cuEventQuery", (void *)driver_event_queried},
                                       {"cuStreamWaitEvent", (void *)driver_stream_waited},
                                       {"cuMemcpyHtoDAsync_v2", (void *)driver_copied_into},
                                       {"cuMemcpyDtoHAsync_v2", (void *)driver_copied_out},
                                       {"nvrtcVersion", (void *)toolkit_version},
                                       {"nvrtcCreateProgram", (void *)toolkit_call},
                                       {"nvrtcCompileProgram", (void *)toolkit_call},
                                       {"nvrtcGetCUBINSize", (void *)toolkit_call},
                                       {"nvrtcGetCUBIN", (void *)toolkit_call},
                                       {"nvrtcGetLTOIRSize", (void *)toolkit_call},
                                       {"nvrtcGetLTOIR", (void *)toolkit_call},
                                       {"nvrtcGetPTXSize", (void *)toolkit_call},
                                       {"nvrtcGetPTX", (void *)toolkit_call},
                                       {"nvrtcGetProgramLogSize", (void *)toolkit_call},
                                       {"nvrtcGetProgramLog", (void *)toolkit_call},
                                       {"nvrtcDestroyProgram", (void *)toolkit_call},
                                       {"__nvJitLinkCreate_12_6", (void *)toolkit_call},
                                       {"__nvJitLinkAddData_12_6", (void *)toolkit_call},
                                       {"__nvJitLinkComplete_12_6", (void *)toolkit_call},
                                       {"__nvJitLinkGetLinkedCubinSize_12_6", (void *)toolkit_call},
                                       {"__nvJitLinkGetLinkedCubin_12_6", (void *)toolkit_call},
                                       {"__nvJitLinkGetErrorLogSize_12_6", (void *)toolkit_call},
                                       {"__nvJitLinkGetErrorLog_12_6", (void *)toolkit_call},
                                       {"__nvJitLinkDestroy_12_6", (void *)toolkit_call}};
#define CHECK_DRIVER_ENTRIES 34u

// The name that alone opens a library of the toolkit, or EMBED_NULL for each one
static const char *s_library_name;

extern "C" void *__wrap_platform_library_opened(const char *name)
{
    const int named = (s_library_name == EMBED_NULL) || check_text_is(name, s_library_name);
    return ((s_device.absent != 0) || !named || fault_read_comes()) ? EMBED_NULL : (void *)s_entries;
}

extern "C" void *__wrap_platform_library_symbol(void *, const char *name)
{
    if ((s_device.missing != EMBED_NULL) && check_text_is(name, s_device.missing))
    {
        return EMBED_NULL;
    }
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_entries) / EMBED_SIZEOF(s_entries[0])); at += 1u)
    {
        if (check_text_is(name, s_entries[at].name))
        {
            return s_entries[at].entry;
        }
    }
    return EMBED_NULL;
}

extern "C" int __wrap_platform_at_close(void (*hook)(void))
{
    s_device.hook = hook;
    return (s_device.no_hook != 0) ? 0 : 1;
}

// The close of the device, as platform_close runs its hook. The pool of the host goes back whole after the hook of a
// program. Here the program goes on, and the cell of the staging region goes back alone
static void check_closed(void)
{
    if (s_device.hook != EMBED_NULL)
    {
        s_device.hook();
        s_device.hook = EMBED_NULL;
        platform_cell_released(fault_cell_large(), platform_place_g_program_owner);
    }
}

// ---- the calls of the device on right data ----

#define CHECK_WORDS 3000u
#define CHECK_LARGE ((1ULL << 20u) + 777ULL)

static unsigned int s_words[CHECK_WORDS];
static unsigned int s_words_back[CHECK_WORDS];
static unsigned long long s_longs[CHECK_WORDS];
static unsigned long long s_longs_back[CHECK_WORDS];
static unsigned char s_bytes[CHECK_LARGE];
static unsigned char s_bytes_back[CHECK_LARGE];
static const char *s_stack_path;

static void check_drawn(void)
{
    unsigned long long seed = 88172645463325252ULL;
    for (unsigned int at = 0u; at < CHECK_WORDS; at += 1u)
    {
        seed ^= seed << 13u;
        seed ^= seed >> 7u;
        seed ^= seed << 17u;
        s_words[at] = (unsigned int)(seed >> 11u);
        s_longs[at] = seed;
    }
    for (unsigned long long at = 0ULL; at < CHECK_LARGE; at += 1ULL)
    {
        s_bytes[at] = (unsigned char)(((at % 3ULL) == 0ULL) ? 0u : ((at * 31ULL) >> 2u));
    }
}

// 1 where the answer `given` of a call is right, and a refusal goes into `*refused`
static int check_went(int given, int *refused)
{
    *refused = *refused || !given;
    return given;
}

// A cell of the device, a fill, a copy and both crossings, one of them longer than the round of the staging region
static int check_cells(int *refused)
{
    void *one = EMBED_NULL;
    void *other = EMBED_NULL;
    int right = check_went(platform_device_room_taken(CHECK_LARGE, platform_place_g_program_owner, 0, &one), refused) &&
                check_went(platform_device_room_taken(CHECK_LARGE, platform_place_g_program_owner, 1, &other), refused);
    right = right && check_went(platform_device_crossed_out(s_bytes_back, one, 4096ULL), refused);
    for (unsigned int at = 0u; right && (at < 4096u); at += 1u)
    {
        right = s_bytes_back[at] == 0u;
    }
    right = right && check_went(platform_device_crossed_into(one, s_bytes, CHECK_LARGE), refused) &&
            check_went(platform_device_copied(other, one, CHECK_LARGE), refused) &&
            check_went(platform_device_crossed_out(s_bytes_back, other, CHECK_LARGE), refused) &&
            check_same(s_bytes, s_bytes_back, CHECK_LARGE);
    right = right && check_went(platform_device_filled(other, 0xA7u, 100ULL), refused) &&
            check_went(platform_device_crossed_out(s_bytes_back, other, 101ULL), refused) &&
            (s_bytes_back[0] == 0xA7u) && (s_bytes_back[99] == 0xA7u) && (s_bytes_back[100] == s_bytes[100]);
    platform_device_given(other, platform_place_g_program_owner);
    platform_device_given(one, platform_place_g_program_owner);
    return right && check_went(platform_device_waited(), refused);
}

// the prefix sums, in place and apart, of both words
static int check_scans(int *refused)
{
    unsigned int *words = EMBED_NULL;
    unsigned long long *longs = EMBED_NULL;
    int right =
        check_went(
            platform_device_room_taken(EMBED_SIZEOF(s_words), platform_place_g_program_owner, 1, (void **)&words),
            refused) &&
        check_went(platform_device_room_taken(2ULL * EMBED_SIZEOF(s_longs), platform_place_g_program_owner, 1,
                                              (void **)&longs),
                   refused) &&
        check_went(platform_device_crossed_into(words, s_words, EMBED_SIZEOF(s_words)), refused) &&
        check_went(platform_device_crossed_into(longs, s_longs, EMBED_SIZEOF(s_longs)), refused) &&
        check_went(platform_device_scanned(words, words, CHECK_WORDS, 0), refused) &&
        check_went(platform_device_scanned(longs, longs + CHECK_WORDS, CHECK_WORDS, 1), refused) &&
        check_went(platform_device_crossed_out(s_words_back, words, EMBED_SIZEOF(s_words)), refused) &&
        check_went(platform_device_crossed_out(s_longs_back, longs + CHECK_WORDS, EMBED_SIZEOF(s_longs)), refused);
    unsigned int running = 0u;
    unsigned long long running_long = 0ULL;
    for (unsigned int at = 0u; right && (at < CHECK_WORDS); at += 1u)
    {
        running_long += s_longs[at];
        right = (s_words_back[at] == running) && (s_longs_back[at] == running_long);
        running += s_words[at];
    }
    return right;
}

// the selection of the bytes that are not 0, and the maximum of signed words
static int check_walks(int *refused)
{
    unsigned char *bytes = EMBED_NULL;
    int *words = EMBED_NULL;
    unsigned long long kept = 0ULL;
    int right =
        check_went(platform_device_room_taken(2ULL * CHECK_WORDS, platform_place_g_program_owner, 1, (void **)&bytes),
                   refused) &&
        check_went(platform_device_crossed_into(bytes, s_bytes, CHECK_WORDS), refused) &&
        check_went(platform_device_bytes_selected(bytes, bytes + CHECK_WORDS, CHECK_WORDS, &kept), refused) &&
        check_went(platform_device_crossed_out(s_bytes_back, bytes + CHECK_WORDS, CHECK_WORDS), refused);
    unsigned long long expected = 0ULL;
    for (unsigned int at = 0u; right && (at < CHECK_WORDS); at += 1u)
    {
        if (s_bytes[at] != 0u)
        {
            right = s_bytes_back[expected] == s_bytes[at];
            expected += 1ULL;
        }
    }
    right = right && (kept == expected);
    int found = 0;
    int most = (int)s_words[0];
    for (unsigned int at = 1u; at < CHECK_WORDS; at += 1u)
    {
        most = ((int)s_words[at] > most) ? (int)s_words[at] : most;
    }
    return right &&
           check_went(platform_device_room_taken(EMBED_SIZEOF(s_words) + 4ULL, platform_place_g_program_owner, 1,
                                                 (void **)&words),
                      refused) &&
           check_went(platform_device_crossed_into(words, s_words, EMBED_SIZEOF(s_words)), refused) &&
           check_went(platform_device_most_i32(words, words + CHECK_WORDS, CHECK_WORDS), refused) &&
           check_went(platform_device_crossed_out(&found, words + CHECK_WORDS, EMBED_SIZEOF(found)), refused) &&
           (found == most);
}

// the sorts: each key with the place that it came from, and the long keys alone
static int check_sorts(int *refused)
{
    unsigned int *words = EMBED_NULL;
    unsigned long long *longs = EMBED_NULL;
    for (unsigned int at = 0u; at < CHECK_WORDS; at += 1u)
    {
        s_words_back[at] = at;
    }
    int right =
        check_went(platform_device_room_taken(4ULL * EMBED_SIZEOF(s_words), platform_place_g_program_owner, 1,
                                              (void **)&words),
                   refused) &&
        check_went(platform_device_room_taken(2ULL * EMBED_SIZEOF(s_longs), platform_place_g_program_owner, 1,
                                              (void **)&longs),
                   refused) &&
        check_went(platform_device_crossed_into(words, s_words, EMBED_SIZEOF(s_words)), refused) &&
        check_went(platform_device_crossed_into(words + (2u * CHECK_WORDS), s_words_back, EMBED_SIZEOF(s_words)),
                   refused) &&
        check_went(platform_device_crossed_into(longs, s_longs, EMBED_SIZEOF(s_longs)), refused) &&
        check_went(platform_device_pairs_sorted_u32(words, words + CHECK_WORDS, words + (2u * CHECK_WORDS),
                                                    words + (3u * CHECK_WORDS), CHECK_WORDS),
                   refused) &&
        check_went(platform_device_keys_sorted_u64(longs, longs + CHECK_WORDS, CHECK_WORDS), refused) &&
        check_went(platform_device_crossed_out(s_words_back, words + (2u * CHECK_WORDS), EMBED_SIZEOF(s_words)),
                   refused) &&
        check_went(platform_device_crossed_out(s_longs_back, longs, EMBED_SIZEOF(s_longs)), refused);
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; right && (at < CHECK_WORDS); at += 1u)
    {
        right = (s_words_back[at] < CHECK_WORDS) &&
                ((at == 0u) || ((s_words[s_words_back[at - 1u]] <= s_words[s_words_back[at]]) &&
                                (s_longs_back[at - 1u] <= s_longs_back[at])));
        sum += s_longs_back[at] - s_longs[at];
    }
    return right && (sum == 0ULL);
}

// a movable cell: its crossings, its copies on the device, a fill and a growth
static int check_movables(int *refused)
{
    const void *cell = EMBED_NULL;
    void *lanes = EMBED_NULL;
    int right =
        check_went(platform_device_movable_room_taken(1000ULL, platform_place_g_program_owner, &cell), refused) &&
        check_went(platform_device_room_taken(1000ULL, platform_place_g_program_owner, 1, &lanes), refused) &&
        check_went(platform_device_movable_crossed_into(cell, 100ULL, s_bytes, 800ULL, platform_place_g_program_owner),
                   refused) &&
        check_went(platform_device_movable_copied_out(lanes, cell, 100ULL, 800ULL), refused) &&
        check_went(platform_device_movable_copied_in(cell, 0ULL, lanes, 50ULL), refused) &&
        check_went(platform_device_movable_filled(cell, 950ULL, 0x3Cu, 50ULL), refused);
    const void *const grown =
        right ? platform_device_movable_grown(cell, 1000ULL, 3000ULL, platform_place_g_program_owner) : EMBED_NULL;
    right = right && check_went(grown != EMBED_NULL, refused) &&
            check_went(
                platform_device_movable_crossed_out(s_bytes_back, grown, 0ULL, 3000ULL, platform_place_g_program_owner),
                refused) &&
            check_same(s_bytes_back, s_bytes, 50ULL) && check_same(s_bytes_back + 100, s_bytes, 800ULL) &&
            (s_bytes_back[950] == 0x3Cu) && (s_bytes_back[999] == 0x3Cu) && (s_bytes_back[1000] == 0u) &&
            (s_bytes_back[2999] == 0u);
    platform_device_movable_given(grown, platform_place_g_program_owner);
    return right;
}

// the facts, the grid of a job, the marks and the carries on the copy engines
static int check_orders(int *refused)
{
    PlatformDeviceFacts facts;
    unsigned int blocks = 0u;
    unsigned long long available = 0ULL;
    unsigned long long longs[2] = {7ULL, 0ULL};
    void *cell = EMBED_NULL;
    PlatformDeviceMark before = {EMBED_NULL};
    PlatformDeviceMark after = {EMBED_NULL};
    int right = check_went(platform_device_facts_read(&facts), refused) && (facts.processors == 46u) &&
                (facts.major == 8u) && (facts.minor == 6u) && (facts.threads_each_processor == 1536u) &&
                check_went(platform_device_free_read(&available), refused) && (available != 0ULL) &&
                check_went(platform_device_stack_given(), refused) &&
                check_went(platform_device_grid_begun(0xFFFFFFFFu, 256u, &blocks), refused) &&
                (platform_device_job_blocks(256u) == 4u) && (blocks == (46u * 4u)) &&
                check_went(platform_device_grid_begun(3u, 256u, &blocks), refused) && (blocks == 3u) &&
                check_went(platform_device_job_ran(256u, [](unsigned int) {}), refused) &&
                check_went(platform_device_room_taken(64ULL, platform_place_g_program_owner, 1, &cell), refused) &&
                check_went(platform_device_mark_begun(&before), refused) &&
                check_went(platform_device_mark_begun(&after), refused) &&
                check_went(platform_device_marked(&before), refused) &&
                check_went(platform_device_mark_ordered(&before), refused) &&
                check_went(platform_device_host_pinned(longs, EMBED_SIZEOF(longs)), refused) &&
                check_went(platform_device_carried_into(cell, &longs[0], 8ULL, &before, &after), refused) &&
                check_went(platform_device_mark_waited(&after), refused) &&
                check_went(platform_device_carried_out(&longs[1], cell, 8ULL, EMBED_NULL, &after), refused) &&
                check_went(platform_device_mark_waited(&after), refused) && (longs[1] == 7ULL) &&
                check_went(platform_device_host_unpinned(longs), refused);
    platform_device_mark_ended(&before);
    platform_device_mark_ended(&after);
    return right;
}

// a library of device code, its kernel, the launches of it and the facts of the two
static int check_libraries(int *refused)
{
    void *library = EMBED_NULL;
    void *kernel = EMBED_NULL;
    unsigned int word = 5u;
    unsigned int *const address = &word;
    void *args[1] = {(void *)&address};
    PlatformDeviceKernelFacts facts;
    PlatformDeviceBounded bounded;
    PlatformDeviceIdentity identity;
    unsigned int blocks = 0u;
    unsigned int shared = 0u;
    int attribute = 0;
    const char *name = EMBED_NULL;
    const int right =
        check_went(platform_device_library_loaded("image", &library), refused) &&
        check_went(platform_device_library_kernel(library, "library_kernel", &kernel), refused) &&
        check_went(platform_device_kernel_shared_set(kernel, 1024u), refused) &&
        check_went(platform_device_kernel_facts_read(kernel, &facts), refused) && (facts.threads_most == 10u) &&
        (facts.shared_bytes == 11ULL) && (facts.local_bytes == 13ULL) && (facts.registers == 14u) &&
        check_went(platform_device_kernel_blocks_each(kernel, 256u, 0u, &blocks), refused) && (blocks == 4u) &&
        check_went(platform_device_library_launched(kernel, 1u, 1u, 0u, args), refused) && (word == 6u) &&
        check_went(platform_device_bounded_launched(kernel, 1u, 1u, 0u, args, &bounded), refused) && (word == 7u) &&
        check_went(platform_device_bounded_reached(&bounded), refused) &&
        (platform_device_bounded_nanoseconds() == 1000ULL) &&
        check_went(platform_device_attribute_read(1, &attribute), refused) && (attribute == 1) &&
        check_went(platform_device_shared_most(&shared), refused) && (shared == 4u) &&
        check_went(platform_device_identity_read(&identity), refused) && (identity.uuid[15] == 0x5Au) &&
        (identity.luid[7] == 0x11u) && (identity.memory_bytes == CHECK_MEMORY_BYTES) &&
        check_went(platform_device_status_named(7, &name), refused) && (name != EMBED_NULL);
    platform_device_library_unloaded(library);
    return right;
}

// a .stack carried into the device, against the file
static int check_stack(int *refused)
{
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned short *lanes = EMBED_NULL;
    unsigned short back[24];
    int right = check_went(stack_upload(s_stack_path, extent, &lanes), refused) && (extent[0] == 1ULL) &&
                (extent[1] == 2ULL) && (extent[2] == 3ULL) && (extent[3] == 4ULL) &&
                check_went(platform_device_crossed_out(back, lanes, EMBED_SIZEOF(back)), refused);
    for (unsigned int at = 0u; right && (at < 24u); at += 1u)
    {
        right = back[at] == (unsigned short)(at * 257u);
    }
    return right;
}

// every call of the device one time on right data, and the close
static int check_run(void *)
{
    check_device_reset();
    int refused = 0;
    const int right = check_cells(&refused) && check_scans(&refused) && check_walks(&refused) &&
                      check_sorts(&refused) && check_movables(&refused) && check_orders(&refused) &&
                      check_libraries(&refused) && check_stack(&refused);
    check_closed();
    return right ? FAULT_RIGHT : (refused ? FAULT_REFUSED : FAULT_WRONG);
}

static void check_walk(void)
{
    FaultWalk walk;
    check_line("walk", "every call gives the right answer", check_run(EMBED_NULL) == FAULT_RIGHT);
    check_line("walk", "a call of the driver, a cell or a read that fails gives a refusal and leaves no cell",
               fault_walked(FAULT_EVERY, check_run, EMBED_NULL, &walk) && (walk.calls != 0ULL));
}

// ---- a device that lacks a part, or answers wrongly ----

// 1 where the device gives its pool now. The device then closes, and the next one is whole
static int check_opens(void)
{
    const int taken = platform_device_storage_taken();
    check_closed();
    return taken;
}

static void check_missing(void)
{
    int ok = 1;
    for (unsigned int at = 0u; at < CHECK_DRIVER_ENTRIES; at += 1u)
    {
        check_device_reset();
        s_device.missing = s_entries[at].name;
        ok = !check_opens() && ok;
    }
    check_line("driver", "a driver with no entry point of one name is no device", ok);
    check_device_reset();
    s_device.absent = 1;
    int count = 7;
    const char *name = EMBED_NULL;
    check_line("driver", "a machine with no driver counts no device and names no error",
               !check_opens() && platform_device_counted(&count) && (count == 0) && !platform_device_waited() &&
                   !platform_device_failure_named(&name) && (platform_device_job_blocks(64u) == 0u));
    check_device_reset();
    s_device.no_hook = 1;
    ok = !platform_device_storage_taken();
    check_line("driver", "a close with no room for the hook leaves the device closed", ok);
    check_device_reset();
    s_device.arch = 123u;
    check_line("driver", "an architecture that the table does not hold is no device", !check_opens());
    check_device_reset();
    s_device.stack = (embed_word)1u << 20u;
    check_line("driver", "a stack that is large enough stays as it is", check_opens() && (s_device.stack > 65536u));
    check_device_reset();
    s_pool_bytes = CHECK_MEMORY_BYTES * 2ULL;
    check_line("driver", "a pool past the memory of the device is refused", !check_opens());
}

// The threads and the blocks of one processor of each architecture, as Tables 33 and 34 of the CUDA C++ Programming
// Guide give them
static void check_architectures(void)
{
    static const unsigned int s_table[11][3] = {{750u, 1024u, 16u},  {800u, 2048u, 32u},  {860u, 1536u, 16u},
                                                {870u, 1536u, 16u},  {890u, 1536u, 24u},  {900u, 2048u, 32u},
                                                {1000u, 2048u, 32u}, {1030u, 2048u, 32u}, {1100u, 1024u, 16u},
                                                {1200u, 1536u, 24u}, {1210u, 1536u, 24u}};
    int ok = 1;
    for (unsigned int at = 0u; at < 11u; at += 1u)
    {
        check_device_reset();
        s_device.arch = s_table[at][0];
        PlatformDeviceFacts facts;
        ok = platform_device_facts_read(&facts) && (facts.arch == s_table[at][0]) &&
             (facts.threads_each_processor == s_table[at][1]) && platform_device_storage_taken() &&
             (platform_device_job_blocks(1u) == s_table[at][2]) && (platform_device_job_blocks(0u) == s_table[at][2]) &&
             (platform_device_job_blocks(512u) == 2u) && ok;
        check_closed();
    }
    check_line("driver", "each architecture has the threads and the blocks of its table", ok);
}

static void check_bounds(void)
{
    void *cell = EMBED_NULL;
    const void *movable = EMBED_NULL;
    unsigned char byte = 0u;
    check_device_reset();
    int ok = !platform_device_room_taken(CHECK_POOL_BYTES + 1ULL, platform_place_g_program_owner, 0, &cell) &&
             !platform_device_room_taken(CHECK_POOL_BYTES + 1ULL, platform_place_g_program_owner, 1, &cell) &&
             !platform_device_movable_room_taken(CHECK_POOL_BYTES + 1ULL, 0xFFFFFFFFu, &movable) &&
             (cell == EMBED_NULL) && (movable == EMBED_NULL);
    check_line("pool", "a cell past the pool is refused on each tier", ok);
    ok = platform_device_room_taken(0ULL, platform_place_g_program_owner, 0, &cell) && (cell == EMBED_NULL) &&
         platform_device_movable_room_taken(0ULL, platform_place_g_program_owner, &movable) &&
         (movable == EMBED_NULL) &&
         (platform_device_movable_grown(movable, 0ULL, 0ULL, platform_place_g_program_owner) == EMBED_NULL) &&
         (platform_device_movable_grown(movable, 0ULL, CHECK_POOL_BYTES + 1ULL, platform_place_g_program_owner) ==
          EMBED_NULL);
    platform_device_given(EMBED_NULL, platform_place_g_program_owner);
    platform_device_movable_given(EMBED_NULL, platform_place_g_program_owner);
    check_line("pool", "a cell of no byte is no cell, and a growth to none is refused", ok);
    ok = platform_device_movable_room_taken(100ULL, platform_place_g_program_owner, &movable) &&
         !platform_device_movable_crossed_out(s_bytes_back, movable, 90ULL, 11ULL, platform_place_g_program_owner) &&
         !platform_device_movable_crossed_into(movable, 101ULL, s_bytes, 1ULL, platform_place_g_program_owner) &&
         !platform_device_movable_filled(movable, 100ULL, 1u, 1ULL) &&
         platform_device_movable_crossed_out(&byte, movable, 0ULL, 0ULL, platform_place_g_program_owner) &&
         platform_device_movable_crossed_into(movable, 0ULL, &byte, 0ULL, platform_place_g_program_owner) &&
         (platform_device_movable_grown(movable, 200ULL, 300ULL, platform_place_g_program_owner) == EMBED_NULL) &&
         (platform_device_movable_grown(movable, 0ULL, 50ULL, platform_place_g_program_owner) != EMBED_NULL);
    check_line("pool", "a span past a movable cell is refused, and a span of no byte goes", ok);
    check_closed();
}

static void check_counts(void)
{
    unsigned long long kept = 1ULL;
    unsigned int blocks = 1u;
    unsigned int word = 0u;
    unsigned long long longs[1] = {0ULL};
    int most = 0;
    check_device_reset();
    const int ok =
        platform_device_scanned_u32(&word, &word, 0ULL, 0) && platform_device_scanned_u64(longs, longs, 0ULL, 0) &&
        platform_device_bytes_selected(s_bytes, s_bytes, 0ULL, &kept) && (kept == 0ULL) &&
        !platform_device_bytes_selected(s_bytes, s_bytes, 1ULL << 32u, &kept) &&
        platform_device_keys_sorted_u64(longs, longs, 1ULL) &&
        !platform_device_keys_sorted_u64(longs, longs, 1ULL << 32u) && !platform_device_most_i32(&most, &most, 0ULL) &&
        platform_device_crossed_into(s_memory, s_bytes, 0ULL) && !platform_device_grid_begun(0u, 1u, &blocks) &&
        !platform_device_grid_begun(1u, 0u, &blocks) && !platform_device_grid_begun(1u, 1u << 30u, &blocks) &&
        (blocks == 0u) && platform_device_room_taken(64ULL, platform_place_g_program_owner, 1, (void **)&longs[0]);
    check_line("counts", "a count of 0 has no work, and one past 32 bits is refused", ok);
    check_line(
        "counts", "the bytes of the cells of each call follow its count",
        (platform_device_scanned_bytes(0ULL, 4ULL) == 0ULL) &&
            (platform_device_scanned_bytes(256ULL, 4ULL) == platform_cell_bytes(4ULL)) &&
            (platform_device_scanned_bytes(1ULL << 40u, 8ULL) == platform_cell_bytes(8192ULL)) &&
            (platform_device_selected_bytes(0ULL) == 0ULL) && (platform_device_selected_bytes(~0ULL) == 0ULL) &&
            (platform_device_selected_bytes(10ULL) == (platform_cell_bytes(40ULL) + platform_cell_bytes(4ULL))) &&
            (platform_device_sorted_bytes(1ULL) == 0ULL) && (platform_device_sorted_bytes(~0ULL) == 0ULL) &&
            (platform_device_sorted_bytes(2ULL) == (platform_cell_bytes(1ULL << 22u) + platform_cell_bytes(4096ULL))) &&
            (platform_device_most_bytes(0ULL) == 0ULL) &&
            (platform_device_most_bytes(257ULL) == platform_cell_bytes(8ULL)) &&
            (platform_device_stage_held() > (1ULL << 20u)));
    check_closed();
    // a grid past 4096 blocks walks with 4096, and a part of the words has a walk of its own
    check_device_reset();
    unsigned char *bytes = EMBED_NULL;
    const unsigned long long many = (4096ULL * 256ULL) + 5ULL;
    check_line("counts", "a selection past the most blocks of a walk keeps each byte",
               platform_device_room_taken(2ULL * many, platform_place_g_program_owner, 1, (void **)&bytes) &&
                   platform_device_filled(bytes, 9u, many) &&
                   platform_device_bytes_selected(bytes, bytes + many, many, &kept) && (kept == many));
    check_closed();
}

// 1 where the pool of the device does not come while the kernel `name` never runs. The next call goes on
static int check_lost(const char *name)
{
    check_device_reset();
    s_device.lost = 1;
    s_device.lost_kernel = name;
    s_wait_ns = 2000000ULL;
    const int refused = !platform_device_storage_taken();
    s_device.lost = 0;
    s_wait_ns = 50000000ULL;
    const int after = platform_device_storage_taken();
    check_closed();
    return refused && after;
}

static void check_waits(void)
{
    check_line("waits", "a probe that never ends gives no device, and the next one does",
               check_lost("platform_device_probe_kernel"));
    check_line("waits", "a storage kernel that never ends gives no pool, and the next one does",
               check_lost("platform_device_storage_kernel"));
    static const char *const s_lost[4] = {"platform_device_taken_kernel", "platform_device_span_kernel",
                                          "platform_device_movable_taken_kernel", "platform_device_available_kernel"};
    int ok = 1;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        check_device_reset();
        ok = platform_device_storage_taken() && ok;
        s_device.lost = 1;
        s_device.lost_kernel = s_lost[at];
        s_wait_ns = 2000000ULL;
        void *cell = EMBED_NULL;
        const void *movable = EMBED_NULL;
        unsigned long long available = 0ULL;
        const int given = (at < 2u) ? platform_device_room_taken(64ULL, platform_place_g_program_owner, 1, &cell)
                          : (at == 2u)
                              ? platform_device_movable_room_taken(64ULL, platform_place_g_program_owner, &movable)
                              : platform_device_free_read(&available);
        ok = !given && ok;
        check_closed();
    }
    check_line("waits", "a crossing that never ends passes its bound and is refused", ok);
    check_device_reset();
    ok = platform_device_storage_taken();
    s_device.lost = 1;
    s_device.context_error = 700;
    const char *name = EMBED_NULL;
    int status = 0;
    ok = ok && !platform_device_waited() && platform_device_failure_read(&status, &name) && (status != 0);
    check_line("waits", "the error of the context ends a wait, and it has a name", ok);
    check_closed();
    check_device_reset();
    void *cell = EMBED_NULL;
    ok = platform_device_room_taken(64ULL, platform_place_g_program_owner, 1, &cell);
    s_device.not_ready = 5u;
    ok = ok && platform_device_crossed_into(cell, s_bytes, 64ULL);
    s_device.not_ready = 0xFFFFFFFFu;
    s_wait_ns = 2000000ULL;
    ok = ok && !platform_device_crossed_into(cell, s_bytes, 64ULL);
    s_device.not_ready = 0u;
    s_device.copy_error = 702;
    ok = ok && !platform_device_crossed_out(s_bytes_back, cell, 64ULL) && (platform_device_status_last() == 702);
    check_line("waits", "a carry waits for its mark, to its bound or to an error", ok);
    check_closed();
    check_device_reset();
    s_wait_ns = 0ULL;
    check_line("waits", "a program that declares no bound waits for a device that answers", check_opens());
}

static void check_notes(void)
{
    check_device_reset();
    s_device.notes = 1;
    int ok = check_opens();
    check_device_reset();
    s_device.notes = 4;
    ok = check_opens() && ok;
    check_line("notes", "a note of the device goes out with the count of the notes after it", ok);
}

static void check_words(void)
{
    char program[] = "program";
    char host[] = "--host";
    char device[] = "--device";
    char other[] = "other";
    int on_host = 0;
    check_device_reset();
    char *words[4] = {program, device, other, host};
    int count = 4;
    int ok = platform_device_chosen(&count, words, &on_host) && (on_host == 1) && (count == 2) && (words[1] == other);
    char *again[3] = {program, host, device};
    count = 3;
    ok = ok && platform_device_chosen(&count, again, &on_host) && (on_host == 0) && (count == 1);
    count = 1;
    ok = ok && platform_device_required(&count, again);
    check_closed();
    check_device_reset();
    char *refused[2] = {program, host};
    count = 2;
    ok = ok && !platform_device_required(&count, refused);
    s_device.absent = 1;
    count = 0;
    ok = ok && !platform_device_chosen(&count, refused, &on_host) && !platform_device_required(&count, refused);
    check_line("words", "the last of --host and --device chooses, and a machine with no device says so", ok);
}

// The calls of a library on EMBED_NULL in place of a handle. Then the answers of a device with fewer parts
static void check_nothing(void)
{
    void *kernel = EMBED_NULL;
    const char *name = EMBED_NULL;
    unsigned int blocks = 7u;
    PlatformDeviceKernelFacts facts;
    PlatformDeviceBounded bounded;
    PlatformDeviceIdentity identity;
    PlatformDeviceMark mark = {EMBED_NULL};
    unsigned char byte = 0u;
    check_device_reset();
    platform_device_library_unloaded(EMBED_NULL);
    int ok =
        !platform_device_library_kernel(EMBED_NULL, "library_kernel", &kernel) &&
        !platform_device_library_launched(EMBED_NULL, 1u, 1u, 0u, EMBED_NULL) &&
        !platform_device_kernel_shared_set(EMBED_NULL, 0u) && !platform_device_kernel_facts_read(EMBED_NULL, &facts) &&
        !platform_device_kernel_blocks_each(EMBED_NULL, 1u, 0u, &blocks) && (blocks == 0u) &&
        !platform_device_bounded_launched(EMBED_NULL, 1u, 1u, 0u, EMBED_NULL, &bounded) &&
        !platform_device_bounded_reached(&bounded) && !platform_device_status_named(0, &name) &&
        !platform_device_marked(&mark) && !platform_device_mark_ordered(&mark) && !platform_device_mark_waited(&mark) &&
        !platform_device_carried_into(s_memory, &byte, 1ULL, &mark, &mark) &&
        !platform_device_carried_out(&byte, s_memory, 1ULL, EMBED_NULL, &mark);
    platform_device_mark_ended(&mark);
    check_line("nothing", "a library, a kernel or a mark of EMBED_NULL is refused", ok);
    s_device.no_luid = 1;
    s_device.blocks_each = -1;
    void *library = EMBED_NULL;
    unsigned int shared = 7u;
    ok = platform_device_identity_read(&identity) && (identity.luid[0] == 0u) && (identity.node_mask == 0u) &&
         platform_device_library_loaded("image", &library) &&
         platform_device_library_kernel(library, "library_kernel", &kernel) &&
         platform_device_kernel_blocks_each(kernel, 1u, 0u, &blocks) && (blocks == 0u) &&
         platform_device_shared_most(&shared) && (shared == 0u) &&
         !platform_device_library_kernel(library, "no_kernel", &kernel) && (platform_device_status_last() == 500) &&
         platform_device_failure_named(&name);
    check_line("nothing", "a device with no LUID and no block answers 0 for them", ok);
    check_closed();
    check_device_reset();
    ok = platform_device_pool_declared(CHECK_POOL_BYTES / 2ULL) && platform_device_storage_taken() &&
         !platform_device_pool_declared(1ULL);
    check_closed();
    ok = ok && platform_device_pool_declared(0ULL);
    check_line("nothing", "a pool takes its declaration before its first cell alone", ok);
}

// The .stack files that the host refuses: none, one of a cut head, one of too few lanes and one whose extents wrap
static void check_stacks(const char *const *paths, int count)
{
    int ok = 1;
    for (int at = 0; at < count; at += 1)
    {
        check_device_reset();
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        unsigned short *lanes = EMBED_NULL;
        ok = !stack_upload(paths[at], extent, &lanes) && ok;
        check_closed();
    }
    check_line("stack", "a .stack that is not whole does not cross", ok);
}

// ---- the toolkit and the cache ----

// The compiler and the linker opened one time in the process. `words[0]` names what the process has of them
static void check_toolkit(const char *given)
{
    check_device_reset();
    const int whole = check_text_is(given, "whole");
    const int bare = check_text_is(given, "bare");
    s_device.absent = check_text_is(given, "none") ? 1 : 0;
    s_toolkit_status = check_text_is(given, "refused") ? 3 : 0;
    s_library_name = bare ? "libnvrtc.so" : EMBED_NULL;
    s_device.missing = check_text_is(given, "part") ? "nvrtcGetCUBIN" : EMBED_NULL;
    const PlatformDeviceCompiler *const compiler = platform_device_compiler_opened();
    s_library_name = bare ? "libnvJitLink.so" : EMBED_NULL;
    s_device.missing = check_text_is(given, "part") ? "__nvJitLinkComplete_12_6" : EMBED_NULL;
    const PlatformDeviceLinker *const linker = platform_device_linker_opened();
    const int opens = whole || bare;
    check_line("toolkit", given,
               ((compiler != EMBED_NULL) == (opens != 0)) &&
                   ((linker != EMBED_NULL) == (opens || check_text_is(given, "refused"))) &&
                   (platform_device_compiler_opened() == compiler) && (platform_device_linker_opened() == linker) &&
                   (!opens || ((compiler->major == 12) && (compiler->minor == 6))));
}

// one image kept and found again, against the image
static int check_cached(void *)
{
    static const char s_source[] = "the source of a kernel";
    unsigned char *image = EMBED_NULL;
    unsigned long long count = 0ULL;
    platform_device_image_kept(s_source, EMBED_SIZEOF(s_source), s_bytes, 5000ULL);
    const int found = platform_device_image_found(s_source, EMBED_SIZEOF(s_source), &image, &count);
    const int right = found && (count == 5000ULL) && check_same(image, s_bytes, count) && (image[count] == 0u);
    platform_cell_released(image, platform_place_g_program_owner);
    return right ? FAULT_RIGHT : (found ? FAULT_WRONG : FAULT_REFUSED);
}

static void check_cache(const char *given, const char *folder)
{
    char found[PLATFORM_PATH_BYTES];
    unsigned char *image = EMBED_NULL;
    unsigned long long count = 0ULL;
    if (check_text_is(given, "none"))
    {
        platform_device_image_kept("source", 6ULL, "image", 5ULL);
        check_line("cache", "a process with no folder for it has no cache",
                   !platform_device_cache_folder(found, EMBED_SIZEOF(found)) &&
                       !platform_device_image_found("source", 6ULL, &image, &count));
        return;
    }
    check_line("cache", given,
               platform_device_cache_folder(found, EMBED_SIZEOF(found)) && check_text_is(found, folder) &&
                   !platform_device_cache_folder(found, 4u));
    check_line("cache", "an image comes back whole", check_cached(EMBED_NULL) == FAULT_RIGHT);
    check_line("cache", "a source that no image is of finds none",
               !platform_device_image_found("another source", 14ULL, &image, &count) && (image == EMBED_NULL));
    FaultWalk walk;
    // where the write of a run fails, the call finds the image that an earlier run kept
    check_line("cache", "each call that fails finds no image or the right one",
               fault_walked(FAULT_EVERY, check_cached, EMBED_NULL, &walk) && (walk.calls != 0ULL));
}

// A file of the cache changed a byte at a time: its magic, the count of its source, its source and its end
static void check_cache_changed(const char *path)
{
    unsigned char kept[6000];
    unsigned long long bytes = 0ULL;
    int ok = (check_cached(EMBED_NULL) == FAULT_RIGHT) && platform_file_read(path, kept, EMBED_SIZEOF(kept), &bytes);
    static const char s_source[] = "the source of a kernel";
    static const unsigned int s_places[3] = {0u, 14u, 22u};
    for (unsigned int at = 0u; ok && (at < 6u); at += 1u)
    {
        const unsigned int place = s_places[at % 3u];
        unsigned char *image = EMBED_NULL;
        unsigned long long count = 0ULL;
        kept[place] ^= 1u;
        // the last three files end inside the head, at the end of the source, and with no byte
        const unsigned long long length = (at < 3u) ? bytes : ((at == 3u) ? 10ULL : ((at == 4u) ? 45ULL : 0ULL));
        kept[place] ^= (at < 3u) ? 0u : 1u;
        ok = platform_file_written(path, kept, length) &&
             !platform_device_image_found(s_source, EMBED_SIZEOF(s_source), &image, &count);
        kept[place] ^= (at < 3u) ? 1u : 0u;
    }
    check_line("cache", "a file that is not an image of the source is none", ok);
}

// a program with no cubin beside it, and one whose cubin has no byte
static void check_cubin(void)
{
    check_device_reset();
    check_line("cubin", "a program with no cubin has no device, and each launch is refused",
               !platform_device_storage_taken() && !platform_device_waited() && !platform_device_waited());
}

int program_main(int count, char **words)
{
    if (count < 2)
    {
        mmgr_line_put(platform_line_out(),
                      "usage: device_host_check <walk | refuse | toolkit | cache | changed | cubin> [<word>...]\n");
        platform_line_out_ended();
        return 2;
    }
    check_drawn();
    if (check_text_is(words[1], "walk") && (count == 3))
    {
        s_stack_path = words[2];
        check_walk();
    }
    else if (check_text_is(words[1], "refuse"))
    {
        check_missing();
        check_architectures();
        check_bounds();
        check_counts();
        check_waits();
        check_notes();
        check_words();
        check_nothing();
        check_stacks(&words[2], count - 2);
    }
    else if (check_text_is(words[1], "toolkit") && (count == 3))
    {
        check_toolkit(words[2]);
    }
    else if (check_text_is(words[1], "cache") && (count == 4))
    {
        check_cache(words[2], words[3]);
    }
    else if (check_text_is(words[1], "changed") && (count == 3))
    {
        check_cache_changed(words[2]);
    }
    else if (check_text_is(words[1], "cubin"))
    {
        check_cubin();
    }
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  device_host_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return ((s_failed == 0u) && (s_passed != 0u)) ? 0 : 1;
}
