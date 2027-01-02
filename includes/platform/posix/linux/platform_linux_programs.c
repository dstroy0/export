// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_linux_programs.c: the calls of the programs that Linux alone has (../platform_posix.h). A pipe closes on
// exec from the call that makes it. A child takes its processors and the idle policy. A wait watches a descriptor of
// the process, and a pseudo-terminal comes from pty.h. The call reads the tree of a program from /proc for its
// processor time and its stop.
//
// A confined child takes a seccomp filter that refuses the network, and each new process where it has no
// box. A child with a box takes the box's Landlock rules. On a kernel with no Landlock it takes a root of its own from
// namespaces, with the box's folders mounted in it
#if defined(__linux__)
// pipe2, the affinity mask, the idle policy, the descriptor of a process and openpty are the system's, outside strict
// C11
#endif
#include "../platform_posix.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(__linux__)
#include "../posix_kernel.h"
#include "linux_confine.h"
#include "linux_kernel.h"
#include "linux_runtime.h"

#include "memoria_operor/memoria_operor.h"

int platform_pipe_made(int ends[2])
{
    const int made = kernel_pipe2(ends, KERNEL_O_CLOEXEC) == 0;
    if (!made)
    {
        ends[0] = -1;
        ends[1] = -1;
    }
    return made;
}

void platform_child_placed(const PlatformStart *start)
{
    if (start->processor_mask != 0ULL)
    {
        (void)kernel_affinity_set(start->processor_mask);
    }
    if (start->priority == PLATFORM_PRIORITY_IDLE)
    {
        (void)kernel_sched_policy(0L, KERNEL_SCHED_IDLE);
    }
}

int platform_child_watched(kernel_pid child, unsigned long long microseconds)
{
#if defined(LINUX_CALL_PIDFD_OPEN)
    // a descriptor number fits an int
    const int watch =
        (int)linux_answered(linux_call6(LINUX_CALL_PIDFD_OPEN, (long)(child), (long)(0u), 0L, 0L, 0L, 0L));
    if (watch >= 0)
    {
        KernelWait ready;
        ready.fd = watch;
        ready.events = KERNEL_POLLIN;
        ready.revents = 0;
        // a wait of 24 days or more has no bound, and a shorter one's milliseconds, rounded up, fit an int
        const int bounded = (microseconds / 1000ULL) < 0x7fffffffULL;
        (void)kernel_poll(&ready, 1u, bounded ? (int)((microseconds + 999ULL) / 1000ULL) : -1);
        kernel_close(watch);
        return 1;
    }
#endif
    (void)child;
    (void)microseconds;
    return 0;
}

// one signature serves the implementation of each platform, and so this one keeps the type the others take
int platform_terminal_pair(int *leader, int *follower, KernelWindow *size) // NOSONAR
{
    return kernel_openpty(leader, follower, size) == 0;
}

int platform_terminal_led(int follower)
{
    return kernel_login_tty(follower) == 0;
}

// A process that /proc lists: its number, its parent and its state. Then the ticks of the processor that it and the
// children that it waited for used. `started` is the tick that it started at. The system gives the number of a
// process that ended to another one, and the two have different starts.
//
// `in_tree` is 1 where the process is in the tree of the program. `asked` is the last signal that the stop of the tree
// sent to it, or 0
typedef struct
{
    unsigned long long pid;
    unsigned long long parent;
    unsigned long long ticks;
    unsigned long long started;
    char state;
    int in_tree;
    int asked;
} PlatformTreeProcess;

// the white space that the read of /proc's stat skips before each field
#define PLATFORM_STAT_SPACE " \t\n\v\f\r"

// the byte after the next `count` fields of /proc's stat from `at`, or EMBED_NULL where the line has fewer
static const char *platform_stat_skipped(const char *at, unsigned int count)
{
    for (unsigned int skipped = 0u; skipped < count; skipped += 1u)
    {
        at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = PLATFORM_STAT_SPACE);
        const embed_word word = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = PLATFORM_STAT_SPACE);
        if (word == 0u)
        {
            return EMBED_NULL;
        }
        at += word;
    }
    return at;
}

// The fields of /proc's stat after the name: the state, the parent, nine fields skipped, and four counts of ticks.
// Then come four fields skipped, and the tick of the start. The answer is the count of fields read, 7 where all of
// them came, as the read of a format counts them
static int platform_stat_fields(const char *at, PlatformTreeProcess *process, unsigned long long ticks[4])
{
    at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                     .other = PLATFORM_STAT_SPACE);
    if (*at == '\0')
    {
        return 0;
    }
    process->state = *at;
    at += 1;
    const char *end = at;
    process->parent = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 10u);
    if (end == at)
    {
        return 1;
    }
    at = platform_stat_skipped(end, 9u);
    if (at == EMBED_NULL)
    {
        return 2;
    }
    for (unsigned int tick = 0u; tick < 4u; tick += 1u)
    {
        end = at;
        ticks[tick] = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 10u);
        if (end == at)
        {
            // Explicit cast narrows a count of at max 4 to the int of the answer
            return 2 + (int)tick;
        }
        at = end;
    }
    at = platform_stat_skipped(at, 4u);
    if (at == EMBED_NULL)
    {
        return 6;
    }
    end = at;
    process->started = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 10u);
    return (end == at) ? 6 : 7;
}

