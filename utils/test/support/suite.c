// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// suite.c: what each Unity suite shares, of export and of each repository over it
#include "suite.h"
#include "embed_types.h"
#include "platform/platform.h"
#include "platform/posix/posix_kernel.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_confine.h"
#include "platform/posix/linux/linux_kernel.h"
#endif

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "base/pool/pool.h"
#include "codecs/zip/zip.h"
#include "endian/endian.h"
#include "text/text.h"

// ORIOR_CELLS_OWNERS set: the pool's report and MMgr's owner table written as the process ends, each owner's bytes now
// and its peak
static void owners_written(void)
{
    char requested[8];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_CELLS_OWNERS",
                    .value_out = requested, .capacity = EMBED_SIZEOF(requested)))
    {
        return;
    }
    static char s_owners[256ULL * 1024ULL];
    VerbaLinea owners = {s_owners, EMBED_SIZEOF(s_owners), 0ULL};
    mmgr_line_put(&owners, "cells pool ");
    pool_usage_write(&owners);
    mmgr_line_ch(&owners, '\n');
    mmgr_line_put(&owners, "cells owners ");
    pool_owners_write(&owners);
    mmgr_line_ch(&owners, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = owners.out,
               .length = mmgr_line_ok(&owners) ? owners.at : 0ULL);
}

unsigned int cli_unity_words_crc(const unsigned int *words, unsigned long long count)
{
    static unsigned char s_bytes[1u << 20u];
    TEST_ASSERT_TRUE((4ULL * count) <= EMBED_SIZEOF(s_bytes));
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = s_bytes + (4ULL * at), .val = words[at],
                         .width = MMGR_ENDIAN_32);
    }
    // a CRC-32 has 32 bits
    return (unsigned int)zip_crc32(s_bytes, 4ULL * count);
}

int cli_unity_peers(void)
{
#if defined(KERNEL_IOS)
    return 0;
#else
    return 1;
#endif
}

void cli_unity_begun(void)
{
    static int s_begun;
    if (!s_begun)
    {
        (void)pool_made(POOL_BYTES);
        (void)platform_at_close(owners_written);
        s_begun = 1;
    }
}

void cli_unity_folder(const char *name, char *full)
{
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = name, .full = full,
                    .capacity = PATH_MAX_LEN))
    {
        memor.cpy(&(MemoriaCfg){.dst = full, .src = name, .bytes = CLI_UNITY_LENGTH(name) + 1ULL});
    }
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = full);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = full);
}

void cli_unity_file(const char *root, const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = text, .size = CLI_UNITY_LENGTH(text)),
                             name);
}

// The cells that fill the temporary tier and the persistent tier, their count and their owner
static struct
{
    void *cell[1u << 16u];
    unsigned int count;
    const CellOwner *owner;
} s_unity_fill;

void cli_unity_pool_filled(const CellOwner *owner)
{
    s_unity_fill.count = 0u;
    s_unity_fill.owner = owner;
    // The two tiers share one block in a program with no regions. A program that has regions keeps the temporary tier
    // in them, and its persistent tier has room of its own
    for (unsigned int tier = 0u; tier < 2u; tier += 1u)
    {
        for (unsigned long long size = 1ULL << 32u; (size >= 8ULL) && (s_unity_fill.count < (1u << 16u));)
        {
            void *const cell = (tier == 0u) ? g_platform_guard->temporary_buf_alloc(size, owner)
                                            : g_platform_guard->persistent_buf_alloc(size, owner);
            if (cell == EMBED_NULL)
            {
                size /= 2ULL;
                continue;
            }
            s_unity_fill.cell[s_unity_fill.count] = cell;
            s_unity_fill.count += 1u;
        }
    }
}

void cli_unity_pool_emptied(void)
{
    for (unsigned int at = 0u; at < s_unity_fill.count; at += 1u)
    {
        g_platform_guard->buf_release(s_unity_fill.cell[at], s_unity_fill.owner);
    }
    s_unity_fill.count = 0u;
}

#if defined(__linux__)
// the refusals of one child at most, each of 5 instructions of the filter
#define REFUSALS_MAX 16u

