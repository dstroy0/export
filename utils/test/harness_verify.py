# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py verify: each module built by every toolchain on this host, its behavior and its lowering compared.

A module is one source under includes. Each module goes through these parts, for each toolchain that this host has:

  behavior   each Unity suite of the folder of the module, linked with the module that the toolchain compiled, and run.
             The module goes ahead of the library of the suites, which comes from clang, and takes the place of the one
             there. The cases judge each build alike. A module whose folder has no suite has no behavior part

  ir         each clang: the source emitted as LLVM IR and lowered from it. The instructions of each function must be
             those of the direct compile. The suites then run on the module of the host that came from the IR

  gimple     gcc only: the optimized GIMPLE of the source, kept beside the disassembly

  disasm     each object disassembled with llvm-objdump: a listing for each function, and its count of instructions

  ghidra     each object analyzed and decompiled by Ghidra headless, in WSL on Windows: a .c for each function

The rows gcc-ppc64le and gcc-ppc64 build for PowerPC with the cross compilers of GNU, one row for each byte order. Such a
row is there where a Linux host has the compilers and the emulator of QEMU. These rows have no behavior part, as the
library of the suites is for the processor of the host.

The rows clang-android, clang-android-x86, clang-ps4, clang-ps5 and clang-switch build for a phone or a console, with no
header of its system. Each has the ir part, as clang has. A run with a module of includes/platform/posix has the behavior
of each console too. The host of the console gives it, and harness_consoles.py has the hosts. --system names the rows of a run, any number of times.

A run is one folder, build/verify-<stamp>/<module>/<toolchain>/. The functions.tsv of a module holds the count of
instructions of each function under every toolchain, with the count of Ghidra beside it. A function that one toolchain
lowers in its own way reads off that table.

