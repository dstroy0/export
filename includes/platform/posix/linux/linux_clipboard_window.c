// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_clipboard_window.c: the clipboard of the program's window on Linux, where the window has one. A compositor of
// Wayland gives the clipboard to a client that has a window, and to no other. Thus the window speaks for the program.
// The window and the clipboard's caller do not know each other, and both know this file (../posix_systems.h)
#include "../posix_systems.h"

#if defined(__linux__)

// The calls of the window, 0 where no window has a clipboard. The thread of the window sets it, and each thread that
// copies or pastes reads it
typedef struct
{
    embed_atomic_uptr window;
} LinuxClipboardWindowCtx;
static LinuxClipboardWindowCtx s_clipboard_window = {EMBED_ATOMIC_INIT(0u)};

void clipboard_window_set(const ClipboardWindow *window)
{
    // Explicit cast stores the address as the word that the atomic holds
    EMBED_ATOMIC_STORE(&s_clipboard_window.window, (embed_atomic_uptr_value)(embed_word)window);
}

const ClipboardWindow *clipboard_window(void)
{
    // Explicit cast reads the word back as the address that clipboard_window_set stored
    return (const ClipboardWindow *)(embed_word)EMBED_ATOMIC_LOAD(&s_clipboard_window.window);
}

int clipboard_window_given(const ClipboardWindowCtx *args, const char *bytes, unsigned long long size)
{
    if (args->each != EMBED_NULL)
    {
        return (size == 0ULL) || args->each(&(ClipboardPiece){.bytes = bytes, .size = size, .context = args->context});
    }
    (void)mmgr_line_put_n(args->out, bytes, size);
    return 1;
}
#endif
