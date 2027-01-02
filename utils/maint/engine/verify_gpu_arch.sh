#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Compile the CUDA arm for each architecture of the list and read the SASS that came out.
#
#   bash utils/maint/engine/verify_gpu_arch.sh
#
# WHAT THIS GRADE IS AND WHAT IT IS NOT
#
# One device is present here, an RTX 3070 at compute 8.6, and a run on it compares the arm with the portable arm.
# No other architecture below has hardware here. The one check for them compiles for the target and disassembles the
# cubin. Real SASS for that architecture must come out. An empty section does not pass, and a stub of PTX does not.
#
# The check finds a target that the toolkit accepts and does not generate for. It finds an intrinsic that the
# architecture does not have, and a fall to a lower compute capability. It runs nothing, and says nothing of behavior.
#
# Rows read "builds" and never "agrees". Only the run on the 3070 earns "agrees", and Ampere is the
# only line in this file that has it.

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
# the CUDA toolkit as this tree's imp finds it, which says how to give its folder where it finds none
source "$ROOT/utils/tools/toolchain_where.sh"
toolchain_where cuda > /dev/null || exit 1
WORK="$ROOT/build/gpu_arch"
mkdir -p "$WORK"

MSVC_BIN="$(toolchain_folder msvc cl)"
if [ -z "$MSVC_BIN" ]; then
    echo "  no MSVC host compiler found. nvcc cannot build on Windows without one."
    exit 1
fi

# Architecture, and the part it is there for. Ampere alone has hardware here.
ARCHES="
sm_75:Turing_T4
sm_80:Ampere_A100_HBM2e
sm_86:Ampere_RTX3070_present
sm_89:Ada_L40S
sm_90:Hopper_H100_HBM3
sm_100:Blackwell_B100_B200_HBM3e
sm_103:Blackwell_B300
sm_110:Blackwell_next
sm_120:Blackwell_RTX50
sm_121:Blackwell_RTX50_refresh
"

PASS=0
FAIL=0

echo
echo "  CUDA arm across architectures. This grades that real SASS was generated, never behavior."
echo
printf "  %-8s %-30s %s\n" "arch" "part" "verdict"

for row in $ARCHES; do
    arch="${row%%:*}"
    part="${row##*:}"
    num="${arch#sm_}"
    cubin="$WORK/$arch.cubin"

    printf "  %-8s %-30s " "$arch" "$part"

    if ! nvcc -ccbin "$MSVC_BIN" -O2 -cubin \
        -gencode "arch=compute_${num},code=${arch}" \
        -I "$ROOT/includes/base/exact_types/integers" \
        -DORIOR_EXACT_HAVE_CUDA=1 \
        -o "$cubin" "$ROOT/includes/base/exact_types/integers/arm.cu" >"$WORK/$arch.log" 2>&1; then
        echo "FAILED to compile"
        grep -iE "error" "$WORK/$arch.log" | head -3 | sed 's/^/      /'
        FAIL=$((FAIL + 1))
        continue
    fi

    # A cubin with no instructions for the kernel passes a build and fails on the part. cuobjdump reads the SASS of the
    # kernel from it.
    lines="$(cuobjdump -sass "$cubin" 2>/dev/null | grep -c "agreement_kernel")"
    total="$(cuobjdump -sass "$cubin" 2>/dev/null | grep -cE "^\s+/\*[0-9a-f]+\*/")"
    if [ "${lines:-0}" -eq 0 ] || [ "${total:-0}" -lt 32 ]; then
        echo "built but no kernel SASS"
        FAIL=$((FAIL + 1))
        continue
    fi

    echo "builds, $total SASS instructions"
    PASS=$((PASS + 1))
done

echo
echo "  $PASS generated real SASS, $FAIL did not"
echo "  only sm_86 has hardware here and is separately run against the portable arm"
echo
[ "$FAIL" -eq 0 ]
