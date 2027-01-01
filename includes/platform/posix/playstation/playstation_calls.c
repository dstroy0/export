// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// playstation_calls.c: the calls of posix_kernel.h on PlayStation 4 and PlayStation 5. Their systems come from FreeBSD
// 9 and FreeBSD 11, and a program makes each call through libkernel, which has the names of POSIX. This file declares
// those names itself, as it includes no header of the system. The link of the program names libkernel.
//
// The records here are those of FreeBSD, the same in both versions.
//
// libkernel has no call that starts a program, links a
// file or gives the folder of the process. Each such call here refuses with its error, KERNEL_ENOSYS
#if defined(__ORBIS__) || defined(__PROSPERO__)
#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the facts of a file, as stat of FreeBSD 9 and 11 lays them
typedef struct
{
    embed_u32 device;
    embed_u32 number;
    embed_u16 mode;
    embed_u16 links;
    embed_u32 user;
    embed_u32 group;
    embed_u32 special;
    KernelTime read;
    KernelTime written;
    KernelTime changed;
    embed_i64 bytes;
    embed_i64 blocks;
    embed_i32 block_bytes;
    embed_u32 flags;
    embed_u32 generation;
    embed_i32 spare;
    KernelTime made;
} PlaystationFacts;
EMBED_STATIC_ASSERT(EMBED_SIZEOF(PlaystationFacts) == 120u, "stat of FreeBSD 9 and 11 has 120 bytes");

// the head of one entry of a folder, as dirent of FreeBSD 9 and 11 lays it. Its name comes after it, terminated
typedef struct
{
    embed_u32 number;
    embed_u16 bytes;
    embed_u8 kind;
    embed_u8 name_bytes;
} PlaystationEntry;

// what a signal does, as sigaction lays it, and the flag that runs a call again which the signal broke
typedef struct
{
    KernelHandler handler;
    int flags;
    embed_u32 mask[4];
} PlaystationSignal;
#define PLAYSTATION_SIGNAL_RESTARTS 0x0002

// the operations of a wait on a word of one process and of its wake, and every sleeper as the count of a wake
#define PLAYSTATION_WORD_WAIT 15
#define PLAYSTATION_WORD_WAKE 16
#define PLAYSTATION_WAKE_ALL 0x7FFFFFFFUL

// the name of the count of the processors that run, and the two states of a thread of libkernel
#define PLAYSTATION_PROCESSORS 58
#define PLAYSTATION_THREAD_DETACHED 1

// the request of the bytes that wait in a descriptor
#define PLAYSTATION_BYTES_READY 0x4004667FUL

// a thread of libkernel and its attributes, each a pointer to a record that libkernel keeps
typedef struct PlaystationThread *PlaystationHandle;
typedef struct PlaystationAttributes *PlaystationAttribute;

