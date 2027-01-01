// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// switch_files.c: the files, the paths and the folders of posix_kernel.h on the Switch, from the service of files
// (switch_services.h). A path starts at the root of the memory card, also where it has no "/" before it. The service
// names a file by a session and has no descriptors. This file keeps them: a table of the open files, and a table of the
// descriptors that point into it.
//
// The card keeps no owner and no permissions of a file. A program reads, writes and runs each of them
#include "switch_services.h"

#if defined(KERNEL_SWITCH)
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"

// the descriptors that a program has open at most, and the first after those of the input, the output and the errors
#define SWITCH_DESCRIPTORS 256u
#define SWITCH_DESCRIPTOR_FIRST 3u

// the bytes of one read or write through the stack, for memory that the service cannot reach
#define SWITCH_CARRIED_BYTES 4096u

// the results of the service that have an error of their own, and that of the kernel for memory it does not give a
// service
#define SWITCH_MEMORY_KEPT 0xD401u
#define SWITCH_PAST_END 0x307202u

// the modes of an open: a read, a write, and a write past the end
#define SWITCH_MODE_READ 1u
#define SWITCH_MODE_WRITE 6u

// an open file or folder: its session, 0 for a folder, its flags, its place and its number
typedef struct
{
    embed_atomic_u32 uses; // the descriptors that point at it, and 0 for a free record
    SwitchHandle session;
    int flags;
    int folder;
    embed_u64 number;
    embed_atomic_u64 at;
} SwitchOpen;

// each descriptor holds the place of its open file plus 1, or 0 where it is free
static SwitchOpen s_opens[SWITCH_DESCRIPTORS];
static embed_atomic_u32 s_descriptors[SWITCH_DESCRIPTORS];

// ---- errors ----

int switch_refused(int error)
{
    kernel_error_set(error);
    return -1;
}

int switch_failed(embed_u32 result)
{
    // the number of a result of the service of files, whose module is 2
    const embed_u32 number = ((result & 0x1FFu) == 2u) ? ((result >> 9u) & 0x1FFFu) : 0u;
    int error = KERNEL_EIO;
    switch (number)
    {
    case 1u:
        error = KERNEL_ENOENT;
        break;
    case 2u:
        error = KERNEL_EEXIST;
        break;
    case 7u:
        error = KERNEL_EBUSY;
        break;
    case 8u:
        error = KERNEL_ENOTEMPTY;
        break;
    case 6001u:
        error = KERNEL_EINVAL;
        break;
    case 6003u:
        error = KERNEL_ENAMETOOLONG;
        break;
    default:
        // the numbers from 30 to 45 each say that a store has no room
        error = ((number >= 30u) && (number < 46u)) ? KERNEL_ENOSPC : error;
        break;
    }
    return switch_refused(error);
}

// ---- paths ----

// `path` as the service takes it, into `out`, with each "." and ".." resolved and zeros after it: 1, or 0
static int switch_path(const char *path, char out[SWITCH_PATH_BYTES])
{
    embed_word at = 0u;
    embed_word length = 1u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .val = 0, .bytes = SWITCH_PATH_BYTES);
    out[0] = '/';
    for (;;)
    {
        embed_word bytes = 0u;
        const char *const part = kernel_path_part(path, &at, &bytes);
        if (bytes == 0u)
        {
            return 1;
        }
        if ((bytes == 2u) && (part[0] == '.') && (part[1] == '.'))
        {
            const embed_word before = length;
            kernel_path_part_dropped(out, &length);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = out + length, .val = 0, .bytes = before - length);
        }
        else if ((bytes != 1u) || (part[0] != '.'))
        {
            const embed_word slash = (length > 1u) ? 1u : 0u;
            if ((length + slash + bytes) >= SWITCH_PATH_BYTES)
            {
                kernel_error_set(KERNEL_ENAMETOOLONG);
                return 0;
            }
            out[length] = (slash != 0u) ? '/' : out[length];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + length + slash, .src = part, .bytes = bytes);
            length += slash + bytes;
        }
    }
}