// the process `pid` read from /proc: 1, or 0 where /proc does not list it whole
static int platform_tree_process_read(unsigned long long pid, PlatformTreeProcess *process)
{
    char path[64];
    VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&path_line, "/proc/");
    mmgr_line_decimal(&path_line, pid, 1u);
    mmgr_line_put(&path_line, "/stat");
    (void)mmgr_line_finish(&path_line);
    PlatformFile *const stat = platform_file_open(path, "r");
    if (stat == EMBED_NULL)
    {
        return 0;
    }
    char line[1024];
    const int read = platform_file_text_read(line, EMBED_SIZEOF(line), stat) != EMBED_NULL;
    platform_file_close(stat);
    // The name may hold spaces and parentheses. The fields come after its last ')'. They are the state, the parent and
    // nine skipped. Then come the user and system ticks of the process and those of the children that it waited for.
    // Four more skipped come before the tick of its start
    const char *const after_name = read ? EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = line,
                                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ')')
                                        : EMBED_NULL;
    unsigned long long ticks[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    if ((after_name == EMBED_NULL) || (platform_stat_fields(after_name + 1, process, ticks) != 7))
    {
        return 0;
    }
    process->pid = pid;
    process->ticks = ticks[0] + ticks[1] + ticks[2] + ticks[3];
    process->in_tree = 0;
    process->asked = 0;
    return 1;
}

// What one listing of /proc gathers: the processes read, the room for them, their count, and 0 once an entry passed
// the room
typedef struct
{
    PlatformTreeProcess *processes;
    unsigned long long capacity;
    unsigned long long count;
    int whole;
} PlatformTreeListing;

// the counts and fills of /proc that a read tries before it fails, where new processes pass each count
#define PLATFORM_TREE_TRIES 4u

// the process number that an entry of /proc names, or 0 where its name is not a process number
static unsigned long long platform_tree_number(const char *name)
{
    const char *end = EMBED_NULL;
    const unsigned long long pid = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = name, .end = &end, .base = 10);
    return ((end != name) && (*end == '\0')) ? pid : 0ULL;
}

// one entry of /proc counted where its name is a process number
static void platform_tree_counted(void *context, const char *name, int folder)
{
    (void)folder;
    // Explicit cast takes the context that platform_tree_read gave as the count that it holds
    unsigned long long *const counted = (unsigned long long *)context;
    *counted += (platform_tree_number(name) != 0ULL) ? 1ULL : 0ULL;
}

// One entry of /proc: the process that it names read where its name is a process number. An entry past the room
// makes the listing not whole
static void platform_tree_entry(void *context, const char *name, int folder)
{
    (void)folder;
    // Explicit cast takes the context that platform_tree_read gave as the listing that it holds
    PlatformTreeListing *const listing = (PlatformTreeListing *)context;
    const unsigned long long pid = platform_tree_number(name);
    PlatformTreeProcess read;
    if (!listing->whole || (pid == 0ULL) || !platform_tree_process_read(pid, &read))
    {
        return;
    }
    listing->whole = listing->count < listing->capacity;
    if (listing->whole)
    {
        listing->processes[listing->count] = read;
        listing->count += 1ULL;
    }
}

// The process `process` marked where it is in the tree of an earlier list `known`, of `count` processes, and the
// signal that it had there. A process that has the number of one that ended has a later start, and it is another one
static void platform_tree_known(PlatformTreeProcess *process, const PlatformTreeProcess *known,
                                unsigned long long count)
{
    for (unsigned long long at = 0ULL; !process->in_tree && (at < count); at += 1ULL)
    {
        process->in_tree =
            known[at].in_tree && (known[at].pid == process->pid) && (known[at].started == process->started);
        process->asked = process->in_tree ? known[at].asked : 0;
    }
}

