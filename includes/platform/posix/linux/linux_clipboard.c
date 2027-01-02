// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_clipboard.c: the clipboard of the system on Linux, the CLIPBOARD selection of the X server. The call speaks to
// it over the socket of the display in X11's own protocol, which Wayland desktops share through XWayland. It reads the
// text as UTF8_STRING. It puts text and files as the owner of the selection, with its own thread to answer each program
// that asks for the content. A content past the capacity of one request goes in pieces, as INCR sends it. Files go as
// the file manager puts them: a list of file URIs, with a cut marked in the copied-files target of GNOME.
//
// A window of the program on Wayland has the clipboard of its compositor, and each call here then goes to it
// (clipboard_window of posix_systems.h). XWayland shares the clipboard with a window of X11 alone
#if defined(__linux__)
// sockets, poll, gethostname and the descriptor flags are POSIX, outside strict C11
#endif
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "base/callback_cfg/callback_cfg.h"
#include "base/pool/pool.h"
#include "base/system_calls/query_calls.h"
#include "base/system_calls/system_calls.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform_services.h"
#include "platform/posix/posix_desktop.h"
#include "platform/posix/posix_systems.h"
#include "text/text.h"

#if defined(__linux__)
#include "platform/posix/posix_kernel.h"

#define X11_NAMED 8u
// One connection to the X server: its socket, and the window that it reads the clipboard into or owns the clipboard
// with. It also holds the max bytes of a request whose length has 16 bits, and those of the longest request that the
// server takes. Last come the atoms that it interned
typedef struct
{
    int socket;
    unsigned int window;
    unsigned long long request_max;
    unsigned long long whole_max;
    unsigned int atom[X11_NAMED];
} PlatformX11;
// the file URI that the clipboard writes a path in, and the characters of a path that a URI keeps as they are
#define CLIPBOARD_FILE_SCHEME "file://"
// the most bytes of a list of files that a paste reads from the clipboard of the window
#define CLIPBOARD_LIST_BYTES (16ULL << 20u)

typedef struct
{
    unsigned char character;
    VerbaLinea *out;
    const char *path;
    char digit;
    const char *list;
    unsigned long long size;
    void (*each)(const EachPathCfg *args);
    void *context;
    unsigned char *at;
    unsigned int value;
    const unsigned char *at_read;
    const PlatformX11 *x11;
    const void *bytes;
    void *bytes_out;
    int wait;
    unsigned char *storage;
    unsigned long long capacity_bytes;
    unsigned char *packet;
    unsigned char *extra;
    unsigned long long capacity;
    unsigned long long *size_pointer;
    char *host_out;
    embed_word capacity_bytes_other;
    unsigned int *number_pointer;
    const char *host;
    unsigned int number;
    const unsigned char *file;
    unsigned long long *at_u64s;
    unsigned int *length;
    const unsigned char *field;
    unsigned int length_value;
    const char *text;
    unsigned char *cookie;
    PlatformX11 *x11_out;
    unsigned int *root;
    unsigned int owner;
    unsigned int window;
    unsigned int property;
    unsigned int property_type;
    unsigned int format;
    unsigned int type;
    unsigned int *type_pointer;
    unsigned int target;
    const unsigned char *request;
    const unsigned char *event;
    unsigned int form;
    int *cut;
    const ClipboardWindowCtx *to;
    unsigned long long *came;
} PosixClipboardCtx;
// whether `character` is in a file URI as it is
EMBED_INLINE int clipboard_unreserved(const PosixClipboardCtx *args)
{
    // Explicit cast reads the byte as its code point
    return (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)args->character})) ||
           (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)args->character})) ||
           (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->character})) ||
           (args->character == '-') || (args->character == '.') || (args->character == '_') ||
           (args->character == '~') || (args->character == '/');
}

// `path` written as a file URI, each byte a URI does not save written as `%XX`
EMBED_INLINE void clipboard_uri_write(const PosixClipboardCtx *args)
{
    static const char s_digits[] = "0123456789ABCDEF";
    mmgr_line_put(args->out, CLIPBOARD_FILE_SCHEME);
    for (const unsigned char *at = (const unsigned char *)args->path; *at != 0u; at += 1)
    {
        if (EMBED_CALL(clipboard_unreserved, PosixClipboardCtx, .character = *at))
        {
            // a byte a URI saves is an ASCII character
            mmgr_line_ch(args->out, (char)*at);
        }
        else
        {
            mmgr_line_ch(args->out, '%');
            mmgr_line_ch(args->out, s_digits[*at >> 4u]);
            mmgr_line_ch(args->out, s_digits[*at & 0x0fu]);
        }
    }
}

// each file of a list of URIs, `size` bytes of `list`, one to a line. The call skips the comments of the list. It
// gives each file to `each` as a path, with its host taken off and its escapes read. The return is how many
static unsigned int clipboard_uris_read(const PosixClipboardCtx *args)
{
    unsigned long long size = args->size;
    unsigned int count = 0u;
    for (unsigned long long at = 0ULL; at < size;)
    {
        unsigned long long end = at;
        end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->list, .at = end, .size = size,
                         .set = "\n\r");
        const unsigned long long scheme = EMBED_SIZEOF(CLIPBOARD_FILE_SCHEME) - 1u;
        int file = (end - at > scheme);
        {
            unsigned long long character = 0ULL;
            while (file && (character < scheme))
            {
                file = args->list[at + character] == CLIPBOARD_FILE_SCHEME[character];
                character += 1ULL;
            }
        }
        if (file)
        {
            unsigned long long from = at + scheme;
            from = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->list, .at = from,
                              .size = end, .set = "/");
            char path[PATH_MAX_LEN];
            VerbaLinea decoded = {path, EMBED_SIZEOF(path), 0ULL};
            unsigned long long character = from;
            while (character < end)
            {
                const unsigned int high = (character + 2ULL < end) ? EMBED_CALL(text_byte.hex_digit, TextByteCfg,
                                                                                .byte = args->list[character + 1ULL])
                                                                   : 16u;
                const unsigned int low = (character + 2ULL < end) ? EMBED_CALL(text_byte.hex_digit, TextByteCfg,
                                                                               .byte = args->list[character + 2ULL])
                                                                  : 16u;
                const int escaped = (args->list[character] == '%') && (high < 16u) && (low < 16u);
                // two hexadecimal digits make a byte, below 256
                mmgr_line_ch(&decoded, escaped ? (char)((high << 4u) | low) : args->list[character]);
                character += escaped ? 2ULL : 0ULL;
                character += 1ULL;
            }
            if (mmgr_line_finish(&decoded) != 0ULL)
            {
                EMBED_CALL(args->each, EachPathCfg, .context = args->context, .path = path);
                count += 1u;
            }
        }
        at = end + 1ULL;
    }
    return count;
}

// the atoms of the core protocol that this file names by number, and the types of what the server sends. Then the
// events that it reports, and the masks that ask for property changes and for the end of a window. Last, the class of a
// window that takes input alone, and the value-mask bit that sets the event mask of a window
#define PLATFORM_X11_ATOM_ATOM 4u
#define PLATFORM_X11_ATOM_STRING 31u
#define X11_ERROR 0u
#define X11_REPLY 1u
#define PLATFORM_X11_PROPERTY_NOTIFY 28u
#define X11_SELECTION_CLEAR 29u
#define X11_DESTROY_NOTIFY 17u
#define X11_SELECTION_REQUEST 30u
#define X11_SELECTION_NOTIFY 31u
#define X11_PROPERTY_CHANGES 0x400000u
#define X11_STRUCTURE_CHANGES 0x20000u
#define X11_INPUT_ONLY 2u
#define X11_EVENT_MASK 0x800u

// the requests this file sends, by their opcodes
#define X11_CREATE_WINDOW 1u
#define X11_CHANGE_WINDOW 2u
#define X11_INTERN_ATOM 16u
#define X11_CHANGE_PROPERTY 18u
#define X11_DELETE_PROPERTY 19u
#define X11_GET_PROPERTY 20u
#define X11_SET_OWNER 22u
#define X11_GET_OWNER 23u
#define X11_CONVERT 24u
#define X11_SEND_EVENT 25u
#define X11_QUERY_EXTENSION 98u

// the milliseconds that the call waits for an answer from the owner of the clipboard, and the bytes of a property that
// one read takes. Then the max bytes of one send of a content, which the capacity of one request also bounds
// (owner_piece_max). Then the max bytes of a content that goes whole in one long request. Last, the max bytes that the
// call reads of the Xauthority file of the reader
#define X11_WAIT 2000
#define X11_PIECE (64u << 10u)
#define X11_SENT_MAX (256u << 10u)
#define X11_WHOLE_MAX (16ULL << 20u)
#define X11_AUTHORITY_MAX (64u << 10u)

