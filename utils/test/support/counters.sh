# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# counters.sh: sourced by each script that builds objects with the counters of gcov, after compile_objects.sh and with TOP
# and WORDS set. It holds the one set of words for those counters (coverage_words of harness_unity.py)

COUNTERS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# the objects that write the counts to their files, and the link words that they need
COVERAGE_OBJECTS=()
COVERAGE_LINK=()

# The words of the counters added to WORDS for the host $1, with the objects of their runtime in the folder $2. With no C
# library, the counts of a program of Linux go to their files through linux_gcov.c, which counts nothing. The linker wraps
# the calls that start and end a child, and the counts of a child then go to its parent.
#
# Clang takes the later of two words that do not agree. At -O0 a call that no program makes stays, and its function is in
# no library. The counters go in before the optimizer runs. With the marks of the life of a local, each early return gets
# a switch of the compiler. One side of it never runs
counters_added() {
    local call
    WORDS+=(-O1 -fno-lto)
    if [[ "$1" == *-linux-* ]]; then
        compile_objects "$2" "$COUNTERS/linux_gcov.c" || return 1
        COVERAGE_OBJECTS=("${OBJECTS[@]}")
        for call in kernel_fork kernel_execve kernel_exit; do
            COVERAGE_LINK+=("-Wl,--wrap=$call")
        done
    fi
    WORDS+=(--coverage -fprofile-update=atomic -Xclang -disable-lifetime-markers)
}