// The filter of `refusals` taken by the thread that calls, for good: 1, or 0. With `flags` as REFUSALS_OF_ALL, each
// other thread of the process takes it too
#define REFUSALS_OF_ALL 1L
static int refusals_taken(const CliUnityRefusal *refusals, unsigned int count, long flags)
{
    ConfineStep steps[(REFUSALS_MAX * 5u) + 1u];
    unsigned int made = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int any = refusals[at].argument == 0u;
        // the low half of an argument is its second half in the order of bytes of a big processor
        const unsigned int place = (unsigned int)EMBED_OFFSETOF(ConfineCall, arguments) +
                                   (any ? 0u : (8u * (refusals[at].argument - 1u))) + (EMBED_BIG_ENDIAN ? 4u : 0u);
        steps[made] = (ConfineStep){CONFINE_LOAD_WORD, 0u, 0u, (embed_u32)EMBED_OFFSETOF(ConfineCall, call)};
        steps[made + 1u] = (ConfineStep){CONFINE_JUMP_EQUAL, 0u, 3u, (embed_u32)refusals[at].call};
        steps[made + 2u] = (ConfineStep){CONFINE_LOAD_WORD, 0u, 0u, place};
        // a refusal of every call of the number holds for each value of the argument
        steps[made + 3u] = any ? (ConfineStep){CONFINE_JUMP_LEAST, 0u, 1u, 0u}
                               : (ConfineStep){CONFINE_JUMP_EQUAL, 0u, 1u, refusals[at].value};
        steps[made + 4u] = (ConfineStep){CONFINE_ANSWER, 0u, 0u, CONFINE_ERROR | (embed_u32)refusals[at].error};
        made += 5u;
    }
    steps[made] = (ConfineStep){CONFINE_ANSWER, 0u, 0u, CONFINE_ALLOWS};
    const ConfineFilter filter = {(embed_u16)(made + 1u), steps};
    return (linux_call6(LINUX_CALL_PRCTL, CONFINE_NO_NEW_RIGHTS, 1L, 0L, 0L, 0L, 0L) == 0L) &&
           (linux_call6(LINUX_CALL_SECCOMP, CONFINE_FILTER_SET, flags, (long)&filter, 0L, 0L, 0L) == 0L);
}

int cli_unity_refused_now(const CliUnityRefusal *refusals, unsigned int count)
{
    return (count <= REFUSALS_MAX) && refusals_taken(refusals, count, REFUSALS_OF_ALL);
}

int cli_unity_refused(const CliUnityRefusal *refusals, unsigned int count, int (*run)(void))
{
    const kernel_pid child = (count <= REFUSALS_MAX) ? kernel_fork() : -1;
    if (child == 0)
    {
        kernel_exit(refusals_taken(refusals, count, 0L) ? run() : 255);
    }
    int status = 0;
    return ((child > 0) && (kernel_waitpid(child, &status, 0) == child) && KERNEL_WIFEXITED(status))
               ? KERNEL_WEXITSTATUS(status)
               : -1;
}
#endif

#if defined(__linux__)
// The guard of the pool as it was, the number of the take to refuse, and the takes so far. A number of 0 refuses none
static struct
{
    MinimumSecurityGuard guard;
    embed_atomic_u32 takes;
    embed_u32 refused;
    int onward;
    int begun;
} s_unity_takes;

// one take counted: 1 where the pool refuses it. With `onward`, the pool refuses each later take too
static int take_counted(void)
{
    const embed_u32 before = EMBED_CALL(embed_atomic_u32_table.fetch_add, EmbedAtomicU32FetchAddCfg,
                                        .word = &s_unity_takes.takes, .value = 1u);
    return (s_unity_takes.refused != 0u) &&
           (s_unity_takes.onward ? ((before + 1u) >= s_unity_takes.refused) : ((before + 1u) == s_unity_takes.refused));
}

static void *take_persistent(embed_word size, const CellOwner *owner)
{
    return take_counted() ? EMBED_NULL : s_unity_takes.guard.persistent_buf_alloc(size, owner);
}

static void *take_temporary(embed_word size, const CellOwner *owner)
{
    return take_counted() ? EMBED_NULL : s_unity_takes.guard.temporary_buf_alloc(size, owner);
}

static const CarcerMovableEntry *take_movable(embed_word size, const CellOwner *owner)
{
    return take_counted() ? EMBED_NULL : s_unity_takes.guard.movable_buf_alloc(size, owner);
}