// The number that stands for a file, from its path: FNV-1a over the path. The card does not keep the case of a letter
// apart, and the number has the same value for both cases
static embed_u64 switch_path_number(const char *path)
{
    embed_u64 number = 0xCBF29CE484222325ULL;
    // each byte is a step of the sum
    for (embed_word at = 0u; path[at] != '\0'; at += 1u)
    {
        const unsigned char byte = (unsigned char)path[at];
        number = (number ^ (((byte >= 'A') && (byte <= 'Z')) ? (byte | 0x20u) : byte)) * 0x100000001B3ULL;
    }
    return number;
}

// A request on the files of the card with the paths `path` and `second`, and with `value` where it takes one. 0, or -1.
// The answer goes into `answer`, or the session that the command opens into `opened`
typedef struct
{
    embed_u32 command;
    const char *path;
    const char *second;
    const void *values;
    embed_u32 value_bytes;
    void *answer;
    embed_u32 answer_bytes;
    SwitchHandle *opened;
} SwitchCardAsk;

static int switch_card_asked(const SwitchCardAsk *ask)
{
    SwitchHandle card = 0u;
    if (!switch_card(&card))
    {
        return switch_refused(KERNEL_ENODEV);
    }
    const embed_u32 result = switch_requested(&(SwitchRequest){.session = card,
                                                               .command = ask->command,
                                                               .values = ask->values,
                                                               .value_bytes = ask->value_bytes,
                                                               .paths = {ask->path, ask->second},
                                                               .answer = ask->answer,
                                                               .answer_bytes = ask->answer_bytes,
                                                               .opened = ask->opened});
    return (result == 0u) ? 0 : switch_failed(result);
}

// one command that takes a path alone: 0, or -1
static int switch_path_asked(embed_u32 command, const char *path)
{
    char whole[SWITCH_PATH_BYTES];
    return switch_path(path, whole) ? switch_card_asked(&(SwitchCardAsk){.command = command, .path = whole}) : -1;
}

// whether `whole` is a folder, into `*folder`: 0, or -1 where the card has nothing there
static int switch_kind(const char *whole, int *folder)
{
    embed_u32 kind = 0u;
    const int found = switch_card_asked(
        &(SwitchCardAsk){.command = 7u, .path = whole, .answer = &kind, .answer_bytes = EMBED_SIZEOF(kind)});
    *folder = kind == 0u;
    return found;
}

int kernel_mkdir(const char *path, kernel_mode mode)
{
    (void)mode;
    return switch_path_asked(2u, path);
}

int kernel_unlink(const char *path)
{
    return switch_path_asked(1u, path);
}

int kernel_rmdir(const char *path)
{
    return switch_path_asked(3u, path);
}

int kernel_rename(const char *from, const char *to)
{
    char old[SWITCH_PATH_BYTES];
    char named[SWITCH_PATH_BYTES];
    int folder = 0;
    if (!switch_path(from, old) || !switch_path(to, named) || (switch_kind(old, &folder) != 0))
    {
        return -1;
    }
    const SwitchCardAsk ask = {.command = folder ? 6u : 5u, .path = old, .second = named};
    const int renamed = switch_card_asked(&ask);
    // The service does not put a file in the place of another, as a rename of POSIX does. The old file goes first
    if ((renamed == 0) || folder || (kernel_error_last() != KERNEL_EEXIST) ||
        (switch_path_number(old) == switch_path_number(named)))
    {
        return renamed;
    }
    return (kernel_unlink(to) == 0) ? switch_card_asked(&ask) : -1;
}

int kernel_chmod(const char *path, kernel_mode mode)
{
    // each file of the card has every permission, and a file that is there thus has those of `mode`
    KernelFacts facts;
    (void)mode;
    return kernel_stat(path, &facts);
}

