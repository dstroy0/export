// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// library_calls.c: the calls of posix_kernel.h that a library of the system gives under the names of POSIX, with the
// same arguments and the same answer. They are libSystem on macOS and libkernel on PlayStation 4 and 5. This file
// declares each name itself, as it includes no header of the system. The calls that the two systems make in ways of
// their own are in macos/macos_calls.c and playstation/playstation_calls.c
#include "posix_kernel.h"

#if defined(__APPLE__) || defined(KERNEL_PLAYSTATION)

extern int close(int descriptor);
extern kernel_ssize read(int descriptor, void *bytes, embed_word count);
extern kernel_ssize write(int descriptor, const void *bytes, embed_word count);
extern kernel_ssize pread(int descriptor, void *bytes, embed_word count, embed_i64 at);
extern kernel_ssize pwrite(int descriptor, const void *bytes, embed_word count, embed_i64 at);
extern embed_i64 lseek(int descriptor, embed_i64 offset, int whence);
extern int ioctl(int descriptor, unsigned long request, ...);
extern int ftruncate(int descriptor, embed_i64 length);
extern int flock(int descriptor, int operation);
extern int unlink(const char *path);
extern int shm_unlink(const char *name);
extern int rmdir(const char *path);
extern int rename(const char *from, const char *to);
extern int chdir(const char *path);
extern void *mmap(void *address, embed_word bytes, int protection, int flags, int descriptor, embed_i64 offset);
extern int munmap(void *address, embed_word bytes);
extern int mprotect(const void *address, embed_word bytes, int protection);
extern int madvise(void *address, embed_word bytes, int advice);
extern int getpid(void);
extern embed_u32 getuid(void);
extern int kill(int process, int signal);
extern int listen(int descriptor, int backlog);
extern kernel_ssize recv(int descriptor, void *bytes, embed_word count, int flags);
extern int shutdown(int descriptor, int how);
extern int setsockopt(int descriptor, int level, int name, const void *value, embed_u32 length);
extern int getsockopt(int descriptor, int level, int name, void *value, embed_u32 *length);
extern int sched_yield(void);

// 1 where a signal broke the call with the answer `answer` before it did its work, and the call runs again
static int library_broken(kernel_ssize answer)
{
    return (answer < 0) && (kernel_error_last() == KERNEL_EINTR);
}

int kernel_close(int descriptor)
{
    return close(descriptor);
}

kernel_ssize kernel_read(int descriptor, void *bytes, embed_word count)
{
    kernel_ssize answer = read(descriptor, bytes, count);
    while (library_broken(answer))
    {
        answer = read(descriptor, bytes, count);
    }
    return answer;
}

kernel_ssize kernel_write(int descriptor, const void *bytes, embed_word count)
{
    kernel_ssize answer = write(descriptor, bytes, count);
    while (library_broken(answer))
    {
        answer = write(descriptor, bytes, count);
    }
    return answer;
}

kernel_ssize kernel_pread(int descriptor, void *bytes, embed_word count, kernel_offset at)
{
    kernel_ssize answer = pread(descriptor, bytes, count, at);
    while (library_broken(answer))
    {
        answer = pread(descriptor, bytes, count, at);
    }
    return answer;
}

kernel_ssize kernel_pwrite(int descriptor, const void *bytes, embed_word count, kernel_offset at)
{
    kernel_ssize answer = pwrite(descriptor, bytes, count, at);
    while (library_broken(answer))
    {
        answer = pwrite(descriptor, bytes, count, at);
    }
    return answer;
}

kernel_offset kernel_lseek(int descriptor, kernel_offset offset, int whence)
{
    return lseek(descriptor, offset, whence);
}

int kernel_ioctl(int descriptor, unsigned long request, void *argument)
{
    return ioctl(descriptor, request, argument);
}

int kernel_ftruncate(int descriptor, kernel_offset length)
{
    return ftruncate(descriptor, length);
}

int kernel_flock(int descriptor, int operation)
{
    return flock(descriptor, operation);
}

int kernel_unlink(const char *path)
{
    return unlink(path);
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

int kernel_chdir(const char *path)
{
    return chdir(path);
}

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

int kernel_listen(int socket, int backlog)
{
    return listen(socket, backlog);
}

kernel_ssize kernel_recv(int socket, void *bytes, embed_word count, int flags)
{
    kernel_ssize answer = recv(socket, bytes, count, flags);
    while (library_broken(answer))
    {
        answer = recv(socket, bytes, count, flags);
    }
    return answer;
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

void kernel_yield(void)
{
    (void)sched_yield();
}

#endif
