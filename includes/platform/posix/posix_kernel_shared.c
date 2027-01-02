// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_kernel_shared.c: the calls of posix_kernel.h that both POSIX systems build the same way from the calls of the
// kernel. They are the resolution of a path, the search along PATH, the environment and the walk of the frames of the
// stack. The local time and the address of a host have files of their own (posix_zone.c, posix_resolver.c)
#if !defined(_WIN32)

#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"
#include "posix_kernel.h"

// the bytes of the longest path that the platform resolves, its terminator among them
#define POSIX_PATH_BYTES 4096u

// the links that a resolution follows at most, as the kernel bounds them
#define POSIX_LINKS_MOST 40u

// ---- the resolution of a path ----

const char *kernel_path_part(const char *path, embed_word *at, embed_word *length)
{
    *at +=
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = path + *at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "/");
    const char *const part = path + *at;
    *length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = part, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "/");
    *at += *length;
    return part;
}

void kernel_path_part_dropped(char *resolved, embed_word *length)
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = resolved, .cap = *length, .byte = '/');
    // the slash comes at or after the start of the resolution, which always opens with one
    *length = ((slash == EMBED_NULL) || (slash == resolved)) ? 1u : (embed_word)(slash - resolved);
    resolved[*length] = '\0';
}

char *kernel_realpath(const char *path, char *resolved, embed_word capacity)
{
    // the path still to walk, with the target of each link put before the rest of it
    char left[POSIX_PATH_BYTES];
    char held[POSIX_PATH_BYTES];
    embed_word length = 0u;
    const embed_word asked = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = EMBED_SIZEOF(left));
    if ((asked == 0u) || (asked >= EMBED_SIZEOF(left)) || (capacity < 2u))
    {
        return EMBED_NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = left, .src = path, .bytes = asked + 1u);
    if (left[0] == '/')
    {
        held[0] = '/';
        held[1] = '\0';
        length = 1u;
    }
    else
    {
        if (kernel_getcwd(held, EMBED_SIZEOF(held)) == EMBED_NULL)
        {
            return EMBED_NULL;
        }
        length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = held, .cap = EMBED_SIZEOF(held));
    }
    unsigned int links = 0u;
    embed_word at = 0u;
    for (;;)
    {
        embed_word part_length = 0u;
        const char *const part = kernel_path_part(left, &at, &part_length);
        if (part_length == 0u)
        {
            break;
        }
        if ((part_length == 1u) && (part[0] == '.'))
        {
            continue;
        }
        if ((part_length == 2u) && (part[0] == '.') && (part[1] == '.'))
        {
            kernel_path_part_dropped(held, &length);
            continue;
        }
        const embed_word before = length;
        const embed_word joined = length + ((length > 1u) ? 1u : 0u) + part_length;
        if (joined >= EMBED_SIZEOF(held))
        {
            return EMBED_NULL;
        }
        if (length > 1u)
        {
            held[length] = '/';
            length += 1u;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = held + length, .src = part, .bytes = part_length);
        length += part_length;
        held[length] = '\0';
        KernelFacts facts;
        if (kernel_lstat(held, &facts) != 0)
        {
            return EMBED_NULL;
        }
        if (!KERNEL_S_ISLNK(facts.st_mode))
        {
            continue;
        }
        // a link: its target goes before the rest of the walk, and an absolute target starts from the root
        links += 1u;
        char target[POSIX_PATH_BYTES];
        const kernel_ssize read = kernel_readlink(held, target, EMBED_SIZEOF(target) - 1u);
        if ((links > POSIX_LINKS_MOST) || (read <= 0))
        {
            return EMBED_NULL;
        }
        // Explicit cast takes the length of the target, which the read bounds by its room
        const embed_word target_length = (embed_word)read;
        const embed_word rest = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left + at, .cap = EMBED_SIZEOF(left));
        if ((target_length + 1u + rest) >= EMBED_SIZEOF(left))
        {
            return EMBED_NULL;
        }
        char walked[POSIX_PATH_BYTES];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walked, .src = target, .bytes = target_length);
        walked[target_length] = '/';
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walked + target_length + 1u, .src = left + at, .bytes = rest + 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = left, .src = walked, .bytes = target_length + rest + 2u);
        at = 0u;
        if (target[0] == '/')
        {
            held[0] = '/';
            held[1] = '\0';
            length = 1u;
        }
        else
        {
            length = before;
            held[length] = '\0';
        }
    }
    if (length >= capacity)
    {
        return EMBED_NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resolved, .src = held, .bytes = length + 1u);
    return resolved;
}

// ---- the environment ----

// the entries of the environment that a set writes at most, past those that the process started with
#define POSIX_SETTINGS_MOST 256u

// the entries at the start that the list of the program itself has room for. A longer list takes pages of the system
#define POSIX_ENTRIES_FEW 256u

// the bytes of one entry that a set writes, its name, its "=", its value and its terminator among them
#define POSIX_SETTING_BYTES 4096u

