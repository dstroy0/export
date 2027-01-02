// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_calls.c: the calls of posix_kernel.h on macOS and on iOS. Neither keeps a stable interface of system calls, and
// Apple supports only the wrappers of libSystem. Each call here is the wrapper of the same name, with the arguments and
// the answer that posix_kernel.h gives it. A failed call leaves the error that kernel_error_last reads. The constants
// of posix_kernel.h are those of macOS, and thus a flag passes through as it is.
//
// macos_library.h declares the wrappers and their records. The calls that iOS gives no program are in
// ../console_calls.c
#if defined(__APPLE__)
#include "cellularum_laboro/cellularum_laboro.h"
#include "macos_library.h"
#include "memoria_operor/memoria_operor.h"

// ---- errors ----

int kernel_error_last(void)
{
    return *__error();
}

void kernel_error_set(int number)
{
    *__error() = number;
}

// ---- descriptors and their files ----

// The descriptor `made` marked to close at an exec, where the call that made it takes no such flag. A thread that
// starts a program between the two calls still passes it on
static int macos_marked(int made)
{
    if (made >= 0)
    {
        (void)fcntl(made, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
    }
    return made;
}

int kernel_open(const char *path, int flags, kernel_mode mode)
{
    // Explicit cast carries the permissions as the mode of the wrapper
    return open(path, flags | KERNEL_O_CLOEXEC, (unsigned int)(embed_u16)mode);
}

int kernel_openat(int folder, const char *path, int flags, kernel_mode mode)
{
    // Explicit cast carries the permissions as the mode of the wrapper
    return openat(folder, path, flags | KERNEL_O_CLOEXEC, (unsigned int)(embed_u16)mode);
}

int kernel_fcntl(int descriptor, int command, long argument)
{
    // Explicit cast narrows the word of a command, a flag set or a descriptor, which an int holds
    return fcntl(descriptor, command, (int)argument);
}

int kernel_dup(int descriptor)
{
    return fcntl(descriptor, KERNEL_F_DUPFD_CLOEXEC, 0);
}

int kernel_dup2(int descriptor, int target)
{
    // dup2 leaves a descriptor that it gives to itself as it is, with the mark of an exec
    if (descriptor == target)
    {
        return (fcntl(descriptor, KERNEL_F_SETFD, 0) < 0) ? -1 : target;
    }
    return dup2(descriptor, target);
}

int kernel_pipe2(int ends[2], int flags)
{
    // macOS has no pipe2: the call makes the pipe, then gives each end the flags. No program gets the ends before the
    // flags hold, as no other thread of the platform starts a program between the two calls
    if (pipe(ends) != 0)
    {
        return -1;
    }
    for (unsigned int end = 0u; end < 2u; end += 1u)
    {
        const int closes =
            ((flags & KERNEL_O_CLOEXEC) == 0) || (fcntl(ends[end], KERNEL_F_SETFD, KERNEL_FD_CLOEXEC) == 0);
        const int waits = ((flags & KERNEL_O_NONBLOCK) == 0) ||
                          (fcntl(ends[end], KERNEL_F_SETFL, fcntl(ends[end], KERNEL_F_GETFL) | KERNEL_O_NONBLOCK) == 0);
        if (!closes || !waits)
        {
            const int error = kernel_error_last();
            (void)kernel_close(ends[0]);
            (void)kernel_close(ends[1]);
            kernel_error_set(error);
            return -1;
        }
    }
    return 0;
}

// macOS has no fadvise. The one advice of the platform is that the pages of the file go out of the cache. An msync that
// invalidates a mapping of the file does that: it writes each changed page first, and then discards them all. F_NOCACHE
// keeps the pages of a later read through the descriptor out of the cache. That flag alone is not enough, since a read
// takes a page that is in the cache already
int kernel_fadvise(int descriptor, kernel_offset at, kernel_offset length, int advice)
{
    MacosFacts found;
    if ((advice != KERNEL_FADV_DONTNEED) || (at != 0) || (length != 0) || (fstat(descriptor, &found) != 0) ||
        (fcntl(descriptor, MACOS_F_NOCACHE, 1) != 0))
    {
        return -1;
    }
    if (found.bytes <= 0)
    {
        return 0;
    }
    // Explicit cast takes the size of the file, which is above 0
    const embed_word bytes = (embed_word)found.bytes;
    void *const mapped = kernel_mmap(EMBED_NULL, bytes, KERNEL_PROT_READ, KERNEL_MAP_SHARED, descriptor, 0);
    if (mapped == KERNEL_MAP_FAILED)
    {
        return -1;
    }
    const int answer = msync(mapped, bytes, MACOS_SYNC_WAITS | MACOS_SYNC_DROPS);
    (void)kernel_munmap(mapped, bytes);
    return answer;
}

// the facts of a file copied from what stat gives into the fields that the platform reads
static void macos_facts_copied(const MacosFacts *found, KernelFacts *facts)
{
    facts->st_mode = found->mode;
    facts->st_uid = found->user;
    facts->st_size = found->bytes;
    facts->st_dev = (embed_u64)found->device;
    facts->st_ino = found->number;
    facts->st_atim = found->read;
    facts->st_mtim = found->written;
}

int kernel_fstat(int descriptor, KernelFacts *facts)
{
    MacosFacts found;
    if (fstat(descriptor, &found) != 0)
    {
        return -1;
    }
    macos_facts_copied(&found, facts);
    return 0;
}

int kernel_stat(const char *path, KernelFacts *facts)
{
    MacosFacts found;
    if (stat(path, &found) != 0)
    {
        return -1;
    }
    macos_facts_copied(&found, facts);
    return 0;
}

int kernel_lstat(const char *path, KernelFacts *facts)
{
    MacosFacts found;
    if (lstat(path, &found) != 0)
    {
        return -1;
    }
    macos_facts_copied(&found, facts);
    return 0;
}

int kernel_isatty(int descriptor)
{
    return isatty(descriptor);
}

// ---- paths ----

int kernel_mkdir(const char *path, kernel_mode mode)
{
    // Explicit cast carries the permissions as the mode of the wrapper
    return mkdir(path, (embed_u16)mode);
}

int kernel_fsync(int descriptor)
{
    // fsync of macOS gives the bytes to the drive, which can keep them in a cache of its own. F_FULLFSYNC waits for the
    // disk. A file system that does not have it gets the plain call
    return (fcntl(descriptor, MACOS_F_FULLFSYNC) == 0) ? 0 : fsync(descriptor);
}

int kernel_shm_open(const char *name, int flags, kernel_mode mode)
{
    // Explicit cast carries the permissions as the mode of the wrapper
    return shm_open(name, flags, (unsigned int)(embed_u16)mode);
}

int kernel_link(const char *from, const char *to)
{
    return link(from, to);
}

int kernel_symlink(const char *target, const char *path)
{
    return symlink(target, path);
}

kernel_ssize kernel_readlink(const char *path, char *bytes, embed_word capacity)
{
    return readlink(path, bytes, capacity);
}

int kernel_chmod(const char *path, kernel_mode mode)
{
    // Explicit cast carries the permissions as the mode of the wrapper
    return chmod(path, (embed_u16)mode);
}

int kernel_utimensat(int folder, const char *path, const KernelTime times[2], int flags)
{
    return utimensat(folder, path, times, flags);
}

char *kernel_getcwd(char *bytes, embed_word capacity)
{
    return getcwd(bytes, capacity);
}

// ---- folders ----

// The first bytes of the record's buffer hold the folder's stream of libSystem. The call reads the entries through
// readdir, and the buffer holds no entries here
static void *macos_folder_stream(const KernelFolder *folder)
{
    void *stream = EMBED_NULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &stream, .src = folder->bytes, .bytes = EMBED_SIZEOF(stream));
    return stream;
}

