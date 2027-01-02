#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Compile every vectorized arm for its target and read the instructions the assembler emitted.
#
#   bash utils/maint/engine/verify_arm_asm.sh
#
# WHAT THIS GRADE IS AND WHAT IT IS NOT
#
# Two of these arms have hardware here, and a run on real data compares them with the portable arm. AVX-512 and SVE
# have no hardware here. The strongest check for them builds for the target and disassembles the object. The
# instructions that came out must be those of the arm.
#
# The check finds a header that gives scalar code. It finds an intrinsic that the compiler emulates, and a flag that
# the compiler ignores. It does not touch behavior, as it computes no value. An error of logic inside the vector loop
# passes it.
#
# A row here reads "emits" and never "agrees". Only a run against the portable arm earns "agrees".

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
# The build of a program of base makes this check: its words and its formats come from base. Base is the repository that has
# export as a dep, or the folder that ORIOR_BASE_TOP names
BASE="$(cd "${ORIOR_BASE_TOP:-$ROOT/../..}" && pwd)"
[ -f "$BASE/includes/build_sources.sh" ] || { echo "  no base at $BASE. ORIOR_BASE_TOP names its folder"; exit 2; }
WORK="$BASE/build/arm_asm"
mkdir -p "$WORK"
# the include folders and the settings that every source of the tree compiles with
source "$BASE/utils/tools/toolchain_where.sh"
source "$BASE/includes/build_sources.sh"
TREE_FLAGS="${EXACT_TYPES_FLAGS[*]}"

PASS=0
FAIL=0

# One row: compile a source for a target and require every named instruction in the output.
#
#   check <label> <compiler> <flags> <source> <objdump> <instruction>...
check() {
    local label="$1"; shift
    local compiler="$1"; shift
    local flags="$1"; shift
    local source="$1"; shift
    local dumper="$1"; shift

    printf "  %-22s " "$label"

    if ! command -v "$compiler" >/dev/null 2>&1; then
        echo "SKIPPED, no $compiler"
        return
    fi

    local object="$WORK/${label//[^A-Za-z0-9_]/_}.o"
    if ! $compiler $flags -c "$source" -o "$object" 2>"$WORK/${label//[^A-Za-z0-9_]/_}.log"; then
        echo "FAILED to compile"
        sed 's/^/      /' "$WORK/${label//[^A-Za-z0-9_]/_}.log" | head -6
        FAIL=$((FAIL + 1))
        return
    fi

    local text
    text="$($dumper -d "$object" 2>/dev/null)"
    local missing=""
    for want in "$@"; do
        if ! printf '%s' "$text" | grep -qi -- "$want"; then
            missing="$missing $want"
        fi
    done

    if [ -n "$missing" ]; then
        echo "COMPILED but did not emit:$missing"
        FAIL=$((FAIL + 1))
    else
        echo "emits $*"
        PASS=$((PASS + 1))
    fi
}

echo
echo "  Instruction selection, read off the object file. This grades emission, never behavior."
echo

ARMS="$ROOT/includes/base/exact_types/integers"


# The two arms that also have hardware here. Checked the same way so the grade is comparable, and
# separately run against portable by bench_exact_arms.
check "avx2 x86-64" gcc \
    "-O2 -mavx2 $TREE_FLAGS -DORIOR_EXACT_HAVE_AVX2=1" \
    "$ARMS/arm_avx2.c" objdump \
    vpcmpeqd ymm

# AVX-512: no hardware here. Emission is the grade.
check "avx512 xeon" gcc \
    "-O2 -mavx512f -mavx512bw -mavx512vl $TREE_FLAGS -DORIOR_EXACT_HAVE_AVX512=1" \
    "$ARMS/arm_avx512.c" objdump \
    vpcmpeqd zmm

# NEON on aarch64, cross compiled. The Pi runs this arm natively and it is separately run there.
check "neon aarch64" aarch64-linux-gnu-gcc \
    "-O2 $TREE_FLAGS -DORIOR_EXACT_HAVE_NEON=1" \
    "$ARMS/arm_neon.c" aarch64-linux-gnu-objdump \
    cmeq uminv

# SVE: no hardware here. Emission is the grade.
#
# The row asks for whilelo and not for whilelt. svwhilelt_b32 takes unsigned operands here. The unsigned form of the
# while instruction is WHILELO, and WHILELT is the signed one.
check "sve neoverse" aarch64-linux-gnu-gcc \
    "-O2 -march=armv8.2-a+sve $TREE_FLAGS -DORIOR_EXACT_HAVE_SVE=1" \
    "$ARMS/arm_sve.c" aarch64-linux-gnu-objdump \
    whilelo cmpne ptest ld1w

echo
echo "  $PASS emitted as written, $FAIL did not"
echo
[ "$FAIL" -eq 0 ]
