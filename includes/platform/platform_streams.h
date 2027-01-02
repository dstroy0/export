// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_streams.h: the streams of the remote mode and the pipes within this process (posix/posix_streams.c,
// windows/windows_streams.c). The record of a wait, PlatformWait, is in platform.h
#ifndef PLATFORM_STREAMS_H
#define PLATFORM_STREAMS_H

#include "platform/platform.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // A stream is a handle of the system that reads and writes bytes and never waits. It is a local socket, or the
    // standard input or output of this process, or a TCP connection. Linux and macOS give each call. Windows gives the
    // calls of a TCP stream. It refuses a local socket and the standard streams, which only the far end of the remote
    // mode needs

    // A local socket that listens at `path`, in a folder that only the reader can open, its handle into `listener`. A
    // file left at `path` by an ended listener goes first. 1, or 0 where the system refuses
    int platform_local_listened(const char *path, unsigned long long *listener);

    // The next connection that waits on `listener`, its stream into `stream`: 1, or 0 where none waits
    int platform_local_accepted(unsigned long long listener, unsigned long long *stream);

    // The listener at `path` joined, the stream into `stream`: 1, or 0 where none listens there
    int platform_local_joined(const char *path, unsigned long long *stream);

    // The standard input, where `output` is 0, or the standard output, as a stream that never waits
    unsigned long long platform_standard_stream(int output);

    // At most `capacity` bytes of `stream` read into `bytes`: their count, 0 where none waits, or -1 where it ended
    long long platform_stream_read(unsigned long long stream, void *bytes, unsigned long long capacity);

    // At most `size` bytes of `bytes` written to `stream`: their count, 0 where it takes none now, or -1 where it ended
    long long platform_stream_written(unsigned long long stream, const void *bytes, unsigned long long size);

    // The wait for the first of `count` streams of `waits` to be ready, `milliseconds` at most: 1, or 0 where none was
    int platform_streams_waited(PlatformWait *waits, unsigned int count, unsigned long long milliseconds);

    // the stream or the listener let go
    void platform_stream_closed(unsigned long long stream);

    // A connection begun to the TCP `port` of `host`, its stream into `stream`. The connection goes on with no wait,
    // and platform_tcp_joined tells when it is open. 1, or 0 where the name gives no address or the system refuses. Each
    // system gives it, and the near end of the remote mode reaches its far host by it
    int platform_tcp_begun(const char *host, unsigned int port, unsigned long long *stream);

    // Whether the connection of `stream` is open: 1 where it is, 0 where it still goes on, and -1 where it failed
    int platform_tcp_joined(unsigned long long stream);

    // A pipe made within this process, its read end into `read_end` and its write end into `write_end`. Neither end
    // goes to a program that this process starts. The write end writes with no wait where `write_unwaited` is 1, and it
    // waits as a program's input does where it is 0. The read end waits as a program's output does. 1, or 0 where the
    // system refuses.
    //
    // The remote mode hands such a pipe to a caller in place of the ends of a program on this machine. An end has the
    // form of an end of a program's record, and so every call on a program's ends takes it
    int platform_pipe_pair(unsigned long long *read_end, unsigned long long *write_end, int write_unwaited);

    // The end `end` of a pipe, or of a program's record, set to write with no wait. A write that finds the pipe full
    // takes what fits, 0 bytes where none fits, and returns at once
    void platform_pipe_unwaited(unsigned long long end);

    // At most `size` bytes of `bytes` written to the write end `write_end`, of a pipe or of a program. The write waits
    // for nothing where the end writes with no wait. The answer is their count, 0 where the pipe is full, or -1 where
    // its reader closed it
    long long platform_pipe_offered(unsigned long long write_end, const void *bytes, unsigned long long size);

    // the end `end` of a pipe that platform_pipe_pair made, closed
    void platform_pipe_closed(unsigned long long end);

#ifdef __cplusplus
}
#endif

#endif
