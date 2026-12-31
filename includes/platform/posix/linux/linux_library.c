// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_library.c: the start of the platform inside a shared library of Linux. The program that loads the library has its
// own entry, its own thread storage and its own end. This file takes the place of linux_runtime.c and linux_loader.c there.
// The kernel gives the vector and the environment of the process through /proc/self.
//
// The library needs no other library and no C library. MMgr's string shim gives it the calls of memory that a compiler
// emits, and the link hides those names from the program. The program calls platform_open first and platform_close last
#if defined(__linux__)

#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "linux_runtime.h"

// the kinds of the entries of the vector of the kernel that the platform reads
#define LINUX_LIBRARY_PAGE_BYTES 6UL
#define LINUX_LIBRARY_HARDWARE_CAPS 16UL

// the words of the vector that a read takes at most. A kernel gives about 40, a kind and a value for each entry
#define LINUX_LIBRARY_VECTOR_WORDS 512u

// the entries of the environment that the platform keeps from the start (posix_kernel_shared.c)
#define LINUX_LIBRARY_ENTRIES 256u

// the start of the program that loaded the library, as far as the platform reads it
static LinuxStart s_linux_start;
// the vector of the kernel, and the entries of the environment, each with a slot at 0 after the last one
static unsigned long s_vector[LINUX_LIBRARY_VECTOR_WORDS + 2u];
static char *s_entries[LINUX_LIBRARY_ENTRIES + 1u];

const LinuxStart *linux_start(void)
{
    return &s_linux_start;
}

// The bytes of the file of the kernel at `path` read into `out`, at most `capacity` of them: their count. A file of
// /proc/self gives its bytes in pieces and has no size. With no `out` the call counts the bytes alone
static embed_word linux_library_read(const char *path, unsigned char *out, embed_word capacity)
{
    const int file = kernel_open(path, KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
    embed_word count = 0u;
    while ((file >= 0) && ((out == EMBED_NULL) || (count < capacity)))
    {
        unsigned char counted[4096];
        const kernel_ssize read = (out == EMBED_NULL) ? kernel_read(file, counted, EMBED_SIZEOF(counted))
                                                      : kernel_read(file, out + count, capacity - count);
        if (read <= 0)
        {
            break;
        }
        // Explicit cast takes the count of a read that gave bytes
        count += (embed_word)read;
    }
    if (file >= 0)
    {
        (void)kernel_close(file);
    }
    return count;
}

// The environment of the process, in pages that last as long as the process. No pool is open yet to take them from
static void linux_library_environment_read(void)
{
    static const char s_path[] = "/proc/self/environ";
    const embed_word bytes = linux_library_read(s_path, EMBED_NULL, 0u);
    if (bytes == 0u)
    {
        return;
    }
    void *const area = kernel_mmap(EMBED_NULL, bytes + 1u, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                                   KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
    if (area == KERNEL_MAP_FAILED)
    {
        return;
    }
    const embed_word read = linux_library_read(s_path, (unsigned char *)area, bytes);
    char *const text = (char *)area;
    unsigned int count = 0u;
    for (embed_word at = 0u; (at < read) && (count < LINUX_LIBRARY_ENTRIES); count += 1u)
    {
        s_entries[count] = text + at;
        at += EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text + at, .cap = (read - at) + 1u) + 1u;
    }
    s_linux_start.environment = s_entries;
    kernel_environment_started(s_entries);
}

// The loader of the system runs this call as it loads the library, before the program can call the library
__attribute__((constructor)) static void linux_library_started(void)
{
    // the read leaves the last entry at 0, which ends the walk
    (void)linux_library_read("/proc/self/auxv", (unsigned char *)s_vector,
                             LINUX_LIBRARY_VECTOR_WORDS * EMBED_SIZEOF(s_vector[0]));
    s_linux_start.vector = s_vector;
    for (const unsigned long *entry = s_vector; entry[0] != 0UL; entry += 2)
    {
        if (entry[0] == LINUX_LIBRARY_PAGE_BYTES)
        {
            s_linux_start.page_bytes = entry[1];
        }
        else if (entry[0] == LINUX_LIBRARY_HARDWARE_CAPS)
        {
            s_linux_start.hardware_caps = entry[1];
        }
        else
        {
            // the platform reads no other entry
        }
    }
    linux_library_environment_read();
}

// ---- the threads ----

// The clone of the kernel starts each thread of the library, as it does in a static program. The program that loads the
// library can have a C library, and its threads have storage in a form that this library does not know. A thread of the
// library thus never runs code of the program that has storage of its own for each thread.
//
// The compiler reaches the storage of the library at one distance from the pointer of the thread, the same in each thread
// (-ftls-model=initial-exec). A thread of the library gets a block of zeros that covers that distance

// a word in the thread storage of the library, whose distance from the pointer gives the place of the rest
static _Thread_local char t_anchor;

// the header of the library in memory, which the linker names
extern const unsigned char __ehdr_start[] __attribute__((visibility("hidden")));

// the places of the headers of the segments in the header of ELF of 64 bits, and the kind of thread storage
#define LINUX_LIBRARY_SEGMENTS_AT 32u
#define LINUX_LIBRARY_SEGMENT_COUNT_AT 56u
#define LINUX_LIBRARY_SEGMENT_TLS 7u

// one header of a segment, as ELF of 64 bits lays it
typedef struct
{
    embed_u32 type;
    embed_u32 flags;
    embed_u64 offset;
    embed_u64 address;
    embed_u64 physical;
    embed_u64 file_bytes;
    embed_u64 memory_bytes;
    embed_u64 align;
} LinuxLibrarySegment;

// the pointer of the thread that calls
static embed_address linux_library_thread_pointer(void)
{
    embed_address pointer;
#if defined(__x86_64__)
    // the first word of the block of a thread holds its own address
    __asm__("movq %%fs:0, %0" : "=r"(pointer));
#elif defined(__powerpc64__)
    __asm__("mr %0, 13" : "=r"(pointer));
#else
    __asm__("mrs %0, tpidr_el0" : "=r"(pointer));
#endif
    return pointer;
}

// The bytes that a block needs before the pointer of its thread and after it, and its alignment. 0 in each where the
// storage of the library starts with bytes other than zero, which a block of zeros cannot give
typedef struct
{
    embed_word before;
    embed_word after;
    embed_word align;
} LinuxLibraryBlock;

static LinuxLibraryBlock linux_library_block(void)
{
    LinuxLibraryBlock block = {0u, 0u, 0u};
    // Explicit casts read the two fields of the header of ELF, and then the segments at their place in the library
    const embed_u64 segments_at = *(const embed_u64 *)(const void *)(__ehdr_start + LINUX_LIBRARY_SEGMENTS_AT);
    const unsigned int count = *(const embed_u16 *)(const void *)(__ehdr_start + LINUX_LIBRARY_SEGMENT_COUNT_AT);
    const LinuxLibrarySegment *const segments = (const LinuxLibrarySegment *)(const void *)(__ehdr_start + segments_at);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((segments[at].type == LINUX_LIBRARY_SEGMENT_TLS) && (segments[at].file_bytes == 0u))
        {
            // The anchor lies in the storage, and thus the storage lies within its own count of bytes of the anchor
            const embed_word bytes = (embed_word)segments[at].memory_bytes;
            const embed_address anchor = (embed_address)&t_anchor;
            const embed_address pointer = linux_library_thread_pointer();
            const embed_address first = anchor - bytes;
            const embed_address last = anchor + bytes;
            block.align = (segments[at].align < 64u) ? 64u : (embed_word)segments[at].align;
            block.before = (first < pointer) ? (pointer - first) : 0u;
            block.after = (last > pointer) ? (last - pointer) : 0u;
            block.before = (block.before + block.align - 1u) & ~(block.align - 1u);
        }
    }
    return block;
}

