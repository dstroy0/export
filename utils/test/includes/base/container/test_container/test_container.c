// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_container.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/base/container/container.c
//
// The descendants of a root are each process under it, and no other. A listing that has a loop ends the walk. A process
// can die three times in a minute. The fourth death stops the restarts, and a death long ago does not count
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "base/container/container.h"
#include "embed_types.h"
#include "platform/platform.h"
#include "program/command_line/command_line.h"
#include "program/program_names.h"
#include "text/text.h"
#include "utils/test/support/suite.h"

static const Process s_tree[6] = {{2u, 1u}, {3u, 2u}, {4u, 3u}, {5u, 1u}, {6u, 9u}, {7u, 6u}};

static const Process s_walk[7] = {{2u, 1u}, {3u, 2u}, {4u, 3u}, {5u, 1u}, {6u, 9u}, {7u, 6u}, {8u, 8u}};

static const Process s_loop[2] = {{2u, 3u}, {3u, 2u}};

static Process s_list_result[1u << 14u];

static Restarts s_restarts;

static unsigned int s_found[8];

// the words of a program that waits a while, as a server does
static const char *const *waiting_words(void)
{
#if defined(_WIN32)
    static const char *const s_words[5] = {"ping", "-n", "30", "127.0.0.1", EMBED_NULL};
#else
    static const char *const s_words[3] = {"sleep", "30", EMBED_NULL};
#endif
    return s_words;
}

// whether `id` is among the `count` ids of s_found
static int found_contains(unsigned int count, unsigned int id)
{
    int seen = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        seen |= s_found[at] == id;
    }
    return seen;
}

// the ids a head reports written to the output, `ids` then each
static void ids_written(const unsigned int *ids, unsigned int count)
{
    char text[64];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "ids");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal(&line, ids[at], 1u);
    }
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = text, .length = line.at);
}

// the head of a container. It starts a program that waits inside and one outside, reports their ids and ends. The
// return is the exit code of the process
static int head_code(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!container_init())
    {
        return 1;
    }
    PlatformProgram inside;
    if (!EMBED_CALL(words_err_msg_internal.spawn, WordsErrMsgCtx, .spawned = &inside, .words = waiting_words(),
                    .folder = EMBED_NULL, .settings = EMBED_NULL, .count = 0u, .detached = 0, .err_msg = &err_msg))
    {
        return 1;
    }
    unsigned int ids[2] = {(unsigned int)inside.id, 0u};
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 300u);
    if (!EMBED_CALL(words_id_internal.started_outside, WordsIdCtx, .words = waiting_words(), .id = &ids[1]))
    {
        return 1;
    }
    unsigned int members[256];
    const unsigned int count = EMBED_CALL(ids_internal.container_members, IdsCtx, .ids = members, .capacity_u32 = 256u);
    int lists_inside = 0;
    int lists_outside = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        lists_inside |= members[at] == ids[0];
        lists_outside |= members[at] == ids[1];
    }
    if (!lists_inside || lists_outside)
    {
        return 1;
    }
    ids_written(ids, 2u);
#if !defined(_WIN32)
    container_members_end();
#endif
    return 0;
}

#if !defined(_WIN32)
// The words that a case gives to this program, which reads them with none from its entry. The return is the exit code
// of the process
static int words_code(void)
{
    static const char *const s_given[4] = {"one", "two words", "", "last"};
    const char *words[8];
    for (unsigned int most = 0u; most <= 8u; most += 4u)
    {
        const unsigned int count =
            command_line_arguments(&(CapacityCountCtx){.words_read = words, .capacity_u32 = most});
        if (count != ((most < 4u) ? most : 4u))
        {
            return 1;
        }
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (!cellul.eq(&(CatenaFinitaCfg){.src = words[at], .other = s_given[at], .cap = 16u}))
            {
                return 2;
            }
        }
    }
    return 0;
}
#endif

void setUp(void)
{
    char head[8];
    cli_unity_begun();
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx,
                   .name = PROGRAM_SETTING "_CONTAINER_HEAD", .value_out = head, .capacity = EMBED_SIZEOF(head)))
    {
#if !defined(_WIN32)
        if (head[0] == 'w')
        {
            platform_process_ended(words_code());
        }
#endif
        platform_process_ended(head_code());
    }
    EMBED_CALL(container_restarts.restarts_init, ContainerRestartsCfg, .restarts = &s_restarts, .max = 3u,
               .within = 60000ULL);
}