// The environment that the process started with, and the entries that each set wrote, in one list that ends with
// EMBED_NULL. A set writes its entry in the table of the settings, and the list points at it.
//
// The list of the environment, with a slot at 0 after the last entry. A slot holds the address of a whole entry. The
// count goes up after its slot has the entry, and thus a reader on another thread finds no empty slot under the count.
// One thread at a time sets an entry, the one that made s_environment_sets 1
static embed_atomic_uptr s_environment_few[POSIX_ENTRIES_FEW + POSIX_SETTINGS_MOST + 1u];
static embed_atomic_uptr *s_environment = s_environment_few;
static embed_atomic_u32 s_environment_count = EMBED_ATOMIC_INIT(0u);
static embed_atomic_u32 s_environment_sets = EMBED_ATOMIC_INIT(0u);
static char s_settings[POSIX_SETTINGS_MOST][POSIX_SETTING_BYTES];
static unsigned int s_setting_count;
_Static_assert(EMBED_SIZEOF(s_environment[0]) == EMBED_SIZEOF(char *),
               "posix_kernel_shared.c: the kernel reads the list as an array of pointers");

// The environment that the process started with, given by the entry of the system. The copy runs here, before the
// process has a second thread, and no later call copies. The pages of a long list last as long as the process, as no
// pool is open yet to take them from
int kernel_environment_started(char **environment)
{
    unsigned int count = 0u;
    while ((environment != EMBED_NULL) && (environment[count] != EMBED_NULL))
    {
        count += 1u;
    }
    s_environment = s_environment_few;
    if (count > POSIX_ENTRIES_FEW)
    {
        const embed_word bytes =
            ((embed_word)count + POSIX_SETTINGS_MOST + 1u) * (embed_word)EMBED_SIZEOF(s_environment[0]);
        void *const pages = kernel_mmap(EMBED_NULL, bytes, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                                        KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
        if (pages == KERNEL_MAP_FAILED)
        {
            EMBED_ATOMIC_STORE(&s_environment[0], (embed_atomic_uptr_value)0u);
            EMBED_ATOMIC_STORE(&s_environment_count, 0u);
            return 0;
        }
        // the pages start at a multiple of each type, and each byte of them is 0
        s_environment = (embed_atomic_uptr *)pages;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // Explicit casts keep the address of the entry in its slot
        EMBED_ATOMIC_STORE(&s_environment[at], (embed_atomic_uptr_value)(embed_word)environment[at]);
    }
    EMBED_ATOMIC_STORE(&s_environment[count], (embed_atomic_uptr_value)0u);
    EMBED_ATOMIC_STORE(&s_environment_count, count);
    return 1;
}

char *kernel_environment_entry(unsigned int at)
{
    // Explicit casts read the address of the entry from its slot
    return (at < EMBED_ATOMIC_LOAD(&s_environment_count)) ? (char *)(embed_word)EMBED_ATOMIC_LOAD(&s_environment[at])
                                                          : EMBED_NULL;
}

// The place in the list of the entry of `name`, or the count of the list where it holds none
static unsigned int posix_entry_found(const char *name, embed_word length)
{
    unsigned int at = 0u;
    for (const char *entry = kernel_environment_entry(at); entry != EMBED_NULL; entry = kernel_environment_entry(at))
    {
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = entry, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = name,
                       .other_cap = length, .ci = EMBED_FALSE) &&
            (entry[length] == '='))
        {
            return at;
        }
        at += 1u;
    }
    return at;
}

char **kernel_environment(void)
{
    // Explicit cast gives the slots as the pointers that they hold
    return (char **)(void *)s_environment;
}

const char *kernel_getenv(const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = POSIX_SETTING_BYTES);
    const char *const entry = kernel_environment_entry(posix_entry_found(name, length));
    // The place of a name stays for the life of the process. An entry that another thread adds after the search has
    // another name, and the call then answers as the search found it
    const int found = (entry != EMBED_NULL) &&
                      EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = entry, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = name, .other_cap = length, .ci = EMBED_FALSE) &&
                      (entry[length] == '=');
    return found ? (entry + length + 1u) : EMBED_NULL;
}

// `name` set to `value`, by the one thread that sets now
static int posix_entry_set(const char *name, const char *value)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = POSIX_SETTING_BYTES);
    const embed_word value_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = POSIX_SETTING_BYTES);
    const unsigned int at = posix_entry_found(name, length);
    // the list has a slot for each entry of the start and for each set
    if ((length == 0u) || ((length + value_length + 2u) > POSIX_SETTING_BYTES) ||
        (s_setting_count >= POSIX_SETTINGS_MOST))
    {
        return -1;
    }
    char *const entry = s_settings[s_setting_count];
    s_setting_count += 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry, .src = name, .bytes = length);
    entry[length] = '=';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry + length + 1u, .src = value, .bytes = value_length + 1u);
    // the entry is whole before its slot has it, and the slot has it before the count goes past it
    EMBED_ATOMIC_STORE(&s_environment[at], (embed_atomic_uptr_value)(embed_word)entry);
    if (at == EMBED_ATOMIC_LOAD(&s_environment_count))
    {
        EMBED_ATOMIC_STORE(&s_environment_count, at + 1u);
    }
    return 0;
}

