// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// console_program.c: a program that uses the calls of posix_kernel.h on a console and says what each one gave. The host
// of the console runs it (harness_consoles.py). It ends with 42 where every check is good, and with 1 elsewhere
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "includes/platform/posix/posix_kernel.h"
#include "memoria_operor/memoria_operor.h"

#define PAGES_PRIVATE (KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS)
#define PAGES_RIGHTS (KERNEL_PROT_READ | KERNEL_PROT_WRITE)
#define ROUNDS 25
#define ROUND_THREADS 4u
// the day that the clock of a host starts at, and the second of the last write of each file
#define DAY 1798675200LL

static embed_atomic_u32 s_bad = EMBED_ATOMIC_INIT(0u);
static embed_atomic_u32 s_done = EMBED_ATOMIC_INIT(0u);
static embed_atomic_u32 s_good = EMBED_ATOMIC_INIT(0u);
static embed_atomic_u32 s_shared = EMBED_ATOMIC_INIT(0u);
static _Thread_local int t_mine = 41;
static _Thread_local int t_zero;

static void said(const char *what, int good)
{
    (void)EMBED_ATOMIC_ADD_32(&s_bad, good ? 0u : 1u);
    (void)kernel_write(KERNEL_STDOUT, good ? "ok   " : "BAD  ", 5u);
    (void)kernel_write(KERNEL_STDOUT, what, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = what, .cap = 400u));
    (void)kernel_write(KERNEL_STDOUT, "\n", 1u);
}
#define SAID(condition_) said(#condition_, (condition_) != 0)
// a call that fails with the error `error_`
#define REFUSED(call_, error_)                                                                                         \
    said(#call_ " refuses with " #error_, ((call_) == -1) && (kernel_error_last() == (error_)))

static int same(const void *left, const void *right, embed_word bytes)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = bytes) == 0;
}

static volatile embed_u32 *word_of(embed_atomic_u32 *word)
{
    return (volatile embed_u32 *)(embed_address)&word->value;
}

// one more thread at its end, for the wait of threads_awaited
static void thread_done(void)
{
    (void)EMBED_ATOMIC_ADD_32(&s_done, 1u);
    kernel_word_wake(word_of(&s_done), 0x7FFFFFFFu);
}

static void threads_awaited(embed_u32 count)
{
    for (embed_u32 done = EMBED_ATOMIC_LOAD(&s_done); done < count; done = EMBED_ATOMIC_LOAD(&s_done))
    {
        (void)kernel_word_wait(word_of(&s_done), done, -1LL);
    }
}

// the storage of a thread, which starts from the values of the image and is the thread's own after that
static void storage_used(void *context)
{
    const int number = (int)(embed_address)context;
    const int first = (t_mine == 41) && (t_zero == 0);
    t_mine += number;
    t_zero = t_mine;
    kernel_yield();
    (void)EMBED_ATOMIC_ADD_32(&s_good, (first && (t_mine == (41 + number)) && (t_zero == t_mine)) ? 1u : 0u);
    thread_done();
}

// spans of pages that a thread takes, fills with its own mark, reads back and gives up
static void pages_used(void *context)
{
    const unsigned char mark = (unsigned char)(embed_address)context;
    for (unsigned int round = 0u; round < 6u; round += 1u)
    {
        const embed_word bytes = 65536u * (1u + ((round + mark) % 3u));
        unsigned char *const at = (unsigned char *)kernel_mmap(EMBED_NULL, bytes, PAGES_RIGHTS, PAGES_PRIVATE, -1, 0);
        int good = at != KERNEL_MAP_FAILED;
        for (embed_word place = 0u; good && (place < bytes); place += 8192u)
        {
            good = at[place] == 0u;
            at[place] = mark;
        }
        kernel_yield();
        for (embed_word place = 0u; good && (place < bytes); place += 8192u)
        {
            good = at[place] == mark;
        }
        good = good && (kernel_munmap(at, bytes) == 0);
        (void)EMBED_ATOMIC_ADD_32(&s_shared, good ? 0u : 1u);
    }
    thread_done();
}

