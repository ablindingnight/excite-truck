#!/usr/bin/env python3
"""Check that each header compiles on its own.

For every header under a root, compile a one-line source that only includes it, with the compiler flags that
ninja uses for a representative source file. A header that fails needs something another header happened to
include first. Run after `python configure.py --no-disc` (or a normal configure) and a build of the
representative object, or let `--like` objects be built on demand by ninja.

  python tools/ci_headers.py                      # the built-in roots
  python tools/ci_headers.py include/game         # one root, flags of src/game/app.cpp
  python tools/ci_headers.py -j 8 --verbose

Headers that are meant to be included only inside another file are listed in tools/ci/header_allow.txt
(one path per line, then `#` and the reason). A listed header that now compiles alone is reported as stale
and fails the run, so the list stays honest. Exit 0 = all good, 1 = failures, 2 = bad setup.
"""
import argparse
import concurrent.futures
import os
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ALLOW = ROOT / "tools" / "ci" / "header_allow.txt"
VERSION = "REXE01"
# header root -> source file whose compiler command supplies the flags
DEFAULT_ROOTS = {"include/game": "src/game/app.cpp"}


def object_for(source: str) -> str:
    return f"build/{VERSION}/{Path(source).with_suffix('.o').as_posix()}"


def compiler_command(source: str) -> list:
    """The compiler words ninja uses for `source`, without its input, output and dependency options."""
    out = subprocess.run(
        ["ninja", "-t", "commands", object_for(source)], cwd=ROOT, capture_output=True, text=True
    )
    lines = [l for l in out.stdout.splitlines() if "mwcceppc" in l]
    if out.returncode or not lines:
        raise SystemExit(f"ci_headers: ninja knows no compile command for {source} (run configure.py first)\n{out.stderr}")
    words = [w.strip('"') for w in shlex.split(lines[-1], posix=False)]
    if "&&" in words:  # the Linux ninja line goes on with `&& python tools/transform_dep.py ...`: not compiler words
        words = words[: words.index("&&")]
    keep, skip = [], 0
    for w in words:
        if skip:
            skip -= 1
        elif w in ("-c", "-o"):
            skip = 1
        elif w != "-MMD":
            keep.append(w)
    return keep


def read_allow() -> dict:
    allow = {}
    if ALLOW.exists():
        for line in ALLOW.read_text(encoding="utf-8").splitlines():
            path, _, why = line.partition("#")
            if path.strip():
                allow[path.strip()] = why.strip()
    return allow


def headers_under(root: str) -> list:
    base = ROOT / root
    return sorted(p.relative_to(ROOT).as_posix() for p in base.rglob("*") if p.suffix in (".h", ".hpp"))


def include_name(header: str) -> str:
    # the longest `-i` root that holds it; "include/game/x.h" is written "game/x.h"
    return header.split("/", 1)[1]


def relative(path: Path) -> str:
    """The path as the compiler is given it: relative to ROOT when it lies under it (MWCC under wibo has only ever seen relative paths)."""
    try:
        return path.relative_to(ROOT).as_posix()
    except ValueError:
        return str(path)


def check(command: list, header: str, workdir: Path):
    stem = header.replace("/", "_")
    src = workdir / f"{stem}.cpp"
    src.write_text(f'#include "{include_name(header)}"\n', encoding="utf-8")
    run = subprocess.run(
        [*command, "-c", relative(src), "-o", relative(workdir / f"{stem}.o")], cwd=ROOT, capture_output=True, text=True
    )
    return header, run.returncode, (run.stdout + run.stderr).strip()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("roots", nargs="*", help="header directories (default: the built-in roots)")
    ap.add_argument("--like", default="src/game/app.cpp", help="source whose flags to use for explicit roots")
    ap.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 2)
    ap.add_argument("--verbose", action="store_true", help="print the compiler output of each failure")
    a = ap.parse_args()

    plan = {r: a.like for r in a.roots} if a.roots else DEFAULT_ROOTS
    allow = read_allow()
    bad, stale, total = [], [], 0
    for root, like in plan.items():
        if not (ROOT / root).is_dir():
            print(f"ci_headers: no such directory {root}", file=sys.stderr)
            return 2
        command = compiler_command(like)
        headers = headers_under(root)
        total += len(headers)
        scratch = ROOT / "build" / VERSION  # under build/, relative to the root, like every other compile
        scratch.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="hdrcheck-", dir=scratch) as tmp, concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
            for header, code, text in pool.map(lambda h: check(command, h, Path(tmp)), headers):
                if header in allow:
                    if code == 0:
                        stale.append(header)
                elif code:
                    bad.append((header, text))
    for header, text in bad:
        lines = text.splitlines()
        at = next((i for i, l in enumerate(lines) if l.lstrip("# ").startswith("Error:")), None)
        print(f"FAIL {header}")
        if a.verbose:
            print("    " + text.replace("\n", "\n    "))
        elif at is not None:  # the source line, the caret line and the message
            print("    " + "\n    ".join(l.strip() for l in lines[max(0, at - 1) : at + 2]))
    for header in stale:
        print(f"STALE ALLOW-LIST ENTRY {header} compiles alone now; remove it from tools/ci/header_allow.txt")
    print(f"ci_headers: {total} headers, {len(bad)} fail, {len(stale)} stale allow-list entries, {len(allow)} allowed")
    return 1 if bad or stale else 0


if __name__ == "__main__":
    sys.exit(main())
