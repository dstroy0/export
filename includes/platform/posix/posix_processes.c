// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_processes.c: whether a process runs on the POSIX systems, as the kernel answers it
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

int command_line_process_running(const PidCtx *args)
{
    // 0 names the group of the caller, and a number past an int names no process
    if ((args->pid == 0u) || (args->pid > 0x7fffffffu))
    {
        return 0;
    }
    // A signal of 0 sends nothing, and the kernel looks for the process all the same. An error that is not the lack of
    // the process, such as the lack of the right, leaves it as one that runs
    return (kernel_kill((kernel_pid)args->pid, 0) == 0) || (kernel_error_last() != KERNEL_ESRCH);
}
#endif