static void memory_checked(void)
{
    unsigned char *const pages = (unsigned char *)kernel_mmap(EMBED_NULL, 200000u, PAGES_RIGHTS, PAGES_PRIVATE, -1, 0);
    SAID((pages != KERNEL_MAP_FAILED) && (pages[0] == 0u) && (pages[199999] == 0u));
    pages[0] = 7u;
    pages[65536] = 8u;
    pages[131072] = 9u;
    SAID(kernel_mmap(pages + 65536, 65536u, KERNEL_PROT_NONE, PAGES_PRIVATE | KERNEL_MAP_FIXED, -1, 0) ==
         pages + 65536);
#if defined(KERNEL_SWITCH)
    SAID(!kernel_frame_readable(pages + 65536) && kernel_frame_readable(pages));
#endif
    SAID(kernel_frame_readable(__builtin_frame_address(0)) && !kernel_frame_readable((const void *)8u));
    SAID(kernel_mprotect(pages + 65536, 65536u, PAGES_RIGHTS) == 0);
    SAID((pages[0] == 7u) && (pages[65536] == 0u) && (pages[131072] == 9u));
    SAID(kernel_munmap(pages, 200000u) == 0);
    unsigned char *const again = (unsigned char *)kernel_mmap(EMBED_NULL, 200000u, PAGES_RIGHTS, PAGES_PRIVATE, -1, 0);
    SAID((again == pages) && (again[0] == 0u) && (again[131072] == 0u));
    SAID(kernel_mmap(EMBED_NULL, 1ULL << 40u, PAGES_RIGHTS, PAGES_PRIVATE, -1, 0) == KERNEL_MAP_FAILED);
    SAID(kernel_error_last() == KERNEL_ENOMEM);
    unsigned char *const wide =
        (unsigned char *)kernel_mmap(EMBED_NULL, 65536u * 150u, PAGES_RIGHTS, PAGES_PRIVATE, -1, 0);
    SAID((wide != KERNEL_MAP_FAILED) && ((wide >= (again + 200000)) || ((wide + (65536u * 150u)) <= again)));
    SAID((kernel_munmap(wide, 65536u * 150u) == 0) && (kernel_munmap(again, 200000u) == 0));
    REFUSED(kernel_munmap(again + 1, 65536u), KERNEL_EINVAL);
}

static void time_checked(void)
{
    KernelTime before;
    KernelTime after;
    const KernelTime span = {1, 500000000L};
    SAID(kernel_clock_gettime(KERNEL_CLOCK_MONOTONIC, &before) == 0);
    SAID(kernel_nanosleep(&span) == 0);
    SAID(kernel_clock_gettime(KERNEL_CLOCK_MONOTONIC, &after) == 0);
    const long long took = ((after.tv_sec - before.tv_sec) * 1000000000LL) + (after.tv_nsec - before.tv_nsec);
    SAID((took >= 1500000000LL) && (took < 1501000000LL));
    SAID((kernel_clock_gettime(KERNEL_CLOCK_REALTIME, &after) == 0) && (after.tv_sec >= DAY) &&
         (after.tv_sec < (DAY + 100LL)));
    // the word after the one of the wait has a value, and a wait that reads it too ends at once
    _Alignas(8) static volatile embed_u32 s_words[2] = {5u, 9u};
    REFUSED(kernel_word_wait(&s_words[0], 5u, 1000000LL), KERNEL_ETIMEDOUT);
    // a word with another value ends the wait at once. A wait that goes on has no end, and the host refuses it
    (void)kernel_word_wait(&s_words[0], 6u, -1LL);
}