int kernel_folder_opened(const char *path, KernelFolder *folder)
{
    folder->descriptor = -1;
    folder->at = 0u;
    folder->held = 0u;
    const int descriptor = open(path, KERNEL_O_RDONLY | KERNEL_O_DIRECTORY | KERNEL_O_CLOEXEC);
    if (descriptor < 0)
    {
        return -1;
    }
    void *const stream = fdopendir(descriptor);
    if (stream == EMBED_NULL)
    {
        const int error = kernel_error_last();
        (void)kernel_close(descriptor);
        kernel_error_set(error);
        return -1;
    }
    folder->descriptor = descriptor;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder->bytes, .src = &stream, .bytes = EMBED_SIZEOF(stream));
    return 0;
}

const KernelEntry *kernel_folder_next(KernelFolder *folder)
{
    void *const stream = macos_folder_stream(folder);
    for (const MacosEntry *found = readdir(stream); found != EMBED_NULL; found = readdir(stream))
    {
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = found->name, .cap = EMBED_SIZEOF(folder->entry.d_name));
        if (length < EMBED_SIZEOF(folder->entry.d_name))
        {
            folder->entry.d_type = found->kind;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder->entry.d_name, .src = found->name, .bytes = length + 1u);
            return &folder->entry;
        }
    }
    return EMBED_NULL;
}