// ---- the names of libkernel ----
extern int *__error(void);
extern int open(const char *path, int flags, ...);
extern int close(int descriptor);
extern kernel_ssize read(int descriptor, void *bytes, embed_word count);
extern kernel_ssize write(int descriptor, const void *bytes, embed_word count);
extern kernel_ssize pread(int descriptor, void *bytes, embed_word count, embed_i64 at);
extern kernel_ssize pwrite(int descriptor, const void *bytes, embed_word count, embed_i64 at);
extern embed_i64 lseek(int descriptor, embed_i64 offset, int whence);
extern int fcntl(int descriptor, int command, ...);
extern int ioctl(int descriptor, unsigned long request, ...);
extern int dup(int descriptor);
extern int dup2(int descriptor, int target);
extern int pipe(int ends[2]);
extern int ftruncate(int descriptor, embed_i64 length);
extern int flock(int descriptor, int operation);
extern int fstat(int descriptor, PlaystationFacts *facts);
extern int stat(const char *path, PlaystationFacts *facts);
extern int lstat(const char *path, PlaystationFacts *facts);
extern int mkdir(const char *path, embed_u16 mode);
extern int unlink(const char *path);
extern int fsync(int descriptor);
extern int shm_open(const char *name, int flags, embed_u16 mode);
extern int shm_unlink(const char *name);
extern int rmdir(const char *path);
extern int rename(const char *from, const char *to);
extern int chmod(const char *path, embed_u16 mode);
extern int utimes(const char *path, const KernelSpan times[2]);
extern int chdir(const char *path);
extern int getdents(int descriptor, char *bytes, int count);
extern void *mmap(void *address, embed_word bytes, int protection, int flags, int descriptor, embed_i64 offset);
extern int munmap(void *address, embed_word bytes);
extern int mprotect(const void *address, embed_word bytes, int protection);
extern int madvise(void *address, embed_word bytes, int advice);
extern int clock_gettime(int clock, KernelTime *now);
extern int nanosleep(const KernelTime *span, KernelTime *left);
extern int getpid(void);
extern embed_u32 getuid(void);
extern int kill(int process, int signal);
extern __attribute__((noreturn)) void _exit(int code);
extern int getpriority(int which, int who);
extern int setpriority(int which, int who, int priority);
extern long sysconf(int name);
extern int sigaction(int number, const PlaystationSignal *asked, PlaystationSignal *before);
extern int socket(int family, int kind, int protocol);
extern int socketpair(int family, int kind, int protocol, int ends[2]);
extern int bind(int descriptor, const void *address, embed_u32 length);
extern int listen(int descriptor, int backlog);
extern int accept(int descriptor, void *address, embed_u32 *length);
extern int connect(int descriptor, const void *address, embed_u32 length);
extern kernel_ssize send(int descriptor, const void *bytes, embed_word count, int flags);
extern kernel_ssize recv(int descriptor, void *bytes, embed_word count, int flags);
extern int shutdown(int descriptor, int how);
extern int setsockopt(int descriptor, int level, int name, const void *value, embed_u32 length);
extern int getsockopt(int descriptor, int level, int name, void *value, embed_u32 *length);
extern int getsockname(int descriptor, void *address, embed_u32 *length);
extern int poll(KernelWait *waits, unsigned int count, int milliseconds);
extern int _umtx_op(void *word, int operation, unsigned long value, void *one, void *two);
extern int pthread_create(PlaystationHandle *handle, const PlaystationAttribute *attributes, void *(*run)(void *),
                          void *context);
extern int pthread_join(PlaystationHandle handle, void **answer);
extern PlaystationHandle pthread_self(void);
extern int pthread_attr_init(PlaystationAttribute *attributes);
extern int pthread_attr_destroy(PlaystationAttribute *attributes);
extern int pthread_attr_setstacksize(PlaystationAttribute *attributes, embed_word bytes);
extern int pthread_attr_setdetachstate(PlaystationAttribute *attributes, int state);
extern int pthread_attr_get_np(PlaystationHandle handle, PlaystationAttribute *attributes);
extern int pthread_attr_getstack(const PlaystationAttribute *attributes, void **least, embed_word *bytes);
extern int sched_yield(void);
extern int getpagesize(void);

// a call that the system does not give a program
static int playstation_refused(void)
{
    *__error() = KERNEL_ENOSYS;
    return -1;
}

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

int kernel_open(const char *path, int flags, kernel_mode mode)
{
    return open(path, flags | KERNEL_O_CLOEXEC, (int)mode);
}

int kernel_openat(int folder, const char *path, int flags, kernel_mode mode)
{
    // a path from the folder of the process, and a whole path, need no folder of their own
    return ((folder == KERNEL_AT_FDCWD) || (path[0] == '/')) ? kernel_open(path, flags, mode) : playstation_refused();
}

int kernel_close(int descriptor)
{
    return close(descriptor);
}

kernel_ssize kernel_read(int descriptor, void *bytes, embed_word count)
{
    return read(descriptor, bytes, count);
}

kernel_ssize kernel_write(int descriptor, const void *bytes, embed_word count)
{
    return write(descriptor, bytes, count);
}

kernel_ssize kernel_pread(int descriptor, void *bytes, embed_word count, kernel_offset at)
{
    return pread(descriptor, bytes, count, at);
}

kernel_ssize kernel_pwrite(int descriptor, const void *bytes, embed_word count, kernel_offset at)
{
    return pwrite(descriptor, bytes, count, at);
}

kernel_offset kernel_lseek(int descriptor, kernel_offset offset, int whence)
{
    return lseek(descriptor, offset, whence);
}

int kernel_fcntl(int descriptor, int command, long argument)
{
    return fcntl(descriptor, command, argument);
}

int kernel_ioctl(int descriptor, unsigned long request, void *argument)
{
    return ioctl(descriptor, request, argument);
}

// the descriptor `made` marked to close at an exec. FreeBSD 9 has no flag for it in the calls that make one
static int playstation_marked(int made)
{
    if (made >= 0)
    {
        (void)fcntl(made, KERNEL_F_SETFD, (long)KERNEL_FD_CLOEXEC);
    }
    return made;
}