// Every process that /proc lists, the tree of `root` marked: the root itself, then each whose parent is in the tree,
// until a pass adds none. With the list `known` of `known_count` processes, the tree starts from the processes of its
// tree that are still there. The records and their count, or EMBED_NULL where a read of /proc fails
// [RETURNS OWNERSHIP]
static PlatformTreeProcess *platform_tree_read(kernel_pid root, const PlatformTreeProcess *known,
                                               unsigned long long known_count, unsigned long long *count)
{
    PlatformTreeListing listing = {EMBED_NULL, 0ULL, 0ULL, 0};
    *count = 0ULL;
    int listed = 1;
    // The read counts the processes, takes one cell at the count, and then fills it. A process can start between the
    // count and the fill. Then the fill passes its room, and the read counts again
    for (unsigned int tried = 0u; listed && !listing.whole && (tried < PLATFORM_TREE_TRIES); tried += 1u)
    {
        platform_cell_released(listing.processes, (unsigned int)platform_place_g_program_owner);
        unsigned long long counted = 0ULL;
        // /proc lists the process that reads it. Thus a list with no process is a read that failed
        listed = platform_folder_listed("/proc", platform_tree_counted, &counted) && (counted != 0ULL);
        listing.capacity = counted;
        listing.count = 0ULL;
        listing.whole = 1;
        // The records last past this call until platform_program_tree_stopped gives them back. No call below the
        // caller holds that life: the persistent tier.
        // Explicit cast takes the cell as the records that it holds
        listing.processes = listed ? (PlatformTreeProcess *)platform_cell_cleared(
                                         counted, EMBED_SIZEOF(PlatformTreeProcess),
                                         (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                                   : EMBED_NULL;
        listed = listed && (listing.processes != EMBED_NULL) &&
                 platform_folder_listed("/proc", platform_tree_entry, &listing);
    }
    if (!listed || !listing.whole || (listing.processes == EMBED_NULL))
    {
        platform_cell_released(listing.processes, (unsigned int)platform_place_g_program_owner);
        return EMBED_NULL;
    }
    PlatformTreeProcess *const processes = listing.processes;
    for (unsigned long long at = 0ULL; at < listing.count; at += 1ULL)
    {
        // a child's process number is positive, and it converts exactly
        processes[at].in_tree = (known == EMBED_NULL) && (processes[at].pid == (unsigned long long)root);
        platform_tree_known(&processes[at], known, known_count);
    }
    int added = 1;
    while (added)
    {
        added = 0;
        for (unsigned long long at = 0ULL; at < listing.count; at += 1ULL)
        {
            for (unsigned long long parent = 0ULL; !processes[at].in_tree && (parent < listing.count); parent += 1ULL)
            {
                processes[at].in_tree = processes[parent].in_tree && (processes[parent].pid == processes[at].parent);
                added = added || processes[at].in_tree;
            }
        }
    }
    *count = listing.count;
    return processes;
}

// The list `processes` of `count` processes read again, with each process that the tree started since then. The new
// list takes the place of the old one, which stays where a read of /proc fails [RETURNS OWNERSHIP]
static PlatformTreeProcess *platform_tree_again(PlatformTreeProcess *processes, unsigned long long *count)
{
    unsigned long long now_count = 0ULL;
    PlatformTreeProcess *const now = platform_tree_read(0, processes, *count, &now_count);
    if (now == EMBED_NULL)
    {
        return processes;
    }
    platform_cell_released(processes, (unsigned int)platform_place_g_program_owner);
    *count = now_count;
    return now;
}

// The processes of the tree that still live, not ended and not left for a reap: their count. Each one that did not
// have the signal `signal_number` last gets it, and `sent` counts those
static unsigned long long platform_tree_living(PlatformTreeProcess *processes, unsigned long long count,
                                               int signal_number, unsigned long long *sent)
{
    unsigned long long living = 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        PlatformTreeProcess now;
        const int alive = processes[at].in_tree && platform_tree_process_read(processes[at].pid, &now) &&
                          (now.started == processes[at].started) && (now.state != 'Z');
        if (alive && (processes[at].asked != signal_number))
        {
            // a process number that /proc lists is positive, which a kernel_pid holds
            kernel_kill((kernel_pid)processes[at].pid, signal_number);
            processes[at].asked = signal_number;
            *sent += 1ULL;
        }
        living += alive ? 1ULL : 0ULL;
    }
    return living;
}

// the step between two looks at the tree of a program that the call asks to end
#define PLATFORM_TREE_STEP_MICROSECONDS 100000ULL

// one signature serves the implementation of each platform, and so this one keeps the type the others take
unsigned long long platform_program_tree_stopped(PlatformProgram *program, unsigned long long grace, // NOSONAR
                                                 unsigned int code)
{
    (void)code;
    // the process number kept is the child's
    const kernel_pid child = (kernel_pid)program->process;
    unsigned long long count = 0ULL;
    PlatformTreeProcess *processes = platform_tree_read(child, EMBED_NULL, 0ULL, &count);
    if (processes == EMBED_NULL)
    {
        kernel_kill(child, KERNEL_SIGKILL);
        return 1ULL;
    }
    unsigned long long asked = 0ULL;
    unsigned long long living = platform_tree_living(processes, count, KERNEL_SIGTERM, &asked);
    const unsigned long long asked_at = platform_clock_ns();
    while ((living != 0ULL) && (((platform_clock_ns() - asked_at) / 1000ULL) < grace))
    {
        platform_paused((unsigned int)(PLATFORM_TREE_STEP_MICROSECONDS / 1000ULL));
        // a program can start another one as it ends, and the tree asks that one too
        processes = platform_tree_again(processes, &count);
        living = platform_tree_living(processes, count, KERNEL_SIGTERM, &asked);
    }
    // the tree ended by force, until a list of it has no process that did not have the signal
    unsigned long long forced = 0ULL;
    unsigned long long sent = living;
    for (unsigned int round = 0u; (sent != 0ULL) && (round < PLATFORM_TREE_TRIES); round += 1u)
    {
        sent = 0ULL;
        processes = platform_tree_again(processes, &count);
        (void)platform_tree_living(processes, count, KERNEL_SIGKILL, &sent);
        forced += sent;
    }
    platform_cell_released(processes, (unsigned int)platform_place_g_program_owner);
    return forced;
}

int platform_program_processor_time(const PlatformProgram *program, unsigned long long *microseconds)
{
    unsigned long long count = 0ULL;
    // the process number kept is the child's
    PlatformTreeProcess *const processes = platform_tree_read((kernel_pid)program->process, EMBED_NULL, 0ULL, &count);
    if (processes == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long ticks = 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        ticks += processes[at].in_tree ? processes[at].ticks : 0ULL;
    }
    platform_cell_released(processes, (unsigned int)platform_place_g_program_owner);
    // the ticks of /proc, which Linux counts at USER_HZ, 100 a second on every architecture
    const long hertz = 100L;
    *microseconds = (hertz > 0L) ? ((ticks * 1000000ULL) / (unsigned long long)hertz) : 0ULL;
    return hertz > 0L;
}

// The architecture that the filter of a confined child runs on, as seccomp names it. Then 1 where the architecture has
// the calls fork and vfork, and the calls of x32 under its numbers. A system of another architecture confines no child
#if defined(__x86_64__)
#define PLATFORM_FILTER_ARCH CONFINE_ARCH_X86_64
#define PLATFORM_FILTER_FORKS 1
#elif defined(__aarch64__)
#define PLATFORM_FILTER_ARCH CONFINE_ARCH_AARCH64
#define PLATFORM_FILTER_FORKS 0
#elif defined(__powerpc64__)
// PowerPC has fork and vfork, and no call of it has a number of x32
#define PLATFORM_FILTER_ARCH (EMBED_BIG_ENDIAN ? CONFINE_ARCH_PPC64 : CONFINE_ARCH_PPC64LE)
#define PLATFORM_FILTER_FORKS 1
#else
#define PLATFORM_FILTER_FORKS 0
#endif

// 1 where the kernel filters the calls of a confined child
#if defined(PLATFORM_FILTER_ARCH)
#define PLATFORM_FILTERS 1
#else
#define PLATFORM_FILTERS 0
#endif

// 1 where the system builds a box for a child, with Landlock or with mounts of its own. Android lets an app make none
// of those calls, and it ends the app that makes one
#if PLATFORM_FILTERS && !defined(__ANDROID__)
#define PLATFORM_BOXES 1
#define PLATFORM_BOX_MOUNTS 1
#else
#define PLATFORM_BOXES 0
#define PLATFORM_BOX_MOUNTS 0
#endif

#if PLATFORM_BOXES
// The folders of the system that each box holds, beside the folders of the start's own box. A box runs the programs of
// the first list, reads the second, and reads and writes the devices of the third
static const char *const s_platform_box_runs[] = {"/usr", "/bin", "/sbin", "/lib", "/lib32", "/lib64", "/opt"};
static const char *const s_platform_box_reads[] = {"/etc", "/proc", "/sys", "/run"};
static const char *const s_platform_box_writes[] = {"/dev"};

// the rights of Landlock that the ABI `abi` of the kernel handles, every one of a file and a folder
static unsigned long long platform_box_handled(long abi)
{
    unsigned long long rights = CONFINE_RUN | CONFINE_WRITE_FILE | CONFINE_READ_FILE | CONFINE_READ_FOLDER |
                                CONFINE_REMOVE_FOLDER | CONFINE_REMOVE_FILE | CONFINE_MAKE_CHARACTER |
                                CONFINE_MAKE_FOLDER | CONFINE_MAKE_FILE | CONFINE_MAKE_SOCKET | CONFINE_MAKE_PIPE |
                                CONFINE_MAKE_BLOCK | CONFINE_MAKE_LINK;
    rights |= (abi >= 2L) ? CONFINE_MOVE : 0ULL;
    rights |= (abi >= 3L) ? CONFINE_TRUNCATE : 0ULL;
    rights |= (abi >= 5L) ? CONFINE_DEVICE : 0ULL;
    return rights;
}

// The rights of Landlock that a rule on a file holds at most, as against a rule on a folder. They are the run, the
// write and the read of a file. Then come its truncate and the ioctl of a device, bits 14 and 15 of the ABI
#define PLATFORM_BOX_FILE_RIGHTS                                                                                       \
    (CONFINE_RUN | CONFINE_WRITE_FILE | CONFINE_READ_FILE | CONFINE_TRUNCATE | CONFINE_DEVICE)

// The rights to read, to read and run, and every right but the run of a program, of the rights in `handled`
#define PLATFORM_BOX_READ (CONFINE_READ_FILE | CONFINE_READ_FOLDER)
#define PLATFORM_BOX_RUN (PLATFORM_BOX_READ | CONFINE_RUN)

// The rule of the ruleset `ruleset` that grants `access` beneath `path`, of the rights in `handled`. A rule on a file
// holds only the rights of a file. 1, or 0 where the kernel refuses the rule. A path that is not there grants nothing
static int platform_box_ruled(int ruleset, const char *path, unsigned long long access, unsigned long long handled)
{
    const int parent = kernel_open(path, KERNEL_O_PATH | KERNEL_O_CLOEXEC, 0u);
    if (parent < 0)
    {
        return 1;
    }
    KernelFacts about;
    const int folder = (kernel_fstat(parent, &about) == 0) && KERNEL_S_ISDIR(about.st_mode);
    ConfineRule rule;
    rule.rights = (access & handled) & (folder ? ~0ULL : PLATFORM_BOX_FILE_RIGHTS);
    rule.folder = parent;
    const long added = (rule.rights == 0ULL)
                           ? 0L
                           : linux_answered(linux_call6(LINUX_CALL_LANDLOCK_ADD_RULE, (long)(ruleset),
                                                        (long)(CONFINE_RULE_PATH), (long)(&rule), (long)(0u), 0L, 0L));
    kernel_close(parent);
    return added == 0L;
}

// the rules of `count` paths of `paths`, each granted `access`: 1, or 0 where the kernel refuses one
static int platform_box_listed(int ruleset, const char *const *paths, unsigned int count, unsigned long long access,
                               unsigned long long handled)
{
    int ruled = 1;
    for (unsigned int at = 0u; ruled && (at < count); at += 1u)
    {
        ruled = platform_box_ruled(ruleset, paths[at], access, handled);
    }
    return ruled;
}

#if PLATFORM_BOX_MOUNTS
// The most paths of a box of mounts, the system's and the start's own together
#define PLATFORM_BOX_MOUNTS_MAX 64u

// The rights of a path in a box of mounts: it writes, it runs programs, and it opens devices. A path with none of them
// only reads
#define PLATFORM_BOX_MOUNT_WRITES 1u
#define PLATFORM_BOX_MOUNT_RUNS 2u
#define PLATFORM_BOX_MOUNT_DEVICES 4u

// The folder that the child mounts its new root on. The child clones each path of its box before this mount covers it
#define PLATFORM_BOX_MOUNT_ROOT "/tmp"

// One path of a box of mounts. It has its name and length, its own rights, and its rights with those of each folder
// that holds it. It records whether it is a folder, and whether an earlier path names it too. Then come the descriptor
// of its clone or -1, and whether the clone is in the new root
typedef struct
{
    const char *path;
    embed_word length;
    unsigned int own;
    unsigned int rights;
    int folder;
    int repeated;
    int tree;
    int placed;
} PlatformBoxMount;

// The paths of a box of mounts and their count
typedef struct
{
    PlatformBoxMount mounts[PLATFORM_BOX_MOUNTS_MAX];
    unsigned int count;
} PlatformBoxMounts;

// The `count` paths of `paths` added with the rights `rights`. A path that is not there adds nothing, and so does a
// path that is not a folder or a file. 1, or 0 with the number of the error kept to E2BIG where the box has no room
static int platform_box_mounts_listed(PlatformBoxMounts *mounts, const char *const *paths, unsigned int count,
                                      unsigned int rights)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        KernelFacts about;
        const int there =
            (kernel_stat(paths[at], &about) == 0) && (KERNEL_S_ISDIR(about.st_mode) || KERNEL_S_ISREG(about.st_mode));
        if (there && (mounts->count == PLATFORM_BOX_MOUNTS_MAX))
        {
            kernel_error_set(KERNEL_E2BIG);
            return 0;
        }
        if (there)
        {
            PlatformBoxMount *const mount = &mounts->mounts[mounts->count];
            mount->path = paths[at];
            mount->length =
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = paths[at], .cap = PLATFORM_TEXT_TO_TERMINATOR);
            mount->own = rights;
            mount->rights = rights;
            mount->folder = KERNEL_S_ISDIR(about.st_mode);
            mount->repeated = 0;
            mount->tree = -1;
            mount->placed = 0;
            mounts->count += 1u;
        }
    }
    return 1;
}