// the atoms this file interns, by place
#define X11_CLIPBOARD 0u
#define X11_UTF8 1u
#define X11_TARGETS 2u
#define X11_INCR 3u
#define X11_URIS 4u
#define X11_COPIED 5u
#define X11_PROPERTY 6u
#define X11_TEXT 7u

static const char *const s_atom_names[X11_NAMED] = {
    "CLIPBOARD",       "UTF8_STRING", "TARGETS", "INCR", "text/uri-list", "x-special/gnome-copied-files",
    "ORIOR_CLIPBOARD", "TEXT",
};

// `value`'s low 16 and 32 bits written least byte first, as the connection's order is; and read back
EMBED_INLINE void x11_put16(const PosixClipboardCtx *args)
{
    args->at[0] = (unsigned char)(args->value & 0xffu);
    args->at[1] = (unsigned char)((args->value >> 8u) & 0xffu);
}

EMBED_INLINE void x11_put32(const PosixClipboardCtx *args)
{
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = args->at, .value = args->value & 0xffffu);
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = args->at + 2, .value = args->value >> 16u);
}

EMBED_INLINE unsigned int x11_get16(const PosixClipboardCtx *args)
{
    return (unsigned int)args->at_read[0] | ((unsigned int)args->at_read[1] << 8u);
}

EMBED_INLINE unsigned int x11_get32(const PosixClipboardCtx *args)
{
    return x11_get16(args) | (EMBED_CALL(x11_get16, PosixClipboardCtx, .at_read = args->at_read + 2) << 16u);
}

// `size` bytes written whole to the server: 1, or 0 where the connection no longer exists. A server that ended sends no
// signal to this program, whose default would end it
EMBED_INLINE int x11_send(const PosixClipboardCtx *args)
{
    unsigned long long size = args->size;
    const unsigned char *at = (const unsigned char *)args->bytes;
    while (size > 0ULL)
    {
        const kernel_ssize wrote = kernel_send(args->x11->socket, at, (embed_word)size, KERNEL_MSG_NOSIGNAL);
        if ((wrote < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (wrote <= 0)
        {
            return 0;
        }
        // a count written is positive here
        at += wrote;
        size -= (unsigned long long)wrote;
    }
    return 1;
}

// `size` bytes read whole from the server. The call waits `wait` milliseconds at max for each piece, or as long as it
// takes for -1. The return is 1, or 0 where no piece came in time or the connection no longer exists
EMBED_INLINE int x11_receive(const PosixClipboardCtx *args)
{
    unsigned long long size = args->size;
    unsigned char *at = (unsigned char *)args->bytes_out;
    while (size > 0ULL)
    {
        KernelWait ready = {args->x11->socket, KERNEL_POLLIN, 0};
        const int polled = kernel_poll(&ready, 1u, args->wait);
        if ((polled < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        const kernel_ssize got = (polled > 0) ? kernel_read(args->x11->socket, at, (embed_word)size) : 0;
        if ((got < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (got <= 0)
        {
            return 0;
        }
        // a count read is positive here
        at += got;
        size -= (unsigned long long)got;
    }
    return 1;
}

// `size` bytes the server sends passed over, read through `storage`, sized for `capacity_bytes`: 1, or 0 where they
// did not come
EMBED_INLINE int x11_pass(const PosixClipboardCtx *args)
{
    unsigned long long size = args->size;
    while (size > 0ULL)
    {
        const unsigned long long piece = (size < args->capacity_bytes) ? size : args->capacity_bytes;
        if (!EMBED_CALL(x11_receive, PosixClipboardCtx, .x11 = args->x11, .bytes_out = args->storage, .size = piece,
                        .wait = X11_WAIT))
        {
            return 0;
        }
        size -= piece;
    }
    return 1;
}

// the next thing that the server sends, 32 bytes, read into `packet`. The further bytes of a reply go into `extra`,
// which has room for `capacity`, and their count into `size`. The call skips the rest. The return is 1, or 0 where
// nothing came within `wait` milliseconds
EMBED_INLINE int x11_packet(const PosixClipboardCtx *args)
{
    unsigned long long *size = args->size_pointer;
    *size = 0ULL;
    if (!EMBED_CALL(x11_receive, PosixClipboardCtx, .x11 = args->x11, .bytes_out = args->packet, .size = 32ULL,
                    .wait = args->wait))
    {
        return 0;
    }
    if ((args->packet[0] & 0x7fu) != X11_REPLY)
    {
        return 1;
    }
    const unsigned long long more =
        (unsigned long long)EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->packet + 4) * 4ULL;
    *size = (more < args->capacity) ? more : args->capacity;
    unsigned char passed[64];
    return EMBED_CALL(x11_receive, PosixClipboardCtx, .x11 = args->x11, .bytes_out = args->extra, .size = *size,
                      .wait = X11_WAIT) &&
           EMBED_CALL(x11_pass, PosixClipboardCtx, .x11 = args->x11, .size = more - *size, .storage = passed,
                      .capacity_bytes = EMBED_SIZEOF(passed));
}

// the reply to the last request, read into `packet` and `extra`. The call skips the events before it. The return is
// 1, or 0 where an error came in its place or nothing came in time
EMBED_INLINE int x11_reply(const PosixClipboardCtx *args)
{
    for (;;)
    {
        if (!EMBED_CALL(x11_packet, PosixClipboardCtx, .x11 = args->x11, .packet = args->packet, .extra = args->extra,
                        .capacity = args->capacity, .size_pointer = args->size_pointer, .wait = X11_WAIT))
        {
            return 0;
        }
        const unsigned int type = args->packet[0] & 0x7fu;
        if ((type == X11_REPLY) || (type == X11_ERROR))
        {
            return type == X11_REPLY;
        }
    }
}

// the display DISPLAY names: its host into `host`, sized for `capacity`, empty for this machine's own socket, and its
// number: 1, or 0 where DISPLAY names none
EMBED_INLINE int x11_display(const PosixClipboardCtx *args)
{
    embed_word capacity = args->capacity_bytes_other;
    unsigned int *number = args->number_pointer;
    char display[256];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "DISPLAY",
                    .value_out = display, .capacity = EMBED_SIZEOF(display)))
    {
        return 0;
    }
    embed_word colon = 0u;
    int found = 0;
    const unsigned long long end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = display,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = display, .cap = POOL_BYTES}), .set = ":");
    found = end != 0ULL;
    colon = found ? (embed_word)(end - 1ULL) : 0u;
    if (!found)
    {
        return 0;
    }
    VerbaLinea named = {args->host_out, capacity, 0ULL};
    mmgr_line_put_n(&named, display, colon);
    (void)mmgr_line_finish(&named);
    *number = 0u;
    // a display's number is no more than an unsigned int stores
    *number = (unsigned int)EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = display, .at = colon + 1u,
                                       .size = cellul.len(&(CatenaFinitaCfg){.src = display, .cap = POOL_BYTES}),
                                       .end = EMBED_NULL);
    return 1;
}