int kernel_utimensat(int folder, const char *path, const KernelTime times[2], int flags)
{
    (void)folder;
    (void)path;
    (void)times;
    (void)flags;
    return kernel_refused();
}

char *kernel_getcwd(char *bytes, embed_word capacity)
{
    if (capacity < 2u)
    {
        (void)switch_refused(KERNEL_ERANGE);
        return EMBED_NULL;
    }
    bytes[0] = '/';
    bytes[1] = '\0';
    return bytes;
}

int kernel_chdir(const char *path)
{
    // the root is the folder of the program, and it stays so
    char whole[SWITCH_PATH_BYTES];
    return (switch_path(path, whole) && (whole[1] == '\0')) ? 0 : kernel_refused();
}

int kernel_shm_open(const char *name, int flags, kernel_mode mode)
{
    (void)name;
    (void)flags;
    (void)mode;
    return kernel_refused();
}

int kernel_shm_unlink(const char *name)
{
    (void)name;
    return kernel_refused();
}

// ---- the table of the descriptors ----

// the open file of `descriptor`, or EMBED_NULL with the error where it has none
static SwitchOpen *switch_open(int descriptor)
{
    // Explicit cast makes a number below 0 one past the table
    const embed_u32 place =
        ((embed_u32)descriptor < SWITCH_DESCRIPTORS) ? EMBED_ATOMIC_LOAD(&s_descriptors[(embed_u32)descriptor]) : 0u;
    if (place == 0u)
    {
        kernel_error_set(KERNEL_EBADF);
        return EMBED_NULL;
    }
    return &s_opens[place - 1u];
}

// a free descriptor pointed at the open file `place`, or -1
static int switch_descriptor_given(embed_u32 place)
{
    for (embed_u32 at = SWITCH_DESCRIPTOR_FIRST; at < SWITCH_DESCRIPTORS; at += 1u)
    {
        embed_u32 none = 0u;
        if (EMBED_ATOMIC_CAS_32(&s_descriptors[at], &none, place + 1u))
        {
            return (int)at;
        }
    }
    return switch_refused(KERNEL_EMFILE);
}

// one use of an open file given back, and its session closed with the last one
static void switch_open_left(SwitchOpen *open)
{
    const SwitchHandle session = open->session;
    if (EMBED_ATOMIC_LOAD(&open->uses) == 1u)
    {
        open->session = 0u;
        if (session != 0u)
        {
            switch_session_closed(session);
        }
    }
    (void)EMBED_ATOMIC_ADD_32(&open->uses, 0xFFFFFFFFu);
}

// a record of the open file with one use, and a descriptor for it, or -1 with the session closed
static int switch_opened(SwitchHandle session, int flags, int folder, embed_u64 number)
{
    for (embed_u32 at = 0u; at < SWITCH_DESCRIPTORS; at += 1u)
    {
        embed_u32 none = 0u;
        SwitchOpen *const open = &s_opens[at];
        if (EMBED_ATOMIC_CAS_32(&open->uses, &none, 1u))
        {
            open->session = session;
            open->flags = flags;
            open->folder = folder;
            open->number = number;
            EMBED_ATOMIC_STORE(&open->at, 0u);
            const int descriptor = switch_descriptor_given(at);
            if (descriptor < 0)
            {
                switch_open_left(open);
            }
            return descriptor;
        }
    }
    if (session != 0u)
    {
        switch_session_closed(session);
    }
    return switch_refused(KERNEL_ENFILE);
}