void kernel_folder_closed(KernelFolder *folder)
{
    // the stream holds the descriptor, and its close closes both
    if (folder->descriptor >= 0)
    {
        (void)closedir(macos_folder_stream(folder));
    }
    folder->descriptor = -1;
}

// ---- time ----

int kernel_clock_gettime(int clock, KernelTime *now)
{
    return clock_gettime(clock, now);
}

int kernel_nanosleep(const KernelTime *span)
{
    return nanosleep(span, EMBED_NULL);
}

// ---- processes ----

void kernel_exit(int code)
{
    // the end that _exit gives: no handler of atexit runs, and no stream flushes
    _exit(code);
}

#if !defined(KERNEL_IOS)
kernel_pid kernel_fork(void)
{
    return fork();
}

int kernel_execve(const char *path, char *const words[], char *const environment[])
{
    return execve(path, words, environment);
}

kernel_pid kernel_waitpid(kernel_pid process, int *status, int options)
{
    // a signal breaks the wait, and the wait runs again
    kernel_pid answer = waitpid(process, status, options);
    while ((answer < 0) && (kernel_error_last() == KERNEL_EINTR))
    {
        answer = waitpid(process, status, options);
    }
    return answer;
}

int kernel_waitid(int which, kernel_id id, KernelChild *child, int options)
{
    int answer = waitid(which, id, child, options);
    while ((answer < 0) && (kernel_error_last() == KERNEL_EINTR))
    {
        answer = waitid(which, id, child, options);
    }
    return answer;
}

int kernel_setpgid(kernel_pid process, kernel_pid group)
{
    return setpgid(process, group);
}

kernel_pid kernel_setsid(void)
{
    return setsid();
}
#endif

int kernel_getpriority(int which, unsigned int who)
{
    // getpriority answers -1 as a priority too: the call clears the error first, and the caller reads it
    kernel_error_set(0);
    return getpriority(which, who);
}

int kernel_setpriority(int which, unsigned int who, int priority)
{
    return setpriority(which, who, priority);
}

unsigned int kernel_processors(void)
{
    const long count = sysconf(MACOS_PROCESSORS);
    // Explicit cast narrows a count of processors, which an unsigned int holds
    return (count > 0L) ? (unsigned int)count : 1u;
}

int kernel_gethostname(char *name, embed_word capacity)
{
    return gethostname(name, capacity);
}

// ---- signals ----

KernelHandler kernel_signal(int number, KernelHandler handler)
{
    const MacosSignal asked = {handler, 0u, MACOS_SIGNAL_RESTARTS};
    MacosSignal before;
    if (sigaction(number, &asked, &before) != 0)
    {
        return KERNEL_SIG_DFL;
    }
    return before.handler;
}

// ---- sockets ----

// The socket `made` marked, as macos_marked marks it. A write through it to an end that the peer closed then fails with
// no signal. The socket has a setting for that on macOS, and a send has no flag for it
static int macos_socket_marked(int made)
{
    const int on = 1;
    if (made >= 0)
    {
        (void)kernel_setsockopt(made, KERNEL_SOL_SOCKET, KERNEL_SO_NOSIGPIPE, &on, EMBED_SIZEOF(on));
    }
    return macos_marked(made);
}

int kernel_socket(int family, int kind, int protocol)
{
    return macos_socket_marked(socket(family, kind, protocol));
}

int kernel_bind(int socket, const void *address, kernel_socklen length)
{
    return bind(socket, address, length);
}

int kernel_socketpair(int family, int kind, int protocol, int ends[2])
{
    const int made = socketpair(family, kind, protocol, ends);
    const int on = 1;
    for (unsigned int end = 0u; (made == 0) && (end < 2u); end += 1u)
    {
        // the ends stay open at an exec, and thus they get this setting alone
        (void)kernel_setsockopt(ends[end], KERNEL_SOL_SOCKET, KERNEL_SO_NOSIGPIPE, &on, EMBED_SIZEOF(on));
    }
    return made;
}

int kernel_accept(int socket, void *address, kernel_socklen *length)
{
    // a signal breaks the wait for a join, and the wait runs again
    int joined = accept(socket, address, length);
    while ((joined < 0) && (kernel_error_last() == KERNEL_EINTR))
    {
        joined = accept(socket, address, length);
    }
    return macos_socket_marked(joined);
}

