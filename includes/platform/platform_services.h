// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_services.h: the calls of the services of the system, and the tables that reach them. They are the keychain,
// the clipboard, the registry, the watch of a tree, and the sockets that connect within a time or listen. The records
// that the calls take are in system_calls.h and command_line_base.h
#ifndef PLATFORM_SERVICES_H
#define PLATFORM_SERVICES_H

#include "base/system_calls/command_line_base_calls.h"

// `secret` stored for `account` of `service`, such as "database" or "plugin sonarqube", in the keychain of the system,
// on this machine alone. It goes under the service name "orior " and `service` (platform/windows_keychain.c,
// platform/posix_keychain.c)
int command_line_keychain_store(const ErrMsgServiceCtx *args);
// the secret stored for `account` of `service`, into `out`, sized for `capacity`. The return is 1, or 0 where the
// keychain holds none
int command_line_keychain_read(const ServiceCtx *args);
// the secret, taken out of the keychain
int command_line_keychain_forget(const ErrMsgServiceCtx *args);

// the text of the clipboard of the system, written into `text` as UTF-8, nothing where it holds none
// (platform/windows_clipboard.c, platform/posix_clipboard.c). The return is 1, or 0 where the read failed
int command_line_clipboard_text_read(const Ctx *args);
// The text of the clipboard as UTF-8, given to `each` a piece at a time as it comes. No cell takes the whole text, and
// thus the text has no bound. A piece starts and ends at a character. `each` gives 1 for the next piece, or 0 to end
// the read. The return is 1 where the whole text came. It is 0 where the clipboard holds no text, the other program
// stopped before the end, or `each` ended the read (platform/windows_clipboard.c, platform/posix_clipboard.c)
int clipboard_text_each(const ClipboardEachCtx *args);
// `size` bytes of UTF-8 `text`, put on the clipboard. The return is 1, or 0 where it did not take them
int command_line_clipboard_text_write(const SizeTextCtx *args);
// the files `paths`, `count` of them, put on the clipboard as the file manager puts them. A paste moves them where
// `cut`, and copies them otherwise. The return is 1, or 0 where it did not take them
int command_line_clipboard_files_append(const CountCtx *args);
// each file that the clipboard holds, passed to `each`. `cut` is 1 for a cut, 0 for a copy, and -1 where the clipboard
// does not say. The return is their count
unsigned int command_line_clipboard_files_read(const EachCtx *args);
// the clipboard emptied
void clipboard_clear(void);
// The clipboard text of the system as UTF-16 units, in the own memory of the system (platform/windows_clipboard.c,
// platform/posix_clipboard.c):
//
// - units_take takes memory for `count` units and `breaks` line ends.
// - units_append reads `bytes` of the units of a movable cell at `offset` into that memory, after what it holds.
// - units_break adds the own line end of the system.
// - units_put puts what the memory holds on the clipboard.
// - units_open gives the units that the clipboard holds, and their count into `count_out`, or EMBED_NULL where it holds
// none.
//   They stay readable until units_close.
//
// Each of the first four gives 1, or 0 where the system or the cell refuses. Only Windows has these calls. The window
// does not use the clipboard of the system as units on X11 or macOS, and there each call refuses
int clipboard_units_take(const ClipboardUnitsCtx *args);
int clipboard_units_append(const CarcerMovableCfg *args);
// The `size` bytes of UTF-8 at `text` go after the units of the take, as UTF-16. A byte that starts no character is one
// unit. The return is 1, or 0 where no take is out or the units do not fit (windows_clipboard.c, posix_clipboard.c)
int clipboard_units_append_text(const SizeTextCtx *args);
int clipboard_units_break(const ClipboardUnitsCtx *args);
int clipboard_units_put(const ClipboardUnitsCtx *args);
const unsigned short *clipboard_units_open(const ClipboardUnitsCtx *args);
void clipboard_units_close(const ClipboardUnitsCtx *args);

// the PATH of the system as the registry stores it now, into `out`, sized for `capacity` (platform/windows_registry.c,
// platform/posix_registry.c). The return is 1, or 0 where there is none, or off Windows. The calls below give the same
int command_line_registry_machine_path(const OutCtx *args);
// an own variable of the reader, read as the registry stores it now, into `out`, sized for `capacity`. The PATH of the
// reader is one of them
int command_line_registry_user_value(const OutCapacityCtx *args);
// an own variable of the reader, set as text whose %NAME% parts expand
int command_line_registry_set_user_value(const ErrMsgNameCtx *args);
// every open program, told that the environment changed
void registry_announce(void);
// The %NAME% parts of a text, expanded into `out`, sized for `capacity`. Where the text does not fit, `out` takes an
// empty text
void command_line_registry_expand(const OutCtx *args);

// the folder `root` and all under it, watched by the system (platform/windows_watch.c, platform/posix_watch.c). The
// call passes each change to `emit` on an own thread of the watch, as it happens. Linux watches each folder by itself,
// and it asks `folder_watched` for each one. The return is 1, or 0 where the system cannot watch it
int command_line_watch_system_start(const RootContextCtx *args);
// the watch stopped, with its thread waited for
void watch_system_stop(void);

