# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py fparith: the Lean theory of includes/base/fparith, built, and its model compared with the C.

    harness.py fparith prove    theory/fparith built with lake, with no proof open and no axiom of its own.

    harness.py fparith match    fparith_values.c and the Lean model on the same inputs, compared line by line. It takes
                                each toolchain of harness.py verify whose programs run on this host.

    harness.py fparith rows     the rows of the tables of fparith_types.h, written for the theory.

    harness.py fparith lines    the lines of the Lean model in a file, for a host with no Lean.

Each function has a Lean definition of the same steps. The theorems hold each one to the rule of IEEE Std 1076,
fixed_generic_pkg, or to the exact number with one round. The match compiles
utils/test/includes/base/fparith/prove/fparith_values.c with the sources of fparith at each level of optimization, and
for clang from its LLVM IR too. The PowerPC rows run under the emulator of QEMU, one for each byte order. The theory needs
no package, and the build of it takes seconds."""

import concurrent.futures
import glob
import os
import platform
import re
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402
from utils.tools import toolchain_where  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness_arith  # noqa: E402
import harness_unity  # noqa: E402
import harness_verify  # noqa: E402

ROOT = findroot.root()
# the repository that has the theory: this one, or the dep that has it
OWNER = next((top for top in [ROOT, *sorted(glob.glob(os.path.join(ROOT, "deps", "*")))]
              if os.path.isdir(os.path.join(top, "theory", "fparith"))), ROOT)
THEORY = os.path.join(OWNER, "theory", "fparith")
SOURCES = [os.path.join(OWNER, "utils", "test", "includes", "base", "fparith", "prove", "fparith_values.c"),
           os.path.join(OWNER, "includes", "base", "fparith", "fparith.c"),
           os.path.join(OWNER, "includes", "base", "fparith", "fparith_exact.c"),
           os.path.join(OWNER, "includes", "base", "arith", "arith.c")]
TYPES = os.path.join(OWNER, "includes", "base", "fparith", "fparith_types.h")
ROWS = os.path.join(THEORY, "Fparith", "Rows.lean")
OUT = os.path.join(ROOT, "build", "fparith")
# a theorem rests on these alone, the axioms of Lean itself
LEAN_AXIOMS = {"propext", "Classical.choice", "Quot.sound"}


def open_proofs():
    """Each line of the theory with a word of harness_arith.OPEN_WORDS outside a comment, as path:line."""
    places = []
    for path in sorted(glob.glob(os.path.join(THEORY, "**", "*.lean"), recursive=True)):
        if os.sep + ".lake" + os.sep in path:
            continue
        with open(path, encoding="utf-8") as handle:
            for number, line in enumerate(handle, start=1):
                if harness_arith.OPEN_WORDS.search(line.split("--", 1)[0]):
                    places.append("%s:%d" % (os.path.relpath(path, ROOT).replace("\\", "/"), number))
    return places


def foreign_axioms():
    """Each theorem that rests on an axiom which is not one of LEAN_AXIOMS, or None where Lean did not list them."""
    names = []
    for path in sorted(glob.glob(os.path.join(THEORY, "Fparith", "*.lean"))):
        with open(path, encoding="utf-8") as handle:
            names += re.findall(r"^theorem (\S+)", handle.read(), re.M)
    os.makedirs(OUT, exist_ok=True)
    asked = os.path.join(OUT, "Axioms.lean")
    with open(asked, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("import Fparith\n" + "".join("#print axioms Fparith.%s\n" % name for name in names))
    listed = subprocess.run(["lake", "env", "lean", asked], cwd=THEORY, capture_output=True, text=True, encoding="utf-8",
                            check=False)
    if listed.returncode != 0:
        print(listed.stdout[-2000:] + listed.stderr[-2000:])
        return None
    rows = re.findall(r"'(\S+)' depends on axioms: \[([^\]]*)\]", listed.stdout)
    return ["%s: %s" % (name, words) for name, words in rows
            if set(re.split(r",\s*", words.strip())) - LEAN_AXIOMS]


def rows_text():
    """Fparith/Rows.lean: the two tables of fparith_types.h as the rows that the theory proves."""
    with open(TYPES, encoding="utf-8") as handle:
        source = handle.read()

    def rows(table):
        body = source.split("#define %s(row_)" % table, 1)[1].split("\n\n", 1)[0]
        return [re.split(r",\s*", row) for row in re.findall(r"row_\(([^)]+)\)", body)]
    lines = ["/-! The rows of the two tables of fparith_types.h, written by harness.py fparith rows. -/", "",
             "namespace Fparith", "", "structure FormRow where", "  name : String", "  whole : Nat", "  part : Nat",
             "  bits : Nat", "  common : Bool", "", "structure ProductRow where", "  one : String", "  other : String",
             "  product : String", "", "def formRows : List FormRow := ["]
    lines += [",\n".join('  ⟨"%s", %s, %s, %s, %s⟩' % (*row[:4], "true" if row[4] == "1" else "false")
                         for row in rows("FPARITH_FORMS")) + "]"]
    lines += ["", "def productRows : List ProductRow := ["]
    lines += [",\n".join('  ⟨"%s", "%s", "%s"⟩' % tuple(row) for row in rows("FPARITH_PRODUCTS")) + "]"]
    return "\n".join([*lines, "", "end Fparith", ""])


def cmd_rows(a):
    """The rows of the tables of the C, written for the theory."""
    with open(ROWS, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(rows_text())
    return 0


def cmd_prove(a):
    """theory/fparith built, every proof closed, and no axiom but those of Lean itself."""
    with open(ROWS, encoding="utf-8") as handle:
        if handle.read() != rows_text():
            print("fparith prove: the rows of the theory are not those of fparith_types.h; harness.py fparith rows writes them")
            return 1
    built = subprocess.run(["lake", "build", "Fparith"], cwd=THEORY)
    if built.returncode != 0:
        print(f"fparith prove: lake build failed with exit code {built.returncode:#x}")
        return 1
    places = open_proofs()
    for place in places:
        print("fparith prove: a proof is open at %s" % place)
    foreign = foreign_axioms()
    for row in foreign or []:
        print("fparith prove: an axiom that is not of Lean: %s" % row)
    if places or foreign or (foreign is None):
        return 1
    print("fparith prove: every proof is closed")
    return 0


def lean_lines():
    """The lines of the Lean program, or None where it does not build or run."""
    built = subprocess.run(["lake", "build", "fparith_match"], cwd=THEORY)
    if built.returncode != 0:
        print("fparith match: the Lean program did not build")
        return None
    program = os.path.join(THEORY, ".lake", "build", "bin", "fparith_match" + (".exe" if os.name == "nt" else ""))
    told = subprocess.run([program], capture_output=True, text=True, check=False)
    if told.returncode != 0:
        print("fparith match: the Lean program failed:\n%s" % told.stderr[-2000:])
        return None
    return told.stdout.splitlines()


def cmd_lines(a):
    """The lines of the Lean program in the file `a.out`, for a host with no Lean."""
    lines = lean_lines()
    if lines is None:
        return 1
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    with open(a.out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines) + "\n")
    print("fparith lines: %d lines" % len(lines))
    return 0


def builders():
    """Each toolchain of harness.py verify whose programs run on this host: its name, its compiler and the toolchain."""
    found = []
    for chain in harness_verify.toolchains():
        if chain.target:
            continue
        compiler = shutil.which(chain.c)
        if chain.name == "msvc":
            compiler = (toolchain_where.where("msvc", "cl", quiet=True) or compiler) if chain.env else None
        if compiler and (not chain.runners or chain.runner()):
            found.append((chain.name, compiler, chain))
    return found


def commands(name, compiler, chain, folder):
    """The rows of one toolchain: the name of the row, the commands that build it, and its program."""
    words = harness_unity.compile_words(ROOT)
    folders = [words[at + 1] for at, word in enumerate(words) if word == "-I"]
    settings = [word[2:] for word in words if word.startswith("-D")]
    if chain.style == "msvc":
        base = [compiler, "/nologo", "/std:c11", "/Zc:preprocessor", "/W3", "/WX", *chain.extra]
        base += ["/experimental:c11atomics"] if name == "msvc" else []
        base += ["/I" + one for one in folders] + ["/D" + one for one in [*settings, "_CRT_SECURE_NO_WARNINGS"]]
        rows = []
        for level in ("O2", "Od"):
            # cl puts the objects of more than one source in a folder, whose name ends in a separator
            objects = os.path.join(folder, level)
            os.makedirs(objects, exist_ok=True)
            program = os.path.join(folder, level + ".exe")
            rows.append((level, [[*base, "/" + level, *SOURCES, "/Fe" + program, "/Fo" + objects + os.sep]], program))
        return rows
    suffix = ".exe" if os.name == "nt" else ""
    base = [compiler, *chain.extra, *harness_arith.MATCH_FLAGS]
    base += [part for one in folders for part in ("-I", one)] + ["-D" + one for one in settings]
    # the emulator has no loader of its target, and so its programs hold their libraries
    link = ["-static"] if chain.runners else []
    levels = [("O2", ["-O2"]), ("O0", ["-O0"]), ("O3", ["-O3"])]
    if name in ("clang", "gcc") and platform.machine().lower() in ("x86_64", "amd64"):
        levels.append(("O3_avx2", ["-O3", "-mavx2"]))
    rows = []
    for level, extra in levels:
        program = os.path.join(folder, level + suffix)
        rows.append((level, [[*base, *extra, *SOURCES, *link, "-o", program]], program))
    if name == "clang":
        # each source out as LLVM IR, and the program from that IR with no pass run again
        program = os.path.join(folder, "ir" + suffix)
        parts = [os.path.join(folder, os.path.basename(source) + ".bc") for source in SOURCES]
        made = [[*base, "-O2", "-c", "-emit-llvm", "-Xclang", "-emit-llvm-uselists", source, "-o", part]
                for source, part in zip(SOURCES, parts)]
        made.append([compiler, "-O2", "-Xclang", "-disable-llvm-passes", *parts, "-o", program])
        rows.append(("ir", made, program))
    return rows


def row_matched(name, chain, row, lines):
    """One row built, run and compared: whether it has each line of Lean, and what there is to say."""
    level, made, program = row
    for command in made:
        built = subprocess.run(command, capture_output=True, text=True, errors="replace", env=chain.env, check=False)
        if built.returncode != 0:
            return False, "%s %s: it does not build\n%s" % (name, level, (built.stdout + built.stderr)[-3000:])
    emulator = chain.runner() if chain.runners else None
    told = subprocess.run([*([emulator] if emulator else []), program], capture_output=True, text=True, check=False)
    own = told.stdout.splitlines()
    index = harness_arith.first_difference(own, lines)
    if told.returncode == 0 and index is None:
        return True, "%s %s: %d lines, each the same" % (name, level, len(own))
    said = "%s %s: exit code %d, the first difference at line %s" % (name, level, told.returncode, index)
    if index is not None:
        said += "\n  C    %s" % (own[index] if index < len(own) else "<none>")
        said += "\n  Lean %s" % (lines[index] if index < len(lines) else "<none>")
    return False, said


def cmd_match(a):
    """The program of each toolchain and the Lean program on the same inputs, compared line by line."""
    if a.lines:
        with open(a.lines, encoding="utf-8") as handle:
            lines = handle.read().splitlines()
    else:
        lines = lean_lines()
    if not lines:
        return 1
    present = builders()
    absent = sorted(set(a.toolchain or []) - {name for name, _, _ in present})
    for name in absent:
        print("fparith match: %s is not on this host" % name)
    jobs = []
    for name, compiler, chain in present:
        folder = os.path.join(OUT, name)
        os.makedirs(folder, exist_ok=True)
        jobs += [(name, chain, row) for row in commands(name, compiler, chain, folder)]
    failed = len(absent)
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, (os.cpu_count() or 2) // 2)) as pool:
        for passed, said in pool.map(lambda job: row_matched(*job, lines), jobs):
            failed += 0 if passed else 1
            print("fparith match: " + said, flush=True)
    return 1 if failed or not jobs else 0


def register(sub):
    """The fparith group's commands added to harness.py's subparsers."""
    group = sub.add_parser("fparith", help="the Lean theory of includes/base/fparith, built and held to the C")
    fparith = group.add_subparsers(dest="command", required=True)
    p = fparith.add_parser("prove", help="theory/fparith built with lake, with no proof open and no axiom of its own")
    p.set_defaults(fn=cmd_prove)
    p = fparith.add_parser("rows", help="the rows of the tables of fparith_types.h, written for the theory")
    p.set_defaults(fn=cmd_rows)
    p = fparith.add_parser("lines", help="the lines of the Lean model in a file, for a host with no Lean")
    p.add_argument("--out", default=os.path.join(OUT, "lean_lines.txt"))
    p.set_defaults(fn=cmd_lines)
    p = fparith.add_parser("match", help="fparith_values.c by each toolchain and the Lean model, compared line by line")
    p.add_argument("--lines", help="the lines that fparith lines wrote, in place of the Lean program")
    p.add_argument("--toolchain", action="append", help="a toolchain that this host must have, any number of times")
    p.set_defaults(fn=cmd_match)