int kernel_connect(int socket, const void *address, kernel_socklen length)
{
    return connect(socket, address, length);
}

kernel_ssize kernel_send(int socket, const void *bytes, embed_word count, int flags)
{
    kernel_ssize answer = send(socket, bytes, count, flags);
    while ((answer < 0) && (kernel_error_last() == KERNEL_EINTR))
    {
        answer = send(socket, bytes, count, flags);
    }
    return answer;
}

int kernel_getsockname(int socket, void *address, kernel_socklen *length)
{
    return getsockname(socket, address, length);
}

// the descriptors that one message carries at most
#define MACOS_DESCRIPTORS_CARRIED 16u
// The bytes of a part of the control with its head, where the part has `bytes_` of data. A part starts at a multiple of
// 4 bytes, and its data comes right after its head
#define MACOS_PART_BYTES(bytes_) ((EMBED_SIZEOF(MacosControl) + (bytes_) + 3u) & ~(embed_word)3u)

kernel_ssize kernel_send_descriptors(int socket, const void *bytes, embed_word count, const int *descriptors,
                                     unsigned int descriptor_count, int flags)
{
    if (descriptor_count > MACOS_DESCRIPTORS_CARRIED)
    {
        kernel_error_set(KERNEL_EINVAL);
        return -1;
    }
    unsigned char control[MACOS_PART_BYTES(EMBED_SIZEOF(int) * MACOS_DESCRIPTORS_CARRIED)] = {0u};
    // Explicit cast takes the piece as the bytes of the call, which the kernel only reads
    KernelPiece piece = {(void *)(embed_address)bytes, count};
    MacosMessage message = {.pieces = &piece, .piece_count = 1};
    if (descriptor_count > 0u)
    {
        const embed_word data = EMBED_SIZEOF(int) * descriptor_count;
        // Explicit casts narrow the bytes of the control, which are below 100
        const MacosControl head = {(embed_u32)(EMBED_SIZEOF(MacosControl) + data), KERNEL_SOL_SOCKET,
                                   KERNEL_SCM_RIGHTS};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = control, .src = &head, .bytes = EMBED_SIZEOF(head));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = control + EMBED_SIZEOF(head), .src = descriptors, .bytes = data);
        message.control = control;
        message.control_bytes = (embed_u32)MACOS_PART_BYTES(data);
    }
    kernel_ssize sent = -1;
    do
    {
        sent = sendmsg(socket, &message, flags);
    } while ((sent < 0) && (kernel_error_last() == KERNEL_EINTR));
    return sent;
}

// The descriptors of the part of the control at `data`, `carried` of them, into `descriptors` up to its `capacity`,
// each marked to close as a program starts. The call closes the rest
static void macos_descriptors_taken(const unsigned char *data, embed_word carried, int *descriptors,
                                    unsigned int capacity, unsigned int *received)
{
    for (embed_word one = 0u; one < carried; one += 1u)
    {
        int descriptor = -1;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &descriptor, .src = data + (one * EMBED_SIZEOF(int)),
                   .bytes = EMBED_SIZEOF(descriptor));
        if (*received < capacity)
        {
            descriptors[*received] = macos_marked(descriptor);
            *received += 1u;
        }
        else
        {
            (void)kernel_close(descriptor);
        }
    }
}

kernel_ssize kernel_receive_descriptors(int socket, void *bytes, embed_word count, int *descriptors,
                                        unsigned int capacity, unsigned int *received)
{
    unsigned char control[MACOS_PART_BYTES(EMBED_SIZEOF(int) * MACOS_DESCRIPTORS_CARRIED)];
    KernelPiece piece = {bytes, count};
    MacosMessage message = {
        .pieces = &piece, .piece_count = 1, .control = control, .control_bytes = EMBED_SIZEOF(control)};
    kernel_ssize read_bytes = -1;
    do
    {
        read_bytes = recvmsg(socket, &message, 0);
    } while ((read_bytes < 0) && (kernel_error_last() == KERNEL_EINTR));
    *received = 0u;
    if (read_bytes < 0)
    {
        return -1;
    }
    // Each part that holds rights gives its descriptors. macOS has no flag that marks them as they come, and the mark
    // comes after the receive
    embed_word at = 0u;
    while ((at + EMBED_SIZEOF(MacosControl)) <= message.control_bytes)
    {
        MacosControl head;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &head, .src = control + at, .bytes = EMBED_SIZEOF(head));
        if ((head.bytes < EMBED_SIZEOF(head)) || (head.bytes > (message.control_bytes - at)))
        {
            break;
        }
        const embed_word data = head.bytes - EMBED_SIZEOF(head);
        if ((head.level == KERNEL_SOL_SOCKET) && (head.kind == KERNEL_SCM_RIGHTS))
        {
            macos_descriptors_taken(control + at + EMBED_SIZEOF(head), data / EMBED_SIZEOF(int), descriptors, capacity,
                                    received);
        }
        at += MACOS_PART_BYTES(data);
    }
    return read_bytes;
}