static void threads_checked(void)
{
    SAID(kernel_processors() == 3u);
    KernelThread *threads[ROUND_THREADS];
    int lost = 0;
    for (embed_u32 at = 0u; at < ROUND_THREADS; at += 1u)
    {
        lost +=
            kernel_thread_started(&threads[at], storage_used, (void *)(embed_address)(at + 1u), 100000u, at >= 2u) != 0;
    }
    SAID(lost == 0);
    kernel_thread_joined(threads[0]);
    kernel_thread_joined(threads[1]);
    threads_awaited(ROUND_THREADS);
    SAID(EMBED_ATOMIC_LOAD(&s_good) == ROUND_THREADS);
    SAID((t_mine == 41) && (t_zero == 0));
    // many threads, each joined or let go, that take and give back pages at the same time
    for (int round = 0; round < ROUNDS; round += 1)
    {
        EMBED_ATOMIC_STORE(&s_done, 0u);
        for (embed_u32 at = 0u; at < ROUND_THREADS; at += 1u)
        {
            lost += kernel_thread_started(&threads[at], pages_used, (void *)(embed_address)(at + 1u), 65536u,
                                          (at & 1u) != 0u) != 0;
        }
        kernel_thread_joined(threads[0]);
        kernel_thread_joined(threads[2]);
        threads_awaited(ROUND_THREADS);
    }
    SAID((lost == 0) && (EMBED_ATOMIC_LOAD(&s_shared) == 0u));
}

// bytes that the image keeps with its constants, where a service of a system can refuse to read them
static const unsigned char s_constant[10000] = {[0] = 1u, [4095] = 2u, [4096] = 3u, [9999] = 4u};
static unsigned char s_back[10000];

static void bytes_checked(void)
{
    KernelFacts facts;
    char text[64];
    const int file = kernel_open("/made/../made/./one.txt", KERNEL_O_RDWR | KERNEL_O_CREAT | KERNEL_O_EXCL, 0644);
    SAID(file >= 3);
    SAID(kernel_write(file, "hello world", 11u) == 11);
    SAID(kernel_pwrite(file, "XY", 2u, 20) == 2);
    SAID((kernel_pread(file, text, EMBED_SIZEOF(text), 0) == 22) && same(text, "hello world\0\0\0\0\0\0\0\0\0XY", 22u));
    SAID((kernel_lseek(file, 6, KERNEL_SEEK_SET) == 6) && (kernel_read(file, text, 5u) == 5) &&
         same(text, "world", 5u));
    SAID((kernel_lseek(file, 1, KERNEL_SEEK_CUR) == 12) && (kernel_lseek(file, -99, KERNEL_SEEK_CUR) == -1));
    SAID((kernel_fstat(file, &facts) == 0) && (facts.st_size == 22) && KERNEL_S_ISREG(facts.st_mode));
    const embed_u64 number = facts.st_ino;
    SAID(kernel_pwrite(file, s_constant, EMBED_SIZEOF(s_constant), 30000) == 10000);
    SAID((kernel_pread(file, s_back, EMBED_SIZEOF(s_back), 30000) == 10000) &&
         same(s_back, s_constant, EMBED_SIZEOF(s_back)));
    SAID((kernel_pread(file, s_back, 8u, 29992) == 8) && same(s_back, "\0\0\0\0\0\0\0", 8u));
    SAID((kernel_ftruncate(file, 22) == 0) && (kernel_lseek(file, 0, KERNEL_SEEK_END) == 22));
    REFUSED(kernel_ftruncate(file, -1), KERNEL_EINVAL);
    const int twin = kernel_dup(file);
    SAID((twin >= 0) && (twin != file) && (kernel_close(file) == 0) && (kernel_fsync(twin) == 0) &&
         (kernel_close(twin) == 0));
    REFUSED(kernel_close(twin), KERNEL_EBADF);
    SAID((kernel_stat("/made/one.txt", &facts) == 0) && (facts.st_ino == number) &&
         (facts.st_mtim.tv_sec == (DAY + 1LL)));
}