// a connection made to the first address that `host`:`port` names that takes it, with its delay of small writes off
// (platform/windows_connect.c, platform/posix_connect.c). The call gives up each address where the connection does not
// come within `milliseconds`. The return is 1, or 0 with the reason
int platform_socket_connected_within(const ErrMsgCtx *args);
// the same, with the microseconds that the search for the addresses took into `resolved`
int platform_socket_connected_time(const ErrMsgCtx *args);
// a socket that listens on a port of the loopback that no one used, with the port into `port`. The return is 1, or 0
// with the reason
int command_line_socket_listening(const ErrMsgPortCtx *args);
// the next connection that it takes, waited for, into `peer`. The return is 1, or 0 where it took none
int command_line_socket_accept(const ListenerCtx *args);

typedef struct
{
    int (*keychain_store)(const ErrMsgServiceCtx *args);
    int (*keychain_forget)(const ErrMsgServiceCtx *args);
} ErrMsgServiceNs;
EMBED_TABLE_LAYOUT(ErrMsgServiceNs, keychain_store, keychain_forget);
EMBED_TABLE_STORAGE ErrMsgServiceNs err_msg_service_internal EMBED_UNUSED = {
    .keychain_store = command_line_keychain_store,
    .keychain_forget = command_line_keychain_forget,
};

typedef struct
{
    int (*keychain_read)(const ServiceCtx *args);
} ServiceNs;
EMBED_TABLE_LAYOUT(ServiceNs, keychain_read);
EMBED_TABLE_STORAGE ServiceNs service_internal EMBED_UNUSED = {
    .keychain_read = command_line_keychain_read,
};

typedef struct
{
    int (*clipboard_text_read)(const Ctx *args);
} pboardTextNs;
EMBED_TABLE_LAYOUT(pboardTextNs, clipboard_text_read);
EMBED_TABLE_STORAGE pboardTextNs internal_table EMBED_UNUSED = {
    .clipboard_text_read = command_line_clipboard_text_read,
};

typedef struct
{
    int (*clipboard_text_write)(const SizeTextCtx *args);
} SizeTextNs;
EMBED_TABLE_LAYOUT(SizeTextNs, clipboard_text_write);
EMBED_TABLE_STORAGE SizeTextNs size_text_internal EMBED_UNUSED = {
    .clipboard_text_write = command_line_clipboard_text_write,
};

typedef struct
{
    int (*clipboard_files_append)(const CountCtx *args);
} CountNs;
EMBED_TABLE_LAYOUT(CountNs, clipboard_files_append);
EMBED_TABLE_STORAGE CountNs count_internal EMBED_UNUSED = {
    .clipboard_files_append = command_line_clipboard_files_append,
};

typedef struct
{
    unsigned int (*clipboard_files_read)(const EachCtx *args);
} EachNs;
EMBED_TABLE_LAYOUT(EachNs, clipboard_files_read);
EMBED_TABLE_STORAGE EachNs each_internal EMBED_UNUSED = {
    .clipboard_files_read = command_line_clipboard_files_read,
};

typedef struct
{
    int (*registry_machine_path)(const OutCtx *args);
    void (*registry_expand)(const OutCtx *args);
} OutNs;
EMBED_TABLE_LAYOUT(OutNs, registry_machine_path, registry_expand);
EMBED_TABLE_STORAGE OutNs out_internal EMBED_UNUSED = {
    .registry_machine_path = command_line_registry_machine_path,
    .registry_expand = command_line_registry_expand,
};

typedef struct
{
    int (*registry_user_value)(const OutCapacityCtx *args);
} OutCapacityNs;
EMBED_TABLE_LAYOUT(OutCapacityNs, registry_user_value);
EMBED_TABLE_STORAGE OutCapacityNs out_capacity_internal EMBED_UNUSED = {
    .registry_user_value = command_line_registry_user_value,
};

typedef struct
{
    int (*registry_set_user_value)(const ErrMsgNameCtx *args);
} ErrMsgRegistryNs;
EMBED_TABLE_LAYOUT(ErrMsgRegistryNs, registry_set_user_value);
EMBED_TABLE_STORAGE ErrMsgRegistryNs err_msg_registry_internal EMBED_UNUSED = {
    .registry_set_user_value = command_line_registry_set_user_value,
};

typedef struct
{
    int (*watch_system_start)(const RootContextCtx *args);
} RootContextNs;
EMBED_TABLE_LAYOUT(RootContextNs, watch_system_start);
EMBED_TABLE_STORAGE RootContextNs root_context_internal EMBED_UNUSED = {
    .watch_system_start = command_line_watch_system_start,
};

typedef struct
{
    int (*socket_connected_within)(const ErrMsgCtx *args);
    int (*socket_connected_time)(const ErrMsgCtx *args);
} ErrMsgConnectedNs;
EMBED_TABLE_LAYOUT(ErrMsgConnectedNs, socket_connected_within, socket_connected_time);
EMBED_TABLE_STORAGE ErrMsgConnectedNs err_msg_connected_internal EMBED_UNUSED = {
    .socket_connected_within = platform_socket_connected_within,
    .socket_connected_time = platform_socket_connected_time,
};

typedef struct
{
    int (*socket_listening)(const ErrMsgPortCtx *args);
} ErrMsgListeningNs;
EMBED_TABLE_LAYOUT(ErrMsgListeningNs, socket_listening);
EMBED_TABLE_STORAGE ErrMsgListeningNs err_msg_listening_internal EMBED_UNUSED = {
    .socket_listening = command_line_socket_listening,
};

typedef struct
{
    int (*socket_accept)(const ListenerCtx *args);
} ListenerNs;
EMBED_TABLE_LAYOUT(ListenerNs, socket_accept);
EMBED_TABLE_STORAGE ListenerNs listener_internal EMBED_UNUSED = {
    .socket_accept = command_line_socket_accept,
};

#endif
