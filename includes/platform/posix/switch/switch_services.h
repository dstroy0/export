// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// switch_services.h: the messages to a service of the Switch, and the files that the service fsp-srv gives. A program
// has the files of the memory card, and a path starts at its root
#ifndef SWITCH_SERVICES_H
#define SWITCH_SERVICES_H

#include "switch_kernel.h"

#if defined(KERNEL_SWITCH)

// the bytes of a path that the service reads, its terminator and the zeros after it among them
#define SWITCH_PATH_BYTES 0x301u

// One request: the session and the command, the values that go with it, and up to two paths. Then one buffer that the
// service reads, or one that it writes. Last is what the answer gives: its values, and a session of its own where the
// command opens one
typedef struct
{
    SwitchHandle session;
    embed_u32 command;
    const void *values;     // The values that go with the command [BORROWS].
    embed_u32 value_bytes;  // At most 64.
    int process;            // 1 where the message names this process.
    const char *paths[2];   // Paths of SWITCH_PATH_BYTES, or EMBED_NULL [BORROWS].
    const void *read;       // The buffer that the service reads [BORROWS].
    void *written;          // The buffer that the service writes [BORROWS].
    embed_u64 buffer_bytes; // The bytes of the one buffer.
    embed_u32 buffer_marks; // 1 where the service gives the buffer on to a device.
    void *answer;           // Where the values of the answer go [BORROWS].
    embed_u32 answer_bytes; // At most 64.
    SwitchHandle *opened;   // Where the session of the answer goes [BORROWS].
} SwitchRequest;

// the request made: 0, or the result of the kernel or of the service
embed_u32 switch_requested(const SwitchRequest *request);

// the session closed, and the service told of it first
void switch_session_closed(SwitchHandle session);

// a session with the service `name`, 8 letters at most: 0, or the result
embed_u32 switch_service_opened(const char *name, SwitchHandle *session);

// the session with the files of the memory card, opened at the first call: 1, or 0 where the system gives none
int switch_card(SwitchHandle *session);

// one entry of a folder, as the service writes it
typedef struct
{
    char name[SWITCH_PATH_BYTES];
    embed_u8 spare[3];
    embed_u8 kind; // 0 for a folder, and 1 for a file.
    embed_u8 rest[3];
    embed_i64 bytes;
} SwitchEntry;

#endif
#endif
