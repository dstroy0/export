# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# platform.sh, sourced by a build script: the files of the platform, which hold every call into the system. The
# folder windows holds the calls of Windows. The folder posix holds the calls that the POSIX systems share. Under it, a
# folder for each of those systems holds the calls of that system alone. Each file compiles to nothing on a system that
# is not its own. Thus a build names the files of every system.
#
#     source includes/platform/platform.sh
PLATFORM_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# The folder of MMgr and embedded_types. Where base is a dep of a program, they are the program's own, beside base.
# Else they are the deps of base
PLATFORM_DEPS="$(cd "$PLATFORM_TOP/../../.." && pwd)"
[ "$(basename "$PLATFORM_DEPS")" = deps ] || PLATFORM_DEPS="$PLATFORM_TOP/../../deps"
# the includes of export, which holds the calls that a program of every kind makes
PLATFORM_EXPORT="$(cd "$PLATFORM_TOP/.." && pwd)"
# `toolchain_folder <tool> <program>` prints the folder of a program of a toolchain. A build that finds its toolchains
# off the PATH defines the call. Elsewhere this one takes the program from the PATH
if ! declare -F toolchain_folder > /dev/null; then
    toolchain_folder()
    {
        local found
        found="$(command -v "${2:-$1}")" || return 1
        dirname "$found"
    }
fi

# `platform_device_choice "$@"` reads where a script's run goes from its words: --host, or --device, which is also
# the choice of no word. PLATFORM_RUN_HOST is 1 for the host. A host run leaves out each program that measures the
# device. A device run starts them, and each says to run with --host where the machine has no device.
# PLATFORM_WORDS holds the other words, in their order, for a script that reads names
platform_device_choice()
{
    PLATFORM_RUN_HOST=0
    PLATFORM_WORDS=()
    local word
    for word in "$@"; do
        case "$word" in
            --host) PLATFORM_RUN_HOST=1 ;;
            --device) PLATFORM_RUN_HOST=0 ;;
            *) PLATFORM_WORDS+=("$word") ;;
        esac
    done
}

# the calls of the platform into the system, which every program links, and the calls built on them that are the same
# on every system. They take no cell of the pool
PLATFORM_SYSTEM=("$PLATFORM_EXPORT/platform/windows/platform_windows.c" "$PLATFORM_EXPORT/platform/posix/platform_posix.c"
    "$PLATFORM_EXPORT/platform/posix/linux/platform_linux.c" "$PLATFORM_EXPORT/platform/posix/macos/platform_macos.c"
    "$PLATFORM_EXPORT/platform/platform_shared.c")

# The calls of Linux into its kernel, each a system call with no C library: files, processes, sockets and the terminal
# (posix_kernel.h). A library links them too. A program also links the entry and the copies of memory below
PLATFORM_LINUX_CALLS=("$PLATFORM_EXPORT/platform/posix/linux/linux_calls.c" "$PLATFORM_EXPORT/platform/posix/linux/linux_process_calls.c"
    "$PLATFORM_EXPORT/platform/posix/linux/linux_socket_calls.c" "$PLATFORM_EXPORT/platform/posix/linux/linux_terminal_calls.c"
    "$PLATFORM_EXPORT/platform/posix/linux/linux_loader.c")
PLATFORM_SYSTEM+=("${PLATFORM_LINUX_CALLS[@]}")

# the same calls on macOS, each the wrapper of libSystem, as Apple keeps no stable interface of system calls
PLATFORM_SYSTEM+=("$PLATFORM_EXPORT/platform/posix/macos/macos_calls.c")

# Both POSIX systems build these calls of posix_kernel.h on those of the kernel. They are the environment, the search
# along PATH, the walk of the frames, the local time and the address of a host
PLATFORM_SYSTEM+=("$PLATFORM_EXPORT/platform/posix/posix_kernel_shared.c" "$PLATFORM_EXPORT/platform/posix/posix_zone.c"
    "$PLATFORM_EXPORT/platform/posix/posix_resolver.c")

# The entry of a program of Linux, static and with no C library: linux_runtime.c gives the start, the thread storage
# and the image's arrays. MMgr's string shim gives the four calls of memory that a compiler emits. A program of
# another system takes those from its C library, and so the list is empty there: the shim would define them twice
case "$(uname -s)" in
Linux) PLATFORM_LINUX_PROGRAM=("$PLATFORM_EXPORT/platform/posix/linux/linux_runtime.c"
    "$PLATFORM_DEPS/mmgr/src/config/mmgr_string_shim.c") ;;
