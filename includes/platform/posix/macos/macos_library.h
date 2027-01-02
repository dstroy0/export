// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_library.h: the names of libSystem that the files of macOS and of iOS call, with their records and their
// constants. This header declares each one itself, and the files include no header of Apple. Thus each source compiles
// for iOS on any machine. Apple gives a stable interface at these names, and not at the system calls under them.
//
// The suite test_macos_library.c compares each record and each constant with the headers of Apple, on a machine that
// has them. It sets MACOS_RECORDS_ALONE, which leaves out the calls, as the headers of Apple declare them too
#ifndef MACOS_LIBRARY_H
#define MACOS_LIBRARY_H

#if defined(__APPLE__)
#include "../posix_kernel.h"

// the facts of a file, as stat lays them
typedef struct
{
    embed_i32 device;
    embed_u16 mode;
    embed_u16 links;
    embed_u64 number;
    embed_u32 user;
    embed_u32 group;
    embed_i32 special;
    embed_i32 between;
    KernelTime read;
    KernelTime written;
    KernelTime changed;
    KernelTime made;
    embed_i64 bytes;
    embed_i64 blocks;
    embed_i32 block_bytes;
    embed_u32 flags;
    embed_u32 generation;
    embed_i32 spare;
    embed_i64 spares[2];
} MacosFacts;

// one entry of a folder, as dirent lays it
typedef struct
{
    embed_u64 number;
    embed_u64 place;
    embed_u16 bytes;
    embed_u16 name_bytes;
    embed_u8 kind;
    char name[1024];
} MacosEntry;

// what a signal does, as sigaction lays it
typedef struct
{
    KernelHandler handler;
    embed_u32 mask;
    int flags;
} MacosSignal;

// a message of a socket, as msghdr lays it, and the head of one part of its control, as cmsghdr lays it
typedef struct
{
    void *name;
    embed_u32 name_bytes;
    KernelPiece *pieces;
    int piece_count;
    void *control;
    embed_u32 control_bytes;
    int flags;
} MacosMessage;
typedef struct
{
    embed_u32 bytes;
    int level;
    int kind;
} MacosControl;

// the image that holds an address, as Dl_info lays it
typedef struct
{
    const char *path;
    void *base;
    const char *symbol;
    void *symbol_at;
} MacosImage;

// The attributes of a thread, as pthread_attr_t lays them. A handle of a thread is a pointer to a record of libSystem
typedef struct
{
    long mark;
    char rest[56];
} MacosAttributes;
typedef struct MacosThread *MacosHandle;

// a time that the system keeps in seconds and microseconds, as timeval lays it
typedef struct
{
    embed_i64 seconds;
    embed_i32 microseconds;
} MacosSpan;

// the facts of a process that sysctl gives, as kinfo_proc lays them: its start, and its state
typedef struct
{
    MacosSpan started;
    unsigned char between[20];
    char state;
    unsigned char rest[611];
} MacosProcess;

// an address that the system found for a name, as addrinfo lays it
typedef struct MacosAddress MacosAddress;
struct MacosAddress
{
    int flags;
    int family;
    int kind;
    int protocol;
    embed_u32 bytes;
    char *name;
    void *address;
    MacosAddress *next;
};

// The commands of fcntl that macOS alone has: no cache for the reads of a descriptor, and a write through to the disk
#define MACOS_F_NOCACHE 48
#define MACOS_F_FULLFSYNC 51
// the words of msync: the call waits for the writes, and the pages go out of the cache
#define MACOS_SYNC_WAITS 0x0010
#define MACOS_SYNC_DROPS 0x0002
// the flag of a signal that runs a call again which the signal broke
#define MACOS_SIGNAL_RESTARTS 0x0002
// the name of the count of the processors that run, and the state of a thread that no call waits for
#define MACOS_PROCESSORS 58
#define MACOS_THREAD_DETACHED 2
// the requests of the size of a terminal, and of the bytes that wait in a descriptor
#define MACOS_WINDOW_SET 0x80087467UL
#define MACOS_BYTES_READY 0x4004667FUL
// the names of the facts of one process in sysctl, and the state of a process that ended and that no wait took
#define MACOS_CTL_KERNEL 1
#define MACOS_KERNEL_PROCESS 14
#define MACOS_PROCESS_BY_ID 1
#define MACOS_PROCESS_ENDED 5
// the level of the options of a local socket, and the option that gives the process at its far end
#define MACOS_SOL_LOCAL 0
#define MACOS_PEER_PROCESS 2
// the qualities of service of a thread: for work that the reader does not see, and for work that goes on beside them
#define MACOS_QUALITY_BACKGROUND 0x09u
#define MACOS_QUALITY_UTILITY 0x11u

#if !defined(MACOS_RECORDS_ALONE)
// The Intel form of macOS keeps two forms of the facts of a file and of an entry of a folder. The name with this end
// gives the one with a number of 64 bits. Every other system of Apple has that form alone
#if defined(__x86_64__) && !defined(KERNEL_IOS)
#define MACOS_NUMBER_64(name_) __asm("_" name_ "$INODE64")
#else
#define MACOS_NUMBER_64(name_)
#endif