int kernel_setenv(const char *name, const char *value)
{
    // a set is a copy of 4096 bytes at most, and another thread waits for its end
    while (EMBED_ATOMIC_EXCHANGE_32(&s_environment_sets, 1u) != 0u)
    {
        platform_paused(0u);
    }
    const int answer = posix_entry_set(name, value);
    EMBED_ATOMIC_STORE(&s_environment_sets, 0u);
    return answer;
}

// ---- the search along PATH ----

// The tries of an exec of a file that is open to write somewhere, and the longest pause between two of them. The pauses
// are 1, 2, 4 and up to 64 milliseconds, about a second in all
#define POSIX_BUSY_TRIES 21u
#define POSIX_BUSY_PAUSE 64ULL

// The exec of the file at `path`. A file that a program wrote a moment ago can still be open to write. Another thread
// of this process forked before the close, and its child holds the descriptor until its own exec. The kernel then
// refuses with ETXTBSY. That child goes on at once, and thus a short wait serves
static int posix_file_execed(const char *path, char *const words[], char *const environment[])
{
    unsigned long long pause = 1ULL;
    int answer = kernel_execve(path, words, environment);
    for (unsigned int tried = 1u; (kernel_error_last() == KERNEL_ETXTBSY) && (tried < POSIX_BUSY_TRIES); tried += 1u)
    {
        platform_paused(pause);
        pause = (pause < POSIX_BUSY_PAUSE) ? (pause * 2ULL) : POSIX_BUSY_PAUSE;
        answer = kernel_execve(path, words, environment);
    }
    return answer;
}

int kernel_execvp(const char *file, char *const words[])
{
    return kernel_execvpe(file, words, kernel_environment());
}

int kernel_execvpe(const char *file, char *const words[], char *const environment[])
{
    if (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = file, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/') !=
        EMBED_NULL)
    {
        return posix_file_execed(file, words, environment);
    }
    const char *const folders = kernel_getenv("PATH");
    const char *at = (folders != EMBED_NULL) ? folders : "/usr/local/bin:/usr/bin:/bin";
    const embed_word file_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = file, .cap = POSIX_PATH_BYTES);
    // the error of a file that is there and does not run says more than that of a folder without the file
    int found = KERNEL_ENOENT;
    for (;;)
    {
        const embed_word folder_length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ":");
        char path[POSIX_PATH_BYTES];
        if ((folder_length + 1u + file_length) < EMBED_SIZEOF(path))
        {
            // an empty folder of PATH names the folder of the process
            const char *const folder = (folder_length > 0u) ? at : ".";
            const embed_word used = (folder_length > 0u) ? folder_length : 1u;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = folder, .bytes = used);
            path[used] = '/';
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + used + 1u, .src = file, .bytes = file_length + 1u);
            (void)posix_file_execed(path, words, environment);
            const int failed = kernel_error_last();
            found = ((failed == KERNEL_ENOENT) || (failed == KERNEL_ENOTDIR)) ? found : failed;
        }
        if (at[folder_length] == '\0')
        {
            kernel_error_set(found);
            return -1;
        }
        at += folder_length + 1u;
    }
}

// ---- the walk of the frames ----

// the most bytes between two frames of one stack, the bytes of the stack that Linux gives a process
#define POSIX_FRAME_BYTES (8ULL << 20u)

// 1 where the two pointers at `frame` are there to read
static int posix_frame_there(void **frame)
{
    return (((embed_address)frame % EMBED_SIZEOF(void *)) == 0u) && kernel_frame_readable(&frame[0]) &&
           kernel_frame_readable(&frame[1]);
}

unsigned int kernel_frames_read(void **addresses, unsigned int capacity)
{
    // Each frame holds the pointer of the frame before it, and the address of return after that pointer. Code that
    // keeps no pointers of its frames leaves any value there. Thus each frame has a check before the walk reads it
    void **frame = (void **)__builtin_frame_address(0);
    unsigned int count = 0u;
    int walks = 1;
    while (walks && (count < capacity) && posix_frame_there(frame))
    {
        void **const before = (void **)frame[0];
#if defined(__powerpc64__)
        // a function of PowerPC keeps its address of return in the frame of its caller, after the chain and one word
        void *const returned = ((before > frame) && posix_frame_there(before) && kernel_frame_readable(&before[2]))
                                   ? before[2]
                                   : EMBED_NULL;
#else
        void *const returned = frame[1];
#endif
        // The frame before is above this one, and on the same stack. The first frame is that of this function. Its
        // address of return is there whatever its caller keeps in the register
        const int follows = (before > frame) && (((embed_address)before - (embed_address)frame) <= POSIX_FRAME_BYTES);
        const int counted = (returned != EMBED_NULL) && (follows || (count == 0u));
        if (counted)
        {
            addresses[count] = returned;
            count += 1u;
        }
        walks = counted && follows;
        frame = walks ? before : frame;
    }
    return count;
}

#endif