// 1 where the path `outer` is the path `inner`, or a folder that holds it
static int platform_box_mount_under(const PlatformBoxMount *inner, const PlatformBoxMount *outer)
{
    if ((outer->length > inner->length) ||
        !EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = inner->path, .cap = inner->length, .other = outer->path,
                    .other_cap = outer->length))
    {
        return 0;
    }
    const char next = inner->path[outer->length];
    return (next == '\0') || (next == '/') || (outer->path[outer->length - 1u] == '/');
}

// Each path takes the rights of each path that holds it, as Landlock grants them. A path that an earlier path names
// again takes no mount of its own
static void platform_box_mounts_joined(PlatformBoxMounts *mounts)
{
    for (unsigned int at = 0u; at < mounts->count; at += 1u)
    {
        PlatformBoxMount *const mount = &mounts->mounts[at];
        for (unsigned int other = 0u; other < mounts->count; other += 1u)
        {
            const PlatformBoxMount *const outer = &mounts->mounts[other];
            const int under = platform_box_mount_under(mount, outer);
            mount->rights |= under ? outer->own : 0u;
            mount->repeated = mount->repeated || (under && (other < at) && (outer->length == mount->length));
        }
    }
}

// The clone of each path, with its flags from its rights. A clone takes the mounts below its path too, and the program
// sees each clone with no set-user bit. 1, or 0 with the number of the error kept where the kernel refuses a clone
static int platform_box_mounts_cloned(PlatformBoxMounts *mounts)
{
    int cloned = 1;
    for (unsigned int at = 0u; cloned && (at < mounts->count); at += 1u)
    {
        PlatformBoxMount *const mount = &mounts->mounts[at];
        if (!mount->repeated)
        {
            // The flags of open_tree are bits of an unsigned int, and a descriptor number fits an int
            mount->tree = (int)linux_answered(linux_call6(
                LINUX_CALL_OPEN_TREE, (long)(KERNEL_AT_FDCWD), (long)(mount->path),
                (long)((unsigned int)(CONFINE_TREE_CLONE | CONFINE_TREE_CLOEXEC | CONFINE_TREE_WHOLE)), 0L, 0L, 0L));
            ConfineMount flags;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &flags, .val = 0, .bytes = EMBED_SIZEOF(flags));
            flags.set = CONFINE_MOUNT_NO_SET_USER |
                        (((mount->rights & PLATFORM_BOX_MOUNT_WRITES) != 0u) ? 0u : CONFINE_MOUNT_READS) |
                        (((mount->rights & PLATFORM_BOX_MOUNT_RUNS) != 0u) ? 0u : CONFINE_MOUNT_NO_RUN) |
                        (((mount->rights & PLATFORM_BOX_MOUNT_DEVICES) != 0u) ? 0u : CONFINE_MOUNT_NO_DEVICES);
            cloned = (mount->tree >= 0) &&
                     (linux_answered(linux_call6(LINUX_CALL_MOUNT_SETATTR, (long)(mount->tree), (long)(""),
                                                 (long)(KERNEL_AT_EMPTY_PATH | CONFINE_TREE_WHOLE), (long)(&flags),
                                                 (long)(EMBED_SIZEOF(flags)), 0L)) == 0L);
        }
    }
    return cloned;
}