// a connection made to the display. Where `host` is empty or `unix`, it is the socket of this machine for the display.
// On Linux it is the abstract socket where the file is not there. Else it is port 6000 and on of the host. The return
// is the socket, or -1
EMBED_INLINE int x11_socket(const PosixClipboardCtx *args)
{
    const int local =
        (args->host[0] == '\0') || cellul.eq(&(CatenaFinitaCfg){.src = args->host, .other = "unix", .cap = 8u});
    if (local)
    {
        for (unsigned int abstract = 0u; abstract < 2u; abstract += 1u)
        {
            KernelAddressLocal address;
            memor.set(&(MemoriaCfg){.dst = &address, .val = 0, .bytes = EMBED_SIZEOF(address)});
            address.sun_family = KERNEL_AF_UNIX;
            VerbaLinea path = {address.sun_path + abstract, EMBED_SIZEOF(address.sun_path) - abstract, 0ULL};
            // the X server's socket is at this path on every system
            mmgr_line_put(&path, "/tmp/.X11-unix/X"); // NOSONAR
            mmgr_line_decimal(&path, args->number, 1u);
            const unsigned long long length = mmgr_line_finish(&path);
            const int made = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
            // an address's length is far below what a kernel_socklen counts
            const kernel_socklen size =
                (kernel_socklen)(EMBED_OFFSETOF(KernelAddressLocal, sun_path) + abstract + length);
            if ((made >= 0) && (length != 0ULL) && (kernel_connect(made, (const struct sockaddr *)&address, size) == 0))
            {
                (void)kernel_fcntl(made, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
                return made;
            }
            if (made >= 0)
            {
                kernel_close(made);
            }
        }
        return -1;
    }
    // the display of number N listens on the port 6000 and N
    KernelAddressIp address;
    if (kernel_host_address(args->host, 6000u + args->number, &address) != 0)
    {
        return -1;
    }
    int made = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    if ((made >= 0) && (kernel_connect(made, &address, EMBED_SIZEOF(address)) != 0))
    {
        kernel_close(made);
        made = -1;
    }
    if (made >= 0)
    {
        (void)kernel_fcntl(made, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
    }
    return made;
}

// a field of the Xauthority file at `at`, with its length first in two bytes, the high byte first. The return is its
// bytes and their count, with the place after it in `at`, or EMBED_NULL where the file ends inside it
EMBED_INLINE const unsigned char *x11_authority_field(const PosixClipboardCtx *args)
{
    unsigned long long *at = args->at_u64s;
    unsigned int *length = args->length;
    if (*at + 2ULL > args->size)
    {
        return EMBED_NULL;
    }
    *length = ((unsigned int)args->file[*at] << 8u) | args->file[*at + 1ULL];
    const unsigned char *const field = args->file + *at + 2ULL;
    *at += 2ULL + *length;
    return (*at <= args->size) ? field : EMBED_NULL;
}

// whether `length` bytes of `field` are the text `text`
EMBED_INLINE int x11_field_is(const PosixClipboardCtx *args)
{
    const embed_word text_length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
    return (args->length_value == text_length) &&
           ((args->length_value == 0u) ||
            (memor.cmp(&(MemoriaCfg){.src = args->field, .other = args->text, .bytes = args->length_value}) == 0));
}

// the MIT-MAGIC-COOKIE-1 the reader's Xauthority file holds for display `number`, for this machine where `host` is
// empty, into `cookie`, 16 bytes: 1, or 0 where it holds none
EMBED_INLINE int x11_cookie(const PosixClipboardCtx *args)
{
    static unsigned char s_file[X11_AUTHORITY_MAX];
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "XAUTHORITY",
                    .value_out = path, .capacity = EMBED_SIZEOF(path)) ||
        (path[0] == '\0'))
    {
        VerbaLinea home = {path, EMBED_SIZEOF(path), 0ULL};
        char folder[PATH_MAX_LEN];
        mmgr_line_put(&home, EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "HOME",
                                        .value_out = folder, .capacity = EMBED_SIZEOF(folder))
                                 ? folder
                                 : "");
        mmgr_line_put(&home, "/.Xauthority");
        (void)mmgr_line_finish(&home);
    }
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(path_from_internal.file_read_at, PathFromCtx, .path = path, .from = 0ULL, .bytes_bytes = s_file,
                    .count_u64 = EMBED_SIZEOF(s_file), .got = &size))
    {
        return 0;
    }
    char own[256];
    own[0] = '\0';
    (void)kernel_gethostname(own, EMBED_SIZEOF(own) - 1u);
    own[EMBED_SIZEOF(own) - 1u] = '\0';
    char display[16];
    VerbaLinea display_line = {display, EMBED_SIZEOF(display), 0ULL};
    mmgr_line_decimal(&display_line, args->number, 1u);
    (void)mmgr_line_finish(&display_line);
    // the families of an address the file names: this machine by its name, and any machine
    static const unsigned int s_local = 256u;
    static const unsigned int s_wild = 65535u;
    for (unsigned long long at = 0ULL; at + 2ULL <= size;)
    {
        const unsigned int family = ((unsigned int)s_file[at] << 8u) | s_file[at + 1ULL];
        at += 2ULL;
        unsigned int lengths[4] = {0u, 0u, 0u, 0u};
        const unsigned char *fields[4] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
        for (unsigned int field = 0u; field < 4u; field += 1u)
        {
            fields[field] = EMBED_CALL(x11_authority_field, PosixClipboardCtx, .file = s_file, .size = size,
                                       .at_u64s = &at, .length = &lengths[field]);
            if (fields[field] == EMBED_NULL)
            {
                return 0;
            }
        }
        const int machine = (family == s_wild) || (args->host[0] != '\0') ||
                            ((family == s_local) && EMBED_CALL(x11_field_is, PosixClipboardCtx, .field = fields[0],
                                                               .length_value = lengths[0], .text = own));
        const int displayed = (lengths[1] == 0u) || EMBED_CALL(x11_field_is, PosixClipboardCtx, .field = fields[1],
                                                               .length_value = lengths[1], .text = display);
        if (machine && displayed &&
            EMBED_CALL(x11_field_is, PosixClipboardCtx, .field = fields[2], .length_value = lengths[2],
                       .text = "MIT-MAGIC-COOKIE-1") &&
            (lengths[3] == 16u))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->cookie, .src = fields[3], .bytes = 16u});
            return 1;
        }
    }
    return 0;
}

// the answer of the server to the setup of the connection, read. The call makes the id of the window from the ids
// that the server gives. It reads the root window and the max bytes that one request takes. The return is 1, or 0
// where the server refused the connection
EMBED_INLINE int x11_set_up(const PosixClipboardCtx *args)
{
    unsigned int *root = args->root;
    unsigned char head[8];
    unsigned char fixed[32];
    if (!EMBED_CALL(x11_receive, PosixClipboardCtx, .x11 = args->x11_out, .bytes_out = head, .size = EMBED_SIZEOF(head),
                    .wait = X11_WAIT) ||
        (head[0] != 1u))
    {
        return 0;
    }
    const unsigned long long length =
        (unsigned long long)EMBED_CALL(x11_get16, PosixClipboardCtx, .at_read = head + 6) * 4ULL;
    if ((length < 40ULL) || !EMBED_CALL(x11_receive, PosixClipboardCtx, .x11 = args->x11_out, .bytes_out = fixed,
                                        .size = EMBED_SIZEOF(fixed), .wait = X11_WAIT))
    {
        return 0;
    }
    const unsigned int base = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = fixed + 4);
    const unsigned int mask_bits = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = fixed + 8);
    const unsigned long long vendor =
        ((unsigned long long)EMBED_CALL(x11_get16, PosixClipboardCtx, .at_read = fixed + 16) + 3ULL) & ~3ULL;
    args->x11_out->request_max =
        (unsigned long long)EMBED_CALL(x11_get16, PosixClipboardCtx, .at_read = fixed + 18) * 4ULL;
    const unsigned long long formats = (unsigned long long)fixed[21] * 8ULL;
    unsigned char capacity[256];
    unsigned char screen[4];
    if (!EMBED_CALL(x11_pass, PosixClipboardCtx, .x11 = args->x11_out, .size = vendor + formats, .storage = capacity,
                    .capacity_bytes = EMBED_SIZEOF(capacity)) ||
        !EMBED_CALL(x11_receive, PosixClipboardCtx, .x11 = args->x11_out, .bytes_out = screen,
                    .size = EMBED_SIZEOF(screen), .wait = X11_WAIT))
    {
        return 0;
    }
    *root = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = screen);
    const unsigned long long read = 32ULL + vendor + formats + 4ULL;
    // the window's id is the first the server gives this client
    args->x11_out->window = base | (mask_bits & (~mask_bits + 1u));
    return (read <= length) && EMBED_CALL(x11_pass, PosixClipboardCtx, .x11 = args->x11_out, .size = length - read,
                                          .storage = capacity, .capacity_bytes = EMBED_SIZEOF(capacity));
}

// The longest request that the server takes, asked of it. BIG-REQUESTS gives a request a length of 32 bits, and the
// call turns it on for this connection. A server with no such extension keeps the bound of its setup. The return is 1,
// or 0 where the connection no longer exists
EMBED_INLINE int x11_long_requests(const PosixClipboardCtx *args)
{
    PlatformX11 *const x11 = args->x11_out;
    x11->whole_max = x11->request_max;
    unsigned char request[20];
    unsigned char reply[32];
    unsigned long long size = 0ULL;
    memor.set(&(MemoriaCfg){.dst = request, .val = 0, .bytes = EMBED_SIZEOF(request)});
    request[0] = (unsigned char)X11_QUERY_EXTENSION;
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = request + 2, .value = 5u);
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = request + 4, .value = 12u);
    memor.cpy(&(MemoriaCfg){.dst = request + 8, .src = "BIG-REQUESTS", .bytes = 12u});
    if (!EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = x11, .bytes = request, .size = EMBED_SIZEOF(request)) ||
        !EMBED_CALL(x11_reply, PosixClipboardCtx, .x11 = x11, .packet = reply, .extra = EMBED_NULL, .capacity = 0ULL,
                    .size_pointer = &size))
    {
        return 0;
    }
    if (reply[8] == 0u)
    {
        return 1;
    }
    // the reply names the opcode of the extension, and its one request is number 0
    request[0] = reply[9];
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = request + 2, .value = 1u);
    if (!EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = x11, .bytes = request, .size = 4ULL) ||
        !EMBED_CALL(x11_reply, PosixClipboardCtx, .x11 = x11, .packet = reply, .extra = EMBED_NULL, .capacity = 0ULL,
                    .size_pointer = &size))
    {
        return 0;
    }
    x11->whole_max = (unsigned long long)EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = reply + 8) * 4ULL;
    return 1;
}

