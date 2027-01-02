# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# export_sources.sh: sourced by the build of a program. It holds the list of the sources of export, which use no other part.
# EXPORT_TOP is the folder that holds the includes of export, wherever the program keeps it.
EXPORT_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"

# The entry and the thread storage of a program of Windows with no C runtime. Such a program links this source and the
# string shim of MMgr, with -nostdlib and -NODEFAULTLIB. Both compile with no link-time optimization, as
# windows_runtime_built of library.sh compiles them. A program with the C runtime, as a sanitized one, leaves both out
EXPORT_WINDOWS_RUNTIME="$EXPORT_TOP/includes/platform/windows/windows_runtime.c"

# Every source of export that a program links, into EXPORT_SOURCES. The bundler is a program of its own, and a build
# links it apart (library.sh). The cellblock of MMgr comes with MMgr. A program that needs its own size of a region
# compiles platform_carcer.c itself. A shared library of Linux takes linux_library.c in place of linux_runtime.c. The
# exact integers in AVX2 need the words of that unit, and a build that takes arm_avx2.c gives it them
#
# Five sources go into a program by its own build. The run of a query uses the writer of base (*_qry_run.c). The counters of
# a coverage build are in *_gcov.c, and a program with a device takes platform_device_defaults.c (platform.sh)
export_sources_found() {
    local source
    EXPORT_SOURCES=()
    while IFS= read -r source; do
        EXPORT_SOURCES+=("$source")
    done < <(find "$EXPORT_TOP/includes" -name '*.c' -not -path '*/program/bundle/*' -not -name platform_carcer.c \
        -not -name linux_library.c -not -name windows_runtime.c -not -name arm_avx2.c \
        -not -name '*_qry_run.c' -not -name '*_gcov.c' -not -name platform_device_defaults.c | sort)
}
