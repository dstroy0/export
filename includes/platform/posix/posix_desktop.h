// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_desktop.h: the calls of the keychain and of the clipboard that the POSIX files take from the file of each
// POSIX system. The folder linux defines them for Linux, and the folder macos defines them for macOS. A POSIX system
// with no file of its own fails at the link, which names each call that it lacks
#ifndef POSIX_DESKTOP_H
#define POSIX_DESKTOP_H
#include "platform/posix/posix_kernel.h"

// Linux and macOS have the clipboard and the keychain of a desktop. A phone of Apple and a console have neither
#if defined(__linux__) || (defined(__APPLE__) && !defined(KERNEL_IOS))
#define POSIX_HAS_DESKTOP 1
#else
#define POSIX_HAS_DESKTOP 0
#endif

#include "platform/posix/posix_systems.h"

#if !defined(_WIN32)

// ---- the keychain (posix_keychain.c; linux/linux_keychain.c, macos/macos_keychain.c) ----

// the max words of a command of the keychain, its EMBED_NULL among them
#define KEYCHAIN_WORDS 10u

// the program that keeps the secrets, as a report names it
const char *keychain_program(void);

// The secret of `args` stored under the keychain's name `named` and the account of `args`, the program run into
// `run_result`: 1 where it started, or 0 with why in `err_buf`
int keychain_store_started(const char *named, const ErrMsgServiceCtx *args, RunResult *run_result, VerbaLinea *err_buf);

// the words of the command that reads the secret of `named` and `account` to its output, and of the command that
// takes it out. Each goes into `words`, KEYCHAIN_WORDS of them at max
void keychain_lookup_words(const char **words, const char *named, const char *account);
void keychain_clear_words(const char **words, const char *named, const char *account);

// ---- the clipboard (posix_clipboard.c; linux/linux_clipboard.c, macos/macos_clipboard.c) ----

// The text as UTF-8 after the units in the pages of units_take, EMBED_NULL until clipboard_units_text_made makes it.
// Its bytes go into `size_out`, or nowhere where that is EMBED_NULL
const char *clipboard_units_text(unsigned long long *size_out);

// the text of the pages dropped, as the clipboard takes another content
void clipboard_units_text_clear(void);

// the UTF-8 text of the units made after them in the pages: 1, or 0 where it does not fit
int clipboard_units_text_made(void);

// the pages that units_take took given back to the system, the system's clipboard told first
void clipboard_units_pages_free(void);

// the text that the system's clipboard serves from the pages let go, before the pages go
void clipboard_units_released(void);

// The text of the clipboard given to `each` as its bytes come. A piece can end inside a character, and the bytes can be
// no UTF-8. The call clipboard_text_each has the same return, and makes whole characters of them (posix_clipboard.c)
int clipboard_bytes_each(const ClipboardEachCtx *args);

#endif

#endif