void tearDown(void)
{
}

void test_descendants_are_every_process_under_a_root(void)
{
    const unsigned int count = EMBED_CALL(container_root.descendants, ContainerRootCfg, .root = 1u, .parents = s_tree,
                                          .count = 6u, .found = s_found, .capacity = 8u);
    TEST_ASSERT_EQUAL_UINT(4u, count);
    for (unsigned int want = 2u; want <= 5u; want += 1u)
    {
        TEST_ASSERT_TRUE(found_contains(count, want));
    }
}

void test_a_leaf_has_no_descendants(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(container_root.descendants, ContainerRootCfg, .root = 4u, .parents = s_tree,
                                          .count = 6u, .found = s_found, .capacity = 8u));
}

void test_children_come_after_their_parents(void)
{
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(container_root.descendants, ContainerRootCfg, .root = 9u, .parents = s_tree,
                                          .count = 6u, .found = s_found, .capacity = 8u));
    TEST_ASSERT_EQUAL_UINT(6u, s_found[0]);
    TEST_ASSERT_EQUAL_UINT(7u, s_found[1]);
}

void test_a_process_is_under_each_process_above_it(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = 1u, .id = 4u, .parents = s_walk, .count = 7u));
    TEST_ASSERT_TRUE(
        EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = 4u, .id = 4u, .parents = s_walk, .count = 7u));
}

void test_a_process_is_under_no_other(void)
{
    TEST_ASSERT_FALSE(
        EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = 5u, .id = 4u, .parents = s_walk, .count = 7u));
    TEST_ASSERT_FALSE(
        EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = 1u, .id = 7u, .parents = s_walk, .count = 7u));
}

void test_a_process_listing_as_its_own_parent_ends_the_walk(void)
{
    TEST_ASSERT_FALSE(
        EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = 1u, .id = 8u, .parents = s_walk, .count = 7u));
}

void test_a_loop_of_reused_ids_ends_the_walk(void)
{
    TEST_ASSERT_FALSE(
        EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = 1u, .id = 2u, .parents = s_loop, .count = 2u));
}

void test_this_process_is_under_its_parent(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    const unsigned int list_entries =
        EMBED_CALL(capacity_processes_internal.processes_list, CapacityProcessesCtx, .processes = s_list_result,
                   .capacity_u32 = EMBED_SIZEOF(s_list_result) / EMBED_SIZEOF(s_list_result[0]));
    const unsigned int own = process_own();
    unsigned int parent = 0u;
    for (unsigned int at = 0u; at < list_entries; at += 1u)
    {
        parent = (s_list_result[at].id == own) ? s_list_result[at].parent : parent;
    }
    TEST_ASSERT_NOT_EQUAL(0u, parent);
    TEST_ASSERT_TRUE(EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = parent, .id = own,
                                .parents = s_list_result, .count = list_entries));
}

void test_a_process_may_die_three_times_a_minute(void)
{
    const unsigned long long start = clock_milliseconds();
    TEST_ASSERT_TRUE(
        EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts, .at = start));
    TEST_ASSERT_TRUE(EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts,
                                .at = start + 1000ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts,
                                .at = start + 2000ULL));
}

void test_a_fourth_death_within_a_minute_stops_restarts_and_is_counted(void)
{
    const unsigned long long start = clock_milliseconds();
    (void)EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts, .at = start);
    (void)EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start + 1000ULL);
    (void)EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start + 2000ULL);
    TEST_ASSERT_FALSE(EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts,
                                 .at = start + 3000ULL));
    TEST_ASSERT_EQUAL_UINT(4u, EMBED_CALL(container_at.restarts_count, ContainerAtCfg, .restarts_read = &s_restarts,
                                          .at = start + 3000ULL));
}

void test_deaths_long_end_are_not_counted(void)
{
    const unsigned long long start = clock_milliseconds();
    (void)EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts, .at = start);
    (void)EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start + 1000ULL);
    (void)EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start + 2000ULL);
    (void)EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start + 3000ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_restarts,
                                .at = start + 200000ULL));
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(container_at.restarts_count, ContainerAtCfg, .restarts_read = &s_restarts,
                                          .at = start + 200000ULL));
}