// The path of `mount` in the new root, written to `target`, and each folder above it made in the new root. Then the
// target itself, a folder or an empty file. A folder of an earlier clone has the folder already. 1, or 0 with the
// number of the error kept
static int platform_box_mount_target(const PlatformBoxMount *mount, char *target, embed_word capacity)
{
    VerbaLinea line = mmgr_line_over(target, capacity);
    mmgr_line_put(&line, PLATFORM_BOX_MOUNT_ROOT);
    mmgr_line_put(&line, mount->path);
    const embed_word length = mmgr_line_finish(&line);
    if (!mmgr_line_ok(&line))
    {
        kernel_error_set(KERNEL_ENAMETOOLONG);
        return 0;
    }
    // The walk starts past the root and its '/', and it stops at each '/' after a folder above the target
    embed_word at = EMBED_SIZEOF(PLATFORM_BOX_MOUNT_ROOT);
    int made = 1;
    while (made && (at < length))
    {
        const char *const slash =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = target + at, .cap = length - at, .byte = (embed_u8)'/');
        // A '/' that chr finds is inside the target, past its start
        const embed_word end = (slash == EMBED_NULL) ? length : (embed_word)(slash - target);
        const int last = end == length;
        target[end] = '\0';
        int result = 0;
        if (!last || mount->folder)
        {
            result = kernel_mkdir(target, 0755);
        }
        else
        {
            const int file = kernel_open(target, KERNEL_O_RDONLY | KERNEL_O_CREAT | KERNEL_O_CLOEXEC, 0600);
            result = (file >= 0) ? kernel_close(file) : -1;
        }
        made = (result == 0) || (kernel_error_last() == KERNEL_EEXIST);
        target[end] = last ? '\0' : '/';
        at = end + 1u;
    }
    return made;
}