int kernel_open(const char *path, int flags, kernel_mode mode)
{
    char whole[SWITCH_PATH_BYTES];
    int folder = 0;
    (void)mode;
    if (!switch_path(path, whole))
    {
        return -1;
    }
    int found = switch_kind(whole, &folder);
    if ((found != 0) && ((flags & KERNEL_O_CREAT) != 0) && (kernel_error_last() == KERNEL_ENOENT))
    {
        // a file of no bytes, whose option of 0 is a plain file
        static const embed_u64 s_empty[2] = {0u, 0u};
        found = switch_card_asked(
            &(SwitchCardAsk){.command = 0u, .path = whole, .values = s_empty, .value_bytes = EMBED_SIZEOF(s_empty)});
        flags &= ~KERNEL_O_EXCL;
        folder = 0;
    }
    if (found != 0)
    {
        return -1;
    }
    const int writes = (flags & KERNEL_O_ACCMODE) != KERNEL_O_RDONLY;
    if ((flags & (KERNEL_O_CREAT | KERNEL_O_EXCL)) == (KERNEL_O_CREAT | KERNEL_O_EXCL))
    {
        return switch_refused(KERNEL_EEXIST);
    }
    if (folder ? writes : ((flags & KERNEL_O_DIRECTORY) != 0))
    {
        return switch_refused(folder ? KERNEL_EISDIR : KERNEL_ENOTDIR);
    }
    const embed_u32 mode_asked = folder ? 3u
                                        : ((((flags & KERNEL_O_ACCMODE) != KERNEL_O_WRONLY) ? SWITCH_MODE_READ : 0u) |
                                           (writes ? SWITCH_MODE_WRITE : 0u));
    SwitchHandle session = 0u;
    if (switch_card_asked(&(SwitchCardAsk){.command = folder ? 9u : 8u,
                                           .path = whole,
                                           .values = &mode_asked,
                                           .value_bytes = EMBED_SIZEOF(mode_asked),
                                           .opened = &session}) != 0)
    {
        return -1;
    }
    const int descriptor = switch_opened(session, flags, folder, switch_path_number(whole));
    if ((descriptor >= 0) && writes && ((flags & KERNEL_O_TRUNC) != 0) && (kernel_ftruncate(descriptor, 0) != 0))
    {
        const int error = kernel_error_last();
        (void)kernel_close(descriptor);
        return switch_refused(error);
    }
    return descriptor;
}

int kernel_openat(int folder, const char *path, int flags, kernel_mode mode)
{
    return ((folder == KERNEL_AT_FDCWD) || (path[0] == '/')) ? kernel_open(path, flags, mode) : kernel_refused();
}

int kernel_close(int descriptor)
{
    const embed_u32 place = ((embed_u32)descriptor < SWITCH_DESCRIPTORS)
                                ? EMBED_ATOMIC_EXCHANGE_32(&s_descriptors[(embed_u32)descriptor], 0u)
                                : 0u;
    if (place == 0u)
    {
        return switch_refused(KERNEL_EBADF);
    }
    switch_open_left(&s_opens[place - 1u]);
    return 0;
}

int kernel_dup(int descriptor)
{
    SwitchOpen *const open = switch_open(descriptor);
    if (open == EMBED_NULL)
    {
        return -1;
    }
    (void)EMBED_ATOMIC_ADD_32(&open->uses, 1u);
    const int made = switch_descriptor_given((embed_u32)(open - s_opens));
    if (made < 0)
    {
        switch_open_left(open);
    }
    return made;
}

int kernel_dup2(int descriptor, int target)
{
    SwitchOpen *const open = switch_open(descriptor);
    if ((open == EMBED_NULL) || ((embed_u32)target >= SWITCH_DESCRIPTORS))
    {
        return switch_refused(KERNEL_EBADF);
    }
    if (descriptor != target)
    {
        (void)EMBED_ATOMIC_ADD_32(&open->uses, 1u);
        const embed_u32 before =
            EMBED_ATOMIC_EXCHANGE_32(&s_descriptors[(embed_u32)target], (embed_u32)(open - s_opens) + 1u);
        if (before != 0u)
        {
            switch_open_left(&s_opens[before - 1u]);
        }
    }
    return target;
}

int kernel_pipe2(int ends[2], int flags)
{
    (void)ends;
    (void)flags;
    return kernel_refused();
}