// a connection made to the display and set up. The call makes a window of its own that hears its own property
// changes, and interns the atoms that this file names. The return is 1, or 0 where the call could not reach the
// display or the display refused it
static int x11_connect(const PosixClipboardCtx *args)
{
    char host[256];
    unsigned int number = 0u;
    args->x11_out->socket = EMBED_CALL(x11_display, PosixClipboardCtx, .host_out = host,
                                       .capacity_bytes_other = EMBED_SIZEOF(host), .number_pointer = &number)
                                ? EMBED_CALL(x11_socket, PosixClipboardCtx, .host = host, .number = number)
                                : -1;
    if (args->x11_out->socket < 0)
    {
        return 0;
    }
    args->x11_out->window = 0u;
    unsigned char cookie[16];
    const int authorized = EMBED_CALL(x11_cookie, PosixClipboardCtx, .host = host, .number = number, .cookie = cookie);
    unsigned char setup[48];
    memor.set(&(MemoriaCfg){.dst = setup, .val = 0, .bytes = EMBED_SIZEOF(setup)});
    setup[0] = 'l';
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = setup + 2, .value = 11u);
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = setup + 6, .value = authorized ? 18u : 0u);
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = setup + 8, .value = authorized ? 16u : 0u);
    if (authorized)
    {
        memor.cpy(&(MemoriaCfg){.dst = setup + 12, .src = "MIT-MAGIC-COOKIE-1", .bytes = 18u});
        memor.cpy(&(MemoriaCfg){.dst = setup + 32, .src = cookie, .bytes = 16u});
    }
    unsigned int root = 0u;
    int made = EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = args->x11_out, .bytes = setup,
                          .size = authorized ? 48ULL : 12ULL) &&
               EMBED_CALL(x11_set_up, PosixClipboardCtx, .x11_out = args->x11_out, .root = &root);
    unsigned char window[36];
    window[0] = (unsigned char)X11_CREATE_WINDOW;
    window[1] = 0u;
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = window + 2, .value = 9u);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = window + 4, .value = args->x11_out->window);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = window + 8, .value = root);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = window + 12, .value = 0u);
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = window + 16, .value = 1u);
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = window + 18, .value = 1u);
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = window + 20, .value = 0u);
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = window + 22, .value = X11_INPUT_ONLY);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = window + 24, .value = 0u);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = window + 28, .value = X11_EVENT_MASK);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = window + 32, .value = X11_PROPERTY_CHANGES);
    made = made &&
           EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = args->x11_out, .bytes = window, .size = EMBED_SIZEOF(window));
    {
        unsigned int at = 0u;
        while (made && (at < X11_NAMED))
        {
            unsigned char intern[8 + 32];
            const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = s_atom_names[at], .cap = 32u});
            const embed_word padded = (length + 3u) & ~(embed_word)3u;
            memor.set(&(MemoriaCfg){.dst = intern, .val = 0, .bytes = EMBED_SIZEOF(intern)});
            intern[0] = (unsigned char)X11_INTERN_ATOM;
            // a request's length in words is far below what 16 bits count
            EMBED_CALL(x11_put16, PosixClipboardCtx, .at = intern + 2, .value = (unsigned int)(2u + (padded / 4u)));
            EMBED_CALL(x11_put16, PosixClipboardCtx, .at = intern + 4, .value = (unsigned int)length);
            memor.cpy(&(MemoriaCfg){.dst = intern + 8, .src = s_atom_names[at], .bytes = length});
            made = EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = args->x11_out, .bytes = intern, .size = 8u + padded);
            at += 1u;
        }
    }
    {
        unsigned int at = 0u;
        while (made && (at < X11_NAMED))
        {
            unsigned char reply[32];
            unsigned long long size = 0ULL;
            made = EMBED_CALL(x11_reply, PosixClipboardCtx, .x11 = args->x11_out, .packet = reply, .extra = EMBED_NULL,
                              .capacity = 0ULL, .size_pointer = &size);
            args->x11_out->atom[at] = made ? EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = reply + 8) : 0u;
            at += 1u;
        }
    }
    made = made && EMBED_CALL(x11_long_requests, PosixClipboardCtx, .x11_out = args->x11_out);
    if (!made)
    {
        kernel_close(args->x11_out->socket);
        args->x11_out->socket = -1;
    }
    return made;
}

// the connection let go
EMBED_INLINE void x11_close(const PosixClipboardCtx *args)
{
    if (args->x11_out->socket >= 0)
    {
        kernel_close(args->x11_out->socket);
    }
    args->x11_out->socket = -1;
}

// `owner` made the owner of the clipboard, None where it is 0: 1, or 0 where the connection no longer exists
EMBED_INLINE int x11_owner_set(const PosixClipboardCtx *args)
{
    unsigned char request[16];
    request[0] = (unsigned char)X11_SET_OWNER;
    request[1] = 0u;
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = request + 2, .value = 4u);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 4, .value = args->owner);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 8, .value = args->x11->atom[X11_CLIPBOARD]);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 12, .value = 0u);
    return EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = args->x11, .bytes = request, .size = EMBED_SIZEOF(request));
}

// the question who owns the clipboard sent to the server: 1, or 0 where the connection no longer exists
EMBED_INLINE int x11_owner_ask(const PosixClipboardCtx *args)
{
    unsigned char request[8];
    request[0] = (unsigned char)X11_GET_OWNER;
    request[1] = 0u;
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = request + 2, .value = 2u);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 4, .value = args->x11->atom[X11_CLIPBOARD]);
    return EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = args->x11, .bytes = request, .size = EMBED_SIZEOF(request));
}

// 1 where the server names a window other than `window` as the owner of the clipboard, or none. 0 where it names
// `window` or gives no answer
EMBED_INLINE int x11_owner_other(const PosixClipboardCtx *args)
{
    unsigned char reply[32];
    unsigned long long got = 0ULL;
    return EMBED_CALL(x11_owner_ask, PosixClipboardCtx, .x11 = args->x11) &&
           EMBED_CALL(x11_reply, PosixClipboardCtx, .x11 = args->x11, .packet = reply, .extra = EMBED_NULL,
                      .capacity = 0ULL, .size_pointer = &got) &&
           (EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = reply + 8) != args->window);
}

// `size` bytes of `bytes` put as the property `property` of `window`, of `property_type` in units of `format` bits.
// They replace what the property had. The return is 1, or 0 where the connection no longer exists
EMBED_INLINE int x11_property_append(const PosixClipboardCtx *args)
{
    unsigned char request[28];
    const unsigned long long padded = (args->size + 3ULL) & ~3ULL;
    const unsigned long long words = 6ULL + (padded / 4ULL);
    // a request past 16 bits of words has 0 there, and its length with this word in the next one
    const unsigned int longer = (words > 0xffffULL) ? 4u : 0u;
    static const unsigned char s_pad[4] = {0u, 0u, 0u, 0u};
    request[0] = (unsigned char)X11_CHANGE_PROPERTY;
    request[1] = 0u;
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = request + 2, .value = (longer == 0u) ? (unsigned int)words : 0u);
    // the caller keeps the size below whole_max, and the words are below what 32 bits count. A short request writes its
    // window over them
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 4, .value = (unsigned int)(words + 1ULL));
    unsigned char *const body = request + longer;
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = body + 4, .value = args->window);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = body + 8, .value = args->property);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = body + 12, .value = args->property_type);
    body[16] = (unsigned char)args->format;
    body[17] = 0u;
    body[18] = 0u;
    body[19] = 0u;
    // the units of the bytes are below what 32 bits count, as the bytes are
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = body + 20,
               .value = (unsigned int)(args->size / (args->format / 8u)));
    return EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = args->x11, .bytes = request, .size = 24ULL + longer) &&
           x11_send(args) &&
           EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = args->x11, .bytes = s_pad, .size = padded - args->size);
}

// the property `property` of `window` deleted
EMBED_INLINE int x11_property_delete(const PosixClipboardCtx *args)
{
    unsigned char request[12];
    request[0] = (unsigned char)X11_DELETE_PROPERTY;
    request[1] = 0u;
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = request + 2, .value = 3u);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 4, .value = args->window);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 8, .value = args->property);
    return EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = args->x11, .bytes = request, .size = EMBED_SIZEOF(request));
}

// the next event of `type` for the window of this connection, of `property` where it is a property change. The call
// waits for it and skips every other event. The return is 1, or 0 where none came in time
EMBED_INLINE int x11_event(const PosixClipboardCtx *args)
{
    for (;;)
    {
        unsigned long long size = 0ULL;
        if (!EMBED_CALL(x11_packet, PosixClipboardCtx, .x11 = args->x11, .packet = args->packet, .extra = EMBED_NULL,
                        .capacity = 0ULL, .size_pointer = &size, .wait = X11_WAIT))
        {
            return 0;
        }
        const unsigned int received = args->packet[0] & 0x7fu;
        const int ours = (received == X11_SELECTION_NOTIFY) &&
                         (EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->packet + 8) == args->x11->window);
        const int changed =
            (received == PLATFORM_X11_PROPERTY_NOTIFY) &&
            (EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->packet + 4) == args->x11->window) &&
            (EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->packet + 8) == args->property) &&
            (args->packet[16] == 0u);
        if ((received == args->type) && (ours || changed))
        {
            return 1;
        }
    }
}

