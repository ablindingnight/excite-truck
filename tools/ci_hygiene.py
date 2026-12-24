#!/usr/bin/env python3
"""Fail if the repository tracks anything that looks like game data.

This project ships source only; the player supplies `main.dol`. Checks over `git ls-files`:

  1. nothing under `orig/` except `.gitkeep`;
  2. no file with a game or build-output extension (.dol .elf .o .rel .iso ...);
  3. no file that starts like a DOL, an ELF, a Yaz0/RARC/U8 archive or a GameCube/Wii disc image;
  4. no file over 1 MB unless listed in tools/ci/hygiene_allow.txt;
  5. no source file with a run of 256 or more consecutive rows of bare numbers (a table dumped from the game
     instead of written as DUMP_DATA, see tools/datagen.py), unless listed.

tools/ci/hygiene_allow.txt: one path per line, then `#` and the reason. A listed path that no longer needs
its entry is reported as stale and fails the run.

  python tools/ci_hygiene.py [--root DIR] [--table-rows N] [--max-bytes N]

Exit 0 = clean, 1 = findings, 2 = bad setup.
"""
import argparse
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BAD_EXT = {".dol", ".elf", ".o", ".a", ".rel", ".sel", ".iso", ".gcm", ".wbfs", ".rvz", ".ciso", ".nfs", ".szs", ".arc", ".tpl", ".thp"}
MAGICS = [(0, b"\x7fELF", "ELF file"), (0, b"Yaz0", "Yaz0 archive"), (0, b"RARC", "RARC archive"), (0, b"U\xaa8-", "U8 archive"),
          (0, b"WBFS", "WBFS image"), (0, b"CISO", "CISO image"), (0x1C, b"\xc2\x33\x9f\x3d", "GameCube disc"), (0x18, b"\x5d\x1c\x9e\xa3", "Wii disc")]
SOURCE_EXT = {".c", ".cpp", ".h", ".hpp", ".inc"}
NUMBER_ROW = re.compile(r"^\s*(?:(?:0x[0-9A-Fa-f]+|-?\d+(?:\.\d+)?f?)\s*,\s*){4,}(?:0x[0-9A-Fa-f]+|-?\d+(?:\.\d+)?f?)?\s*,?\s*(//.*)?$")


def looks_like_dol(head: bytes) -> bool:
    """A DOL header: 18 text/data file offsets, 18 load addresses, 18 sizes, then bss and entry."""
    if len(head) < 0x100:
        return False
    offsets = struct.unpack(">18I", head[0:72])
    addrs = struct.unpack(">18I", head[72:144])
    sizes = struct.unpack(">18I", head[144:216])
    entry = struct.unpack(">I", head[0xE0:0xE4])[0]
    used = [(o, a, s) for o, a, s in zip(offsets, addrs, sizes) if s]
    return (bool(used) and offsets[0] == 0x100 and 0x80000000 <= entry < 0x81800000
            and all(o >= 0x100 and 0x80000000 <= a < 0x81800000 for o, a, s in used))


def longest_number_run(text: str) -> int:
    best = run = 0
    for line in text.splitlines():
        if NUMBER_ROW.match(line):
            run += 1
            best = max(best, run)
        else:
            run = 0
    return best


def read_allow(path: Path) -> dict:
    allow = {}
    if path.exists():
        for line in path.read_text(encoding="utf-8").splitlines():
            name, _, why = line.partition("#")
            if name.strip():
                allow[name.strip()] = why.strip()
    return allow


def tracked(root: Path) -> list:
    out = subprocess.run(["git", "ls-files", "-z"], cwd=root, capture_output=True)
    if out.returncode:
        raise SystemExit("ci_hygiene: git ls-files failed: " + out.stderr.decode(errors="replace"))
    return [p for p in out.stdout.decode("utf-8", "surrogateescape").split("\0") if p]


def inspect(root: Path, files: list, max_bytes: int, table_rows: int, allow: dict):
    """Return (findings, used_allow). A finding is (path, reason)."""
    findings, used = [], set()

    def report(path, reason, allowable=True):
        if allowable and path in allow:
            used.add(path)
        else:
            findings.append((path, reason))

    for name in files:
        path = root / name
        if name.startswith("orig/") and Path(name).name != ".gitkeep":
            report(name, "tracked file under orig/ (the player's own files go there)", False)
            continue
        if Path(name).suffix.lower() in BAD_EXT:
            report(name, f"{Path(name).suffix} file")
            continue
        if not path.is_file():
            continue  # a submodule or a removed file
        size = path.stat().st_size
        with open(path, "rb") as f:
            head = f.read(0x100)
        for off, magic, what in MAGICS:
            if head[off : off + len(magic)] == magic:
                report(name, what)
                break
        else:
            if looks_like_dol(head):
                report(name, "starts like a DOL header")
            elif size > max_bytes:
                report(name, f"{size} bytes, over the {max_bytes} byte limit")
            elif Path(name).suffix in SOURCE_EXT:
                run = longest_number_run(path.read_text(encoding="utf-8", errors="replace"))
                if run >= table_rows:
                    report(name, f"{run} consecutive rows of bare numbers (a dumped table?)")
    return findings, used


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--root", type=Path, default=ROOT)
    ap.add_argument("--allow", type=Path, help="allow-list file (default tools/ci/hygiene_allow.txt under --root)")
    ap.add_argument("--max-bytes", type=int, default=1_000_000)
    ap.add_argument("--table-rows", type=int, default=256)
    a = ap.parse_args()
    allow = read_allow(a.allow or a.root / "tools" / "ci" / "hygiene_allow.txt")
    files = tracked(a.root)
    findings, used = inspect(a.root, files, a.max_bytes, a.table_rows, allow)
    for path, reason in findings:
        print(f"FAIL {path}: {reason}")
    stale = sorted(set(allow) - used)
    for path in stale:
        print(f"STALE ALLOW-LIST ENTRY {path}: nothing to allow any more; remove it from tools/ci/hygiene_allow.txt")
    print(f"ci_hygiene: {len(files)} tracked files, {len(findings)} findings, {len(stale)} stale allow-list entries")
    return 1 if findings or stale else 0


if __name__ == "__main__":
    sys.exit(main())