int kernel_fcntl(int descriptor, int command, long argument)
{
    const SwitchOpen *const open = switch_open(descriptor);
    if (open == EMBED_NULL)
    {
        return -1;
    }
    switch (command)
    {
    case KERNEL_F_DUPFD:
    case KERNEL_F_DUPFD_CLOEXEC:
        // a descriptor at or past a place that the caller names is not there
        return (argument <= (long)SWITCH_DESCRIPTOR_FIRST) ? kernel_dup(descriptor) : kernel_refused();
    case KERNEL_F_GETFD:
        // the program starts no other, and each descriptor is its own
        return KERNEL_FD_CLOEXEC;
    case KERNEL_F_SETFD:
        return 0;
    case KERNEL_F_GETFL:
        return open->flags;
    default:
        return kernel_refused();
    }
}

int kernel_ioctl(int descriptor, unsigned long request, void *argument)
{
    (void)descriptor;
    (void)request;
    (void)argument;
    return kernel_refused();
}

int kernel_flock(int descriptor, int operation)
{
    // the service keeps a file that is open to write from every other open, and one program runs
    (void)operation;
    return (switch_open(descriptor) != EMBED_NULL) ? 0 : -1;
}

int kernel_fadvise(int descriptor, kernel_offset at, kernel_offset length, int advice)
{
    (void)descriptor;
    (void)at;
    (void)length;
    (void)advice;
    return kernel_refused();
}

// ---- the bytes of a file ----

// a request with no path on the session of an open file: its values and its answer. The result of it
static embed_u32 switch_file_asked(const SwitchOpen *open, embed_u32 command, const embed_u64 *value, embed_u64 *answer)
{
    return switch_requested(&(SwitchRequest){.session = open->session,
                                             .command = command,
                                             .values = value,
                                             .value_bytes = (value != EMBED_NULL) ? EMBED_SIZEOF(*value) : 0u,
                                             .answer = answer,
                                             .answer_bytes = (answer != EMBED_NULL) ? EMBED_SIZEOF(*answer) : 0u});
}

// one read into `to`, or one write from `from`, of `count` bytes at `at`, the bytes that went into `*moved`
static embed_u32 switch_bytes_sent(const SwitchOpen *open, void *to, const void *from, embed_u64 count, embed_u64 at,
                                   embed_u64 *moved)
{
    // an option of 0, the place and the count
    const embed_u64 values[3] = {0u, at, count};
    *moved = count;
    return switch_requested(&(SwitchRequest){.session = open->session,
                                             .command = (from != EMBED_NULL) ? 1u : 0u,
                                             .values = values,
                                             .value_bytes = EMBED_SIZEOF(values),
                                             .read = from,
                                             .written = to,
                                             .buffer_bytes = count,
                                             .buffer_marks = 1u,
                                             .answer = (from != EMBED_NULL) ? EMBED_NULL : moved,
                                             .answer_bytes = (from != EMBED_NULL) ? 0u : EMBED_SIZEOF(*moved)});
}

// the same, and a write past the end of the file grows the file first, with zeros, as a write of POSIX leaves it
static embed_u32 switch_bytes_asked(const SwitchOpen *open, void *to, const void *from, embed_u64 count, embed_u64 at,
                                    embed_u64 *moved)
{
    embed_u32 result = switch_bytes_sent(open, to, from, count, at, moved);
    if ((result == SWITCH_PAST_END) && (from != EMBED_NULL))
    {
        result = switch_file_asked(open, 3u, &at, EMBED_NULL);
        result = (result == 0u) ? switch_bytes_sent(open, to, from, count, at, moved) : result;
    }
    return result;
}