// The property that this connection reads the clipboard into, read whole and given to the read `to`, then deleted. Its
// type goes into `type` and its bytes into `size`, and `came` counts the bytes given. The bytes of a property of INCR
// are the size of the content, and the read gets none of them. The return is 1, or 0 where the call could not read it
EMBED_INLINE int x11_property_alloc(const PosixClipboardCtx *args)
{
    unsigned int *type = args->type_pointer;
    unsigned long long *size = args->size_pointer;
    // the piece lies in a cell of this call, as two threads can paste at once
    unsigned char *const piece = g_platform_guard->temporary_buf_alloc(X11_PIECE, g_platform_owner);
    int read = piece != EMBED_NULL;
    *size = 0ULL;
    int more = read;
    for (unsigned long long offset = 0ULL; more;)
    {
        unsigned char request[24];
        request[0] = (unsigned char)X11_GET_PROPERTY;
        request[1] = 0u;
        EMBED_CALL(x11_put16, PosixClipboardCtx, .at = request + 2, .value = 6u);
        EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 4, .value = args->x11->window);
        EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 8, .value = args->x11->atom[X11_PROPERTY]);
        EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 12, .value = 0u);
        // an offset in words is below what 32 bits count for any property a server holds
        EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 16, .value = (unsigned int)offset);
        EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 20, .value = X11_PIECE / 4u);
        unsigned char reply[32];
        unsigned long long got = 0ULL;
        read = EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = args->x11, .bytes = request,
                          .size = EMBED_SIZEOF(request)) &&
               EMBED_CALL(x11_reply, PosixClipboardCtx, .x11 = args->x11, .packet = reply, .extra = piece,
                          .capacity = X11_PIECE, .size_pointer = &got);
        if (!read)
        {
            break;
        }
        *type = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = reply + 8);
        const unsigned long long after = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = reply + 12);
        const unsigned long long bytes =
            (unsigned long long)EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = reply + 16) *
            ((reply[1] != 0u) ? reply[1] / 8u : 1u);
        const unsigned long long taken = (bytes < got) ? bytes : got;
        *size += taken;
        if (*type != args->x11->atom[X11_INCR])
        {
            // Explicit cast reads the bytes of the property as characters
            read = clipboard_window_given(args->to, (const char *)piece, taken);
            *args->came += taken;
        }
        more = read && (after != 0ULL);
        offset += got / 4ULL;
    }
    g_platform_guard->buf_release(piece, g_platform_owner);
    return read && EMBED_CALL(x11_property_delete, PosixClipboardCtx, .x11 = args->x11, .window = args->x11->window,
                              .property = args->x11->atom[X11_PROPERTY]);
}

// the content of the clipboard as `target`, given to the read `to`. The call reads a content that comes in pieces piece
// by piece, as INCR sends it. The return is 1, or 0 where its owner has none as `target` or does not answer in time
static int x11_convert(const PosixClipboardCtx *args)
{
    unsigned char request[24];
    request[0] = (unsigned char)X11_CONVERT;
    request[1] = 0u;
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = request + 2, .value = 6u);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 4, .value = args->x11->window);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 8, .value = args->x11->atom[X11_CLIPBOARD]);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 12, .value = args->target);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 16, .value = args->x11->atom[X11_PROPERTY]);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = request + 20, .value = 0u);
    unsigned char packet[32];
    if (!EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = args->x11, .bytes = request, .size = EMBED_SIZEOF(request)) ||
        !EMBED_CALL(x11_event, PosixClipboardCtx, .x11 = args->x11, .type = X11_SELECTION_NOTIFY, .property = 0u,
                    .packet = packet) ||
        (EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = packet + 20) == 0u))
    {
        return 0;
    }
    unsigned int type = 0u;
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(x11_property_alloc, PosixClipboardCtx, .x11 = args->x11, .to = args->to, .came = args->came,
                    .type_pointer = &type, .size_pointer = &size))
    {
        return 0;
    }
    if (type != args->x11->atom[X11_INCR])
    {
        return 1;
    }
    // The deletion of the INCR property asks for the first piece. The call reads each piece as the owner puts it, and a
    // piece of none ends the content
    for (size = 1ULL; size > 0ULL;)
    {
        if (!EMBED_CALL(x11_event, PosixClipboardCtx, .x11 = args->x11, .type = PLATFORM_X11_PROPERTY_NOTIFY,
                        .property = args->x11->atom[X11_PROPERTY], .packet = packet) ||
            !EMBED_CALL(x11_property_alloc, PosixClipboardCtx, .x11 = args->x11, .to = args->to, .came = args->came,
                        .type_pointer = &type, .size_pointer = &size))
        {
            return 0;
        }
    }
    return 1;
}

// One copy of this program. It has the bytes of its pages, the count of its holders, and the place and size of each
// form in `content`. The content fills the rest of the pages. `held` changes under the lock of the owner alone, and
// the rest never changes. Thus the thread that serves the copy reads it with no lock
typedef struct
{
    unsigned long long pages;
    unsigned int held;
    int has[CLIPBOARD_FORMS];
    unsigned long long at[CLIPBOARD_FORMS];
    unsigned long long size[CLIPBOARD_FORMS];
    char content[];
} X11Copied;

// A copy that goes to a program in pieces, as INCR sends it. It has the copy, the form and the bytes sent, then the
// window, the property and the type that take them. No copy marks a free place
typedef struct
{
    X11Copied *copied;
    unsigned int form;
    unsigned long long sent;
    unsigned int requestor;
    unsigned int property;
    unsigned int type;
} X11Sending;
// the programs that take a copy in pieces at once. One past them takes the place of the first
#define X11_SENDINGS 4u

// The first part goes between the threads, under `lock`. It is the copy that a paste of this program reads, and 1 in
// `changed` until the server hears of a change of it. `settled` is 1 once the server named `window` as the owner for
// that copy. Then come 1 in `serving` while the thread runs, 1 in `starting` until it reached the server, and the pipe
// that wakes it.
//
// The rest is the own of the thread that serves, and it alone writes to the connection. It holds the connection and the
// copy that the server knows of. Then come the questions for the owner that wait for a reply, and how many of them are
// older than the last change. Last are the copies that go in pieces, and the place that goes next
typedef struct
{
    embed_atomic_u32 lock;
    X11Copied *own;
    int changed;
    int settled;
    unsigned int window;
    int serving;
    int starting;
    int piped;
    int wake_pipe[2];
    Thread thread;
    PlatformX11 x11;
    X11Copied *offered;
    unsigned int asked;
    unsigned int asked_before;
    X11Sending sending[X11_SENDINGS];
    unsigned int sending_next;
} X11Owner;

static X11Owner s_owner;
static Wake s_started = WAKE_INIT;

// The lock covers a few words, never a call of the system but the yield. Thus a wait for it is short
static void owner_locked(void)
{
    while (EMBED_CALL(embed_atomic_u32_table.exchange, EmbedAtomicU32ExchangeCfg, .word = &s_owner.lock, .value = 1u) !=
           0u)
    {
        platform_thread_yield();
    }
}

static void owner_unlocked(void)
{
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_owner.lock, .value = 0u);
}

// ---- the copies ----

// a copy that one holder less keeps, its pages given back where it has no other. The caller does not have the lock
static void copied_let_go(X11Copied *copied)
{
    if (copied == EMBED_NULL)
    {
        return;
    }
    owner_locked();
    copied->held -= 1u;
    const int last = copied->held == 0u;
    owner_unlocked();
    if (last)
    {
        platform_pages_released(copied, copied->pages);
    }
}

