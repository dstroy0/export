// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bounds.h: the longest path, the longest line and the longest name that the command line handles. The platform, the
// command line and the query take them from here
#ifndef BOUNDS_H
#define BOUNDS_H

// the longest path and the longest line the command line handles
#define PATH_MAX_LEN 1024u

#define ERR_MSG_MAX_LEN 4096u

// The longest name of a process or a mount that the command line keeps, with its end. It is no bound for the name of an
// entry of a folder
#define NAME_MAX_LEN 256u

// The longest name of an entry of a folder that a listing gives, with its end, as PLATFORM_ENTRY_NAME_BYTES is. A name on
// Windows has 255 units of UTF-16 at max, each of 3 bytes of UTF-8 at max. A name on macOS has 255 characters at max,
// each of 4 bytes at max
#define ENTRY_NAME_MAX_LEN 1024u

#endif