static void files_checked(void)
{
    KernelFacts facts;
    char text[2];
    REFUSED(kernel_stat("/none", &facts), KERNEL_ENOENT);
    SAID(kernel_mkdir("/made", 0755) == 0);
    REFUSED(kernel_mkdir("/made", 0755), KERNEL_EEXIST);
    bytes_checked();
    REFUSED(kernel_open("/made/one.txt", KERNEL_O_RDWR | KERNEL_O_CREAT | KERNEL_O_EXCL, 0644), KERNEL_EEXIST);
    REFUSED(kernel_open("/made", KERNEL_O_RDWR, 0), KERNEL_EISDIR);
    REFUSED(kernel_open("/made/one.txt", KERNEL_O_RDONLY | KERNEL_O_DIRECTORY, 0), KERNEL_ENOTDIR);
    static char s_long[900];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_long, .val = 'a', .bytes = EMBED_SIZEOF(s_long) - 1u);
    REFUSED(kernel_stat(s_long, &facts), KERNEL_ENAMETOOLONG);
    const int kept = kernel_open("/made/two.txt", KERNEL_O_WRONLY | KERNEL_O_CREAT | KERNEL_O_APPEND, 0644);
    SAID((kernel_write(kept, "a", 1u) == 1) && (kernel_lseek(kept, 0, KERNEL_SEEK_SET) == 0) &&
         (kernel_write(kept, "b", 1u) == 1));
    REFUSED(kernel_read(kept, text, 1u), KERNEL_EBADF);
    SAID(kernel_close(kept) == 0);
    SAID((kernel_rename("/made/two.txt", "/made/one.txt") == 0) && (kernel_stat("/made/one.txt", &facts) == 0) &&
         (facts.st_size == 2));
    REFUSED(kernel_rmdir("/made"), KERNEL_ENOTEMPTY);
    static KernelFolder s_folder;
    unsigned int found = 0u;
    SAID(kernel_folder_opened("/made", &s_folder) == 0);
    for (const KernelEntry *entry = kernel_folder_next(&s_folder); entry != EMBED_NULL;
         entry = kernel_folder_next(&s_folder))
    {
        // a system can give the two names of the folder itself and of the one above it
        found += (entry->d_name[0] != '.')
                     ? (same(entry->d_name, "one.txt", 8u) && (entry->d_type == KERNEL_DT_REG) ? 1u : 9u)
                     : 0u;
    }
    SAID(found == 1u);
    kernel_folder_closed(&s_folder);
    const int mapped = kernel_open("/made/one.txt", KERNEL_O_RDONLY, 0);
    const char *const view = (const char *)kernel_mmap(EMBED_NULL, 2u, KERNEL_PROT_READ, KERNEL_MAP_PRIVATE, mapped, 0);
    SAID((view != KERNEL_MAP_FAILED) && same(view, "ab", 2u));
    SAID((kernel_munmap((void *)(embed_address)view, 2u) == 0) && (kernel_close(mapped) == 0));
    SAID((kernel_unlink("/made/one.txt") == 0) && (kernel_rmdir("/made") == 0));
}

int main(int count, char **words)
{
    char path[300];
#if defined(KERNEL_SWITCH)
    // the system gives a program no words, and a loader gives those of its table
    SAID((count == 0) || ((count == 2) && same(words[1], "two words", 10u)));
    SAID((count == 0) ||
         ((kernel_program_path(path, EMBED_SIZEOF(path)) == 15u) && same(path, "/switch/try.nro", 16u)));
    REFUSED(kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0), KERNEL_ENOSYS);
#else
    SAID((count == 1) && same(words[0], "/app0/eboot.bin", 16u));
    SAID((kernel_program_path(path, EMBED_SIZEOF(path)) == 15u) && same(path, words[0], 16u));
#endif
    REFUSED(kernel_fork(), KERNEL_ENOSYS);
    memory_checked();
    time_checked();
    threads_checked();
    files_checked();
    said("the end", 1);
    return (EMBED_ATOMIC_LOAD(&s_bad) == 0u) ? 42 : 1;
}