*) PLATFORM_LINUX_PROGRAM=() ;;
esac
# The words that compile a program of Linux with no C library, as each build of a program compiles one. No math call sets
# errno. An atomic on aarch64 is the processor's own instruction, with no call into libgcc. C++ compiles with no
# exceptions: nothing throws, and the unwind of an exception is a call into the runtime of C++. A function has no
# stack protector, which a gcc of a distribution adds by default. Its failure is a call into the C library
#
# PLATFORM_LINUX_LINK links a static program, and it opens no library. No build takes PLATFORM_LINUX_DRIVER_LINK by
# itself. A program that calls the driver of the GPU asks for it. That program names libcuda.so.1 and no other library,
# and so it does not start on a machine without the driver. It gives the driver the string shim of MMgr.
#
# PLATFORM_LINUX_DRIVER is the path of the driver, or of the stub of the CUDA toolkit. It is empty where the machine
# has neither, and the words of the link are then empty too. The driver loads the C library for itself, and the linker
# thus leaves the names of the driver's own needs alone. Some linkers drop a library whose names no object needs, and one
# word stops that.
#
# The program nvcc cuts the word after -Xcompiler at each comma, and thus no word here has a comma.
#
# PLATFORM_LINUX_LIBRARY has the start of the platform inside a shared library, in place of PLATFORM_LINUX_PROGRAM. The
# words of its compile and of its link follow. The map hides the names of the string shim from the program that loads
# the library
PLATFORM_LINUX_LIBRARY=()
PLATFORM_LINUX_LIBRARY_WORDS=()
PLATFORM_LINUX_LIBRARY_LINK=()
PLATFORM_LINUX_DRIVER=""
PLATFORM_LINUX_WORDS=()
PLATFORM_LINUX_LINK=()
PLATFORM_LINUX_DRIVER_LINK=()
case "$(uname -s)" in
Linux)
    PLATFORM_LINUX_WORDS=(-fno-math-errno -fno-exceptions -fno-stack-protector)
    case "$(uname -m)" in
    aarch64) PLATFORM_LINUX_WORDS+=(-mno-outline-atomics) ;;
    *) ;;
    esac
    PLATFORM_LINUX_LINK=(-nostdlib -static)
    for platform_word in /usr/lib/wsl/lib/libcuda.so.1 "/usr/lib/$(uname -m)-linux-gnu/libcuda.so.1" /usr/lib64/libcuda.so.1 \
        "$(dirname "$(command -v nvcc 2> /dev/null || echo /none/nvcc)")/../lib64/stubs/libcuda.so"; do
        if [[ -z "$PLATFORM_LINUX_DRIVER" ]] && [[ -f "$platform_word" ]]; then
            PLATFORM_LINUX_DRIVER="$platform_word"
        fi
    done
    unset platform_word
    if [[ -n "$PLATFORM_LINUX_DRIVER" ]]; then
        PLATFORM_LINUX_DRIVER_LINK=(-nostdlib -no-pie -Xlinker --export-dynamic -Xlinker --undefined=memcpy
            -Xlinker --allow-shlib-undefined -Xlinker --no-as-needed -Xlinker "$PLATFORM_LINUX_DRIVER")
    fi
    PLATFORM_LINUX_LIBRARY=("$PLATFORM_EXPORT/platform/posix/linux/linux_library.c"
        "$PLATFORM_DEPS/mmgr/src/config/mmgr_string_shim.c")
    PLATFORM_LINUX_LIBRARY_WORDS=(-fPIC -ftls-model=initial-exec "${PLATFORM_LINUX_WORDS[@]}")
    PLATFORM_LINUX_LIBRARY_LINK=(-shared -nostdlib -Xlinker -z -Xlinker defs
        -Xlinker "--version-script=$PLATFORM_TOP/posix/linux/linux_library.map")
    ;;
