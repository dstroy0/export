// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// console_calls.c: the calls of posix_kernel.h that a system with one program of a maker does not give it. Such a
// program starts no other one and has no terminal, on iOS as on a console. A console also links no file and opens no
// library. Each such call refuses with KERNEL_ENOSYS
#include "posix_kernel.h"

#if defined(KERNEL_ALONE)

int kernel_refused(void)
{
    kernel_error_set(KERNEL_ENOSYS);
    return -1;
}

kernel_pid kernel_setsid(void)
{
    return kernel_refused();
}

int kernel_setpgid(kernel_pid process, kernel_pid group)
{
    (void)process;
    (void)group;
    return kernel_refused();
}

int kernel_waitid(int which, kernel_id id, KernelChild *child, int options)
{
    (void)which;
    (void)id;
    (void)child;
    (void)options;
    return kernel_refused();
}

kernel_pid kernel_waitpid(kernel_pid process, int *status, int options)
{
    (void)process;
    (void)status;
    (void)options;
    return kernel_refused();
}

int kernel_execve(const char *path, char *const words[], char *const environment[])
{
    (void)path;
    (void)words;
    (void)environment;
    return kernel_refused();
}

kernel_pid kernel_fork(void)
{
    return kernel_refused();
}

int kernel_window_set(int descriptor, const KernelWindow *size)
{
    (void)descriptor;
    (void)size;
    return kernel_refused();
}

int kernel_login_tty(int terminal)
{
    (void)terminal;
    return kernel_refused();
}

int kernel_openpty(int *control, int *terminal, const KernelWindow *size)
{
    (void)control;
    (void)terminal;
    (void)size;
    return kernel_refused();
}
#endif

#if defined(KERNEL_CONSOLE)

int kernel_isatty(int descriptor)
{
    // a program of a console has no terminal
    (void)descriptor;
    return 0;
}

kernel_ssize kernel_readlink(const char *path, char *bytes, embed_word capacity)
{
    (void)path;
    (void)bytes;
    (void)capacity;
    return kernel_refused();
}

int kernel_symlink(const char *target, const char *path)
{
    (void)target;
    (void)path;
    return kernel_refused();
}

int kernel_link(const char *from, const char *to)
{
    (void)from;
    (void)to;
    return kernel_refused();
}

int kernel_gethostname(char *name, embed_word capacity)
{
    (void)name;
    (void)capacity;
    return kernel_refused();
}

embed_word kernel_module_path(const void *address, char *path, embed_word capacity, embed_u64 *base)
{
    (void)address;
    (void)path;
    (void)capacity;
    (void)base;
    return 0u;
}

unsigned long kernel_hardware_caps(void)
{
    return 0UL;
}

void kernel_library_closed(void *library)
{
    (void)library;
}

void *kernel_library_symbol(void *library, const char *name)
{
    (void)library;
    (void)name;
    return EMBED_NULL;
}

void *kernel_library_opened(const char *name)
{
    (void)name;
    return EMBED_NULL;
}
#endif