int kernel_dup(int descriptor)
{
    return playstation_marked(dup(descriptor));
}

int kernel_dup2(int descriptor, int target)
{
    // dup2 leaves a descriptor that it gives to itself as it is, with its mark
    if (descriptor == target)
    {
        return (fcntl(descriptor, KERNEL_F_SETFD, 0L) < 0) ? -1 : target;
    }
    return dup2(descriptor, target);
}

int kernel_pipe2(int ends[2], int flags)
{
    if (pipe(ends) != 0)
    {
        return -1;
    }
    for (unsigned int end = 0u; end < 2u; end += 1u)
    {
        if ((flags & KERNEL_O_CLOEXEC) != 0)
        {
            (void)playstation_marked(ends[end]);
        }
        if ((flags & KERNEL_O_NONBLOCK) != 0)
        {
            (void)fcntl(ends[end], KERNEL_F_SETFL, (long)KERNEL_O_NONBLOCK);
        }
    }
    return 0;
}

int kernel_ftruncate(int descriptor, kernel_offset length)
{
    return ftruncate(descriptor, length);
}

int kernel_flock(int descriptor, int operation)
{
    return flock(descriptor, operation);
}

int kernel_fadvise(int descriptor, kernel_offset at, kernel_offset length, int advice)
{
    // the advice is a hint, and libkernel has no call for it
    (void)descriptor;
    (void)at;
    (void)length;
    (void)advice;
    return playstation_refused();
}

// the facts of a file that the platform reads, where the call `answer` gave them: 0, or its -1
static int playstation_facts(int answer, const PlaystationFacts *found, KernelFacts *facts)
{
    if (answer != 0)
    {
        return -1;
    }
    facts->st_mode = found->mode;
    facts->st_uid = found->user;
    facts->st_size = found->bytes;
    facts->st_dev = found->device;
    facts->st_ino = found->number;
    facts->st_atim = found->read;
    facts->st_mtim = found->written;
    return 0;
}

int kernel_fstat(int descriptor, KernelFacts *facts)
{
    PlaystationFacts found;
    return playstation_facts(fstat(descriptor, &found), &found, facts);
}

int kernel_stat(const char *path, KernelFacts *facts)
{
    PlaystationFacts found;
    return playstation_facts(stat(path, &found), &found, facts);
}

int kernel_lstat(const char *path, KernelFacts *facts)
{
    PlaystationFacts found;
    return playstation_facts(lstat(path, &found), &found, facts);
}

int kernel_isatty(int descriptor)
{
    // a program of a console has no terminal
    (void)descriptor;
    return 0;
}

// ---- paths ----

int kernel_mkdir(const char *path, kernel_mode mode)
{
    return mkdir(path, (embed_u16)mode);
}

int kernel_unlink(const char *path)
{
    return unlink(path);
}

int kernel_fsync(int descriptor)
{
    return fsync(descriptor);
}

int kernel_shm_open(const char *name, int flags, kernel_mode mode)
{
    return shm_open(name, flags, (embed_u16)mode);
}

int kernel_shm_unlink(const char *name)
{
    return shm_unlink(name);
}

int kernel_rmdir(const char *path)
{
    return rmdir(path);
}

int kernel_rename(const char *from, const char *to)
{
    return rename(from, to);
}

int kernel_link(const char *from, const char *to)
{
    (void)from;
    (void)to;
    return playstation_refused();
}

int kernel_symlink(const char *target, const char *path)
{
    (void)target;
    (void)path;
    return playstation_refused();
}

kernel_ssize kernel_readlink(const char *path, char *bytes, embed_word capacity)
{
    (void)path;
    (void)bytes;
    (void)capacity;
    return playstation_refused();
}

int kernel_chmod(const char *path, kernel_mode mode)
{
    return chmod(path, (embed_u16)mode);
}