*) ;;
esac
# ORIOR_COVERAGE=1 gives a program of Linux gcov's counters, and the program has no C library. Each of the two compilers
# has a runtime of its own here.
#
# Under clang, each object has a constructor that registers its writeout. The runtime linux_gcov.c runs each writeout at
# the end that exit gives, and adds the counts to the .gcda. It carries no counters.
#
# GCC's manual gives the counters to such a program in another way. Each object puts its gcov information in the section
# gcov_info and has no constructor of its counters. At the end, the runtime linux_gcc_gcov.c streams the information. Then
# the merge-stream of gcov-tool adds each stream to the .gcda. The library libgcov comes after every object of the link,
# for the one call of it that the runtime makes. Each path in a .gcno is absolute, and gcov thus finds each source from
# any folder.
#
# The two compilers number the branches of a line in two ways. A report that reads both counts a branch two times, and a
# run takes one of them alone. The words of the device pass of nvcc leave the words of both out (exact_types.sh).
#
# The functions of MMgr and embedded_types carry no counters: their own suites and scan measure
# them, and the report leaves them out. Every check still runs their code. Their counters make a check of sha256 take
# twelve times its plain time on the Pi 5, and two times without them. A build reaches their sources as
# deps/mmgr and as includes/file_defs/../../deps/mmgr. The filter thus names the folders alone
PLATFORM_COVERAGE_WORDS=()
if [[ -n "${ORIOR_COVERAGE:-}" ]] && [ "$(uname -s)" = Linux ]; then
    if cc --version 2> /dev/null | grep -qi clang; then
        PLATFORM_COVERAGE_WORDS=(--coverage -fprofile-update=atomic
            "-fprofile-exclude-files=/mmgr/;/embedded_types/;/linux_gcov[.]c")
        PLATFORM_LINUX_PROGRAM+=("$PLATFORM_TOP/posix/linux/linux_gcov.c")
    else
        PLATFORM_COVERAGE_WORDS=(--coverage -fprofile-update=atomic -fprofile-info-section=gcov_info -fprofile-abs-path
            "-fprofile-exclude-files=/mmgr/;/embedded_types/")
        PLATFORM_LINUX_PROGRAM+=("$PLATFORM_TOP/posix/linux/linux_gcc_gcov.c")
        PLATFORM_LINUX_LINK+=(-lgcov)
    fi
    PLATFORM_LINUX_WORDS+=("${PLATFORM_COVERAGE_WORDS[@]}")
fi
# The same words for the host compiler that nvcc runs, each one passed to it through -Xcompiler. An nvcc line that
# compiles host code takes them, and its atomics and its math call into no library. The program nvcc runs the host
# compiler through sh, which ends a command at a semicolon. A word that holds one goes between single quotes, which sh
# takes off
PLATFORM_LINUX_NVCC_WORDS=()
for platform_word in "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}"; do
    case "$platform_word" in
    *\;*) PLATFORM_LINUX_NVCC_WORDS+=(-Xcompiler "'$platform_word'") ;;
    *) PLATFORM_LINUX_NVCC_WORDS+=(-Xcompiler "$platform_word") ;;
    esac
done
unset platform_word

# A caller that sets PLATFORM_WINDOWS_BARE=1 before it sources this file builds programs of Windows with no C runtime. The
# check that cl puts on the frame of a function calls into the runtime. Every nvcc line thus takes the word that leaves it
# out, and no frame of such a program has that check. A program of Linux has none either.
#
# A word with a slash at its start would become a path in the shell of MSYS. PLATFORM_WINDOWS_LINK links such a
# program. The kernel, the shell and the sockets of the system stay, and no default library does.
#
# The entry, the thread storage and the string shim come from PLATFORM_WINDOWS_PROGRAM. Clang compiles them, since cl has no
# words for them (exact_types_bare_built of exact_types.sh). No constructor of C++ runs in such a program, and the link
# refuses an object that has one
PLATFORM_WINDOWS_PROGRAM=()
PLATFORM_WINDOWS_LINK=()
case "${PLATFORM_WINDOWS_BARE:-0}:$(uname -s)" in
1:MINGW* | 1:MSYS* | 1:CYGWIN*)
    PLATFORM_LINUX_NVCC_WORDS+=(-Xcompiler -GS-)
    PLATFORM_WINDOWS_PROGRAM=("$PLATFORM_EXPORT/platform/windows/windows_runtime.c"
        "$PLATFORM_DEPS/mmgr/src/config/mmgr_string_shim.c")
    PLATFORM_WINDOWS_LINK=(-Xlinker -NODEFAULTLIB -lkernel32 -luser32 -ladvapi32 -lshell32 -lws2_32 -lole32 -luuid -lsecur32
        -lcrypt32)
    ;;
*) ;;
esac

# the run of the qry writer: its shared memory, its file and its clock
PLATFORM_QRY_RUN=("$PLATFORM_TOP/windows/windows_qry_run.c" "$PLATFORM_TOP/posix/posix_qry_run.c")

# the programs that a program starts and holds: their pipes, their jobs or groups, their ends and their processor time
PLATFORM_PROGRAMS=("$PLATFORM_EXPORT/platform/windows/platform_windows_programs.c" "$PLATFORM_EXPORT/platform/posix/platform_posix_programs.c"
    "$PLATFORM_EXPORT/platform/posix/linux/platform_linux_programs.c" "$PLATFORM_EXPORT/platform/posix/macos/platform_macos_programs.c")

# The mount of a tree as a folder, read only (platform_mount.h). Linux serves it through FUSE, and the others refuse
# it. It holds the programs, since Linux starts fusermount3 to mount the folder
PLATFORM_MOUNT=("$PLATFORM_TOP/windows/windows_mount.c" "$PLATFORM_TOP/posix/linux/linux_mount.c"
    "$PLATFORM_TOP/posix/macos/macos_mount.c" "${PLATFORM_PROGRAMS[@]}")