// a copy of the forms that `args` gives, which its caller holds. EMBED_NULL where the system gives no pages
static X11Copied *copied_made(const ClipboardWindowCtx *args)
{
    unsigned long long bytes = EMBED_OFFSETOF(X11Copied, content);
    for (unsigned int form = 0u; form < CLIPBOARD_FORMS; form += 1u)
    {
        bytes += (args->bytes[form] != EMBED_NULL) ? args->size[form] : 0ULL;
    }
    X11Copied *const copied = (X11Copied *)platform_pages_mapped(bytes);
    if (copied == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    // the pages of the system start at 0
    copied->pages = bytes;
    copied->held = 1u;
    unsigned long long at = 0ULL;
    for (unsigned int form = 0u; form < CLIPBOARD_FORMS; form += 1u)
    {
        if (args->bytes[form] == EMBED_NULL)
        {
            continue;
        }
        copied->has[form] = 1;
        copied->at[form] = at;
        copied->size[form] = args->size[form];
        if (args->size[form] > 0ULL)
        {
            memor.cpy(&(MemoriaCfg){.dst = copied->content + at, .src = args->bytes[form], .bytes = args->size[form]});
        }
        at += args->size[form];
    }
    return copied;
}

// ---- the thread that serves the copy ----

// The most bytes of a content that one request takes. A request counts its words in 16 bits, and the words of its
// head are among them. Thus the bound of the server is below 256 KiB, and a longer piece breaks the connection
static unsigned long long owner_piece_max(void)
{
    const unsigned long long max = (s_owner.x11.request_max > 64ULL) ? s_owner.x11.request_max - 64ULL : 0ULL;
    return (max < X11_SENT_MAX) ? max : X11_SENT_MAX;
}

// The most bytes of a content that goes whole. The server takes a long request where it has BIG-REQUESTS. A program
// that takes a content in pieces can lose it. The window manager of wlroots 0.20 ends the paste where the pipe of its
// reader is full as a piece comes. Thus a content goes in pieces only past this bound
static unsigned long long owner_whole_max(void)
{
    const unsigned long long max = (s_owner.x11.whole_max > 64ULL) ? s_owner.x11.whole_max - 64ULL : 0ULL;
    return (max < X11_WHOLE_MAX) ? max : X11_WHOLE_MAX;
}

// the form of the copy that `target` asks for, or CLIPBOARD_FORMS where the copy has none as it
EMBED_INLINE unsigned int owner_form_get(const PosixClipboardCtx *args)
{
    const unsigned int *const atom = s_owner.x11.atom;
    const int text = (args->target == atom[X11_UTF8]) || (args->target == atom[X11_TEXT]) ||
                     (args->target == PLATFORM_X11_ATOM_STRING);
    unsigned int form = CLIPBOARD_FORMS;
    if (text)
    {
        form = CLIPBOARD_FORM_TEXT;
    }
    else if (args->target == atom[X11_URIS])
    {
        form = CLIPBOARD_FORM_URIS;
    }
    else if (args->target == atom[X11_COPIED])
    {
        form = CLIPBOARD_FORM_COPIED;
    }
    const int has = (form < CLIPBOARD_FORMS) && (s_owner.offered != EMBED_NULL) && s_owner.offered->has[form];
    return has ? form : CLIPBOARD_FORMS;
}

// the call tells the program that asked what it got: the property that holds it, or none where the call refused it
EMBED_INLINE void owner_notify(const PosixClipboardCtx *args)
{
    unsigned char event[44];
    memor.set(&(MemoriaCfg){.dst = event, .val = 0, .bytes = EMBED_SIZEOF(event)});
    event[0] = (unsigned char)X11_SEND_EVENT;
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = event + 2, .value = 11u);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = event + 4,
               .value = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->request + 12));
    event[12] = (unsigned char)X11_SELECTION_NOTIFY;
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = event + 16,
               .value = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->request + 4));
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = event + 20,
               .value = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->request + 12));
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = event + 24,
               .value = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->request + 16));
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = event + 28,
               .value = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->request + 20));
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = event + 32, .value = args->property);
    (void)EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = &s_owner.x11, .bytes = event, .size = EMBED_SIZEOF(event));
}

// a copy that goes in pieces let go, and its place free
static void owner_sending_ended(X11Sending *sending)
{
    X11Copied *const copied = sending->copied;
    *sending = (X11Sending){EMBED_NULL, 0u, 0ULL, 0u, 0u, 0u};
    copied_let_go(copied);
}

// a content of the copy that one request does not take begun in pieces. The property gets its size as INCR, and the
// deletion of that property asks for the first piece
EMBED_INLINE void owner_sending_begun(const PosixClipboardCtx *args)
{
    X11Sending *place = EMBED_NULL;
    for (unsigned int at = 0u; (place == EMBED_NULL) && (at < X11_SENDINGS); at += 1u)
    {
        place = (s_owner.sending[at].copied == EMBED_NULL) ? &s_owner.sending[at] : EMBED_NULL;
    }
    if (place == EMBED_NULL)
    {
        // a program that stopped in the middle of a paste asks for no more pieces, and its place goes to this one
        place = &s_owner.sending[s_owner.sending_next];
        s_owner.sending_next = (s_owner.sending_next + 1u) % X11_SENDINGS;
        owner_sending_ended(place);
    }
    // the window hears the property changes of the requestor, and its end
    unsigned char receive[16];
    receive[0] = (unsigned char)X11_CHANGE_WINDOW;
    receive[1] = 0u;
    EMBED_CALL(x11_put16, PosixClipboardCtx, .at = receive + 2, .value = 4u);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = receive + 4, .value = args->window);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = receive + 8, .value = X11_EVENT_MASK);
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = receive + 12, .value = X11_PROPERTY_CHANGES | X11_STRUCTURE_CHANGES);
    // the call puts the size of a content as the lower bound of INCR, cut to what 32 bits count
    const unsigned long long whole = s_owner.offered->size[args->form];
    unsigned char size[4];
    EMBED_CALL(x11_put32, PosixClipboardCtx, .at = size,
               .value = (whole < 0xffffffffULL) ? (unsigned int)whole : 0xffffffffu);
    (void)EMBED_CALL(x11_send, PosixClipboardCtx, .x11 = &s_owner.x11, .bytes = receive, .size = EMBED_SIZEOF(receive));
    (void)EMBED_CALL(x11_property_append, PosixClipboardCtx, .x11 = &s_owner.x11, .window = args->window,
                     .property = args->property, .property_type = s_owner.x11.atom[X11_INCR], .format = 32u,
                     .bytes = size, .size = EMBED_SIZEOF(size));
    owner_locked();
    s_owner.offered->held += 1u;
    owner_unlocked();
    *place = (X11Sending){s_owner.offered, args->form, 0ULL, args->window, args->property, args->property_type};
}

// the call answers the request of a program for the clipboard: the targets that it holds, or its content as the
// target asks. The call puts the answer whole on the property of the requestor. Past the capacity of one request, it
// writes the answer in pieces as INCR sends them
EMBED_INLINE void owner_request(const PosixClipboardCtx *args)
{
    const PlatformX11 *const x11 = &s_owner.x11;
    const unsigned int requestor = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->request + 12);
    const unsigned int target = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->request + 20);
    // an old program names no property, and gets its content in the property that its target names
    const unsigned int named = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->request + 24);
    const unsigned int property = (named != 0u) ? named : target;
    if (target == x11->atom[X11_TARGETS])
    {
        unsigned char targets[6 * 4];
        unsigned int count = 0u;
        const unsigned int offers[6] = {x11->atom[X11_TARGETS], x11->atom[X11_UTF8], PLATFORM_X11_ATOM_STRING,
                                        x11->atom[X11_TEXT],    x11->atom[X11_URIS], x11->atom[X11_COPIED]};
        for (unsigned int at = 0u; at < 6u; at += 1u)
        {
            if ((at == 0u) || (EMBED_CALL(owner_form_get, PosixClipboardCtx, .target = offers[at]) < CLIPBOARD_FORMS))
            {
                EMBED_CALL(x11_put32, PosixClipboardCtx, .at = targets + (count * 4u), .value = offers[at]);
                count += 1u;
            }
        }
        (void)EMBED_CALL(x11_property_append, PosixClipboardCtx, .x11 = x11, .window = requestor, .property = property,
                         .property_type = PLATFORM_X11_ATOM_ATOM, .format = 32u, .bytes = targets,
                         .size = count * 4ULL);
        EMBED_CALL(owner_notify, PosixClipboardCtx, .request = args->request, .property = property);
        return;
    }
    const unsigned int form = EMBED_CALL(owner_form_get, PosixClipboardCtx, .target = target);
    if (form >= CLIPBOARD_FORMS)
    {
        EMBED_CALL(owner_notify, PosixClipboardCtx, .request = args->request, .property = 0u);
        return;
    }
    const X11Copied *const copied = s_owner.offered;
    const unsigned int type = (target == x11->atom[X11_TEXT]) ? x11->atom[X11_UTF8] : target;
    if (copied->size[form] <= owner_whole_max())
    {
        (void)EMBED_CALL(x11_property_append, PosixClipboardCtx, .x11 = x11, .window = requestor, .property = property,
                         .property_type = type, .format = 8u, .bytes = copied->content + copied->at[form],
                         .size = copied->size[form]);
    }
    else
    {
        EMBED_CALL(owner_sending_begun, PosixClipboardCtx, .window = requestor, .property = property,
                   .property_type = type, .form = form);
    }
    EMBED_CALL(owner_notify, PosixClipboardCtx, .request = args->request, .property = property);
}

