// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// suite.c: what each Unity suite shares, of export and of each repository over it
#include "suite.h"
#include "embed_types.h"
#include "platform/platform.h"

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

// The cells that fill the temporary tier, their count and their owner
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
    for (unsigned long long size = 1ULL << 32u; (size >= 8ULL) && (s_unity_fill.count < (1u << 16u));)
    {
        void *const cell = g_platform_guard->temporary_buf_alloc(size, owner);
        if (cell == EMBED_NULL)
        {
            size /= 2ULL;
            continue;
        }
        s_unity_fill.cell[s_unity_fill.count] = cell;
        s_unity_fill.count += 1u;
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

// One character of Unity's report onto the output line of the platform, which goes out at each end of a line
void cli_unity_output_char(int character)
{
    // Explicit cast takes the character of the report, which Unity gives from 0 to 255
    mmgr_line_ch(platform_line_out(), (char)character);
    if (character == '\n')
    {
        platform_line_out_ended();
    }
}

// The jump of Unity with no C library, on Linux alone (suite_jump.h). Windows and macOS keep their C library's
// setjmp, and their objects are not ELF
#if defined(__linux__)
// the frame of the test that runs, which Unity's TEST_PROTECT saves and its TEST_ABORT restores (suite_jump.h)
static _Alignas(16) unsigned long long s_jump_frame[CLI_UNITY_FRAME_WORDS];

unsigned long long *cli_unity_jump_frame(void)
{
    return s_jump_frame;
}

#if defined(__aarch64__)
// AAPCS64 5.1.1 and 5.1.2 keep x19 to x28, the frame pointer x29, the link register x30 and the stack pointer. They
// also keep the low halves d8 to d15 of v8 to v15. The jump answers its value, or 1 where the value is 0
__asm__(".text\n"
        ".global cli_unity_setjmp\n"
        ".type cli_unity_setjmp, %function\n"
        "cli_unity_setjmp:\n"
        "    stp x19, x20, [x0, #0]\n"
        "    stp x21, x22, [x0, #16]\n"
        "    stp x23, x24, [x0, #32]\n"
        "    stp x25, x26, [x0, #48]\n"
        "    stp x27, x28, [x0, #64]\n"
        "    stp x29, x30, [x0, #80]\n"
        "    mov x2, sp\n"
        "    str x2, [x0, #104]\n"
        "    stp d8, d9, [x0, #112]\n"
        "    stp d10, d11, [x0, #128]\n"
        "    stp d12, d13, [x0, #144]\n"
        "    stp d14, d15, [x0, #160]\n"
        "    mov w0, #0\n"
        "    ret\n"
        ".size cli_unity_setjmp, . - cli_unity_setjmp\n"
        ".global cli_unity_longjmp\n"
        ".type cli_unity_longjmp, %function\n"
        "cli_unity_longjmp:\n"
        "    ldp x19, x20, [x0, #0]\n"
        "    ldp x21, x22, [x0, #16]\n"
        "    ldp x23, x24, [x0, #32]\n"
        "    ldp x25, x26, [x0, #48]\n"
        "    ldp x27, x28, [x0, #64]\n"
        "    ldp x29, x30, [x0, #80]\n"
        "    ldr x2, [x0, #104]\n"
        "    mov sp, x2\n"
        "    ldp d8, d9, [x0, #112]\n"
        "    ldp d10, d11, [x0, #128]\n"
        "    ldp d12, d13, [x0, #144]\n"
        "    ldp d14, d15, [x0, #160]\n"
        "    cmp w1, #0\n"
        "    csinc w0, w1, wzr, ne\n"
        "    br x30\n"
        ".size cli_unity_longjmp, . - cli_unity_longjmp\n");
#elif defined(__x86_64__)
// the System V ABI of x86-64: rbx, rbp and r12 to r15, the stack pointer past the return address, and the return
// address. The jump answers its value, or 1 where the value is 0
__asm__(".text\n"
        ".global cli_unity_setjmp\n"
        ".type cli_unity_setjmp, @function\n"
        "cli_unity_setjmp:\n"
        "    mov %rbx, 0(%rdi)\n"
        "    mov %rbp, 8(%rdi)\n"
        "    mov %r12, 16(%rdi)\n"
        "    mov %r13, 24(%rdi)\n"
        "    mov %r14, 32(%rdi)\n"
        "    mov %r15, 40(%rdi)\n"
        "    lea 8(%rsp), %rdx\n"
        "    mov %rdx, 48(%rdi)\n"
        "    mov (%rsp), %rdx\n"
        "    mov %rdx, 56(%rdi)\n"
        "    xor %eax, %eax\n"
        "    ret\n"
        ".size cli_unity_setjmp, . - cli_unity_setjmp\n"
        ".global cli_unity_longjmp\n"
        ".type cli_unity_longjmp, @function\n"
        "cli_unity_longjmp:\n"
        "    xor %eax, %eax\n"
        "    cmp $1, %esi\n"
        "    adc %esi, %eax\n"
        "    mov 0(%rdi), %rbx\n"
        "    mov 8(%rdi), %rbp\n"
        "    mov 16(%rdi), %r12\n"
        "    mov 24(%rdi), %r13\n"
        "    mov 32(%rdi), %r14\n"
        "    mov 40(%rdi), %r15\n"
        "    mov 48(%rdi), %rsp\n"
        "    jmp *56(%rdi)\n"
        ".size cli_unity_longjmp, . - cli_unity_longjmp\n");
#elif defined(__powerpc64__)
// The ABI of ELF on PowerPC of 64 bits. The frame has the stack pointer, the pointer of the table, the address of return
// and the condition register. Then come r14 to r31, f14 to f31 and v20 to v31. The jump answers its value, or 1 where the
// value is 0. Under the first ABI of ELF the name of a function is that of its descriptor
#if defined(_CALL_ELF) && (_CALL_ELF == 2)
#define CLI_UNITY_ENTRY(name_)                                                                                         \
    ".global " name_ "\n"                                                                                              \
    ".type " name_ ", @function\n" name_ ":\n"                                                                         \
    ".Lcode_" name_ ":\n"
#else
#define CLI_UNITY_ENTRY(name_)                                                                                         \
    ".section .opd, \"aw\"\n"                                                                                         \
    ".balign 8\n"                                                                                                      \
    ".global " name_ "\n" name_ ":\n"                                                                                  \
    "    .quad .Lcode_" name_ ", .TOC.@tocbase, 0\n"                                                                   \
    ".type " name_ ", @function\n"                                                                                     \
    ".text\n"                                                                                                          \
    ".Lcode_" name_ ":\n"
#endif
__asm__(".text\n"
        CLI_UNITY_ENTRY("cli_unity_setjmp")
        "    std 1, 0(3)\n"
        "    std 2, 8(3)\n"
        "    mflr 5\n"
        "    std 5, 16(3)\n"
        "    mfcr 5\n"
        "    std 5, 24(3)\n"
        "    std 14, 32(3)\n"
        "    std 15, 40(3)\n"
        "    std 16, 48(3)\n"
        "    std 17, 56(3)\n"
        "    std 18, 64(3)\n"
        "    std 19, 72(3)\n"
        "    std 20, 80(3)\n"
        "    std 21, 88(3)\n"
        "    std 22, 96(3)\n"
        "    std 23, 104(3)\n"
        "    std 24, 112(3)\n"
        "    std 25, 120(3)\n"
        "    std 26, 128(3)\n"
        "    std 27, 136(3)\n"
        "    std 28, 144(3)\n"
        "    std 29, 152(3)\n"
        "    std 30, 160(3)\n"
        "    std 31, 168(3)\n"
        "    stfd 14, 176(3)\n"
        "    stfd 15, 184(3)\n"
        "    stfd 16, 192(3)\n"
        "    stfd 17, 200(3)\n"
        "    stfd 18, 208(3)\n"
        "    stfd 19, 216(3)\n"
        "    stfd 20, 224(3)\n"
        "    stfd 21, 232(3)\n"
        "    stfd 22, 240(3)\n"
        "    stfd 23, 248(3)\n"
        "    stfd 24, 256(3)\n"
        "    stfd 25, 264(3)\n"
        "    stfd 26, 272(3)\n"
        "    stfd 27, 280(3)\n"
        "    stfd 28, 288(3)\n"
        "    stfd 29, 296(3)\n"
        "    stfd 30, 304(3)\n"
        "    stfd 31, 312(3)\n"
        "    li 5, 320\n"
        "    stvx 20, 5, 3\n"
        "    li 5, 336\n"
        "    stvx 21, 5, 3\n"
        "    li 5, 352\n"
        "    stvx 22, 5, 3\n"
        "    li 5, 368\n"
        "    stvx 23, 5, 3\n"
        "    li 5, 384\n"
        "    stvx 24, 5, 3\n"
        "    li 5, 400\n"
        "    stvx 25, 5, 3\n"
        "    li 5, 416\n"
        "    stvx 26, 5, 3\n"
        "    li 5, 432\n"
        "    stvx 27, 5, 3\n"
        "    li 5, 448\n"
        "    stvx 28, 5, 3\n"
        "    li 5, 464\n"
        "    stvx 29, 5, 3\n"
        "    li 5, 480\n"
        "    stvx 30, 5, 3\n"
        "    li 5, 496\n"
        "    stvx 31, 5, 3\n"
        "    li 3, 0\n"
        "    blr\n"
        ".size cli_unity_setjmp, . - .Lcode_cli_unity_setjmp\n"
        CLI_UNITY_ENTRY("cli_unity_longjmp")
        "    ld 14, 32(3)\n"
        "    ld 15, 40(3)\n"
        "    ld 16, 48(3)\n"
        "    ld 17, 56(3)\n"
        "    ld 18, 64(3)\n"
        "    ld 19, 72(3)\n"
        "    ld 20, 80(3)\n"
        "    ld 21, 88(3)\n"
        "    ld 22, 96(3)\n"
        "    ld 23, 104(3)\n"
        "    ld 24, 112(3)\n"
        "    ld 25, 120(3)\n"
        "    ld 26, 128(3)\n"
        "    ld 27, 136(3)\n"
        "    ld 28, 144(3)\n"
        "    ld 29, 152(3)\n"
        "    ld 30, 160(3)\n"
        "    ld 31, 168(3)\n"
        "    lfd 14, 176(3)\n"
        "    lfd 15, 184(3)\n"
        "    lfd 16, 192(3)\n"
        "    lfd 17, 200(3)\n"
        "    lfd 18, 208(3)\n"
        "    lfd 19, 216(3)\n"
        "    lfd 20, 224(3)\n"
        "    lfd 21, 232(3)\n"
        "    lfd 22, 240(3)\n"
        "    lfd 23, 248(3)\n"
        "    lfd 24, 256(3)\n"
        "    lfd 25, 264(3)\n"
        "    lfd 26, 272(3)\n"
        "    lfd 27, 280(3)\n"
        "    lfd 28, 288(3)\n"
        "    lfd 29, 296(3)\n"
        "    lfd 30, 304(3)\n"
        "    lfd 31, 312(3)\n"
        "    li 5, 320\n"
        "    lvx 20, 5, 3\n"
        "    li 5, 336\n"
        "    lvx 21, 5, 3\n"
        "    li 5, 352\n"
        "    lvx 22, 5, 3\n"
        "    li 5, 368\n"
        "    lvx 23, 5, 3\n"
        "    li 5, 384\n"
        "    lvx 24, 5, 3\n"
        "    li 5, 400\n"
        "    lvx 25, 5, 3\n"
        "    li 5, 416\n"
        "    lvx 26, 5, 3\n"
        "    li 5, 432\n"
        "    lvx 27, 5, 3\n"
        "    li 5, 448\n"
        "    lvx 28, 5, 3\n"
        "    li 5, 464\n"
        "    lvx 29, 5, 3\n"
        "    li 5, 480\n"
        "    lvx 30, 5, 3\n"
        "    li 5, 496\n"
        "    lvx 31, 5, 3\n"
        "    ld 1, 0(3)\n"
        "    ld 2, 8(3)\n"
        "    ld 5, 16(3)\n"
        "    mtlr 5\n"
        "    ld 5, 24(3)\n"
        "    mtcr 5\n"
        "    mr 3, 4\n"
        "    cmpwi 3, 0\n"
        "    bnelr\n"
        "    li 3, 1\n"
        "    blr\n"
        ".size cli_unity_longjmp, . - .Lcode_cli_unity_longjmp\n");
#endif
#endif
