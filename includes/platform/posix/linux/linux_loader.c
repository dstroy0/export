// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_loader.c: the loader of the system and its threads, for a program whose link gives them. A program that calls a
// driver, such as libcuda.so.1, links the C library of the system for these calls alone. The C library then belongs to the
// driver, and the platform keeps its own calls of the kernel.
//
// Each name below is weak. A static program has none of them, and each is 0 there. It opens no library, and it makes its
// threads with the clone of the kernel. The link alone makes the choice, and both programs have the same objects.
//
// A program that exports the names of MMgr's string shim gives them to the libraries that it opens. The loader looks for
// a name in the program first
#if defined(__linux__)

#include "../posix_kernel.h"
#include "linux_runtime.h"

// the words of an attribute of a thread, which the C library keeps inside 64 bytes on each processor
#define LINUX_ATTRIBUTE_WORDS 8u
// the flag that binds each name of a library as it opens, and the state of a thread that no call waits for
#define LINUX_RTLD_NOW 2
#define LINUX_THREAD_DETACHED 1

extern __attribute__((weak)) void *dlopen(const char *name, int flags);
extern __attribute__((weak)) void *dlsym(void *library, const char *name);
extern __attribute__((weak)) int dlclose(void *library);
extern __attribute__((weak)) int pthread_create(unsigned long *thread, const embed_u64 *attribute,
                                                void *(*run)(void *context), void *context);
extern __attribute__((weak)) int pthread_join(unsigned long thread, void **answer);
extern __attribute__((weak)) int pthread_attr_init(embed_u64 *attribute);
extern __attribute__((weak)) int pthread_attr_destroy(embed_u64 *attribute);
extern __attribute__((weak)) int pthread_attr_setstacksize(embed_u64 *attribute, embed_word bytes);
extern __attribute__((weak)) int pthread_attr_setdetachstate(embed_u64 *attribute, int state);

int linux_loader_there(void)
{
    return (&dlopen != EMBED_NULL) && (&dlsym != EMBED_NULL) && (&dlclose != EMBED_NULL) &&
           (&pthread_create != EMBED_NULL) && (&pthread_join != EMBED_NULL) && (&pthread_attr_init != EMBED_NULL) &&
           (&pthread_attr_destroy != EMBED_NULL) && (&pthread_attr_setstacksize != EMBED_NULL) &&
           (&pthread_attr_setdetachstate != EMBED_NULL);
}

void *kernel_library_opened(const char *name)
{
    return linux_loader_there() ? dlopen(name, LINUX_RTLD_NOW) : EMBED_NULL;
}

void *kernel_library_symbol(void *library, const char *name)
{
    return (linux_loader_there() && (library != EMBED_NULL)) ? dlsym(library, name) : EMBED_NULL;
}

void kernel_library_closed(void *library)
{
    if (linux_loader_there() && (library != EMBED_NULL))
    {
        (void)dlclose(library);
    }
}

int linux_loader_thread_started(unsigned long *thread, void *(*run)(void *context), void *context,
                                embed_word stack_bytes, int detached)
{
    embed_u64 attribute[LINUX_ATTRIBUTE_WORDS] = {0u};
    if (pthread_attr_init(attribute) != 0)
    {
        return -1;
    }
    const int whole = (pthread_attr_setstacksize(attribute, stack_bytes) == 0) &&
                      ((detached == 0) || (pthread_attr_setdetachstate(attribute, LINUX_THREAD_DETACHED) == 0)) &&
                      (pthread_create(thread, attribute, run, context) == 0);
    (void)pthread_attr_destroy(attribute);
    return whole ? 0 : -1;
}

void linux_loader_thread_joined(unsigned long thread)
{
    (void)pthread_join(thread, EMBED_NULL);
}

#endif