void cli_unity_take_refused(unsigned int at)
{
    if (!s_unity_takes.begun)
    {
        // the table lies in pages that the program only reads, and each page of it opens for the write
        const embed_word page = (embed_word)platform_page_bytes();
        const embed_word table = (embed_word)g_platform_guard;
        const embed_word first = table & ~(page - 1u);
        const embed_word end = (table + EMBED_SIZEOF(MinimumSecurityGuard) + page - 1u) & ~(page - 1u);
        TEST_ASSERT_EQUAL_INT(0, kernel_mprotect((void *)first, end - first, KERNEL_PROT_READ | KERNEL_PROT_WRITE));
        memor.cpy(&(MemoriaCfg){
            .dst = &s_unity_takes.guard, .src = g_platform_guard, .bytes = EMBED_SIZEOF(MinimumSecurityGuard)});
        MinimumSecurityGuard counted = s_unity_takes.guard;
        counted.persistent_buf_alloc = take_persistent;
        counted.temporary_buf_alloc = take_temporary;
        counted.movable_buf_alloc = take_movable;
        memor.cpy(&(MemoriaCfg){.dst = (void *)table, .src = &counted, .bytes = EMBED_SIZEOF(MinimumSecurityGuard)});
        s_unity_takes.begun = 1;
    }
    s_unity_takes.refused = 0u;
    s_unity_takes.onward = 0;
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_unity_takes.takes, .value = 0u);
    s_unity_takes.refused = at;
}

int cli_unity_take_ended(void)
{
    const embed_u32 takes =
        EMBED_CALL(embed_atomic_u32_table.load, EmbedAtomicU32LoadCfg, .word = &s_unity_takes.takes);
    const int refused = (s_unity_takes.refused != 0u) && (takes >= s_unity_takes.refused);
    s_unity_takes.refused = 0u;
    return refused;
}
#endif

#if defined(__linux__)
// the exit code of a child that reached no refusal, added to the answer of its run
#define SWEPT_ENDED 128

// what a failure of a sweep of the takes says of its run, with one take refused and with the later ones too
static const char *const s_swept_takes[2] = {"the run with this take refused: ",
                                             "the run with this take and each later one refused: "};

// one run of a sweep judged: a failure tells the number of the refusal and what the run gave
static void swept_judged(const char *refused, unsigned int at, int answer)
{
    char why[NAME_MAX_LEN];
    VerbaLinea line = mmgr_line_over(why, sizeof(why));
    mmgr_line_put(&line, refused);
    mmgr_line_decimal(&line, at, 1u);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, answer, why);
}
void cli_unity_takes_swept(const CellOwner *owner, int (*run)(void))
{
    const unsigned long long before = mmgr_owner_in_use(owner);
    unsigned int at = 1u;
    for (int refused = 1; refused; at += 1u)
    {
        // the take alone, and then the take with each later one, as a pool with no room refuses them
        for (int onward = 0; onward < 2; onward += 1)
        {
            cli_unity_take_refused(at);
            s_unity_takes.onward = onward;
            const int answer = run();
            const int ended = cli_unity_take_ended();
            refused = (onward != 0) ? refused : ended;
            swept_judged(s_swept_takes[onward], at, answer);
            TEST_ASSERT_EQUAL_UINT_MESSAGE(at, (mmgr_owner_in_use(owner) == before) ? at : 0u,
                                           "the cells that the run with this take refused left");
        }
    }
}
#endif

#if defined(__linux__)
void cli_unity_takes_swept_apart(int (*run)(void))
{
    int refused = 1;
    for (unsigned int at = 1u; refused; at += 1u)
    {
        for (int onward = 0; onward < 2; onward += 1)
        {
            const kernel_pid child = kernel_fork();
            if (child == 0)
            {
                cli_unity_take_refused(at);
                s_unity_takes.onward = onward;
                const int answer = run();
                kernel_exit(answer + (cli_unity_take_ended() ? 0 : SWEPT_ENDED));
            }
            int status = 0;
            const int ended = (child > 0) && (kernel_waitpid(child, &status, 0) == child) && KERNEL_WIFEXITED(status);
            const int code = ended ? KERNEL_WEXITSTATUS(status) : 1;
            swept_judged(s_swept_takes[onward], at, code % SWEPT_ENDED);
            refused = (onward != 0) ? refused : (code < SWEPT_ENDED);
        }
    }
}
#endif