// the next piece of a copy that goes in pieces, as the requestor deleted the last. A piece of none ends the copy
EMBED_INLINE void owner_piece_send(const PosixClipboardCtx *args)
{
    const unsigned int window = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->event + 4);
    const unsigned int property = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = args->event + 8);
    X11Sending *sending = EMBED_NULL;
    for (unsigned int at = 0u; (args->event[16] == 1u) && (sending == EMBED_NULL) && (at < X11_SENDINGS); at += 1u)
    {
        X11Sending *const one = &s_owner.sending[at];
        const int asked = (one->copied != EMBED_NULL) && (one->requestor == window) && (one->property == property);
        sending = asked ? one : EMBED_NULL;
    }
    if (sending == EMBED_NULL)
    {
        return;
    }
    const X11Copied *const copied = sending->copied;
    const unsigned long long left = copied->size[sending->form] - sending->sent;
    const unsigned long long piece = (left < owner_piece_max()) ? left : owner_piece_max();
    (void)EMBED_CALL(x11_property_append, PosixClipboardCtx, .x11 = &s_owner.x11, .window = sending->requestor,
                     .property = sending->property, .property_type = sending->type, .format = 8u,
                     .bytes = copied->content + copied->at[sending->form] + sending->sent, .size = piece);
    sending->sent += piece;
    if (piece == 0ULL)
    {
        owner_sending_ended(sending);
    }
}

// the copies that go in pieces to a window that ended, let go
EMBED_INLINE void owner_requestor_ended(const PosixClipboardCtx *args)
{
    for (unsigned int at = 0u; at < X11_SENDINGS; at += 1u)
    {
        X11Sending *const one = &s_owner.sending[at];
        if ((one->copied != EMBED_NULL) && (one->requestor == args->window))
        {
            owner_sending_ended(one);
        }
    }
}

// The server asked who owns the clipboard, as it cleared this window or took a change. The clear can be older than the
// last copy of this program, and the clear does not tell. A window that takes the clipboard again from itself gets no
// clear
static void owner_asked(void)
{
    s_owner.asked += EMBED_CALL(x11_owner_ask, PosixClipboardCtx, .x11 = &s_owner.x11) ? 1u : 0u;
}

// the owner that the server names, `owner`. A reply to a question older than the last change says nothing. Where
// another window owns the clipboard, the copy of this program ends
EMBED_INLINE void owner_told(const PosixClipboardCtx *args)
{
    s_owner.asked -= (s_owner.asked > 0u) ? 1u : 0u;
    if (s_owner.asked_before > 0u)
    {
        s_owner.asked_before -= 1u;
        return;
    }
    if (args->owner == s_owner.x11.window)
    {
        owner_locked();
        s_owner.settled = !s_owner.changed;
        s_owner.window = s_owner.x11.window;
        owner_unlocked();
        return;
    }
    X11Copied *const offered = s_owner.offered;
    s_owner.offered = EMBED_NULL;
    X11Copied *before = EMBED_NULL;
    owner_locked();
    // a copy that the server does not know of yet takes the clipboard back in the next pass
    if (!s_owner.changed)
    {
        before = s_owner.own;
        s_owner.own = EMBED_NULL;
    }
    owner_unlocked();
    copied_let_go(before);
    copied_let_go(offered);
}

// a change of the copy told to the server: the clipboard taken for it, or let go for none. The return is 1, or 0
// where the connection no longer exists
static int owner_turn(void)
{
    owner_locked();
    const int changed = s_owner.changed;
    s_owner.changed = 0;
    X11Copied *const own = s_owner.own;
    if (changed && (own != EMBED_NULL))
    {
        own->held += 1u;
    }
    owner_unlocked();
    if (!changed)
    {
        return 1;
    }
    X11Copied *const before = s_owner.offered;
    s_owner.offered = own;
    s_owner.asked_before = s_owner.asked;
    copied_let_go(before);
    if (!EMBED_CALL(x11_owner_set, PosixClipboardCtx, .x11 = &s_owner.x11,
                    .owner = (own != EMBED_NULL) ? s_owner.x11.window : 0u))
    {
        return 0;
    }
    // the reply tells that the server has the change
    if (own != EMBED_NULL)
    {
        owner_asked();
    }
    return 1;
}

// One thing that the server sent taken: 1, or 0 where the connection no longer exists
static int owner_packet_taken(void)
{
    unsigned char packet[32];
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(x11_packet, PosixClipboardCtx, .x11 = &s_owner.x11, .packet = packet, .extra = EMBED_NULL,
                    .capacity = 0ULL, .size_pointer = &size, .wait = X11_WAIT))
    {
        return 0;
    }
    const unsigned int type = packet[0] & 0x7fu;
    if (type == X11_SELECTION_CLEAR)
    {
        owner_asked();
    }
    else if (type == X11_REPLY)
    {
        EMBED_CALL(owner_told, PosixClipboardCtx,
                   .owner = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = packet + 8));
    }
    else if (type == X11_SELECTION_REQUEST)
    {
        EMBED_CALL(owner_request, PosixClipboardCtx, .request = packet);
    }
    else if (type == PLATFORM_X11_PROPERTY_NOTIFY)
    {
        EMBED_CALL(owner_piece_send, PosixClipboardCtx, .event = packet);
    }
    else if (type == X11_DESTROY_NOTIFY)
    {
        EMBED_CALL(owner_requestor_ended, PosixClipboardCtx,
                   .window = EMBED_CALL(x11_get32, PosixClipboardCtx, .at_read = packet + 8));
    }
    return 1;
}

// The copies of this program served until the connection ends. The thread stays where another program takes the
// clipboard, and the next copy wakes it
static void owner_run(void *context)
{
    (void)context;
    int serving = EMBED_CALL(x11_connect, PosixClipboardCtx, .x11_out = &s_owner.x11) && owner_turn();
    if (serving)
    {
        s_owner.starting = 0;
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_started);
    }
    while (serving)
    {
        KernelWait waits[2] = {{s_owner.x11.socket, KERNEL_POLLIN, 0}, {s_owner.wake_pipe[0], KERNEL_POLLIN, 0}};
        const int ready = kernel_poll(waits, 2u, -1);
        if (ready <= 0)
        {
            continue;
        }
        if (waits[1].revents != 0)
        {
            char drained[64];
            (void)kernel_read(s_owner.wake_pipe[0], drained, EMBED_SIZEOF(drained));
        }
        serving = owner_turn() && ((waits[0].revents == 0) || owner_packet_taken());
    }
    EMBED_CALL(x11_close, PosixClipboardCtx, .x11_out = &s_owner.x11);
    for (unsigned int at = 0u; at < X11_SENDINGS; at += 1u)
    {
        owner_sending_ended(&s_owner.sending[at]);
    }
    X11Copied *const offered = s_owner.offered;
    s_owner.offered = EMBED_NULL;
    s_owner.asked = 0u;
    s_owner.asked_before = 0u;
    owner_locked();
    X11Copied *const own = s_owner.own;
    s_owner.own = EMBED_NULL;
    s_owner.changed = 0;
    s_owner.serving = 0;
    owner_unlocked();
    copied_let_go(offered);
    copied_let_go(own);
    s_owner.starting = 0;
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_started);
}

// ---- the calls on the clipboard of X11 ----

// `copied` in the place of the copy that a paste reads, or none for a clear. The call tells the thread that serves, or
// starts it where it does not run. The return is 1, or 0 where the call could not reach the display
static int owner_changed(X11Copied *copied)
{
    owner_locked();
    X11Copied *const before = s_owner.own;
    s_owner.own = copied;
    s_owner.changed = 1;
    s_owner.settled = 0;
    const int start = !s_owner.serving;
    s_owner.serving = 1;
    s_owner.starting = start ? 1 : s_owner.starting;
    owner_unlocked();
    copied_let_go(before);
    if (!start)
    {
        const char one = 1;
        (void)kernel_write(s_owner.wake_pipe[1], &one, 1u);
        return 1;
    }
    // the pipe stays open from the first copy on
    s_owner.piped = s_owner.piped || (kernel_pipe2(s_owner.wake_pipe, KERNEL_O_CLOEXEC) == 0);
    unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_started);
    s_owner.thread = (Thread){.run = owner_run, .priority = PLATFORM_PRIORITY_WORK};
    if (!s_owner.piped || !EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_owner.thread))
    {
        owner_locked();
        X11Copied *const own = s_owner.own;
        s_owner.own = EMBED_NULL;
        s_owner.changed = 0;
        s_owner.serving = 0;
        s_owner.starting = 0;
        owner_unlocked();
        copied_let_go(own);
        return 0;
    }
    while (s_owner.starting)
    {
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_started, .seen = wake_seen);
        wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_started);
    }
    owner_locked();
    const int serving = s_owner.serving;
    owner_unlocked();
    return serving;
}

static int x11_clipboard_put(const ClipboardWindowCtx *args)
{
    X11Copied *const copied = copied_made(args);
    return (copied != EMBED_NULL) && owner_changed(copied);
}

static void x11_clipboard_clear(void)
{
    (void)owner_changed(EMBED_NULL);
}

