# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py consoles: a program of each console, run on its host.

No public machine is a PlayStation or a Switch. The harness links utils/test/consoles/console_program.c with the
files of a console and with MMgr, and the host of the console runs the image. The host answers the calls of the console as the
public documents give them. Thus the run proves that the files agree with the documents, and not that a console does.

Each image runs under many seeds, and a seed is one order of the threads. The image comes from two builds: the direct
compile, and the code that the LLVM IR of each source lowers to. The emulated processor of PlayStation has no AVX, and its
images are for the first x86-64. The verify command compiles each source for the processor of the console itself.

The hosts need unicorn and pyelftools."""

import concurrent.futures
import importlib.util
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOSTS = os.path.join("utils", "test", "consoles")
POSIX = os.path.join("includes", "platform", "posix")
WORDS = ["-std=c11", "-O2", "-g", "-ffreestanding", "-nostdlibinc", "-fno-stack-protector", "-ffunction-sections", "-fdata-sections", "-DMMGR_ENABLE_DMA=0", "-DMMGR_ENABLE_EXTRAM=0",
         "-DMMGR_ALIGN_BYTES=32", "-DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1", "-DMMGR_CARCER_OWNERS=1024u", "-Iincludes", "-I.",
         "-Ideps/mmgr/include", "-Ideps/mmgr/src", "-Ideps/embedded_types/include"]
PLAYSTATION = ("playstation_host.py", ["library_calls.c", os.path.join("playstation", "playstation_calls.c")], ["-march=x86-64"], 42, [[]])
# each console: its target, its host, its own sources, its own words, the code of a good run, and the starts of its runs.
# The system of the Switch takes no code from a program that it started
SYSTEMS = {
    "switch": ("aarch64-none-elf", "switch_host.py",
               [os.path.join("switch", name) for name in ("switch_calls.c", "switch_files.c", "switch_runtime.c", "switch_services.c")],
               ["-D__SWITCH__", "-mcpu=cortex-a57", "-fPIC", "-ftls-model=local-exec"], 42,
               [["--start", start, "--manager", manager] for start in ("loader", "system") for manager in ("short", "long")]),
    "ps4": ("x86_64-scei-ps4", *PLAYSTATION),
    "ps5": ("x86_64-sie-ps5", *PLAYSTATION),
}


def present():
    """whether this machine has what the hosts need"""
    return all(importlib.util.find_spec(name) is not None for name in ("unicorn", "elftools")) and None not in map(shutil.which, ("clang", "ld.lld"))


def ran(command):
    return subprocess.run(command, cwd=ROOT, capture_output=True, text=True, errors="replace", check=False)


def compiled(job):
    """one source into its object, straight or by way of its IR: an empty text, or why it did not compile"""
    source, obj, words, by_ir = job
    if not by_ir:
        made = ran(["clang", *words, "-c", "-o", obj, source])
        return made.stderr if made.returncode else ""
    bitcode = obj + ".bc"
    made = ran(["clang", *words, "-c", "-emit-llvm", "-Xclang", "-emit-llvm-uselists", "-o", bitcode, source])
    target = [word for word in words if word.startswith(("--target=", "-m", "-f", "-O"))]
    if made.returncode == 0:
        made = ran(["clang", *target, "-Wno-unused-command-line-argument", "-c", "-Xclang", "-disable-llvm-passes", "-o", obj, bitcode])
    return made.stderr if made.returncode else ""


def traps(folder, words):
    """The names of libkernel that the files of PlayStation declare, each a trap with its name after it."""
    names = []
    for source in PLAYSTATION[1]:
        with open(os.path.join(ROOT, POSIX, source), encoding="utf-8") as handle:
            names += re.findall(r"^extern [^;(]*?\b(\w+)\(", handle.read(), re.M)
    source = os.path.join(folder, "libkernel.s")
    with open(source, "w", encoding="utf-8", newline="\n") as out:
        out.write(".text\n")
        for name in sorted(set(names)):
            out.write('.globl %s\n%s:\n    movq %%rcx, %%r10\n    syscall\n    ret\n    .asciz "%s"\n' % (name, name, name))
    made = ran(["clang", words[0], "-c", "-o", source[:-2] + ".o", source])
    return made.stderr if made.returncode else ""


def image_made(system, by_ir):
    """the image of a console: its path, or None and why"""
    target, _, sources, own, _, _ = SYSTEMS[system]
    folder = os.path.join(ROOT, "build", "consoles", system + ("-ir" if by_ir else ""))
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    words = ["--target=" + target, *WORDS, *own]
    listed = [os.path.join(POSIX, name) for name in ("console_calls.c", "posix_kernel_shared.c", *sources)]
    jobs = [(source, os.path.join(folder, os.path.basename(source)[:-2] + ".o"), [*words, "-Wall", "-Werror"], by_ir) for source in listed]
    jobs.append((os.path.join(HOSTS, "console_program.c"), os.path.join(folder, "console_program.o"), words, by_ir))
    mmgr = sorted(os.path.join(at, name) for at, _, names in os.walk(os.path.join(ROOT, "deps", "mmgr", "src")) for name in names if name.endswith(".c"))
    jobs += [(source, os.path.join(folder, "mmgr_%d.o" % number), [*words, "-w"], by_ir) for number, source in enumerate(mmgr)]
    with concurrent.futures.ThreadPoolExecutor(max(1, (os.cpu_count() or 2) // 2)) as pool:
        wrong = [why for why in pool.map(compiled, jobs) if why]
    if system != "switch":
        wrong += [why for why in [traps(folder, words)] if why]
    if wrong:
        return None, wrong[0]
    image = os.path.join(folder, "image.elf")
    objects = sorted(os.path.join(folder, name) for name in os.listdir(folder) if name.endswith(".o"))
    script = ["-pie", "--no-dynamic-linker", "-z", "text", "-T", os.path.join(POSIX, "switch", "switch.ld")] if system == "switch" else ["-m", "elf_x86_64", "-static", "-e", "main"]
    linked = ran([shutil.which("ld.lld"), *script, "--gc-sections", "-o", image, *objects])
    return (image, "") if linked.returncode == 0 else (None, linked.stderr)


def image_ran(system, image, start, seed):
    """one run of an image: None where it is good, or what it said"""
    done = ran([sys.executable, os.path.join(HOSTS, SYSTEMS[system][1]), image, "--seed", str(seed), *start])
    good = 0 if "system" in start else SYSTEMS[system][4]
    bad = [line for line in done.stdout.splitlines() if not line.startswith("ok ")] + done.stderr.splitlines()[-3:]
    if done.returncode == good and not bad and "ok   the end" in done.stdout.splitlines()[-1]:
        return None
    return "%s seed %d: code %d\n%s" % (" ".join(start), seed, done.returncode, "\n".join("      " + line[:200] for line in bad[:6]))


def judged(system, by_ir, seeds, jobs):
    """every run of one image: whether all are good, and a line that says it"""
    image, why = image_made(system, by_ir)
    if image is None:
        return False, "the image did not build\n" + "\n".join("      " + line[:200] for line in why.splitlines()[:8])
    runs = [(start, seed) for start in SYSTEMS[system][5] for seed in range(1, seeds + 1)]
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        bad = [said for said in pool.map(lambda run: image_ran(system, image, *run), runs) if said]
    return not bad, "%d of %d runs good%s" % (len(runs) - len(bad), len(runs), "".join("\n    " + said for said in bad[:3]))


def consoles(systems, seeds, jobs):
    if not present():
        print("consoles: the hosts need unicorn, pyelftools, clang and ld.lld")
        return 1
    failed = 0
    for system in systems or sorted(SYSTEMS):
        for by_ir in (False, True):
            good, said = judged(system, by_ir, seeds, jobs)
            failed += not good
            print("  %-7s %-9s %s  %s" % (system, "ir run" if by_ir else "behavior", "ok" if good else "FAILED", said), flush=True)
    return 1 if failed else 0


def register(sub):
    """The consoles command added to harness.py's subparsers"""
    p = sub.add_parser("consoles", help="a program of each console, run on its host")
    p.add_argument("--system", action="append", choices=sorted(SYSTEMS), help="a console of the run, and each one where none is named")
    p.add_argument("--seeds", type=int, default=10, help="the orders of the threads that each start runs under")
    p.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2), help="the runs at once")
    p.set_defaults(fn=lambda a: consoles(a.system, a.seeds, a.jobs))