#if CLI_UNITY_CALLS_SWEPT
// the sixth argument that marks a call of the handler, which the filter lets pass
#define SWEPT_MARK 0x5A17C3E1L
// the signal of a call that a filter stops, the answer of a filter that sends it, and the count of the calls
#define SWEPT_SIGNAL 31
#define SWEPT_STOPS 0x00030000u
#define SWEPT_CALLS (EMBED_SIZEOF(s_swept_calls) / EMBED_SIZEOF(s_swept_calls[0]))

// The registers of the thread that a signal stops, from the start of the record that the handler gets. They come after
// the flags, the link and the stack of the record
typedef struct
{
    unsigned char before[40];
    long r8;
    long r9;
    long r10;
    long kept[5];
    long rdi;
    long rsi;
    long rbp;
    long rbx;
    long rdx;
    long rax;
} SweptRegisters;

// the calls that the filter stops
static const long s_swept_calls[] = {
    LINUX_CALL_READ,        LINUX_CALL_WRITE,      LINUX_CALL_PREAD64,       LINUX_CALL_PWRITE64,
    LINUX_CALL_LSEEK,       LINUX_CALL_OPENAT,     LINUX_CALL_STATX,         LINUX_CALL_FTRUNCATE,
    LINUX_CALL_FSYNC,       LINUX_CALL_MKDIRAT,    LINUX_CALL_UNLINKAT,      LINUX_CALL_RENAMEAT2,
    LINUX_CALL_LINKAT,      LINUX_CALL_SYMLINKAT,  LINUX_CALL_READLINKAT,    LINUX_CALL_FCHMODAT,
    LINUX_CALL_UTIMENSAT,   LINUX_CALL_GETDENTS64, LINUX_CALL_IOCTL,         LINUX_CALL_FCNTL,
    LINUX_CALL_FLOCK,       LINUX_CALL_PIPE2,      LINUX_CALL_DUP3,          LINUX_CALL_SOCKET,
    LINUX_CALL_CONNECT,     LINUX_CALL_BIND,       LINUX_CALL_LISTEN,        LINUX_CALL_ACCEPT4,
    LINUX_CALL_GETSOCKNAME, LINUX_CALL_SETSOCKOPT, LINUX_CALL_GETSOCKOPT,    LINUX_CALL_SOCKETPAIR,
    LINUX_CALL_PPOLL,       LINUX_CALL_EVENTFD2,   LINUX_CALL_INOTIFY_INIT1, LINUX_CALL_INOTIFY_ADD_WATCH,
    LINUX_CALL_GETCWD,      LINUX_CALL_CHDIR,      LINUX_CALL_MEMFD_CREATE,  LINUX_CALL_SENDTO,
    LINUX_CALL_SENDMSG,     LINUX_CALL_RECVMSG};

// the number of the call to refuse, its error, and the calls so far
static unsigned int s_swept_at;
static int s_swept_error;
static embed_atomic_u32 s_swept_made = EMBED_ATOMIC_INIT(0u);

// One call that the filter stopped. The handler gives the error, or it makes the call itself with the mark
static void swept_call(int number, void *info, void *context)
{
    SweptRegisters *const at = (SweptRegisters *)context;
    (void)number;
    (void)info;
    const embed_u32 before =
        EMBED_CALL(embed_atomic_u32_table.fetch_add, EmbedAtomicU32FetchAddCfg, .word = &s_swept_made, .value = 1u);
    at->rax = ((before + 1u) == s_swept_at)
                  ? -(long)s_swept_error
                  : linux_call6(at->rax, at->rdi, at->rsi, at->rdx, at->r10, at->r8, SWEPT_MARK);
}