// the same through a room on the stack, a part at a time
static embed_u32 switch_bytes_carried(const SwitchOpen *open, void *to, const void *from, embed_u64 count, embed_u64 at,
                                      embed_u64 *moved)
{
    unsigned char room[SWITCH_CARRIED_BYTES];
    embed_u64 done = 0u;
    embed_u32 result = 0u;
    embed_u64 went = SWITCH_CARRIED_BYTES;
    while ((result == 0u) && (done < count) && (went == SWITCH_CARRIED_BYTES))
    {
        const embed_u64 left = count - done;
        const embed_u64 part = (left < SWITCH_CARRIED_BYTES) ? left : SWITCH_CARRIED_BYTES;
        if (from != EMBED_NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = room, .src = (const unsigned char *)from + done, .bytes = part);
        }
        result = switch_bytes_asked(open, (from != EMBED_NULL) ? EMBED_NULL : room,
                                    (from != EMBED_NULL) ? room : EMBED_NULL, part, at + done, &went);
        went = (result == 0u) ? went : 0u;
        if ((to != EMBED_NULL) && (went != 0u))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = (unsigned char *)to + done, .src = room, .bytes = went);
        }
        done += went;
    }
    *moved = done;
    return (done != 0u) ? 0u : result;
}

// a read or a write of `count` bytes at `at`: the bytes that went, or -1
static kernel_ssize switch_bytes_moved(const SwitchOpen *open, void *to, const void *from, embed_u64 count,
                                       embed_u64 at)
{
    embed_u64 moved = 0u;
    if (count == 0u)
    {
        return 0;
    }
    embed_u32 result = switch_bytes_asked(open, to, from, count, at, &moved);
    if (result == SWITCH_MEMORY_KEPT)
    {
        result = switch_bytes_carried(open, to, from, count, at, &moved);
    }
    return (result == 0u) ? (kernel_ssize)moved : switch_failed(result);
}

