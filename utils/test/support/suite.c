// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// suite.c: what each Unity suite shares, of export and of each repository over it
#include "suite.h"
#include "embed_types.h"
#include "platform/platform.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_confine.h"
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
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

// the filter of `refusals` taken by the process that calls, for good: 1, or 0
static int refusals_taken(const CliUnityRefusal *refusals, unsigned int count)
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
           (linux_call6(LINUX_CALL_SECCOMP, CONFINE_FILTER_SET, 0L, (long)&filter, 0L, 0L, 0L) == 0L);
}

int cli_unity_refused(const CliUnityRefusal *refusals, unsigned int count, int (*run)(void))
{
    const kernel_pid child = (count <= REFUSALS_MAX) ? kernel_fork() : -1;
    if (child == 0)
    {
        kernel_exit(refusals_taken(refusals, count) ? run() : 255);
    }
    int status = 0;
    return ((child > 0) && (kernel_waitpid(child, &status, 0) == child) && KERNEL_WIFEXITED(status))
               ? KERNEL_WEXITSTATUS(status)
               : -1;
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