// the filter of the calls taken by this process for good: 1, or 0
static int swept_taken(void)
{
    ConfineStep steps[SWEPT_CALLS + 6u];
    const unsigned int count = (unsigned int)SWEPT_CALLS;
    steps[0] = (ConfineStep){CONFINE_LOAD_WORD, 0u, 0u, (embed_u32)EMBED_OFFSETOF(ConfineCall, call)};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        steps[at + 1u] = (ConfineStep){CONFINE_JUMP_EQUAL, (embed_u8)(count - at), 0u, (embed_u32)s_swept_calls[at]};
    }
    steps[count + 1u] = (ConfineStep){CONFINE_ANSWER, 0u, 0u, CONFINE_ALLOWS};
    steps[count + 2u] =
        (ConfineStep){CONFINE_LOAD_WORD, 0u, 0u, (embed_u32)EMBED_OFFSETOF(ConfineCall, arguments) + 40u};
    steps[count + 3u] = (ConfineStep){CONFINE_JUMP_EQUAL, 0u, 1u, (embed_u32)SWEPT_MARK};
    steps[count + 4u] = (ConfineStep){CONFINE_ANSWER, 0u, 0u, CONFINE_ALLOWS};
    steps[count + 5u] = (ConfineStep){CONFINE_ANSWER, 0u, 0u, SWEPT_STOPS};
    const ConfineFilter filter = {(embed_u16)(count + 6u), steps};
    // the kernel gives each handler of x86-64 the record of the signal and the registers, as its second and its third
    // argument
    (void)kernel_signal(SWEPT_SIGNAL, (KernelHandler)(embed_word)swept_call);
    return (linux_call6(LINUX_CALL_PRCTL, CONFINE_NO_NEW_RIGHTS, 1L, 0L, 0L, 0L, 0L) == 0L) &&
           (linux_call6(LINUX_CALL_SECCOMP, CONFINE_FILTER_SET, 0L, (long)&filter, 0L, 0L, 0L) == 0L);
}

void cli_unity_calls_swept(int error, int (*run)(void))
{
    int reached = 1;
    for (unsigned int at = 1u; reached; at += 1u)
    {
        const kernel_pid child = kernel_fork();
        if (child == 0)
        {
            s_swept_at = at;
            s_swept_error = error;
            const int answer = swept_taken() ? run() : 1;
            kernel_exit(answer + ((EMBED_ATOMIC_LOAD(&s_swept_made) < at) ? SWEPT_ENDED : 0));
        }
        int status = 0;
        const int ended = (child > 0) && (kernel_waitpid(child, &status, 0) == child) && KERNEL_WIFEXITED(status);
        const int code = ended ? KERNEL_WEXITSTATUS(status) : 1;
        TEST_ASSERT_EQUAL_UINT_MESSAGE(at, ended ? at : 0u, "a signal ended the run with this call refused");
        swept_judged("the run with this call refused: ", at, code % SWEPT_ENDED);
        reached = code < SWEPT_ENDED;
    }
}
#endif

// the tree a parse writes a test's JSON into, anew at each parse
static Json s_json;

const Json *cli_unity_parsed(const char *text, unsigned long long size, unsigned int *root)
{
    g_platform_guard->buf_release(s_json.node, mmgr_owner_of_buf(platform_pool_series(), s_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    *root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &s_json, .text = text,
                       .size = size, .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_checks_owner);
    return &s_json;
}

void cli_unity_parsed_released(void)
{
    g_platform_guard->buf_release(s_json.node, mmgr_owner_of_buf(platform_pool_series(), s_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

const char *cli_unity_member_text(unsigned int node, const char *name)
{
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = &s_json, .object = node, .name = name),
                                        .length_pointer = EMBED_NULL);
    return (text != EMBED_NULL) ? text : "";
}

unsigned int cli_unity_finding(unsigned int found, const char *code, const char *part)
{
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &s_json,
                                          .array = found, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                            .json_read = &s_json, .array = found, .index = at);
        const char *const message =
            cli_unity_member_text(EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                             .object = one, .name = "message"),
                                  "value");
        const int code_matches =
            (code == EMBED_NULL) ||
            cellul.eq(&(CatenaFinitaCfg){.src = cli_unity_member_text(one, "code"), .other = code, .cap = POOL_BYTES});
        const int part_matches =
            (part == EMBED_NULL) ||
            (cellul.find(&(CatenaFinitaCfg){
                 .src = message, .cap = POOL_BYTES, .other = part, .other_cap = POOL_BYTES}) != EMBED_NULL);
        if (code_matches && part_matches)
        {
            return one;
        }
    }
    return JSON_NONE;
}