// Each clone moved into the new root, the shortest path first. A folder is then there before each path that it holds.
// 1, or 0 with the number of the error kept where a move fails
static int platform_box_mounts_placed(PlatformBoxMounts *mounts)
{
    char target[KERNEL_PATH_BYTES + EMBED_SIZEOF(PLATFORM_BOX_MOUNT_ROOT)];
    int placed = 1;
    for (unsigned int round = 0u; placed && (round < mounts->count); round += 1u)
    {
        PlatformBoxMount *next = EMBED_NULL;
        for (unsigned int at = 0u; at < mounts->count; at += 1u)
        {
            PlatformBoxMount *const mount = &mounts->mounts[at];
            const int waits = !mount->repeated && !mount->placed;
            next = (waits && ((next == EMBED_NULL) || (mount->length < next->length))) ? mount : next;
        }
        if (next != EMBED_NULL)
        {
            next->placed = 1;
            placed = platform_box_mount_target(next, target, EMBED_SIZEOF(target)) &&
                     (linux_answered(linux_call6(LINUX_CALL_MOVE_MOUNT, (long)(next->tree), (long)(""),
                                                 (long)(KERNEL_AT_FDCWD), (long)(target),
                                                 (long)(CONFINE_MOVE_FROM_DESCRIPTOR), 0L)) == 0L);
        }
    }
    return placed;
}

// The text `text` of `length` bytes written to the file `path` of /proc. 1, or 0 with the number of the error kept
static int platform_box_mapped(const char *path, const char *text, embed_word length)
{
    const int file = kernel_open(path, KERNEL_O_WRONLY | KERNEL_O_CLOEXEC, 0u);
    if (file < 0)
    {
        return 0;
    }
    const kernel_ssize written = kernel_write(file, text, length);
    kernel_close(file);
    // A length of a few bytes fits a kernel_ssize
    return written == (kernel_ssize)length;
}

// The map of the file `path` that gives the number `id` the same number inside the namespace. 1, or 0 with the number
// of the error kept
static int platform_box_id_mapped(const char *path, unsigned long long id)
{
    char text[64];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_decimal(&line, id, 1u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, id, 1u);
    mmgr_line_put(&line, " 1\n");
    const embed_word length = mmgr_line_finish(&line);
    return platform_box_mapped(path, text, length);
}

// The new root made the root of the child, and the old root taken away. The new root then takes no write and runs
// nothing. 1, or 0 with the number of the error kept
static int platform_box_rooted(void)
{
    ConfineMount flags;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &flags, .val = 0, .bytes = EMBED_SIZEOF(flags));
    flags.set = CONFINE_MOUNT_READS | CONFINE_MOUNT_NO_SET_USER | CONFINE_MOUNT_NO_DEVICES | CONFINE_MOUNT_NO_RUN;
    return (kernel_chdir(PLATFORM_BOX_MOUNT_ROOT) == 0) &&
           (linux_answered(linux_call6(LINUX_CALL_PIVOT_ROOT, (long)("."), (long)("."), 0L, 0L, 0L, 0L)) == 0L) &&
           (linux_answered(linux_call6(LINUX_CALL_UMOUNT2, (long)("."), (long)(LINUX_MNT_DETACH), 0L, 0L, 0L, 0L)) ==
            0) &&
           (kernel_chdir("/") == 0) &&
           (linux_answered(linux_call6(LINUX_CALL_MOUNT_SETATTR, (long)(KERNEL_AT_FDCWD), (long)("/"), (long)(0u),
                                       (long)(&flags), (long)(EMBED_SIZEOF(flags)), 0L)) == 0L);
}

