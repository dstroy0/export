// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_comms_grants.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/network/comms/comms.c
//
// The cases share the one container of the process. Each group has parts and channels of its own, and runs once
#include "base/callback_cfg/callback_cfg.h"
#include "network/comms/comms.c"
#include "network/comms/comms.h"
#include "network/comms/comms_grants.c"
#include "network/comms/comms_serve.c"
#include "network/comms/comms_view.c"
#include "network/transfer/transfer.h"
#include "utils/test/support/suite.h"
#if defined(__linux__) && defined(__x86_64__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_grant_names_its_channel_and_every_channel_under_it(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "*", .channel = "lsp/rust"));
    TEST_ASSERT_TRUE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/rust", .channel = "lsp/rust"));
    TEST_ASSERT_TRUE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/*", .channel = "lsp/rust"));
    TEST_ASSERT_TRUE(
        EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/*", .channel = "lsp/rust/diagnostics"));
}

void test_a_grant_names_no_other_channel(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/*", .channel = "lsp"));
    TEST_ASSERT_FALSE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/*", .channel = "lspx/rust"));
    TEST_ASSERT_FALSE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/rust", .channel = "lsp/python"));
}

void test_a_grant_is_within_one_that_names_every_channel_it_names(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = "lsp/rust", .outer = "lsp/*"));
    TEST_ASSERT_TRUE(EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = "lsp/rust/*", .outer = "lsp/*"));
    TEST_ASSERT_TRUE(EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = "anything/at/all", .outer = "*"));
}

void test_a_grant_is_not_within_a_narrower_one(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = "lsp/*", .outer = "lsp/rust"));
    TEST_ASSERT_FALSE(EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = "*", .outer = "lsp/*"));
}

#if defined(__linux__) && defined(__x86_64__)
// the flags of a clone that is a thread, the first argument of the call. A clone that is a process has others
#define THREAD_CLONE 0x003D0F00u

// an interface that does not open says why, and a later try says it again
static int child_with_no_interface(void)
{
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        char address[PATH_MAX_LEN];
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        if (ipc_open(&(IpcAddressCfg){.address = address, .err_msg = &err_msg}) || (mmgr_line_finish(&err_msg) == 0ULL))
        {
            return 1;
        }
    }
    return 0;
}
#endif

// No case of this suite opens the interface, as it opens once in a process
void test_an_interface_with_no_socket_or_no_thread_does_not_open(void)
{
#if defined(__linux__) && defined(__x86_64__)
    const CliUnityRefusal refused[2] = {
        {.call = LINUX_CALL_SOCKET, .error = KERNEL_EMFILE},
        {.call = LINUX_CALL_CLONE, .error = KERNEL_EAGAIN, .argument = 1u, .value = THREAD_CLONE}};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&refused[at], 1u, child_with_no_interface));
    }
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}