void test_a_container_ends_its_members_and_no_other_process(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    char program[PATH_MAX_LEN];
    char why[256];
    char said[64];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(platform_program_path(program, sizeof(program)) != 0u);
    const char *const words[2] = {program, EMBED_NULL};
    const PlatformSetting setting = {PROGRAM_SETTING "_CONTAINER_HEAD", "1"};
    PlatformProgram head;
    TEST_ASSERT_TRUE(EMBED_CALL(words_err_msg_internal.spawn, WordsErrMsgCtx, .spawned = &head, .words = words,
                                .settings = &setting, .count = 1u, .err_msg = &err_msg));
    unsigned long long size = 0ULL;
    for (unsigned long long read = 1ULL; (read != 0ULL) && (size < (sizeof(said) - 1u)); size += read)
    {
        read = command_line_spawn_read(&(CapacityPipeHandleCtx){
            .pipe_handle = head.out, .piece = said + size, .capacity = (sizeof(said) - 1u) - size});
    }
    said[size] = '\0';
    TEST_ASSERT_EQUAL_INT64(0LL, command_line_spawn_wait(&(SpawnedCtx){.spawned = &head}));
    command_line_spawn_close(&(SpawnedCtx){.spawned = &head});
    TEST_ASSERT_EQUAL_MEMORY("ids ", said, 4u);
    // the two ids, one digit at a time as each is a step of its number
    unsigned int ids[2] = {0u, 0u};
    unsigned int each = 0u;
    for (unsigned long long at = 4ULL; at < size; at += 1ULL)
    {
        each += (said[at] == ' ') ? 1u : 0u;
        if ((said[at] >= '0') && (said[at] <= '9') && (each < 2u))
        {
            ids[each] = (ids[each] * 10u) + (unsigned int)(said[at] - '0');
        }
    }
    TEST_ASSERT_TRUE((ids[0] != 0u) && (ids[1] != 0u));
    TEST_ASSERT_TRUE(command_line_process_running(&(PidCtx){.pid = ids[1]}));
    system_calls_spawn_tree_end(&(IdCtx){.id_u64 = ids[1]});
    int inside = 1;
    for (unsigned int tries = 0u; inside && (tries < 50u); tries += 1u)
    {
        inside = command_line_process_running(&(PidCtx){.pid = ids[0]});
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
    }
    TEST_ASSERT_FALSE(inside);
}

void test_a_death_past_the_largest_maximum_stops_restarts(void)
{
    // a maximum past the largest one is the largest one
    container_restarts_init(&(ContainerRestartsCfg){.restarts = &s_restarts, .max = ~0u, .within = 60000ULL});
    ContainerRestartsAtCfg death = {.restarts = &s_restarts, .at = 1000ULL};
    for (unsigned int at = 0u; at < RESTARTS_MAX; at += 1u)
    {
        TEST_ASSERT_TRUE(container_restarts_dy(&death));
        death.at += 1ULL;
    }
    for (unsigned int more = 0u; more < 3u; more += 1u)
    {
        TEST_ASSERT_FALSE(container_restarts_dy(&death));
        death.at += 1ULL;
    }
    // the deaths go out of the span, and the process can start again
    death.at += 70000ULL;
    TEST_ASSERT_TRUE(container_restarts_dy(&death));
}

void test_a_program_reads_the_words_that_it_started_with(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the entry of a program of Windows has its words");
#else
    CLI_UNITY_NEEDS_PROGRAMS();
    char program[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(platform_program_path(program, sizeof(program)) != 0u);
    const char *const words[6] = {program, "one", "two words", "", "last", EMBED_NULL};
    const PlatformSetting setting = {PROGRAM_SETTING "_CONTAINER_HEAD", "words"};
    PlatformProgram head;
    TEST_ASSERT_TRUE(EMBED_CALL(words_err_msg_internal.spawn, WordsErrMsgCtx, .spawned = &head, .words = words,
                                .settings = &setting, .count = 1u, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_INT64(0LL, command_line_spawn_wait(&(SpawnedCtx){.spawned = &head}));
    command_line_spawn_close(&(SpawnedCtx){.spawned = &head});
#endif
}