embed_word linux_storage_bytes(void)
{
    const LinuxLibraryBlock block = linux_library_block();
    return (block.align == 0u) ? 0u : (block.before + block.after + LINUX_THREAD_BLOCK_BYTES + (2u * block.align));
}

void *linux_storage_laid(void *area)
{
    const LinuxLibraryBlock block = linux_library_block();
    // Explicit casts round the address of the area up to the alignment. The kernel gives pages of zeros
    const embed_address first = ((embed_address)area + block.align - 1u) & ~(embed_address)(block.align - 1u);
    void *const pointer = (void *)(first + block.before);
#if defined(__x86_64__)
    // Explicit cast writes the word that holds the address of the block itself
    *(void **)pointer = pointer;
#endif
    return pointer;
}

int linux_threads_masked(void)
{
    return 1;
}

// ---- what a library leaves to the program ----

// The loader and the threads of the system belong to the program. The library opens no other library, as a static program
// opens none
int linux_loader_there(void)
{
    return 0;
}

void *kernel_library_opened(const char *name)
{
    (void)name;
    return EMBED_NULL;
}

void *kernel_library_symbol(void *library, const char *name)
{
    (void)library;
    (void)name;
    return EMBED_NULL;
}

void kernel_library_closed(void *library)
{
    (void)library;
}

int linux_loader_thread_started(unsigned long *thread, void *(*run)(void *context), void *context,
                                embed_word stack_bytes, int detached)
{
    (void)thread;
    (void)run;
    (void)context;
    (void)stack_bytes;
    (void)detached;
    return -1;
}

void linux_loader_thread_joined(unsigned long thread)
{
    (void)thread;
}

// the destructors belong to the loader of the system, which runs them as the program ends
void linux_destructors_ran(void)
{
}

#endif
