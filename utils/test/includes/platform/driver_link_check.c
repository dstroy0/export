// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// driver_link_check.c: a static program of Linux opens no library, and it exits with 0.
//
// The script driver_link_check.sh links the same program with the driver of the GPU and reads what it names. It does not
// run that program.
#include "platform/platform.h"

int program_main(int count, char **words)
{
    (void)count;
    (void)words;
    return (platform_library_opened("libcuda.so.1") == EMBED_NULL) ? 0 : 1;
}
