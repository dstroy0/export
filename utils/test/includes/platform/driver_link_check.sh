#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds driver_link_check with the two links of a program of Linux, and reads what each names. The checks:
#
#   - `static`  the program names no library, and it opens none.
#   - `driver`  the program of PLATFORM_LINUX_DRIVER_LINK names libcuda.so.1 and no other library. The C library there
#               is a defect.
#
# A machine with no driver and no stub of the CUDA toolkit links no program of the second form. A line of the output names
# that. No program of that form runs here.
#
# Linux alone.
#
#     utils/test/includes/platform/driver_link_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../.." && pwd)"
# The build of a program of base makes this check: its words and its formats come from base. Base is the repository that has
# export as a dep, or the folder that ORIOR_BASE_TOP names
BASE="$(cd "${ORIOR_BASE_TOP:-$TOP/../..}" && pwd)"
[ -f "$BASE/includes/build_sources.sh" ] || { echo "  no base at $BASE. ORIOR_BASE_TOP names its folder"; exit 2; }
OUT="$BASE/build/driver_link_check"
mkdir -p "$OUT"
source "$BASE/utils/tools/toolchain_where.sh"
source "$BASE/includes/build_sources.sh"
rm -f "$OUT/static" "$OUT/driver"
words=(-std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra
    "${EXACT_TYPES_FLAGS[@]}" "$HERE/driver_link_check.c" "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}"
    "${EXACT_TYPES_CARCER[@]}")

checks=0
failed=0
check_that() {
    checks=$((checks + 1))
    if [ "$1" -ne 0 ]; then
        failed=$((failed + 1))
        echo "  FAILED: $2"
    fi
}
# the libraries that the program $1 names, on one line
named() {
    readelf -d "$1" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' | tr '\n' ' '
}
cc -o "$OUT/static" "${words[@]}" "${PLATFORM_LINUX_LINK[@]}" ||
    { echo "  build failed: the static driver_link_check did not compile"; exit 2; }
[ -z "$(named "$OUT/static")" ]
check_that $? "static: the program names $(named "$OUT/static")"
"$OUT/static"
check_that $? "static: the program opens a library"
if [ -n "$PLATFORM_LINUX_DRIVER" ]; then
    gcov=()
    [ "${#PLATFORM_COVERAGE_WORDS[@]}" -eq 0 ] || gcov=(-lgcov)
    cc -o "$OUT/driver" "${words[@]}" "${PLATFORM_LINUX_DRIVER_LINK[@]}" "${gcov[@]+"${gcov[@]}"}" ||
        { echo "  build failed: the driver_link_check of the driver did not compile"; exit 2; }
    [ "$(named "$OUT/driver")" = "libcuda.so.1 " ]
    check_that $? "driver: the program names $(named "$OUT/driver")"
else
    echo "  driver: not linked, as this machine has no libcuda.so.1 and no stub of it"
fi
echo "  driver_link_check: $checks checks, $failed failed"
[ "$failed" -eq 0 ]