// The content of the clipboard, given to the read `args`. A copy of this program that the server has not confirmed yet
// is the last one, and it goes as it is. Once the server confirmed it, another program can take the clipboard before
// the thread that serves hears of it. The read thus asks the server first
static int x11_clipboard_read(const ClipboardWindowCtx *args)
{
    owner_locked();
    X11Copied *own = s_owner.own;
    const int settled = s_owner.settled;
    const unsigned int window = s_owner.window;
    if (own != EMBED_NULL)
    {
        own->held += 1u;
    }
    owner_unlocked();
    PlatformX11 x11;
    int connected = 0;
    if ((own == EMBED_NULL) || settled)
    {
        connected = EMBED_CALL(x11_connect, PosixClipboardCtx, .x11_out = &x11);
    }
    if ((own != EMBED_NULL) && connected)
    {
        const int other = EMBED_CALL(x11_owner_other, PosixClipboardCtx, .x11 = &x11, .window = window);
        if (other)
        {
            copied_let_go(own);
            own = EMBED_NULL;
        }
        else
        {
            EMBED_CALL(x11_close, PosixClipboardCtx, .x11_out = &x11);
        }
    }
    if (own != EMBED_NULL)
    {
        // a clipboard that this program owns holds the forms it put, and no other
        const int read = own->has[args->form] &&
                         clipboard_window_given(args, own->content + own->at[args->form], own->size[args->form]);
        copied_let_go(own);
        return read;
    }
    static const unsigned int s_atoms[CLIPBOARD_FORMS] = {X11_UTF8, X11_URIS, X11_COPIED};
    // a content that stopped after its first bytes gets no second read as another target
    unsigned long long came = 0ULL;
    const int read = connected && (EMBED_CALL(x11_convert, PosixClipboardCtx, .x11 = &x11,
                                              .target = x11.atom[s_atoms[args->form]], .to = args, .came = &came) ||
                                   ((came == 0ULL) && (args->form == CLIPBOARD_FORM_TEXT) &&
                                    EMBED_CALL(x11_convert, PosixClipboardCtx, .x11 = &x11,
                                               .target = PLATFORM_X11_ATOM_STRING, .to = args, .came = &came)));
    EMBED_CALL(x11_close, PosixClipboardCtx, .x11_out = &x11);
    return read;
}

// ---- the calls of the command line ----

static const ClipboardWindow s_x11_clipboard = {x11_clipboard_put, x11_clipboard_read, x11_clipboard_clear};

// the clipboard of the program's window, or the one of X11 where no window has one
static const ClipboardWindow *clipboard_calls(void)
{
    const ClipboardWindow *const window = clipboard_window();
    return (window != EMBED_NULL) ? window : &s_x11_clipboard;
}

int command_line_clipboard_text_read(const Ctx *args)
{
    return EMBED_CALL(clipboard_calls()->read, ClipboardWindowCtx, .form = CLIPBOARD_FORM_TEXT,
                      .out = args->text_verba_linea_pointer);
}

int clipboard_bytes_each(const ClipboardEachCtx *args)
{
    return EMBED_CALL(clipboard_calls()->read, ClipboardWindowCtx, .form = CLIPBOARD_FORM_TEXT, .each = args->each,
                      .context = args->context);
}

int command_line_clipboard_text_write(const SizeTextCtx *args)
{
    return EMBED_CALL(clipboard_calls()->put, ClipboardWindowCtx, .bytes = {args->text}, .size = {args->size});
}

int command_line_clipboard_files_append(const CountCtx *args)
{
    // a URI writes each byte of a path as 3 bytes at max, and each path adds its scheme and a line end
    const unsigned long long uri_capacity = (unsigned long long)args->count * ((3ULL * PATH_MAX_LEN) + 16ULL);
    const unsigned long long text_capacity = (unsigned long long)args->count * (PATH_MAX_LEN + 1ULL);
    char *const uris_cell = g_platform_guard->temporary_buf_alloc(uri_capacity + 1ULL, g_platform_owner);
    char *const copied_cell = g_platform_guard->temporary_buf_alloc(uri_capacity + 8ULL, g_platform_owner);
    char *const text_cell = g_platform_guard->temporary_buf_alloc(text_capacity + 1ULL, g_platform_owner);
    VerbaLinea uris = mmgr_line_over(uris_cell, uri_capacity + 1ULL);
    VerbaLinea copied = mmgr_line_over(copied_cell, uri_capacity + 8ULL);
    VerbaLinea text = mmgr_line_over(text_cell, text_capacity + 1ULL);
    mmgr_line_put(&copied, args->cut ? "cut" : "copy");
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(clipboard_uri_write, PosixClipboardCtx, .out = &uris, .path = args->paths[at]);
        mmgr_line_put(&uris, "\r\n");
        mmgr_line_ch(&copied, '\n');
        EMBED_CALL(clipboard_uri_write, PosixClipboardCtx, .out = &copied, .path = args->paths[at]);
        mmgr_line_put(&text, (at > 0u) ? "\n" : "");
        mmgr_line_put(&text, args->paths[at]);
    }
    const int put = mmgr_line_ok(&uris) && mmgr_line_ok(&copied) && mmgr_line_ok(&text) &&
                    EMBED_CALL(clipboard_calls()->put, ClipboardWindowCtx, .bytes = {text.out, uris.out, copied.out},
                               .size = {text.at, uris.at, copied.at});
    g_platform_guard->buf_release(uris.out, g_platform_owner);
    g_platform_guard->buf_release(copied.out, g_platform_owner);
    g_platform_guard->buf_release(text.out, g_platform_owner);
    return put;
}

// The files of the copied-files target of GNOME, `size` bytes of `list`, whose first line is `cut` or `copy`. The call
// gives each file to `each`, with 1 in `cut` where the user cut them. The return is how many.
//
// A program can answer a request for this target with a list of URIs that has no such line, as xclip does. The first
// line then names a file too, and the list does not say whether the files move
EMBED_INLINE unsigned int clipboard_copied_read(const PosixClipboardCtx *args)
{
    const int moved = (args->size >= 3ULL) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->list, .other = "cut", .bytes = 3u) == 0);
    const int kept = (args->size >= 4ULL) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->list, .other = "copy", .bytes = 4u) == 0);
    const unsigned long long word = moved ? 3ULL : (kept ? 4ULL : 0ULL);
    // the word is a line of its own, and the list can end after it
    const int named = (word != 0ULL) && ((word == args->size) || (args->list[word] == '\n'));
    const unsigned long long first = named ? ((word == args->size) ? word : (word + 1ULL)) : 0ULL;
    *args->cut = named ? moved : -1;
    return EMBED_CALL(clipboard_uris_read, PosixClipboardCtx, .list = args->list + first, .size = args->size - first,
                      .each = args->each, .context = args->context);
}

unsigned int command_line_clipboard_files_read(const EachCtx *args)
{
    *args->cut_pointer = -1;
    // the list lies in pages of the system, which commits only those that it fills
    char *const pages = (char *)platform_pages_mapped(CLIPBOARD_LIST_BYTES);
    if (pages == EMBED_NULL)
    {
        return 0u;
    }
    const ClipboardWindow *const clipboard = clipboard_calls();
    unsigned int count = 0u;
    VerbaLinea list = mmgr_line_over(pages, CLIPBOARD_LIST_BYTES);
    if (EMBED_CALL(clipboard->read, ClipboardWindowCtx, .form = CLIPBOARD_FORM_COPIED, .out = &list))
    {
        count = mmgr_line_ok(&list)
                    ? EMBED_CALL(clipboard_copied_read, PosixClipboardCtx, .list = list.out, .size = list.at,
                                 .each = args->each, .context = args->context, .cut = args->cut_pointer)
                    : 0u;
    }
    else
    {
        list = mmgr_line_over(pages, CLIPBOARD_LIST_BYTES);
        const int read = EMBED_CALL(clipboard->read, ClipboardWindowCtx, .form = CLIPBOARD_FORM_URIS, .out = &list) &&
                         mmgr_line_ok(&list);
        count = read ? EMBED_CALL(clipboard_uris_read, PosixClipboardCtx, .list = list.out, .size = list.at,
                                  .each = args->each, .context = args->context)
                     : 0u;
    }
    platform_pages_released(pages, CLIPBOARD_LIST_BYTES);
    return count;
}

void clipboard_clear(void)
{
    clipboard_calls()->clear();
}

void clipboard_units_released(void)
{
    // a put copies the text out of the pages, and the clipboard serves nothing from them
}

int clipboard_units_put(const ClipboardUnitsCtx *args)
{
    (void)args;
    unsigned long long size = 0ULL;
    const char *const text = clipboard_units_text_made() ? clipboard_units_text(&size) : EMBED_NULL;
    const int put =
        (text != EMBED_NULL) && EMBED_CALL(clipboard_calls()->put, ClipboardWindowCtx, .bytes = {text}, .size = {size});
    // the clipboard has a copy of its own, and the pages go
    clipboard_units_pages_free();
    return put;
}
#endif