// The child kept in the box `box` through namespaces of its own, for a kernel with no Landlock. Its new root holds the
// system's folders and the box's own, each mounted with its rights, and no other. Its network has no device. Its
// folder stays the folder that it had. 1, or 0 with the number of the error kept where the kernel refuses a step
static int platform_child_mounted(const PlatformBox *box)
{
    char folder[KERNEL_PATH_BYTES];
    if (kernel_getcwd(folder, EMBED_SIZEOF(folder)) == EMBED_NULL)
    {
        return 0;
    }
    PlatformBoxMounts mounts;
    mounts.count = 0u;
    const int listed =
        platform_box_mounts_listed(&mounts, s_platform_box_runs,
                                   EMBED_SIZEOF(s_platform_box_runs) / EMBED_SIZEOF(s_platform_box_runs[0]),
                                   PLATFORM_BOX_MOUNT_RUNS) &&
        platform_box_mounts_listed(&mounts, s_platform_box_reads,
                                   EMBED_SIZEOF(s_platform_box_reads) / EMBED_SIZEOF(s_platform_box_reads[0]), 0u) &&
        platform_box_mounts_listed(&mounts, s_platform_box_writes,
                                   EMBED_SIZEOF(s_platform_box_writes) / EMBED_SIZEOF(s_platform_box_writes[0]),
                                   PLATFORM_BOX_MOUNT_WRITES | PLATFORM_BOX_MOUNT_DEVICES) &&
        platform_box_mounts_listed(&mounts, box->reads, box->read_count, 0u) &&
        platform_box_mounts_listed(&mounts, box->writes, box->write_count, PLATFORM_BOX_MOUNT_WRITES) &&
        platform_box_mounts_listed(&mounts, box->runs, box->run_count, PLATFORM_BOX_MOUNT_RUNS);
    if (!listed)
    {
        return 0;
    }
    platform_box_mounts_joined(&mounts);
    // The numbers of the user and the group come before the namespace, which maps them
    const unsigned long long user = kernel_getuid();
    // Explicit cast reads the number of the group, which getgid answers and which no error makes negative
    const unsigned long long group = (unsigned long long)linux_call0(LINUX_CALL_GETGID);
    return (linux_answered(linux_call6(LINUX_CALL_UNSHARE,
                                       (long)(CONFINE_CLONE_USERS | CONFINE_CLONE_MOUNTS | CONFINE_CLONE_NETWORK), 0L,
                                       0L, 0L, 0L, 0L)) == 0) &&
           platform_box_mapped("/proc/self/setgroups", "deny", 4u) &&
           platform_box_id_mapped("/proc/self/uid_map", user) && platform_box_id_mapped("/proc/self/gid_map", group) &&
           (linux_answered(linux_call6(LINUX_CALL_MOUNT, (long)(EMBED_NULL), (long)("/"), (long)(EMBED_NULL),
                                       (long)(CONFINE_OLD_WHOLE | CONFINE_OLD_PRIVATE), (long)(EMBED_NULL), 0L)) ==
            0) &&
           platform_box_mounts_cloned(&mounts) &&
           (linux_answered(linux_call6(LINUX_CALL_MOUNT, (long)("tmpfs"), (long)(PLATFORM_BOX_MOUNT_ROOT),
                                       (long)("tmpfs"), (long)(CONFINE_OLD_NO_SET_USER | CONFINE_OLD_NO_DEVICES),
                                       (long)("mode=0755"), 0L)) == 0) &&
           platform_box_mounts_placed(&mounts) && platform_box_rooted() && (kernel_chdir(folder) == 0);
}
#endif

// The child kept in the box `box` through Landlock: the system's folders and the box's own, and no other. A kernel
// with no Landlock keeps it through namespaces where the system has them. 1, or 0 with the number of the error kept
// where neither holds it or the kernel refuses a rule
static int platform_child_boxed(const PlatformBox *box)
{
    const long abi = linux_answered(linux_call6(LINUX_CALL_LANDLOCK_CREATE_RULESET, (long)(EMBED_NULL), (long)(0u),
                                                (long)(CONFINE_RULES_VERSION), 0L, 0L, 0L));
    if (abi < 1L)
    {
#if PLATFORM_BOX_MOUNTS
        return platform_child_mounted(box);
#else
        return 0;
#endif
    }
    const unsigned long long handled = platform_box_handled(abi);
    ConfineRules ruled;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &ruled, .val = 0, .bytes = EMBED_SIZEOF(ruled));
    ruled.rights = handled;
    // a descriptor number fits an int
    const int ruleset = (int)linux_answered(linux_call6(LINUX_CALL_LANDLOCK_CREATE_RULESET, (long)(&ruled),
                                                        (long)(EMBED_SIZEOF(ruled)), (long)(0u), 0L, 0L, 0L));
    if (ruleset < 0)
    {
        return 0;
    }
    const unsigned long long writes = handled & ~CONFINE_RUN;
    const int whole = platform_box_listed(ruleset, s_platform_box_runs,
                                          EMBED_SIZEOF(s_platform_box_runs) / EMBED_SIZEOF(s_platform_box_runs[0]),
                                          PLATFORM_BOX_RUN, handled) &&
                      platform_box_listed(ruleset, s_platform_box_reads,
                                          EMBED_SIZEOF(s_platform_box_reads) / EMBED_SIZEOF(s_platform_box_reads[0]),
                                          PLATFORM_BOX_READ, handled) &&
                      platform_box_listed(ruleset, s_platform_box_writes,
                                          EMBED_SIZEOF(s_platform_box_writes) / EMBED_SIZEOF(s_platform_box_writes[0]),
                                          writes, handled) &&
                      platform_box_listed(ruleset, box->reads, box->read_count, PLATFORM_BOX_READ, handled) &&
                      platform_box_listed(ruleset, box->writes, box->write_count, writes, handled) &&
                      platform_box_listed(ruleset, box->runs, box->run_count, PLATFORM_BOX_RUN, handled) &&
                      (linux_answered(linux_call6(LINUX_CALL_LANDLOCK_RESTRICT_SELF, (long)(ruleset), (long)(0u), 0L,
                                                  0L, 0L, 0L)) == 0L);
    kernel_close(ruleset);
    return whole;
}

#endif

#if PLATFORM_BOXES
// The filter of a child with a box. It lets only its own architecture run, and it ends a call of x32. It refuses
// io_uring_setup with ENOSYS, and a socket of IPv4, IPv6 or packets with EACCES. Each other call runs. The jumps go
// forward only, and each counts the instructions that it passes over
static const ConfineStep s_platform_boxed_filter[15] = {
    {CONFINE_LOAD_WORD, 0u, 0u, EMBED_OFFSETOF(ConfineCall, arch)},
    {CONFINE_JUMP_EQUAL, 1u, 0u, PLATFORM_FILTER_ARCH},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ENDS},
    {CONFINE_LOAD_WORD, 0u, 0u, EMBED_OFFSETOF(ConfineCall, call)},
#if PLATFORM_FILTER_FORKS
    {CONFINE_JUMP_LEAST, 9u, 0u, 0x40000000u},
