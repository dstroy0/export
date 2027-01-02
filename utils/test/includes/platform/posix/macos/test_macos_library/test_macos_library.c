// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_macos_library.c: the records and the constants that macos_library.h and posix_kernel.h give for macOS and for
// iOS, beside those of the headers of Apple. The platform includes none of those headers, and a wrong offset there is a
// wrong answer of a call. Only a machine with the headers compares them
#if defined(__APPLE__)
#define _DARWIN_C_SOURCE
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <signal.h>
#include <stddef.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#define MACOS_RECORDS_ALONE
#include "platform/posix/macos/macos_library.h"
#endif
#include "utils/test/support/suite.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

#if defined(__APPLE__)
// the field `own_` of the record `Own_` has the place and the bytes of the field `field_` of the record `System_`
#define SAME_FIELD(Own_, own_, System_, field_)                                                                        \
    do                                                                                                                 \
    {                                                                                                                  \
        TEST_ASSERT_EQUAL_UINT64_MESSAGE(offsetof(System_, field_), offsetof(Own_, own_), #System_ " " #field_);       \
        TEST_ASSERT_EQUAL_UINT64_MESSAGE(sizeof(((System_ *)0)->field_), sizeof(((Own_ *)0)->own_),                    \
                                         #System_ " " #field_);                                                        \
    } while (0)
#define SAME_BYTES(Own_, System_) TEST_ASSERT_EQUAL_UINT64_MESSAGE(sizeof(System_), sizeof(Own_), #System_)
#define SAME_NUMBER(own_, system_) TEST_ASSERT_EQUAL_INT64_MESSAGE((long long)(system_), (long long)(own_), #system_)
#endif

void test_the_records_of_files_and_folders_are_those_of_the_system(void)
{
#if defined(__APPLE__)
    SAME_BYTES(MacosFacts, struct stat);
    SAME_FIELD(MacosFacts, device, struct stat, st_dev);
    SAME_FIELD(MacosFacts, mode, struct stat, st_mode);
    SAME_FIELD(MacosFacts, number, struct stat, st_ino);
    SAME_FIELD(MacosFacts, user, struct stat, st_uid);
    SAME_FIELD(MacosFacts, read, struct stat, st_atimespec);
    SAME_FIELD(MacosFacts, written, struct stat, st_mtimespec);
    SAME_FIELD(MacosFacts, bytes, struct stat, st_size);
    SAME_BYTES(MacosEntry, struct dirent);
    SAME_FIELD(MacosEntry, kind, struct dirent, d_type);
    SAME_FIELD(MacosEntry, name, struct dirent, d_name);
    SAME_BYTES(KernelTime, struct timespec);
    SAME_BYTES(MacosSpan, struct timeval);
    SAME_FIELD(MacosSpan, microseconds, struct timeval, tv_usec);
#else
    TEST_IGNORE_MESSAGE("the headers of Apple are on its systems alone");
#endif
}

void test_the_records_of_sockets_and_waits_are_those_of_the_system(void)
{
#if defined(__APPLE__)
    SAME_BYTES(MacosMessage, struct msghdr);
    SAME_FIELD(MacosMessage, pieces, struct msghdr, msg_iov);
    SAME_FIELD(MacosMessage, piece_count, struct msghdr, msg_iovlen);
    SAME_FIELD(MacosMessage, control, struct msghdr, msg_control);
    SAME_FIELD(MacosMessage, control_bytes, struct msghdr, msg_controllen);
    SAME_BYTES(MacosControl, struct cmsghdr);
    SAME_FIELD(MacosControl, level, struct cmsghdr, cmsg_level);
    SAME_FIELD(MacosControl, kind, struct cmsghdr, cmsg_type);
    // the data of a part comes right after its head, and a part starts at a multiple of 4 bytes
    SAME_NUMBER(sizeof(MacosControl) + 5u, CMSG_LEN(5));
    SAME_NUMBER((sizeof(MacosControl) + 5u + 3u) & ~3ull, CMSG_SPACE(5));
    SAME_BYTES(KernelPiece, struct iovec);
    SAME_BYTES(KernelWait, struct pollfd);
    SAME_BYTES(KernelAddressLocal, struct sockaddr_un);
    SAME_BYTES(KernelAddressIp, struct sockaddr_in);
    SAME_BYTES(KernelAddressIp6, struct sockaddr_in6);
    SAME_BYTES(MacosAddress, struct addrinfo);
    SAME_FIELD(MacosAddress, address, struct addrinfo, ai_addr);
    SAME_FIELD(MacosAddress, next, struct addrinfo, ai_next);
#else
    TEST_IGNORE_MESSAGE("the headers of Apple are on its systems alone");
#endif
}

void test_the_records_of_processes_and_threads_are_those_of_the_system(void)
{
#if defined(__APPLE__)
    SAME_BYTES(MacosSignal, struct sigaction);
    SAME_FIELD(MacosSignal, mask, struct sigaction, sa_mask);
    SAME_FIELD(MacosSignal, flags, struct sigaction, sa_flags);
    TEST_ASSERT_TRUE(sizeof(KernelChild) >= sizeof(siginfo_t));
    SAME_BYTES(MacosAttributes, pthread_attr_t);
    SAME_BYTES(MacosHandle, pthread_t);
    SAME_BYTES(MacosImage, Dl_info);
    SAME_FIELD(MacosImage, base, Dl_info, dli_fbase);
    SAME_BYTES(MacosProcess, struct kinfo_proc);
    SAME_FIELD(MacosProcess, started, struct kinfo_proc, kp_proc.p_starttime);
    SAME_FIELD(MacosProcess, state, struct kinfo_proc, kp_proc.p_stat);
    SAME_BYTES(KernelWindow, struct winsize);
#else
    TEST_IGNORE_MESSAGE("the headers of Apple are on its systems alone");
#endif
}

void test_the_constants_are_those_of_the_system(void)
{
#if defined(__APPLE__)
    SAME_NUMBER(MACOS_F_NOCACHE, F_NOCACHE);
    SAME_NUMBER(MACOS_F_FULLFSYNC, F_FULLFSYNC);
    SAME_NUMBER(KERNEL_F_DUPFD_CLOEXEC, F_DUPFD_CLOEXEC);
    SAME_NUMBER(MACOS_SYNC_WAITS, MS_SYNC);
    SAME_NUMBER(MACOS_SYNC_DROPS, MS_INVALIDATE);
    SAME_NUMBER(MACOS_SIGNAL_RESTARTS, SA_RESTART);
    SAME_NUMBER(MACOS_PROCESSORS, _SC_NPROCESSORS_ONLN);
    SAME_NUMBER(MACOS_THREAD_DETACHED, PTHREAD_CREATE_DETACHED);
    SAME_NUMBER(MACOS_WINDOW_SET, TIOCSWINSZ);
    SAME_NUMBER(MACOS_BYTES_READY, FIONREAD);
    SAME_NUMBER(MACOS_CTL_KERNEL, CTL_KERN);
    SAME_NUMBER(MACOS_KERNEL_PROCESS, KERN_PROC);
    SAME_NUMBER(MACOS_PROCESS_BY_ID, KERN_PROC_PID);
    SAME_NUMBER(MACOS_PROCESS_ENDED, SZOMB);
    SAME_NUMBER(MACOS_SOL_LOCAL, SOL_LOCAL);
    SAME_NUMBER(MACOS_PEER_PROCESS, LOCAL_PEERPID);
    SAME_NUMBER(MACOS_QUALITY_BACKGROUND, QOS_CLASS_BACKGROUND);
    SAME_NUMBER(MACOS_QUALITY_UTILITY, QOS_CLASS_UTILITY);
    SAME_NUMBER(KERNEL_O_CREAT, O_CREAT);
    SAME_NUMBER(KERNEL_O_EXCL, O_EXCL);
    SAME_NUMBER(KERNEL_O_TRUNC, O_TRUNC);
    SAME_NUMBER(KERNEL_O_APPEND, O_APPEND);
    SAME_NUMBER(KERNEL_O_NONBLOCK, O_NONBLOCK);
    SAME_NUMBER(KERNEL_O_DIRECTORY, O_DIRECTORY);
    SAME_NUMBER(KERNEL_O_NOFOLLOW, O_NOFOLLOW);
    SAME_NUMBER(KERNEL_O_CLOEXEC, O_CLOEXEC);
    SAME_NUMBER(KERNEL_MAP_ANONYMOUS, MAP_ANONYMOUS);
    SAME_NUMBER(KERNEL_MAP_FIXED, MAP_FIXED);
    SAME_NUMBER(KERNEL_CLOCK_MONOTONIC, CLOCK_MONOTONIC);
    SAME_NUMBER(KERNEL_AF_INET6, AF_INET6);
    SAME_NUMBER(KERNEL_SOL_SOCKET, SOL_SOCKET);
    SAME_NUMBER(KERNEL_SO_NOSIGPIPE, SO_NOSIGPIPE);
    SAME_NUMBER(KERNEL_SCM_RIGHTS, SCM_RIGHTS);
    SAME_NUMBER(KERNEL_EAGAIN, EAGAIN);
    SAME_NUMBER(KERNEL_ENOSYS, ENOSYS);
    SAME_NUMBER(KERNEL_ETIMEDOUT, ETIMEDOUT);
#else
    TEST_IGNORE_MESSAGE("the headers of Apple are on its systems alone");
#endif
}
