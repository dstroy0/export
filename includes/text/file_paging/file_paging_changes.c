// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_changes.c: the changes between two writes of one text, from the ranges that each took from its file.
//
// A byte of the file that both writes took is the same in the two new files. Everything between two such ranges is a
// change. The ranges of a write go up in the file, as each edit puts its text in the shadow. Thus one pass over the two
// lists finds the changes, and it reads no byte of a file
#include "file_paging.h"

unsigned long long file_paging_changes(const FilePagingChangesCfg *args)
{
    unsigned long long count = 0ULL;
    // the first byte of each new file that no shared range has yet
    unsigned long long before = 0ULL;
    unsigned long long after = 0ULL;
    unsigned long long one = 0ULL;
    unsigned long long other = 0ULL;
    for (int goes_on = 1; goes_on;)
    {
        goes_on = (one < args->befores) && (other < args->afters);
        // past the last shared range, the ends of the two files close the last change
        unsigned long long shared_before = args->before_size;
        unsigned long long shared_after = args->after_size;
        unsigned long long size = 0ULL;
        if (goes_on)
        {
            const FilePageSpan *const left = &args->before[one];
            const FilePageSpan *const right = &args->after[other];
            const unsigned long long left_end = left->from + left->size;
            const unsigned long long right_end = right->from + right->size;
            const unsigned long long from = (left->from > right->from) ? left->from : right->from;
            const unsigned long long to = (left_end < right_end) ? left_end : right_end;
            one += (left_end <= right_end) ? 1ULL : 0ULL;
            other += (right_end <= left_end) ? 1ULL : 0ULL;
            if (from >= to)
            {
                continue;
            }
            size = to - from;
            shared_before = left->to + (from - left->from);
            shared_after = right->to + (from - right->from);
        }
        if ((shared_before != before) || (shared_after != after))
        {
            args->change[count] = (FilePageChange){before, shared_before - before, after, shared_after - after};
            count += 1ULL;
        }
        before = shared_before + size;
        after = shared_after + size;
    }
    return count;
}
