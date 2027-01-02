#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# linux_loader.sh: a program of Linux that names a driver in its link and no C library, and the same program with no driver.
# It exits with 1 where a link needs more than the driver, or where a program fails. Where the machine has libcuda.so.1, a
# third program names that one. It finds a call there and does not call it.
#
#     utils/test/linux_loader/linux_loader.sh
set -u
TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
HERE="$TOP/utils/test/linux_loader"
CC="${CC:-clang}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
BUILD_SUFFIX=-loader
source "$TOP/includes/program/build_parts/library.sh"
source "$TOP/includes/program/build_parts/compile_objects.sh"
source "$TOP/utils/test/support/counters.sh"
HOST="$(uname -m)-unknown-linux-gnu"
OUT="$TOP/build/linux_loader/$HOST"

POSIX="$TOP/includes/platform/posix"
SOURCES=("$TOP"/includes/platform/platform_{carcer,pool,file,shared,process}.c "$POSIX/platform_posix.c"
    "$POSIX"/posix_{kernel_shared,zone,resolver}.c "$POSIX/linux/platform_linux.c"
    "$POSIX"/linux/linux_{calls,process_calls,socket_calls,terminal_calls,loader,runtime}.c
    "$TOP/includes/base/job_ring/job_ring.c" "$TOP/includes/base/system_calls/wake.c" "$HERE/linux_loader_program.c")
atomic_words_of "$HOST"
WORDS=("$CC" -std=c11 -O2 -g -c -fno-math-errno -fno-stack-protector "${MMGR_LIBRARY_WORDS[@]}" ${ATOMIC_WORDS[@]+"${ATOMIC_WORDS[@]}"})
# ORIOR_COVERAGE builds with the counters of gcov, in a folder of its own, for the coverage run of the suites
if [[ -n "${ORIOR_COVERAGE:-}" ]]; then
    OUT="$OUT-coverage"
    counters_added "$HOST" "$OUT/counters_objects" || exit 1
fi
mkdir -p "$OUT"
compile_objects "$OUT/objects" "${SOURCES[@]}" || exit 1
mmgr_built "$HOST"
# The cellblock of platform_carcer.c takes the place of the one of MMgr, whose objects thus go in as an archive
archived "$OUT/libmmgr.a" "${MMGR_OBJECTS[@]}" || exit 1
"$CC" -shared -nostdlib -fPIC -O2 -fvisibility=hidden -Wl,-soname,libdriver_of_check.so.1 -o "$OUT/libdriver_of_check.so.1" \
    "$HERE/linux_loader_driver.c" || { echo "  the driver of the check did not link"; exit 1; }

# the program `name` linked with the libraries after it, and with no C library. The program gives the string shim of MMgr to
# the driver, and thus exports its names
linked() {
    local name="$1"
    shift
    "$CC" -nostdlib -no-pie -Wl,--export-dynamic -Wl,-u,memcpy -Wl,--allow-shlib-undefined -o "$OUT/$name" "${OBJECTS[@]}" \
        ${COVERAGE_OBJECTS[@]+"${COVERAGE_OBJECTS[@]}"} "$OUT/libmmgr.a" "$@" ${COVERAGE_LINK[@]+"${COVERAGE_LINK[@]}"} || { echo "  $name did not link"; exit 1; }
}
FAILED=0
# the program `name` run with the words after `needed`, where the link has to need the library `needed` and no other
ran() {
    local name="$1" needed="$2" found code
    shift 2
    found="$(readelf -d "$OUT/$name" | sed -n 's/.*NEEDED.*\[\(.*\)\].*/\1/p' | tr '\n' ' ')"
    timeout 60 "$OUT/$name" "$@"
    code=$?
    echo "linux loader: $name needs ${found:-nothing }and exits with $code"
    { [ "$found" = "${needed:+$needed }" ] && [ "$code" -eq 0 ]; } || FAILED=1
}
linked with_none -static
ran with_none "" libdriver_of_check.so.1 0
linked with_driver "$OUT/libdriver_of_check.so.1" -Wl,-rpath,"$OUT"
ran with_driver libdriver_of_check.so.1 libdriver_of_check.so.1 2
for folder in /usr/lib/wsl/lib /usr/lib/x86_64-linux-gnu /usr/lib64; do
    if [ -e "$folder/libcuda.so.1" ]; then
        linked with_cuda "$folder/libcuda.so.1" -Wl,-rpath,"$folder"
        ran with_cuda libcuda.so.1 libcuda.so.1 1
        break
    fi
done
exit "$FAILED"