// the open file of `descriptor` where it can read, or write where `writes` is 1. EMBED_NULL with the error elsewhere
static SwitchOpen *switch_open_for(int descriptor, int writes)
{
    SwitchOpen *const open = switch_open(descriptor);
    if (open == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const int access = open->flags & KERNEL_O_ACCMODE;
    if (open->folder || (access == (writes ? KERNEL_O_RDONLY : KERNEL_O_WRONLY)))
    {
        kernel_error_set(open->folder ? KERNEL_EISDIR : KERNEL_EBADF);
        return EMBED_NULL;
    }
    return open;
}

kernel_ssize kernel_pread(int descriptor, void *bytes, embed_word count, kernel_offset at)
{
    const SwitchOpen *const open = switch_open_for(descriptor, 0);
    return (open != EMBED_NULL) ? switch_bytes_moved(open, bytes, EMBED_NULL, count, (embed_u64)at) : -1;
}

kernel_ssize kernel_pwrite(int descriptor, const void *bytes, embed_word count, kernel_offset at)
{
    const SwitchOpen *const open = switch_open_for(descriptor, 1);
    return (open != EMBED_NULL) ? switch_bytes_moved(open, EMBED_NULL, bytes, count, (embed_u64)at) : -1;
}

kernel_ssize kernel_read(int descriptor, void *bytes, embed_word count)
{
    if ((descriptor == KERNEL_STDIN) && (EMBED_ATOMIC_LOAD(&s_descriptors[KERNEL_STDIN]) == 0u))
    {
        // the program has no input, and a read of it is at its end
        return 0;
    }
    SwitchOpen *const open = switch_open_for(descriptor, 0);
    if (open == EMBED_NULL)
    {
        return -1;
    }
    const embed_u64 at = EMBED_ATOMIC_LOAD(&open->at);
    const kernel_ssize moved = switch_bytes_moved(open, bytes, EMBED_NULL, count, at);
    if (moved > 0)
    {
        EMBED_ATOMIC_STORE(&open->at, at + (embed_u64)moved);
    }
    return moved;
}

kernel_ssize kernel_write(int descriptor, const void *bytes, embed_word count)
{
    if (((descriptor == KERNEL_STDOUT) || (descriptor == KERNEL_STDERR)) &&
        (EMBED_ATOMIC_LOAD(&s_descriptors[descriptor]) == 0u))
    {
        // the output and the errors go to the log of the system
        switch_text_given((const char *)bytes, count);
        return (kernel_ssize)count;
    }
    SwitchOpen *const open = switch_open_for(descriptor, 1);
    if (open == EMBED_NULL)
    {
        return -1;
    }
    embed_u64 at = EMBED_ATOMIC_LOAD(&open->at);
    if ((open->flags & KERNEL_O_APPEND) != 0)
    {
        const embed_u32 result = switch_file_asked(open, 4u, EMBED_NULL, &at);
        if (result != 0u)
        {
            return switch_failed(result);
        }
    }
    const kernel_ssize moved = switch_bytes_moved(open, EMBED_NULL, bytes, count, at);
    if (moved > 0)
    {
        EMBED_ATOMIC_STORE(&open->at, at + (embed_u64)moved);
    }
    return moved;
}

kernel_offset kernel_lseek(int descriptor, kernel_offset offset, int whence)
{
    SwitchOpen *const open = switch_open(descriptor);
    embed_u64 from = 0u;
    if (open == EMBED_NULL)
    {
        return -1;
    }
    if (whence == KERNEL_SEEK_CUR)
    {
        from = EMBED_ATOMIC_LOAD(&open->at);
    }
    else if ((whence == KERNEL_SEEK_END) && !open->folder)
    {
        const embed_u32 result = switch_file_asked(open, 4u, EMBED_NULL, &from);
        if (result != 0u)
        {
            return switch_failed(result);
        }
    }
    const kernel_offset at = (kernel_offset)from + offset;
    if (at < 0)
    {
        return switch_refused(KERNEL_EINVAL);
    }
    EMBED_ATOMIC_STORE(&open->at, (embed_u64)at);
    return at;
}

int kernel_ftruncate(int descriptor, kernel_offset length)
{
    const SwitchOpen *const open = switch_open_for(descriptor, 1);
    const embed_u64 bytes = (embed_u64)length;
    if ((open == EMBED_NULL) || (length < 0))
    {
        return (open == EMBED_NULL) ? -1 : switch_refused(KERNEL_EINVAL);
    }
    const embed_u32 result = switch_file_asked(open, 3u, &bytes, EMBED_NULL);
    return (result == 0u) ? 0 : switch_failed(result);
}

int kernel_fsync(int descriptor)
{
    const SwitchOpen *const open = switch_open(descriptor);
    if ((open == EMBED_NULL) || open->folder)
    {
        // a folder has no bytes of its own that wait for the card
        return (open == EMBED_NULL) ? -1 : 0;
    }
    const embed_u32 result = switch_file_asked(open, 2u, EMBED_NULL, EMBED_NULL);
    return (result == 0u) ? 0 : switch_failed(result);
}

// ---- the facts of a file ----

static void switch_facts_laid(KernelFacts *facts, int folder, embed_u64 number, embed_u64 bytes)
{
    *facts = (KernelFacts){.st_mode = folder ? (KERNEL_S_IFDIR | 0777u) : (KERNEL_S_IFREG | 0777u),
                           .st_size = (embed_i64)bytes,
                           .st_dev = 1u,
                           .st_ino = number};
}

int kernel_fstat(int descriptor, KernelFacts *facts)
{
    const SwitchOpen *const open = switch_open(descriptor);
    embed_u64 bytes = 0u;
    if (open == EMBED_NULL)
    {
        return -1;
    }
    const embed_u32 result = open->folder ? 0u : switch_file_asked(open, 4u, EMBED_NULL, &bytes);
    // the service gives the times of a file for its path alone, and those of a descriptor are 0
    switch_facts_laid(facts, open->folder, open->number, bytes);
    return (result == 0u) ? 0 : switch_failed(result);
}

int kernel_stat(const char *path, KernelFacts *facts)
{
    char whole[SWITCH_PATH_BYTES];
    int folder = 0;
    embed_u64 bytes = 0u;
    if (!switch_path(path, whole) || (switch_kind(whole, &folder) != 0))
    {
        return -1;
    }
    if (!folder)
    {
        static const embed_u32 s_read = SWITCH_MODE_READ;
        SwitchOpen file = {.session = 0u};
        if (switch_card_asked(&(SwitchCardAsk){.command = 8u,
                                               .path = whole,
                                               .values = &s_read,
                                               .value_bytes = EMBED_SIZEOF(s_read),
                                               .opened = &file.session}) != 0)
        {
            return -1;
        }
        const embed_u32 result = switch_file_asked(&file, 4u, EMBED_NULL, &bytes);
        switch_session_closed(file.session);
        if (result != 0u)
        {
            return switch_failed(result);
        }
    }
    switch_facts_laid(facts, folder, switch_path_number(whole), bytes);
    // the times of the make, the last write and the last read, in seconds, and a mark that they are there. A system
    // before version 3 gives none, and a folder has none
    embed_u64 times[4] = {0u, 0u, 0u, 0u};
    const int error = kernel_error_last();
    if (!folder && (switch_card_asked(&(SwitchCardAsk){
                        .command = 14u, .path = whole, .answer = times, .answer_bytes = EMBED_SIZEOF(times)}) == 0))
    {
        facts->st_mtim.tv_sec = (kernel_time)times[1];
        facts->st_atim.tv_sec = (kernel_time)times[2];
    }
    kernel_error_set(error);
    return 0;
}

int kernel_lstat(const char *path, KernelFacts *facts)
{
    // the card has no links
    return kernel_stat(path, facts);
}

// ---- folders ----

int kernel_folder_opened(const char *path, KernelFolder *folder)
{
    folder->at = 0u;
    folder->held = 0u;
    folder->descriptor = kernel_open(path, KERNEL_O_RDONLY | KERNEL_O_DIRECTORY, 0u);
    return (folder->descriptor >= 0) ? 0 : -1;
}

const KernelEntry *kernel_folder_next(KernelFolder *folder)
{
    if (folder->at >= folder->held)
    {
        const SwitchOpen *const open = switch_open(folder->descriptor);
        embed_u64 entries = 0u;
        if (open == EMBED_NULL)
        {
            return EMBED_NULL;
        }
        const embed_u64 room = EMBED_SIZEOF(folder->bytes) / EMBED_SIZEOF(SwitchEntry);
        const embed_u32 result = switch_requested(&(SwitchRequest){.session = open->session,
                                                                   .command = 0u,
                                                                   .written = folder->bytes,
                                                                   .buffer_bytes = room * EMBED_SIZEOF(SwitchEntry),
                                                                   .answer = &entries,
                                                                   .answer_bytes = EMBED_SIZEOF(entries)});
        if ((result != 0u) || (entries == 0u) || (entries > room))
        {
            if (result != 0u)
            {
                (void)switch_failed(result);
            }
            return EMBED_NULL;
        }
        folder->at = 0u;
        folder->held = entries * EMBED_SIZEOF(SwitchEntry);
    }
    SwitchEntry entry;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &entry, .src = folder->bytes + folder->at, .bytes = EMBED_SIZEOF(entry));
    folder->at += EMBED_SIZEOF(entry);
    entry.name[EMBED_SIZEOF(entry.name) - 1u] = '\0';
    folder->entry.d_type = (entry.kind == 0u) ? KERNEL_DT_DIR : KERNEL_DT_REG;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder->entry.d_name, .src = entry.name,
               .bytes = EMBED_SIZEOF(entry.name));
    return &folder->entry;
}

void kernel_folder_closed(KernelFolder *folder)
{
    if (folder->descriptor >= 0)
    {
        (void)kernel_close(folder->descriptor);
    }
    folder->descriptor = -1;
}
#endif
