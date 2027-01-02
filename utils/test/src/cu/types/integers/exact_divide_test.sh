#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../../.." && pwd)"
# The build of a program of base makes this check: its words and its formats come from base. Base is the repository that has
# export as a dep, or the folder that ORIOR_BASE_TOP names
BASE="$(cd "${ORIOR_BASE_TOP:-$TOP/../..}" && pwd)"
[ -f "$BASE/includes/build_sources.sh" ] || { echo "  no base at $BASE. ORIOR_BASE_TOP names its folder"; exit 2; }
source "$BASE/utils/maint/engine/build_stamp.sh"
source "$BASE/utils/tools/toolchain_where.sh"
source "$BASE/includes/build_sources.sh"
build_stamp exact_divide_test

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/exact_divide_test.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/exact_divide_test"
        HOST_FLAGS=(-Xcompiler -fPIC)
        ;;
esac

rm -f "$BINARY"
exact_types_compile "${EXACT_TYPES_ARITHMETIC[@]}" || exit 1
EXACT_TYPES_PROGRAM_FLAGS=("${EXACT_TYPES_FLAGS[@]}")
exact_types_split_link "$BINARY" "$TEST/exact_divide_test.cu" "${EXACT_TYPES_OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build the test"; exit 1; }

"$BINARY"
STATUS=$?
echo "  exact divide test exit $STATUS"
exit "$STATUS"