A source that a toolchain does not compile fails the run. The objects of gcc on Windows are for another C library than
the one of the suites. Thus gcc has no behavior part there."""

import concurrent.futures
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402
from utils.tools import toolchain_where  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness_cli  # noqa: E402
import harness_consoles  # noqa: E402
import harness_unity  # noqa: E402

ROOT = findroot.root()
WINDOWS = os.name == "nt"
# the groups that --tag names, each the folders of its sources
TAGS = {one: ("includes/" + one,) for one in ("base", "codecs", "formats", "graphics", "network", "platform", "program", "text")}
# The sources that a toolchain does not take, by the name of the toolchain, each with the reason. The run leaves them out
NOT_TAKEN = {
    "gcc": {} if not WINDOWS else {
        "includes/platform/windows/platform_windows_programs.c": "its headers of Windows have no pseudo console",
        "includes/platform/windows/windows_processes.c": "its headers of Windows have no PROCESS_MEMORY_COUNTERS_EX2"},
    "msvc": {"includes/platform/windows/windows_runtime.c": "it has no assembly in a C source"},
    "clang-cl": {"includes/platform/windows/windows_runtime.c": "it reads assembly in the form of Intel"},
}
# The phones and the consoles: the row of each, its target and the words of its own. A name of a unit of x86-64 or of
# AArch64 in a source keeps it from the rows of the other processor
SYSTEMS = (("clang-android", "aarch64-linux-android30", ()), ("clang-android-x86", "x86_64-linux-android30", ()),
           ("clang-ps4", "x86_64-scei-ps4", ()), ("clang-ps5", "x86_64-sie-ps5", ()),
           ("clang-switch", "aarch64-none-elf", ("-D__SWITCH__", "-mcpu=cortex-a57", "-fPIC", "-ftls-model=local-exec")))
UNITS = {"aarch64": ("_avx2.c", "_avx512.c"), "x86_64": ("_neon.c", "_sve.c")}
# the words of the vector unit of a source, for the compilers of GNU and for those of MSVC
VECTOR_WORDS = {"arm_avx2.c": {"gnu": ["-mavx2"], "msvc": ["/arch:AVX2"]}}
# The modules that a toolchain compiles and whose suites it does not link, by its name. A weak name of cl has another form
# than one of clang, and the library then gives its own module beside this one
NOT_LINKED = {"msvc": ("includes/platform/platform_process.c",)}
# the modules that take the place of the C runtime, which the suites of Windows keep (windows_runtime.sh runs them)
NO_BEHAVIOR = ("includes/platform/windows/windows_runtime.c",)
GHIDRA_SCRIPT = os.path.join("deps", "mmgr", "test", "verify", "DecompileAll.java")
GHIDRA_WSL = "/mnt/orior_test/tools/ghidra"
# the copies of Ghidra that run at once, each a Java machine with a heap of its own
GHIDRA_JOBS = 4
# the orders of the threads that the program of a console runs under, from each of its starts
CONSOLE_SEEDS = 4


def ran(command, env=None, cwd=ROOT, limit=600):
    """a command run whole, with its output as text. A command past its limit has the exit code 124"""
    try:
        return subprocess.run([str(word) for word in command], cwd=cwd, capture_output=True, text=True, errors="replace",
                              env=env, timeout=limit, check=False)
    except subprocess.TimeoutExpired:
        return subprocess.CompletedProcess(command, 124, "", "stopped after %d s" % limit)


class Toolchain:
    """one compiler: how it takes a source, and whether its objects link with the library of the suites"""

    def __init__(self, name, c, cxx, style, links, extra=(), runners=()):
        self.name = name
        self.extra = extra
        self.runners = runners
        self.c = c
        self.cxx = cxx
        self.style = style
        self.links = links
        self.env = None
        # the target of a row for another system, and whether the row has the ir part
        self.target = next((word[len("--target="):] for word in extra if word.startswith("--target=")), "")
        self.lowers = style == "gnu" and name.startswith("clang")

    def left_out(self, path):
        """why this toolchain does not take the module at `path`, or an empty text where it takes it"""
        own = self.target or {"amd64": "x86_64", "arm64": "aarch64"}.get(platform.machine().lower(), platform.machine())
        if path.endswith(UNITS.get(own.split("-")[0], ())):
            return "it is for a unit of another processor"
        return NOT_TAKEN.get(self.name, {}).get(path, "")

    def present(self):
        if None in (shutil.which(self.c), shutil.which(self.cxx)) or (self.style == "msvc" and self.env is None):
            return False
        return not self.runners or self.runner() is not None

    def runner(self):
        """the emulator that runs the programs of another processor, or None where the host has none of its names"""
        return next((found for found in map(shutil.which, self.runners) if found), None)

    def compile(self, words, source, out, extra=()):
        """`source` compiled into `out` with the words of the compile database, less the words of clang alone"""
        cxx = "-xc++" in words
        extra = [*extra, *VECTOR_WORDS.get(os.path.basename(source), {}).get(self.style, [])]
        standard = next(word for word in words if word.startswith("-std="))[len("-std="):]
        folders = [word[2:] for word in words if word.startswith("-I") and len(word) > 2]
        folders += [words[at + 1] for at, word in enumerate(words) if word in ("-I", "-isystem")]
        settings = [word[2:] for word in words if word.startswith("-D")]
        if self.style == "msvc":
            # The sources of C++17 name the members of a record in its initializer, and cl takes that from C++20 on
            standard = "c++20" if standard == "c++17" and self.name == "msvc" else standard
            command = [self.cxx if cxx else self.c, "/nologo", "/c", "/O2", "/Z7", "/w", "/Zc:preprocessor",
                       "/std:" + standard, "/TP" if cxx else "/Tc" + source]
            command += [] if cxx or self.name == "clang-cl" else ["/experimental:c11atomics"]
            command += ["/Zc:__cplusplus", "/EHsc", source] if cxx else []
            command += ["/I" + path for path in folders] + ["/D" + one for one in settings]
            command += list(extra) + ["/Fo" + out]
        else:
            command = [self.cxx if cxx else self.c, "-c", "-x", "c++" if cxx else "c", "-std=" + standard, "-O2", "-g", "-w", *self.extra]
            command += ["-I" + path for path in folders] + ["-D" + one for one in settings]
            command += list(extra) + ["-o", out, source]
        return ran(command, self.env)


def msvc_env():
    """the environment that vcvars64 sets, read once. cl needs it for its headers. None where the host has no MSVC"""
    cl = toolchain_where.where("msvc", "cl", quiet=True) if WINDOWS else None
    if not cl:
        return None
    # cl is VC/Tools/MSVC/<version>/bin/Hostx64/x64/cl.exe, and the script is VC/Auxiliary/Build/vcvars64.bat
    top = cl
    for _ in range(8):
        top = os.path.dirname(top)
    script = os.path.join(top, "VC", "Auxiliary", "Build", "vcvars64.bat")
    if not os.path.isfile(script):
        return None
    said = subprocess.run('cmd /c ""%s" >nul && set"' % script, capture_output=True, text=True, shell=True, check=False)
    env = dict(line.split("=", 1) for line in said.stdout.splitlines() if "=" in line)
    return env or None


def toolchains():
    """Every toolchain that the harness knows. The ones of MSVC have the environment of vcvars64."""

    # A program of Linux has no C library. Each object for it compiles with the words that say so
    alone = [] if WINDOWS or sys.platform == "darwin" else ["-fno-math-errno", "-fno-stack-protector"]
    if alone and os.uname().machine == "aarch64":
        alone.append("-mno-outline-atomics")
    chains = [Toolchain("clang", "clang", "clang++", "gnu", True, alone), Toolchain("gcc", "gcc", "g++", "gnu", not WINDOWS, alone)]
    if sys.platform == "linux":
        # The first ABI of ELF names the descriptor of a function and not its code. A section for each function gives the
        # disassembly its name
        chains += [Toolchain("gcc-ppc64le", "powerpc64le-linux-gnu-gcc", "powerpc64le-linux-gnu-g++", "gnu", False,
                             runners=("qemu-ppc64le", "qemu-ppc64le-static")),
                   Toolchain("gcc-ppc64", "powerpc64-linux-gnu-gcc", "powerpc64-linux-gnu-g++", "gnu", False,
                             ("-ffunction-sections",), ("qemu-ppc64", "qemu-ppc64-static"))]
    chains += [Toolchain(name, "clang", "clang++", "gnu", False, ["--target=" + target, "-ffreestanding", "-nostdlibinc", *words])
               for name, target, words in SYSTEMS]
    if WINDOWS:
        chains += [Toolchain("clang-cl", "clang-cl", "clang-cl", "msvc", True), Toolchain("msvc", "cl", "cl", "msvc", True)]
        env = msvc_env()
        for chain in chains:
            chain.env = env if chain.style == "msvc" else None
    return chains


def entries(run_root):
    """the compile database of a scanner, each source by its path from the top of the tree"""
    out = os.path.join(run_root, "compile_commands.json")
    made = ran([sys.executable, "-I", os.path.join("utils", "maint", "engine", "clangd_database.py"),
                "--under", "includes", "--no-headers", "--out", out])
    if made.returncode != 0:
        raise SystemExit("verify: the compile database did not build\n" + made.stdout + made.stderr)
    with open(out, encoding="utf-8") as listed:
        rows = json.load(listed)
    return {os.path.relpath(row["file"], ROOT).replace("\\", "/"): row["arguments"] for row in rows}


def modules_chosen(every, names, tags):
    """the paths of the modules that --module and --tag name, and every one where neither does"""
    chosen = set()
    for name in names or []:
        found = [path for path in every if path == name or os.path.splitext(os.path.basename(path))[0] == name]
        if not found:
            raise SystemExit("verify: no module %s" % name)
        chosen.update(found)
    for tag in tags or []:
        if tag not in TAGS:
            raise SystemExit("verify: no tag %s; the tags are %s" % (tag, ", ".join(sorted(TAGS))))
        chosen.update(path for path in every if path.startswith(tuple(folder + "/" for folder in TAGS[tag])))
    return sorted(chosen or every)


def disassembled(objdump, obj):
    """the instructions of each function, with each address and each symbol taken out"""
    functions = {}
    name = None
    for line in ran([objdump, "-d", "--no-show-raw-insn", "--no-leading-addr", obj]).stdout.splitlines():
        head = re.match(r"^\s*(?:[0-9a-f]+\s+)?<([^>]+)>:\s*$", line)
        if head:
            name = head.group(1)
            functions[name] = []
        elif name and line.startswith((" ", "\t")) and line.strip():
            functions[name].append(re.sub(r"\s+", " ", re.sub(r"\b0x[0-9a-f]+\b|<[^>]*>", "#", line.strip())))
    return functions


def ghidra_command():
    """the words that start analyzeHeadless, or None where this host does not have it"""
    if not WINDOWS:
        found = shutil.which("analyzeHeadless")
        return [found] if found else None
    found = ran(["wsl.exe", "-e", "find", GHIDRA_WSL + "/", "-maxdepth", "4", "-name", "analyzeHeadless"]).stdout.split()
    return ["wsl.exe", "-e", found[0]] if found else None


def ghidra_decompiled(command, obj, out):
    """every function of `obj` decompiled into `out`: whether it did, and the count of instructions of each function"""
    def there(path):
        path = os.path.abspath(path).replace("\\", "/")
        return "/mnt/%s%s" % (path[0].lower(), path[2:]) if WINDOWS else path
    os.makedirs(os.path.join(out, "project"), exist_ok=True)
    script = os.path.join(ROOT, GHIDRA_SCRIPT)
    ran([*command, there(os.path.join(out, "project")), "verify", "-import", there(obj), "-scriptPath",
         there(os.path.dirname(script)), "-postScript", os.path.basename(script), there(out), "-deleteProject"], limit=1800)
    table = os.path.join(out, "functions.tsv")
    if not os.path.isfile(table):
        return False, {}
    with open(table, encoding="utf-8") as rows:
        cells = [row.rstrip("\n").split("\t") for row in list(rows)[1:]]
    return True, {row[0]: int(row[3]) for row in cells if len(row) >= 4}


def object_read(command, compiled, obj):
    """ghidra_decompiled for `obj` after the compile that gives it, or no reading where it did not compile"""
    if compiled.result()[0] is None:
        return False, {}
    return ghidra_decompiled(command, obj, os.path.join(os.path.dirname(obj), "ghidra"))


class Suites:
    """the library of the suites and the suites of each folder of modules, which each behavior part takes"""

    def __init__(self, folders):
        self.target, self.suffix, self.libraries = harness_unity.host_target()
        self.library = harness_cli.suite_library_built(self.target, dict(os.environ))
        self.unity = harness_unity.unity_folder(ROOT)
        self.folders = {}
        self.sources = {}
        self.included = {}
        for folder in harness_unity.suite_dirs(ROOT, [], (harness_unity.SUITES_FOUND,)):
            tested = os.path.relpath(os.path.dirname(folder), os.path.join(ROOT, "utils", "test")).replace("\\", "/")
            if tested in folders:
                self.sources[folder] = harness_unity.generate_runner(ROOT, folder, self.unity)
                self.folders.setdefault(tested, []).append(folder)
                with open(os.path.join(folder, os.path.basename(folder) + ".c"), encoding="utf-8") as suite:
                    self.included[folder] = {"includes/" + one for one in re.findall(r'^#include "([^"]+\.c)"', suite.read(), re.M)}

    def of(self, path):
        """The folders of the suites that test the folder of the module at `path`. A suite that includes a source of that
        folder has the names of the module already, and it takes no second one"""
        folder = os.path.dirname(path)
        if path in NO_BEHAVIOR:
            return []
        return [suite for suite in self.folders.get(folder, [])
                if not any(os.path.dirname(one) == folder for one in self.included[suite])]

    def room(self, run_root, folder):
        """The folder that a program runs in, two under the top of the tree, since a suite names the files of its
        repository from there. Each program has one of its own, as two that run at once can write files of one name"""
        name = "verify_unit_" + hashlib.sha1(os.path.relpath(folder, run_root).encode()).hexdigest()[:12]
        room = os.path.join(ROOT, "build", name)
        os.makedirs(room, exist_ok=True)
        return room

    def linked(self, suite, obj, folder, name):
        """the suite linked with the module in `obj` ahead of the library: the program, or None and why"""
        program = os.path.join(folder, name + self.suffix)
        # harness_unity compiles the suite, its runner and Unity with each word of a suite, and links them with what the
        # library's place holds. An archive gives no member whose names an object ahead of it has
        libraries = [self.library, *self.libraries]
        built, why = harness_unity.suite_built(ROOT, suite, self.unity, obj, self.target, self.suffix, libraries, folder,
                                               harness_unity.plain_words(ROOT), source=self.sources[suite])
        if built is None:
            return None, "\n".join("      " + line[:220] for line in why.splitlines() if re.search(r"error|undefined|duplicate", line))
        os.replace(built, program)
        return program, ""

    def cleared(self):
        """the rooms of a run deleted, which hold the files of the suites alone"""
        for name in os.listdir(os.path.join(ROOT, "build")):
            if name.startswith("verify_unit_"):
                shutil.rmtree(os.path.join(ROOT, "build", name), ignore_errors=True)

    def judged(self, program, folder):
        """the program run: whether each case passed, and its last count"""
        played = ran([program], harness_unity.suite_env(), folder, harness_unity.SUITE_LIMIT_S)
        count = harness_unity.RESULT.search(played.stdout)
        said = "%s tests, %s failures, %s ignored" % count.groups() if count else "no count, exit %d" % played.returncode
        return played.returncode == 0 and count is not None, said


def first_lines(tool, count=4):
    lines = [line for line in (tool.stdout + tool.stderr).splitlines() if re.search(r"error|undefined|fatal", line)]
    return "\n".join("      " + line[:220] for line in lines[:count])


def object_of(run_root, chain, path):
    """the object that module_compiled gives for the module at `path`"""
    return os.path.join(run_root, stem_of(path), chain.name, "module.obj" if chain.style == "msvc" else "module.o")


def stem_of(path):
    return re.sub(r"[^A-Za-z0-9_.]", "_", path)


def module_compiled(run_root, chain, path, words, objdump):
    """one source through one toolchain: its object and its listing. None and why where it does not compile"""
    folder = os.path.join(run_root, stem_of(path), chain.name)
    os.makedirs(folder, exist_ok=True)
    obj = object_of(run_root, chain, path)
    source = os.path.join(ROOT, path)
    extra = []
    if chain.name.startswith("gcc"):
        os.makedirs(os.path.join(folder, "gimple"), exist_ok=True)
        extra = ["-fdump-tree-optimized", "-dumpdir", os.path.join(folder, "gimple") + os.sep]
    built = chain.compile(words, source, obj, extra)
    if built.returncode != 0:
        return None, first_lines(built) or "      exit %d" % built.returncode
    listing = disassembled(objdump, obj)
    with open(os.path.join(folder, "module.dis"), "w", encoding="utf-8", newline="\n") as out:
        for function, lines in sorted(listing.items()):
            out.write("%s:\n%s\n\n" % (function, "\n".join("    " + line for line in lines)))
    return listing, ""


def lowered(chain, words, source, folder, name):
    """`source` emitted as LLVM IR and lowered with no pass run again: the object, or None and why"""
    bitcode = os.path.join(folder, name + ".bc")
    obj = os.path.join(folder, name + "_ir.o")
    # The IR goes out as bitcode, since clang can write a text of it that it does not read back. The bitcode keeps the lists
    # of uses, as the code generator breaks ties by them. The IR is what the optimizer gave. A second run of the passes
    # would make another program than the direct compile
    emitted = chain.compile(words, source, bitcode, ["-emit-llvm", "-Xclang", "-emit-llvm-uselists"])
    if emitted.returncode != 0:
        return None, first_lines(emitted)
    made = ran([chain.c, "-c", "-O2", "-g", "-w", *chain.extra, "-Xclang", "-disable-llvm-passes", bitcode, "-o", obj])
    return (obj, "") if made.returncode == 0 else (None, first_lines(made))


def behavior(run_root, suites, path, objects):
    """each suite of the module at `path`, run on the module of each toolchain and on the lowering of clang. `objects` has
    the object of each, by the name of the toolchain and of the part. It gives the lines that tell it, and the failures"""
    lines = []
    failures = []
    for (name, part), obj in objects.items():
        for suite in suites.of(path):
            # each program has a folder of its own, as two suites can write files of one name
            folder = os.path.join(run_root, stem_of(path), name, part.replace(" ", "_"), os.path.basename(suite))
            os.makedirs(folder, exist_ok=True)
            program, why = suites.linked(suite, obj, folder, "suite") if obj else (None, "")
            passed, said = suites.judged(program, suites.room(run_root, folder)) if program else (False, "it does not build\n" + why)
            lines.append("  %-17s %-9s %s  %s: %s" % (name, part, "ok" if passed else "FAILED", os.path.basename(suite), said))
            if not passed:
                failures.append("%s %s: %s of %s, %s" % (path, name, part, os.path.basename(suite), said.split("\n")[0]))
    return lines, failures


def verify(names, tags, systems, use_ghidra, jobs):
    began = time.monotonic()
    objdump = toolchain_where.where("llvm", "llvm-objdump", quiet=True) or shutil.which("llvm-objdump")
    if objdump is None:
        print("verify: llvm-objdump is not found, and each part reads its listings")
        return 1
    known = [chain for chain in toolchains() if not systems or chain.name in systems]
    unknown = set(systems or []) - {chain.name for chain in known}
    if unknown:
        raise SystemExit("verify: no system %s; the systems are %s" % (", ".join(sorted(unknown)),
                                                                      ", ".join(chain.name for chain in toolchains())))
    chains = [chain for chain in known if chain.present()]
    absent = [chain.name for chain in known if not chain.present()]
    run_root = os.path.join(ROOT, "build", "verify-" + time.strftime("%Y%m%d-%H%M%S"))
    os.makedirs(run_root, exist_ok=True)
    every = entries(run_root)
    modules = modules_chosen(every, names, tags)
    ghidra = ghidra_command() if use_ghidra else None
    print("verify: %d modules, toolchains %s%s%s" % (len(modules), ", ".join(chain.name for chain in chains),
                                                    (", absent " + ", ".join(absent)) if absent else "",
                                                    ", no Ghidra on this host" if use_ghidra and ghidra is None else ""))
    failures = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool, \
            concurrent.futures.ThreadPoolExecutor(max_workers=GHIDRA_JOBS) as readers, \
            concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as players:
        built = {(path, chain.name): pool.submit(module_compiled, run_root, chain, path, every[path], objdump)
                 for path in modules for chain in chains if not chain.left_out(path)}
        clang = next((chain for chain in chains if chain.name == "clang"), None)
        from_ir = {(path, chain.name): pool.submit(lowered, chain, every[path], os.path.join(ROOT, path),
                                                   os.path.join(run_root, stem_of(path)), chain.name)
                   for path in modules for chain in chains if chain.lowers and (path, chain.name) in built}
        read = {(path, chain.name): readers.submit(object_read, ghidra, built[(path, chain.name)],
                                                   object_of(run_root, chain, path))
                for path in modules for chain in chains if ghidra and (path, chain.name) in built}
        # a run of the rows of other systems alone has nothing for the suites of this host
        linked = any(chain.links for chain in chains)
        suites = Suites({os.path.dirname(path) for path in modules}) if linked else None
        if linked and suites.library is None:
            print("verify: the library of the suites did not build, and no behavior runs")
            failures.append("the library of the suites did not build")
            suites = None

        def module_played(path):
            """the behavior of the module at `path`, once each of its objects is there"""
            objects = {(chain.name, "behavior"): object_of(run_root, chain, path) if built[(path, chain.name)].result()[0] is not None
                       else None for chain in chains if chain.links and (path, chain.name) in built and
                       path not in NOT_LINKED.get(chain.name, ())}
            if clang is not None:
                objects[("clang", "ir run")] = from_ir[(path, "clang")].result()[0]
            return behavior(run_root, suites, path, objects)

        # The players wait for the compiles of the pool, and thus they are a pool of their own
        played = {path: players.submit(module_played, path) for path in modules if suites is not None and suites.of(path)}
        for path in modules:
            print("== %s" % path)
            counts = {}
            for chain in chains:
                if (path, chain.name) not in built:
                    print("  %-17s compile   left out: %s" % (chain.name, chain.left_out(path)))
                    continue
                listing, why = built[(path, chain.name)].result()
                if listing is None:
                    print("  %-17s compile   FAILED\n%s" % (chain.name, why))
                    failures.append("%s %s: it does not compile" % (path, chain.name))
                    continue
                for function, lines in listing.items():
                    counts.setdefault(function, {})[chain.name] = len(lines)
                if ghidra:
                    done, summary = read[(path, chain.name)].result()
                    if not done:
                        failures.append("%s %s: Ghidra did not decompile it" % (path, chain.name))
                    for function, count in summary.items():
                        counts.setdefault(function, {})[chain.name + ":ghidra"] = count
            for chain in [chain for chain in chains if (path, chain.name) in from_ir]:
                listing = built[(path, chain.name)].result()[0]
                if listing is None:
                    continue
                obj, why = from_ir[(path, chain.name)].result()
                if obj is None:
                    print("  %-17s ir        FAILED, the IR does not lower\n%s" % (chain.name, why))
                    failures.append("%s %s: the IR does not lower" % (path, chain.name))
                    continue
                other = disassembled(objdump, obj)
                apart = sorted(name for name in set(listing) | set(other) if listing.get(name) != other.get(name))
                print("  %-17s ir        %s" % (chain.name, "ok, each function lowers from the IR as the direct compile does" if not apart
                                               else "APART in %d functions: %s" % (len(apart), ", ".join(apart[:6]))))
                if apart:
                    failures.append("%s %s: the IR lowers apart from the direct compile in %s" % (path, chain.name, ", ".join(apart[:6])))
            if path in played:
                lines, failed = played[path].result()
                print("\n".join(lines))
                failures += failed
            columns = sorted({column for row in counts.values() for column in row})
            with open(os.path.join(run_root, stem_of(path), "functions.tsv"), "w", encoding="utf-8", newline="\n") as table:
                table.write("function\t%s\n" % "\t".join(columns))
                for function in sorted(counts):
                    table.write("%s\t%s\n" % (function, "\t".join(str(counts[function].get(one, "")) for one in columns)))
            apart = [row for row in counts.values() if len({row.get(chain.name) for chain in chains}) > 1]
            print("  functions %d, with counts of instructions apart across the toolchains in %d" % (len(counts), len(apart)),
                  flush=True)
    # the behavior of a console is that of its whole program, as its host runs no single module
    hosted = [chain.name for chain in chains if chain.name[len("clang-"):] in harness_consoles.SYSTEMS]
    if hosted and any(path.startswith("includes/platform/posix/") for path in modules):
        print("== the consoles" + ("" if harness_consoles.present() else ": no behavior, as unicorn, pyelftools or ld.lld is not on this host"))
        for name in hosted if harness_consoles.present() else []:
            for by_ir in (False, True):
                part = "ir run" if by_ir else "behavior"
                passed, said = harness_consoles.judged(name[len("clang-"):], by_ir, CONSOLE_SEEDS, jobs)
                print("  %-17s %-9s %s  %s" % (name, part, "ok" if passed else "FAILED", said), flush=True)
                if not passed:
                    failures.append("%s %s: %s" % (name, part, said.split("\n")[0]))
    if suites is not None:
        suites.cleared()
    print("verify: %d modules in %d s, the run in %s" % (len(modules), time.monotonic() - began, os.path.relpath(run_root, ROOT)))
    if failures:
        print("%d failures:" % len(failures))
        for failure in failures:
            print("  " + failure)
    return 1 if failures else 0


def cmd_verify(a):
    return verify(a.module, a.tag, a.system, not a.no_ghidra, a.jobs)


def register(sub):
    """The verify command added to harness.py's subparsers"""
    p = sub.add_parser("verify", help="each module built by every toolchain here: behavior, IR, lowering, disassembly")
    p.add_argument("--module", action="append", help="a module to verify, its path or its name, any number of times")
    p.add_argument("--tag", action="append", help="a tag of modules to verify: %s" % ", ".join(sorted(TAGS)))
    p.add_argument("--system", action="append", help="a toolchain of the run, as clang-switch, and each one where none is named")
    p.add_argument("--no-ghidra", action="store_true", help="leave out Ghidra's decompile")
    p.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2), help="the compiles that run at once")
    p.set_defaults(fn=cmd_verify)
