# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py fparith: the Lean theory of includes/base/fparith, built, and its model compared with the C.

    harness.py fparith prove    theory/fparith built with lake, with no proof open and no axiom of its own.

    harness.py fparith match    fparith_values.c and the Lean model on the same inputs, compared line by line.

Each function of fparith.c has a Lean definition of the same steps. The theorems hold each one to the rule of IEEE Std
1076, fixed_generic_pkg. The match arm compiles utils/test/includes/base/fparith/prove/fparith_values.c with fparith.c at
each level of optimization that a program uses. The theory needs no package, and the build of it takes seconds."""

import glob
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness_arith  # noqa: E402
import harness_cli  # noqa: E402
import harness_unity  # noqa: E402

ROOT = findroot.root()
# the repository that has the theory: this one, or the dep that has it
OWNER = next((top for top in [ROOT, *sorted(glob.glob(os.path.join(ROOT, "deps", "*")))]
              if os.path.isdir(os.path.join(top, "theory", "fparith"))), ROOT)
THEORY = os.path.join(OWNER, "theory", "fparith")
SOURCES = [os.path.join(OWNER, "utils", "test", "includes", "base", "fparith", "prove", "fparith_values.c"),
           os.path.join(OWNER, "includes", "base", "fparith", "fparith.c")]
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


def cmd_prove(a):
    """theory/fparith built, every proof closed, and no axiom but those of Lean itself."""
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


def cmd_match(a):
    """Each row's C program and the Lean program on the same inputs, compared line by line."""
    os.makedirs(OUT, exist_ok=True)
    built = subprocess.run(["lake", "build", "fparith_match"], cwd=THEORY)
    if built.returncode != 0:
        print("fparith match: the Lean program did not build")
        return 1
    target, suffix, libraries = harness_unity.host_target()
    library = harness_cli.suite_library_built(target, dict(os.environ))
    if library is None:
        return 1
    lean_run = subprocess.run([os.path.join(THEORY, ".lake", "build", "bin", "fparith_match" + suffix)],
                              capture_output=True, text=True, check=False)
    if lean_run.returncode != 0:
        print("fparith match: the Lean program failed:\n%s" % lean_run.stderr[-2000:])
        return 1
    lean_lines = lean_run.stdout.splitlines()
    failed = 0
    for name, words in harness_arith.MATCH_ROWS:
        if "-mavx2" in words and not target.startswith("x86_64"):
            continue
        program = os.path.join(OUT, "match_" + name + suffix)
        # fparith.c comes ahead of the library at the row's words, and the library's own copy stays out of the link
        command = [os.environ.get("CC", "clang"), "--target=" + target, *harness_arith.MATCH_FLAGS, *words,
                   *harness_unity.compile_words(ROOT), *harness_unity.link_words(ROOT), *SOURCES, library, *libraries,
                   "-o", program]
        compiled = subprocess.run(command, capture_output=True, text=True, check=False)
        if compiled.returncode != 0:
            print("fparith match: %s did not compile:\n%s" % (name, (compiled.stdout + compiled.stderr)[-3000:]))
            failed += 1
            continue
        c_run = subprocess.run([program], capture_output=True, text=True, check=False)
        c_lines = c_run.stdout.splitlines()
        index = harness_arith.first_difference(c_lines, lean_lines)
        if (c_run.returncode == 0) and (index is None):
            print("fparith match: %s: %d lines, each the same" % (name, len(c_lines)))
            continue
        failed += 1
        print("fparith match: %s: exit code %d, the first difference at line %s" % (name, c_run.returncode, index))
        if index is not None:
            print("  C    %s" % (c_lines[index] if index < len(c_lines) else "<none>"))
            print("  Lean %s" % (lean_lines[index] if index < len(lean_lines) else "<none>"))
    return 1 if failed else 0


def register(sub):
    """The fparith group's commands added to harness.py's subparsers."""
    group = sub.add_parser("fparith", help="the Lean theory of includes/base/fparith, built and held to the C")
    fparith = group.add_subparsers(dest="command", required=True)
    p = fparith.add_parser("prove", help="theory/fparith built with lake, with no proof open and no axiom of its own")
    p.set_defaults(fn=cmd_prove)
    p = fparith.add_parser("match", help="fparith_values.c and the Lean model on the same inputs, compared line by line")
    p.set_defaults(fn=cmd_match)