#else
    {CONFINE_JUMP, 0u, 0u, 0u},
#endif
    {CONFINE_JUMP_EQUAL, 6u, 0u, LINUX_CALL_IO_URING_SETUP},
    {CONFINE_JUMP_EQUAL, 0u, 4u, LINUX_CALL_SOCKET},
    // the family of a socket is its first argument
    {CONFINE_LOAD_WORD, 0u, 0u, EMBED_OFFSETOF(ConfineCall, arguments[0])},
    {CONFINE_JUMP_EQUAL, 4u, 0u, KERNEL_AF_INET},
    {CONFINE_JUMP_EQUAL, 3u, 0u, KERNEL_AF_INET6},
    {CONFINE_JUMP_EQUAL, 2u, 0u, KERNEL_AF_PACKET},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ALLOWS},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ERROR | (KERNEL_ENOSYS & CONFINE_ERROR_BITS)},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ERROR | (KERNEL_EACCES & CONFINE_ERROR_BITS)},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ENDS},
};

#endif

#if PLATFORM_FILTERS
// The filter of a child with no box. It refuses what the filter of a box refuses. It also refuses fork and vfork, and a
// clone with no CLONE_THREAD, with EPERM, and clone3 with ENOSYS. The C library then makes its threads with clone
static const ConfineStep s_platform_unforked_filter[22] = {
    {CONFINE_LOAD_WORD, 0u, 0u, EMBED_OFFSETOF(ConfineCall, arch)},
    {CONFINE_JUMP_EQUAL, 1u, 0u, PLATFORM_FILTER_ARCH},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ENDS},
    {CONFINE_LOAD_WORD, 0u, 0u, EMBED_OFFSETOF(ConfineCall, call)},
#if PLATFORM_FILTER_FORKS
    {CONFINE_JUMP_LEAST, 16u, 0u, 0x40000000u},
#else
    {CONFINE_JUMP, 0u, 0u, 0u},
#endif
    {CONFINE_JUMP_EQUAL, 13u, 0u, LINUX_CALL_IO_URING_SETUP},
#if PLATFORM_FILTER_FORKS
    {CONFINE_JUMP_EQUAL, 11u, 0u, LINUX_CALL_FORK},
    {CONFINE_JUMP_EQUAL, 10u, 0u, LINUX_CALL_VFORK},
#else
    {CONFINE_JUMP, 0u, 0u, 0u},
    {CONFINE_JUMP, 0u, 0u, 0u},
#endif
    {CONFINE_JUMP_EQUAL, 10u, 0u, LINUX_CALL_CLONE3},
    {CONFINE_JUMP_EQUAL, 0u, 2u, LINUX_CALL_CLONE},
    // the flags of clone are its first argument, and CLONE_THREAD is in their low word
    {CONFINE_LOAD_WORD, 0u, 0u, EMBED_OFFSETOF(ConfineCall, arguments[0])},
    {CONFINE_JUMP_BITS, 5u, 6u, CONFINE_CLONE_THREAD},
    {CONFINE_JUMP_EQUAL, 0u, 4u, LINUX_CALL_SOCKET},
    // the family of a socket is its first argument
    {CONFINE_LOAD_WORD, 0u, 0u, EMBED_OFFSETOF(ConfineCall, arguments[0])},
    {CONFINE_JUMP_EQUAL, 5u, 0u, KERNEL_AF_INET},
    {CONFINE_JUMP_EQUAL, 4u, 0u, KERNEL_AF_INET6},
    {CONFINE_JUMP_EQUAL, 3u, 0u, KERNEL_AF_PACKET},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ALLOWS},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ERROR | (KERNEL_EPERM & CONFINE_ERROR_BITS)},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ERROR | (KERNEL_ENOSYS & CONFINE_ERROR_BITS)},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ERROR | (KERNEL_EACCES & CONFINE_ERROR_BITS)},
    {CONFINE_ANSWER, 0u, 0u, CONFINE_ENDS},
};
#endif

int platform_child_confined(const PlatformStart *start)
{
#if PLATFORM_FILTERS
    if (linux_answered(linux_call6(LINUX_CALL_PRCTL, CONFINE_NO_NEW_RIGHTS, 1L, 0L, 0L, 0L, 0L)) != 0)
    {
        return 0;
    }
#if PLATFORM_BOXES
    if ((start->box != EMBED_NULL) && !platform_child_boxed(start->box))
    {
        return 0;
    }
    const int boxed = start->box != EMBED_NULL;
    // the count of a filter is far below what 16 bits count
    const ConfineFilter filter = {
        (embed_u16)(boxed ? (EMBED_SIZEOF(s_platform_boxed_filter) / EMBED_SIZEOF(s_platform_boxed_filter[0]))
                          : (EMBED_SIZEOF(s_platform_unforked_filter) / EMBED_SIZEOF(s_platform_unforked_filter[0]))),
        boxed ? s_platform_boxed_filter : s_platform_unforked_filter};
#else
    if (start->box != EMBED_NULL)
    {
        kernel_error_set(KERNEL_ENOSYS);
        return 0;
    }
    const ConfineFilter filter = {
        (embed_u16)(EMBED_SIZEOF(s_platform_unforked_filter) / EMBED_SIZEOF(s_platform_unforked_filter[0])),
        s_platform_unforked_filter};
#endif
    return linux_answered(linux_call6(LINUX_CALL_SECCOMP, CONFINE_FILTER_SET, 0L, (long)(&filter), 0L, 0L, 0L)) == 0L;
#else
    (void)start;
    kernel_error_set(KERNEL_ENOSYS);
    return 0;
#endif
}
#endif