// ---- waits ----

int kernel_poll(KernelWait *waits, unsigned int count, int milliseconds)
{
    return poll(waits, count, milliseconds);
}

// ---- terminals ----

#if !defined(KERNEL_IOS)
int kernel_openpty(int *control, int *terminal, const KernelWindow *size)
{
    if (openpty(control, terminal, EMBED_NULL, EMBED_NULL, size) != 0)
    {
        return -1;
    }
    // as on Linux, neither end passes to a program that the process starts
    (void)fcntl(*control, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
    (void)fcntl(*terminal, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
    return 0;
}

int kernel_login_tty(int terminal)
{
    return login_tty(terminal);
}

int kernel_window_set(int descriptor, const KernelWindow *size)
{
    return ioctl(descriptor, MACOS_WINDOW_SET, size);
}
#endif

int kernel_bytes_ready(int descriptor, int *count)
{
    return ioctl(descriptor, MACOS_BYTES_READY, count);
}

// ---- threads ----

#if defined(KERNEL_IOS)
int kernel_word_wait(volatile embed_u32 *word, embed_u32 expected, long long nanoseconds)
{
    // Explicit casts take the address of the word, which the wait only reads
    void *const address = (void *)(embed_address)word;
    if (nanoseconds < 0LL)
    {
        return (os_sync_wait_on_address(address, expected, EMBED_SIZEOF(*word), MACOS_ADDRESS_PRIVATE) < 0) ? -1 : 0;
    }
    // a wait of no time takes the least limit, as the call refuses a limit of 0
    const embed_u64 limit = (nanoseconds == 0LL) ? 1u : (embed_u64)nanoseconds;
    return (os_sync_wait_on_address_with_timeout(address, expected, EMBED_SIZEOF(*word), MACOS_ADDRESS_PRIVATE,
                                                 MACOS_ADDRESS_CLOCK, limit) < 0)
               ? -1
               : 0;
}

void kernel_word_wake(volatile embed_u32 *word, unsigned int count)
{
    // Explicit cast takes the address of the word, which the wake only reads
    void *const address = (void *)(embed_address)word;
    (void)((count > 1u) ? os_sync_wake_by_address_all(address, EMBED_SIZEOF(*word), MACOS_ADDRESS_PRIVATE)
                        : os_sync_wake_by_address_any(address, EMBED_SIZEOF(*word), MACOS_ADDRESS_PRIVATE));
}
#else
int kernel_word_wait(volatile embed_u32 *word, embed_u32 expected, long long nanoseconds)
{
    // A wait of no time on Linux answers at once, and a limit of 0 on macOS has no end. Such a wait takes the least
    // limit, one microsecond. A wait with no limit takes 0
    // Explicit cast narrows a limit in microseconds, which the caller keeps below 2^32
    const embed_u32 microseconds =
        (nanoseconds < 0LL) ? 0u : ((nanoseconds < 1000LL) ? 1u : (embed_u32)(nanoseconds / 1000LL));
    // Explicit cast takes the address of the word, which the wait only reads
    const int answer = __ulock_wait(MACOS_ULOCK_COMPARE_AND_WAIT, (void *)(embed_address)word, expected, microseconds);
    return (answer < 0) ? -1 : 0;
}

void kernel_word_wake(volatile embed_u32 *word, unsigned int count)
{
    const embed_u32 operation = MACOS_ULOCK_COMPARE_AND_WAIT | ((count > 1u) ? MACOS_ULOCK_WAKE_ALL : 0u);
    // Explicit cast takes the address of the word, which the wake only reads
    (void)__ulock_wake(operation, (void *)(embed_address)word, 0u);
}
#endif

// a thread of libSystem, its work and its context
struct KernelThread
{
    MacosHandle handle;
    void (*run)(void *context);
    void *context;
    int detached;
};

// the start of each thread: its work, then its record given back where it runs detached, as no join comes for it
static void *macos_thread_began(void *argument)
{
    // Explicit cast reads the argument as the record of the thread
    KernelThread *const thread = (KernelThread *)argument;
    thread->run(thread->context);
    if (thread->detached != 0)
    {
        (void)kernel_munmap(thread, EMBED_SIZEOF(KernelThread));
    }
    return EMBED_NULL;
}

int kernel_frame_readable(const void *at)
{
    // the system gives the end of the stack of a thread and its bytes, and the stack goes down from there
    const embed_address end = (embed_address)pthread_get_stackaddr_np(pthread_self());
    const embed_address bytes = (embed_address)pthread_get_stacksize_np(pthread_self());
    const embed_address place = (embed_address)at;
    return (place < end) && ((end - place) >= EMBED_SIZEOF(void *)) && ((end - place) <= bytes);
}

int kernel_thread_started(KernelThread **thread, void (*run)(void *context), void *context, embed_word stack_bytes,
                          int detached)
{
    // the record lives in pages of its own, as on Linux, and goes back at the join or as a detached thread ends
    KernelThread *const record =
        (KernelThread *)kernel_mmap(EMBED_NULL, EMBED_SIZEOF(KernelThread), KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                                    KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
    if (record == KERNEL_MAP_FAILED)
    {
        return -1;
    }
    record->run = run;
    record->context = context;
    record->detached = detached;
    MacosAttributes attributes;
    int answer = pthread_attr_init(&attributes);
    const embed_word page = (embed_word)getpagesize();
    // Explicit cast takes the page size, which getpagesize answers positive
    const embed_word stack = (stack_bytes + page - 1u) & ~(page - 1u);
    answer = (answer == 0) ? pthread_attr_setstacksize(&attributes, stack) : answer;
    answer =
        ((answer == 0) && (detached != 0)) ? pthread_attr_setdetachstate(&attributes, MACOS_THREAD_DETACHED) : answer;
    // A detached thread can end and give its record back before the create returns. Its handle goes to a word of the
    // call's own. A joined thread keeps its record until the join, and the handle goes there after the create
    MacosHandle handle;
    answer = (answer == 0) ? pthread_create(&handle, &attributes, macos_thread_began, record) : answer;
    (void)pthread_attr_destroy(&attributes);
    if (answer != 0)
    {
        (void)kernel_munmap(record, EMBED_SIZEOF(KernelThread));
        kernel_error_set(answer);
        return -1;
    }
    if (detached == 0)
    {
        record->handle = handle;
    }
    *thread = record;
    return 0;
}

void kernel_thread_joined(KernelThread *thread)
{
    (void)pthread_join(thread->handle, EMBED_NULL);
    (void)kernel_munmap(thread, EMBED_SIZEOF(KernelThread));
}

long kernel_thread_id(void)
{
    embed_u64 number = 0u;
    (void)pthread_threadid_np(EMBED_NULL, &number);
    // Explicit cast takes the number of the thread, which the system keeps below 2^63
    return (long)number;
}

// ---- the module ----

embed_word kernel_program_path(char *path, embed_word capacity)
{
    // a capacity is far below what an embed_u32 counts
    embed_u32 size = (embed_u32)capacity;
    if (_NSGetExecutablePath(path, &size) != 0)
    {
        return 0u;
    }
    return cellul.len(&(CatenaFinitaCfg){.src = path, .cap = capacity});
}

embed_word kernel_module_path(const void *address, char *path, embed_word capacity, embed_u64 *base)
{
    MacosImage found;
    if ((dladdr(address, &found) == 0) || (found.path == EMBED_NULL))
    {
        return 0u;
    }
    if (base != EMBED_NULL)
    {
        // Explicit cast reads the address of the image's first byte as a number
        *base = (embed_u64)(embed_address)found.base;
    }
    if (path == EMBED_NULL)
    {
        return 1u;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = found.path, .cap = capacity);
    if (length >= capacity)
    {
        return 0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = found.path, .bytes = length + 1u);
    return length;
}

embed_word kernel_page_bytes(void)
{
    // Explicit cast takes the page size, which getpagesize answers positive
    return (embed_word)getpagesize();
}

unsigned long kernel_hardware_caps(void)
{
    // macOS gives no bits of the features of the processor, and no SVE runs there
    return 0UL;
}

// ---- libraries ----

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

#endif