int kernel_utimensat(int folder, const char *path, const KernelTime times[2], int flags)
{
    // The one call for the times of a path takes both of them, and it follows a link. Where a time stays as it is, or
    // is the time now, the call reads it first
    KernelFacts facts;
    KernelTime now;
    KernelSpan spans[2];
    if (((folder != KERNEL_AT_FDCWD) && (path[0] != '/')) || (flags != 0))
    {
        return playstation_refused();
    }
    if ((kernel_stat(path, &facts) != 0) || (clock_gettime(KERNEL_CLOCK_REALTIME, &now) != 0))
    {
        return -1;
    }
    const KernelTime held[2] = {facts.st_atim, facts.st_mtim};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const long mark = times[at].tv_nsec;
        const KernelTime *const time =
            (mark == KERNEL_UTIME_OMIT) ? &held[at] : ((mark == KERNEL_UTIME_NOW) ? &now : &times[at]);
        spans[at].tv_sec = time->tv_sec;
        spans[at].tv_usec = time->tv_nsec / 1000L;
    }
    return utimes(path, spans);
}

char *kernel_getcwd(char *bytes, embed_word capacity)
{
    (void)bytes;
    (void)capacity;
    (void)playstation_refused();
    return EMBED_NULL;
}

int kernel_chdir(const char *path)
{
    return chdir(path);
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
    for (;;)
    {
        if (folder->at >= folder->held)
        {
            // Explicit cast gives the whole record of the entries to the read as its bytes
            const int got = getdents(folder->descriptor, (char *)folder->bytes, (int)EMBED_SIZEOF(folder->bytes));
            if (got <= 0)
            {
                return EMBED_NULL;
            }
            folder->at = 0u;
            folder->held = (embed_word)got;
        }
        PlaystationEntry head;
        const embed_word left = folder->held - folder->at;
        if (left < EMBED_SIZEOF(head))
        {
            return EMBED_NULL;
        }
        const unsigned char *const at = folder->bytes + folder->at;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &head, .src = at, .bytes = EMBED_SIZEOF(head));
        // an entry that says more than the read gave ends the list
        if ((head.bytes > left) || (head.bytes < (EMBED_SIZEOF(head) + head.name_bytes + 1u)))
        {
            return EMBED_NULL;
        }
        folder->at += head.bytes;
        // an entry with no number is one that the folder no longer has
        if ((head.number != 0u) && (head.name_bytes < EMBED_SIZEOF(folder->entry.d_name)))
        {
            folder->entry.d_type = head.kind;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder->entry.d_name, .src = at + EMBED_SIZEOF(head),
                       .bytes = head.name_bytes);
            folder->entry.d_name[head.name_bytes] = '\0';
            return &folder->entry;
        }
    }
}

void kernel_folder_closed(KernelFolder *folder)
{
    if (folder->descriptor >= 0)
    {
        (void)close(folder->descriptor);
    }
    folder->descriptor = -1;
}

// ---- memory ----

void *kernel_mmap(void *address, embed_word bytes, int protection, int flags, int descriptor, kernel_offset offset)
{
    return mmap(address, bytes, protection, flags, descriptor, offset);
}

int kernel_munmap(void *address, embed_word bytes)
{
    return munmap(address, bytes);
}

int kernel_mprotect(void *address, embed_word bytes, int protection)
{
    return mprotect(address, bytes, protection);
}

