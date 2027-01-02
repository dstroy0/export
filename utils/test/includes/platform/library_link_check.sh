#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds the platform of a library (EXACT_TYPES_PLATFORM_LIBRARY) as a shared library of Linux, and a program that loads
# it (library_link_check.c). The checks:
#
#   - `needs`  the library names no other library.
#   - `names`  the library leaves no name without a definition.
#   - `hides`  the library gives the program no name of the C library, and no entry.
#   - `runs`   the program opens the pool of the library, and a worker of the library sums the bytes of a cell.
#
# Linux alone.
#
#     utils/test/includes/platform/library_link_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../.." && pwd)"
# The build of a program of base makes this check: its words and its formats come from base. Base is the repository that has
# export as a dep, or the folder that ORIOR_BASE_TOP names
BASE="$(cd "${ORIOR_BASE_TOP:-$TOP/../..}" && pwd)"
[ -f "$BASE/includes/build_sources.sh" ] || { echo "  no base at $BASE. ORIOR_BASE_TOP names its folder"; exit 2; }
OUT="$BASE/build/library_link_check"
rm -rf "$OUT"
mkdir -p "$OUT"
# the library runs inside a program of the system, and the counters of a program of base have no place there
unset ORIOR_COVERAGE
source "$BASE/utils/tools/toolchain_where.sh"
source "$BASE/includes/build_sources.sh"
cc -std=c11 -O2 -Wall -Wextra "${PLATFORM_LINUX_LIBRARY_WORDS[@]}" "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/liblibrary_link.so" \
    "$HERE/library_link_check.c" "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM_LIBRARY[@]}" "${EXACT_TYPES_CARCER[@]}" \
    "${PLATFORM_LINUX_LIBRARY_LINK[@]}" || { echo "  build failed: the library did not link"; exit 2; }
cc -std=c11 -O2 -Wall -Wextra -DLIBRARY_LINK_HOST=1 -o "$OUT/host" "$HERE/library_link_check.c" -L "$OUT" -llibrary_link \
    -Wl,-rpath,"$OUT" || { echo "  build failed: the program did not link"; exit 2; }

checks=0
failed=0
check_that() {
    checks=$((checks + 1))
    if [ "$1" -ne 0 ]; then
        failed=$((failed + 1))
        echo "  FAILED: $2"
    fi
}
needs="$(readelf -d "$OUT/liblibrary_link.so" | grep NEEDED)"
[ -z "$needs" ]
check_that $? "needs: the library names $needs"
names="$(nm -D --undefined-only "$OUT/liblibrary_link.so")"
[ -z "$names" ]
check_that $? "names: no definition for $names"
given="$(nm -D --defined-only "$OUT/liblibrary_link.so" | grep -wE 'mem(cpy|set|move|cmp|chr)|str[a-z]+|_start|main')"
[ -z "$given" ]
check_that $? "hides: the library gives $given"
timeout 60 "$OUT/host"
code=$?
[ "$code" -eq 0 ]
check_that $? "runs: the program exits with $code"
echo "  library_link_check: $checks checks, $failed failed"
[ "$failed" -eq 0 ]