extern int *__error(void);
extern int open(const char *path, int flags, ...);
extern int openat(int folder, const char *path, int flags, ...);
extern int fcntl(int descriptor, int command, ...);
extern int ioctl(int descriptor, unsigned long request, ...);
extern int dup2(int descriptor, int target);
extern int pipe(int ends[2]);
extern int fstat(int descriptor, MacosFacts *facts) MACOS_NUMBER_64("fstat");
extern int stat(const char *path, MacosFacts *facts) MACOS_NUMBER_64("stat");
extern int lstat(const char *path, MacosFacts *facts) MACOS_NUMBER_64("lstat");
extern int isatty(int descriptor);
extern int mkdir(const char *path, embed_u16 mode);
extern int fsync(int descriptor);
extern int msync(void *address, embed_word bytes, int words);
extern int shm_open(const char *name, int flags, ...);
extern int link(const char *from, const char *to);
extern int symlink(const char *target, const char *path);
extern kernel_ssize readlink(const char *path, char *bytes, embed_word capacity);
extern int chmod(const char *path, embed_u16 mode);
extern int utimensat(int folder, const char *path, const KernelTime times[2], int flags);
extern char *getcwd(char *bytes, embed_word capacity);
extern void *fdopendir(int descriptor) MACOS_NUMBER_64("fdopendir");
extern MacosEntry *readdir(void *stream) MACOS_NUMBER_64("readdir");
extern int closedir(void *stream);
extern int clock_gettime(int clock, KernelTime *now);
extern int nanosleep(const KernelTime *span, KernelTime *left);
extern __attribute__((noreturn)) void _exit(int code);
extern int getpriority(int which, embed_u32 who);
extern int setpriority(int which, embed_u32 who, int priority);
extern long sysconf(int name);
extern int getpagesize(void);
extern int gethostname(char *name, embed_word capacity);
extern int sigaction(int number, const MacosSignal *asked, MacosSignal *before);
extern int socket(int family, int kind, int protocol);
extern int socketpair(int family, int kind, int protocol, int ends[2]);
extern int bind(int descriptor, const void *address, embed_u32 length);
extern int accept(int descriptor, void *address, embed_u32 *length);
extern int connect(int descriptor, const void *address, embed_u32 length);
extern kernel_ssize send(int descriptor, const void *bytes, embed_word count, int flags);
extern kernel_ssize sendmsg(int descriptor, const MacosMessage *message, int flags);
extern kernel_ssize recvmsg(int descriptor, MacosMessage *message, int flags);
extern int getsockname(int descriptor, void *address, embed_u32 *length);
extern int getpeereid(int descriptor, embed_u32 *user, embed_u32 *group);
extern int getaddrinfo(const char *host, const char *service, const MacosAddress *asked, MacosAddress **found);
extern void freeaddrinfo(MacosAddress *found);
extern int poll(KernelWait *waits, unsigned int count, int milliseconds);
extern int sysctl(int *names, unsigned int count, void *before, embed_word *bytes, void *set, embed_word set_bytes);
extern int sysctlbyname(const char *name, void *before, embed_word *bytes, void *set, embed_word set_bytes);
extern int pthread_create(MacosHandle *handle, const MacosAttributes *attributes, void *(*run)(void *), void *context);
extern int pthread_join(MacosHandle handle, void **answer);
extern MacosHandle pthread_self(void);
extern int pthread_threadid_np(MacosHandle handle, embed_u64 *number);
extern void *pthread_get_stackaddr_np(MacosHandle handle);
extern embed_word pthread_get_stacksize_np(MacosHandle handle);
extern int pthread_attr_init(MacosAttributes *attributes);
extern int pthread_attr_destroy(MacosAttributes *attributes);
extern int pthread_attr_setstacksize(MacosAttributes *attributes, embed_word bytes);
extern int pthread_attr_setdetachstate(MacosAttributes *attributes, int state);
extern int pthread_set_qos_class_self_np(unsigned int quality, int below);
extern int dladdr(const void *address, MacosImage *image);
extern int _NSGetExecutablePath(char *path, embed_u32 *bytes);

#if defined(KERNEL_IOS)
// The wait on an address that Apple makes public, from iOS 17.4 on. A wait compares `bytes` bytes at the address with
// the value. It answers -1 with the error where it did not sleep to a wake. A limit is in nanoseconds and is not 0
#define MACOS_ADDRESS_PRIVATE 0u
#define MACOS_ADDRESS_CLOCK 32u
extern int os_sync_wait_on_address(void *address, embed_u64 value, embed_word bytes, embed_u32 flags);
extern int os_sync_wait_on_address_with_timeout(void *address, embed_u64 value, embed_word bytes, embed_u32 flags,
                                                embed_u32 clock, embed_u64 nanoseconds);
extern int os_sync_wake_by_address_any(void *address, embed_word bytes, embed_u32 flags);
extern int os_sync_wake_by_address_all(void *address, embed_word bytes, embed_u32 flags);
#else
// The address wait and wake of macOS. The operation is compare and wait on 32 or 64 bits, and a wake goes to one
// sleeper or to every one. The limit is in microseconds, and 0 is no end. With MACOS_ULOCK_NO_ERRNO the answer is the
// error
#define MACOS_ULOCK_COMPARE_AND_WAIT 1u
#define MACOS_ULOCK_COMPARE_AND_WAIT64 5u
#define MACOS_ULOCK_WAKE_ALL 0x00000100u
#define MACOS_ULOCK_NO_ERRNO 0x01000000u
extern int __ulock_wait(embed_u32 operation, void *address, embed_u64 value, embed_u32 microseconds);
extern int __ulock_wake(embed_u32 operation, void *address, embed_u64 wake_value);

// the calls that iOS gives no program: another program, a terminal of its own, and a socket that launchd made
extern int fork(void);
extern int execve(const char *path, char *const words[], char *const environment[]);
extern int waitpid(int process, int *status, int options);
extern int waitid(int which, embed_u32 id, KernelChild *child, int options);
extern int setpgid(int process, int group);
extern int setsid(void);
extern int openpty(int *control, int *terminal, char *name, void *modes, const KernelWindow *size);
extern int login_tty(int terminal);
extern int launch_activate_socket(const char *name, int **descriptors, embed_word *count);
extern void free(void *memory);
#endif
#endif
#endif

#endif