int kernel_madvise(void *address, embed_word bytes, int advice)
{
    return madvise(address, bytes, advice);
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

kernel_pid kernel_getpid(void)
{
    return getpid();
}

unsigned int kernel_getuid(void)
{
    return getuid();
}

int kernel_kill(kernel_pid process, int signal)
{
    return kill(process, signal);
}

void kernel_exit(int code)
{
    _exit(code);
}

kernel_pid kernel_fork(void)
{
    return playstation_refused();
}

int kernel_execve(const char *path, char *const words[], char *const environment[])
{
    (void)path;
    (void)words;
    (void)environment;
    return playstation_refused();
}

kernel_pid kernel_waitpid(kernel_pid process, int *status, int options)
{
    (void)process;
    (void)status;
    (void)options;
    return playstation_refused();
}

int kernel_waitid(int which, kernel_id id, KernelChild *child, int options)
{
    (void)which;
    (void)id;
    (void)child;
    (void)options;
    return playstation_refused();
}

int kernel_setpgid(kernel_pid process, kernel_pid group)
{
    (void)process;
    (void)group;
    return playstation_refused();
}

kernel_pid kernel_setsid(void)
{
    return playstation_refused();
}

int kernel_getpriority(int which, unsigned int who)
{
    // getpriority answers -1 as a priority too: the call clears the error first, and the caller reads it
    *__error() = 0;
    return getpriority(which, (int)who);
}

int kernel_setpriority(int which, unsigned int who, int priority)
{
    return setpriority(which, (int)who, priority);
}

unsigned int kernel_processors(void)
{
    const long count = sysconf(PLAYSTATION_PROCESSORS);
    return (count > 0L) ? (unsigned int)count : 1u;
}

int kernel_gethostname(char *name, embed_word capacity)
{
    (void)name;
    (void)capacity;
    return playstation_refused();
}

// ---- signals ----

KernelHandler kernel_signal(int number, KernelHandler handler)
{
    const PlaystationSignal asked = {handler, PLAYSTATION_SIGNAL_RESTARTS, {0u, 0u, 0u, 0u}};
    PlaystationSignal before;
    return (sigaction(number, &asked, &before) == 0) ? before.handler : KERNEL_SIG_DFL;
}

// ---- sockets ----

// the socket `made` marked, and a write through it to an end that the peer closed fails with no signal
static int playstation_socket_marked(int made)
{
    const int on = 1;
    if (made >= 0)
    {
        (void)setsockopt(made, KERNEL_SOL_SOCKET, KERNEL_SO_NOSIGPIPE, &on, (embed_u32)EMBED_SIZEOF(on));
    }
    return playstation_marked(made);
}

int kernel_socket(int family, int kind, int protocol)
{
    return playstation_socket_marked(socket(family, kind, protocol));
}

int kernel_socketpair(int family, int kind, int protocol, int ends[2])
{
    return socketpair(family, kind, protocol, ends);
}

int kernel_bind(int socket, const void *address, kernel_socklen length)
{
    return bind(socket, address, length);
}

int kernel_listen(int socket, int backlog)
{
    return listen(socket, backlog);
}

int kernel_accept(int socket, void *address, kernel_socklen *length)
{
    return playstation_socket_marked(accept(socket, address, length));
}

int kernel_connect(int socket, const void *address, kernel_socklen length)
{
    return connect(socket, address, length);
}

kernel_ssize kernel_send(int socket, const void *bytes, embed_word count, int flags)
{
    return send(socket, bytes, count, flags | KERNEL_MSG_NOSIGNAL);
}

kernel_ssize kernel_recv(int socket, void *bytes, embed_word count, int flags)
{
    return recv(socket, bytes, count, flags);
}

int kernel_shutdown(int socket, int how)
{
    return shutdown(socket, how);
}

int kernel_setsockopt(int socket, int level, int name, const void *value, kernel_socklen length)
{
    return setsockopt(socket, level, name, value, length);
}

int kernel_getsockopt(int socket, int level, int name, void *value, kernel_socklen *length)
{
    return getsockopt(socket, level, name, value, length);
}

int kernel_getsockname(int socket, void *address, kernel_socklen *length)
{
    return getsockname(socket, address, length);
}

kernel_ssize kernel_send_descriptors(int socket, const void *bytes, embed_word count, const int *descriptors,
                                     unsigned int descriptor_count, int flags)
{
    // a program of a console starts no other, and it has none to give a descriptor to
    (void)descriptors;
    return (descriptor_count == 0u) ? kernel_send(socket, bytes, count, flags) : playstation_refused();
}

kernel_ssize kernel_receive_descriptors(int socket, void *bytes, embed_word count, int *descriptors,
                                        unsigned int capacity, unsigned int *received)
{
    (void)descriptors;
    (void)capacity;
    *received = 0u;
    return recv(socket, bytes, count, 0);
}

// ---- waits ----

int kernel_poll(KernelWait *waits, unsigned int count, int milliseconds)
{
    return poll(waits, count, milliseconds);
}

// ---- terminals ----

int kernel_openpty(int *control, int *terminal, const KernelWindow *size)
{
    (void)control;
    (void)terminal;
    (void)size;
    return playstation_refused();
}

int kernel_login_tty(int terminal)
{
    (void)terminal;
    return playstation_refused();
}

int kernel_window_set(int descriptor, const KernelWindow *size)
{
    (void)descriptor;
    (void)size;
    return playstation_refused();
}

int kernel_bytes_ready(int descriptor, int *count)
{
    return ioctl(descriptor, PLAYSTATION_BYTES_READY, count);
}

// ---- threads ----

int kernel_word_wait(volatile embed_u32 *word, embed_u32 expected, long long nanoseconds)
{
    KernelTime span = {nanoseconds / 1000000000LL, (long)(nanoseconds % 1000000000LL)};
    // Explicit cast takes the address of the word, which the wait only reads
    return _umtx_op((void *)(embed_address)word, PLAYSTATION_WORD_WAIT, expected, EMBED_NULL,
                    (nanoseconds < 0LL) ? EMBED_NULL : &span);
}

void kernel_word_wake(volatile embed_u32 *word, unsigned int count)
{
    (void)_umtx_op((void *)(embed_address)word, PLAYSTATION_WORD_WAKE, (count > 1u) ? PLAYSTATION_WAKE_ALL : 1UL,
                   EMBED_NULL, EMBED_NULL);
}

// a thread of libkernel, its work and its context
struct KernelThread
{
    PlaystationHandle handle;
    void (*run)(void *context);
    void *context;
    int detached;
};

// the start of each thread: its work, then its record given back where it runs detached, as no join comes for it
static void *playstation_thread_began(void *argument)
{
    // Explicit cast reads the argument as the record of the thread
    KernelThread *const thread = (KernelThread *)argument;
    thread->run(thread->context);
    if (thread->detached != 0)
    {
        (void)munmap(thread, EMBED_SIZEOF(KernelThread));
    }
    return EMBED_NULL;
}

int kernel_thread_started(KernelThread **thread, void (*run)(void *context), void *context, embed_word stack_bytes,
                          int detached)
{
    // the record has pages of its own, and it goes back at the join or as a detached thread ends
    KernelThread *const record =
        (KernelThread *)mmap(EMBED_NULL, EMBED_SIZEOF(KernelThread), KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                             KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
    if (record == KERNEL_MAP_FAILED)
    {
        return -1;
    }
    record->run = run;
    record->context = context;
    record->detached = detached;
    PlaystationAttribute attributes;
    int answer = pthread_attr_init(&attributes);
    if (answer == 0)
    {
        const embed_word page = (embed_word)getpagesize();
        answer = pthread_attr_setstacksize(&attributes, (stack_bytes + page - 1u) & ~(page - 1u));
        answer = ((answer == 0) && (detached != 0))
                     ? pthread_attr_setdetachstate(&attributes, PLAYSTATION_THREAD_DETACHED)
                     : answer;
        // a detached thread can give its record back before the create returns, and its handle thus goes elsewhere
        PlaystationHandle handle = EMBED_NULL;
        answer = (answer == 0) ? pthread_create(&handle, &attributes, playstation_thread_began, record) : answer;
        (void)pthread_attr_destroy(&attributes);
        if ((answer == 0) && (detached == 0))
        {
            record->handle = handle;
        }
    }
    if (answer != 0)
    {
        (void)munmap(record, EMBED_SIZEOF(KernelThread));
        *__error() = answer;
        return -1;
    }
    *thread = record;
    return 0;
}

void kernel_thread_joined(KernelThread *thread)
{
    (void)pthread_join(thread->handle, EMBED_NULL);
    (void)munmap(thread, EMBED_SIZEOF(KernelThread));
}

long kernel_thread_id(void)
{
    // the record of a live thread has an address of its own
    return (long)(embed_address)pthread_self();
}

void kernel_yield(void)
{
    (void)sched_yield();
}

int kernel_frame_readable(const void *at)
{
    void *least = EMBED_NULL;
    embed_word bytes = 0u;
    PlaystationAttribute attributes;
    if (pthread_attr_init(&attributes) != 0)
    {
        return 0;
    }
    const int found = (pthread_attr_get_np(pthread_self(), &attributes) == 0) &&
                      (pthread_attr_getstack(&attributes, &least, &bytes) == 0);
    (void)pthread_attr_destroy(&attributes);
    const embed_address from = (embed_address)least;
    const embed_address place = (embed_address)at;
    return found && (place >= from) && (bytes >= EMBED_SIZEOF(void *)) &&
           ((place - from) <= (bytes - EMBED_SIZEOF(void *)));
}

// ---- the module ----

embed_word kernel_program_path(char *path, embed_word capacity)
{
    // the system mounts the folder of each program at one place, and it starts one file there
    static const char s_program[] = "/app0/eboot.bin";
    if (capacity < EMBED_SIZEOF(s_program))
    {
        return 0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = s_program, .bytes = EMBED_SIZEOF(s_program));
    return EMBED_SIZEOF(s_program) - 1u;
}

embed_word kernel_module_path(const void *address, char *path, embed_word capacity, embed_u64 *base)
{
    (void)address;
    (void)path;
    (void)capacity;
    (void)base;
    return 0u;
}

embed_word kernel_page_bytes(void)
{
    return (embed_word)getpagesize();
}

unsigned long kernel_hardware_caps(void)
{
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
