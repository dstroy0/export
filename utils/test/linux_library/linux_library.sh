#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# linux_library.sh: the platform linked as a shared library of Linux, and a program with the entry of the system that loads
# it. It exits with 1 where the library needs another library, where it leaves a name with no definition, or where the
# program fails. The second library names a driver of the check in its link, and needs that library alone. The third names
# libcuda.so.1, where the machine has it. The program makes no call of the driver.
#
#     utils/test/linux_library/linux_library.sh
set -u
TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
HERE="$TOP/utils/test/linux_library"
CC="${CC:-clang}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
# the objects of a shared library are apart from those of a program, and each has code for any address
BUILD_SUFFIX=-shared
SANITIZE_WORDS=(-fPIC)
source "$TOP/includes/program/build_parts/library.sh"
source "$TOP/includes/program/build_parts/compile_objects.sh"
source "$TOP/utils/test/support/counters.sh"
HOST="$(uname -m)-unknown-linux-gnu"
OUT="$TOP/build/linux_library/$HOST"

# the calls of the platform into the system, and the job ring that the program shares its state through. The start of a
# program, its process stage and its boxes stay out
POSIX="$TOP/includes/platform/posix"
SOURCES=("$TOP"/includes/platform/platform_{carcer,pool,file,shared}.c "$POSIX/platform_posix.c"
    "$POSIX"/posix_{kernel_shared,zone,resolver}.c "$POSIX/linux/platform_linux.c"
    "$POSIX"/linux/linux_{calls,process_calls,socket_calls,terminal_calls,loader,library}.c
    "$TOP/includes/base/job_ring/job_ring.c" "$TOP/includes/base/system_calls/wake.c")
atomic_words_of "$HOST"
WORDS=("$CC" -std=c11 -O2 -g -c -fPIC -ftls-model=initial-exec -fno-math-errno -fno-stack-protector "${MMGR_LIBRARY_WORDS[@]}" ${ATOMIC_WORDS[@]+"${ATOMIC_WORDS[@]}"})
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
# MMgr's string shim defines memcpy and its like for the library alone, and the link hides them from the program
printf '{ local: mem*; str*; __ehdr_start; };\n' > "$OUT/names.map"
FAILED=0
# The library in the folder `name` linked with the libraries after `call`, then a program that loads it. The library has to
# need the library `needed` alone, or none where that is empty. The program finds the call `call` there
library_checked() {
    local folder="$OUT/$1" needed="$2" call="$3" found code
    shift 3
    mkdir -p "$folder"
    "$CC" -shared -nostdlib -o "$folder/libplatform.so" "${OBJECTS[@]}" ${COVERAGE_OBJECTS[@]+"${COVERAGE_OBJECTS[@]}"} \
        "$OUT/libmmgr.a" "$@" ${COVERAGE_LINK[@]+"${COVERAGE_LINK[@]}"} -Wl,-z,defs \
        -Wl,--allow-shlib-undefined -Wl,--version-script="$OUT/names.map" || { echo "  the library did not link"; exit 1; }
    found="$(readelf -d "$folder/libplatform.so" | sed -n 's/.*NEEDED.*\[\(.*\)\].*/\1/p' | tr '\n' ' ')"
    if [ "$found" != "${needed:+$needed }" ] || nm -D --undefined-only "$folder/libplatform.so" | grep .; then
        echo "  the library needs ${found:-nothing }and the names above"
        exit 1
    fi
    if nm -D --defined-only "$folder/libplatform.so" | grep -wE 'mem(cpy|set|move|cmp)|str[a-z]+|_start'; then
        echo "  the library gives the program a name of the C library"
        exit 1
    fi
    "$CC" -std=c11 -O2 "${MMGR_LIBRARY_WORDS[@]}" -o "$folder/host" "$HERE/linux_library_host.c" -L "$folder" -lplatform \
        -Wl,--allow-shlib-undefined -Wl,-rpath,"$folder" || { echo "  the program did not link"; exit 1; }
    # the library has each entry of a long environment, and the program looks for one of them
    (
        for entry in $(seq 600); do export "LINUX_LIBRARY_ENTRY_$entry=1"; done
        LINUX_LIBRARY_WORD=given timeout 60 "$folder/host" ${needed:+"$needed" "$call"}
    )
    code=$?
    echo "linux library: with ${needed:-no driver}, the program exits with $code"
    [ "$code" -eq 0 ] || FAILED=1
}
library_checked alone "" ""
"$CC" -shared -nostdlib -fPIC -O2 -fvisibility=hidden -Wl,-soname,libdriver_of_check.so.1 -o "$OUT/libdriver_of_check.so.1" \
    "$TOP/utils/test/linux_loader/linux_loader_driver.c" || { echo "  the driver of the check did not link"; exit 1; }
library_checked with_driver libdriver_of_check.so.1 driver_answer -Wl,--no-as-needed "$OUT/libdriver_of_check.so.1" -Wl,-rpath,"$OUT"
for place in /usr/lib/wsl/lib /usr/lib/x86_64-linux-gnu /usr/lib64; do
    if [ -e "$place/libcuda.so.1" ]; then
        library_checked with_cuda libcuda.so.1 cuInit -Wl,--no-as-needed "$place/libcuda.so.1" -Wl,-rpath,"$place"
        break
    fi
done
exit "$FAILED"
