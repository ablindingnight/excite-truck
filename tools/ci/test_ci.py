"""Tests for the disc-free CI pieces: `configure.py --no-disc`, `datagen.py --zero`, ci_hygiene.py, ci_headers.py.

  python -m unittest discover -s tools/ci -p "test_*.py"
"""
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT))

import ci_headers  # noqa: E402
import ci_hygiene  # noqa: E402
from tools import project  # noqa: E402


def git(cwd, *args):
    subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True)


def dol_header():
    head = bytearray(0x100)
    struct.pack_into(">I", head, 0, 0x100)
    struct.pack_into(">I", head, 72, 0x80003100)
    struct.pack_into(">I", head, 144, 0x1000)
    struct.pack_into(">I", head, 0xE0, 0x80003100)
    return bytes(head)


class HygieneTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        git(self.root, "init", "-q")
        git(self.root, "config", "core.autocrlf", "false")
        (self.root / "orig" / "REXE01").mkdir(parents=True)
        (self.root / "orig" / "REXE01" / ".gitkeep").write_text("")
        (self.root / "src").mkdir()
        (self.root / "src" / "a.cpp").write_text("int f() { return 1; }\n")

    def tearDown(self):
        self.tmp.cleanup()

    def run_check(self, allow=None, **kw):
        git(self.root, "add", "-A")
        findings, used = ci_hygiene.inspect(
            self.root, ci_hygiene.tracked(self.root), kw.get("max_bytes", 1000), kw.get("table_rows", 256), allow or {}
        )
        return dict(findings), used

    def test_clean_tree_has_no_findings(self):
        self.assertEqual(self.run_check()[0], {})

    def test_orig_file_other_than_gitkeep(self):
        (self.root / "orig" / "REXE01" / "main.dol").write_bytes(b"x")
        found, _ = self.run_check(allow={"orig/REXE01/main.dol": "even listed, orig/ never passes"})
        self.assertIn("orig/REXE01/main.dol", found)

    def test_extension(self):
        (self.root / "src" / "a.o").write_bytes(b"x")
        self.assertIn("src/a.o", self.run_check()[0])

    def test_dol_header_without_extension(self):
        (self.root / "src" / "blob").write_bytes(dol_header() + bytes(64))
        self.assertIn("starts like a DOL", self.run_check()[0]["src/blob"])

    def test_ordinary_binary_is_not_a_dol(self):
        (self.root / "src" / "blob").write_bytes(bytes(0x200))
        self.assertEqual(self.run_check()[0], {})

    def test_magic_numbers(self):
        for name, data in {"e": b"\x7fELF" + bytes(16), "y": b"Yaz0" + bytes(16), "g": bytes(0x1C) + b"\xc2\x33\x9f\x3d" + bytes(8)}.items():
            (self.root / "src" / name).write_bytes(data)
        found, _ = self.run_check()
        self.assertEqual({"src/e", "src/y", "src/g"}, set(found))

    def test_size_limit_and_allow_list(self):
        (self.root / "src" / "big.txt").write_text("x" * 2000)
        self.assertIn("src/big.txt", self.run_check()[0])
        found, used = self.run_check(allow={"src/big.txt": "symbol names"})
        self.assertEqual(found, {})
        self.assertEqual(used, {"src/big.txt"})

    def test_dumped_table(self):
        rows = "".join("    0x00000001, 0x00000002, 0x00000003, 0x00000004,\n" for _ in range(300))
        (self.root / "src" / "t.inc").write_text(rows)
        self.assertIn("consecutive rows", self.run_check(max_bytes=10**6)[0]["src/t.inc"])

    def test_table_run_is_broken_by_code(self):
        row = "    0x00000001, 0x00000002, 0x00000003, 0x00000004,\n"
        (self.root / "src" / "t.inc").write_text((row * 200 + "int gap;\n") * 2)
        self.assertEqual(self.run_check(max_bytes=10**6)[0], {})

    def test_longest_number_run_counts_floats_and_comments(self):
        text = "1.0f, 2.0f, 3.0f, 4.5f, // row\n" * 3 + "x\n" + "1, 2, 3, 4, 5\n"
        self.assertEqual(ci_hygiene.longest_number_run(text), 3)

    def test_stale_allow_entry_fails_main(self):
        git(self.root, "add", "-A")
        (self.root / "tools" / "ci").mkdir(parents=True)
        (self.root / "tools" / "ci" / "hygiene_allow.txt").write_text("src/a.cpp  # nothing wrong with it\n")
        argv = ["ci_hygiene.py", "--root", str(self.root)]
        with mock.patch.object(sys, "argv", argv):
            self.assertEqual(ci_hygiene.main(), 1)

    def test_this_repository_is_clean(self):
        with mock.patch.object(sys, "argv", ["ci_hygiene.py"]):
            self.assertEqual(ci_hygiene.main(), 0)


class HeaderCheckTests(unittest.TestCase):
    def test_include_name_drops_the_include_root(self):
        self.assertEqual(ci_headers.include_name("include/game/x.h"), "game/x.h")

    def test_compiler_command_keeps_flags_and_drops_io(self):
        line = ('build\\tools\\sjiswrap.exe build\\compilers\\GC\\3.0a5\\mwcceppc.exe -nodefaults -pragma "cats off" '
                "-i include -MMD -c src\\game\\app.cpp -o build\\REXE01\\src\\game\\app.o")
        done = mock.Mock(returncode=0, stdout="note\n" + line + "\n", stderr="")
        with mock.patch.object(ci_headers.subprocess, "run", return_value=done):
            words = ci_headers.compiler_command("src/game/app.cpp")
        self.assertEqual(words[:2], ["build\\tools\\sjiswrap.exe", "build\\compilers\\GC\\3.0a5\\mwcceppc.exe"])
        self.assertIn("cats off", words)
        for dropped in ("-MMD", "-c", "-o", "src\\game\\app.cpp"):
            self.assertNotIn(dropped, words)

    def test_compiler_command_cuts_the_linux_ninja_tail(self):
        line = ("build/tools/sjiswrap.exe build/compilers/GC/3.0a5/mwcceppc.exe -nodefaults -pragma \"cats off\" -i include -MMD -c src/game/app.cpp "
                "-o build/REXE01/src/game/app.o && python tools/transform_dep.py build/REXE01/src/game/app.d build/REXE01/src/game/app.d")
        done = mock.Mock(returncode=0, stdout=line + "\n", stderr="")
        with mock.patch.object(ci_headers.subprocess, "run", return_value=done):
            words = ci_headers.compiler_command("src/game/app.cpp")
        for dropped in ("&&", "python", "tools/transform_dep.py", "-MMD", "-c", "-o", "src/game/app.cpp", "build/REXE01/src/game/app.o"):
            self.assertNotIn(dropped, words)
        self.assertEqual(words[-2:], ["-i", "include"])
        self.assertIn("cats off", words)

    def test_check_passes_relative_paths_for_files_under_the_root(self):
        done = mock.Mock(returncode=0, stdout="", stderr="")
        work = ci_headers.ROOT / "build" / "REXE01" / "hdrcheck-test"
        work.mkdir(parents=True, exist_ok=True)
        self.addCleanup(shutil.rmtree, work, ignore_errors=True)
        with mock.patch.object(ci_headers.subprocess, "run", return_value=done) as run:
            ci_headers.check(["cc"], "include/game/x.h", work)
        words = run.call_args[0][0]
        self.assertEqual(words, ["cc", "-c", "build/REXE01/hdrcheck-test/include_game_x.h.cpp", "-o", "build/REXE01/hdrcheck-test/include_game_x.h.o"])
        self.assertEqual(run.call_args[1]["cwd"], ci_headers.ROOT)

    def test_main_puts_its_scratch_under_build(self):
        seen = []
        def fake_check(command, header, workdir):
            seen.append(workdir); return header, 0, ""
        argv = ["ci_headers.py", "include/game"]
        with mock.patch.object(sys, "argv", argv), mock.patch.object(ci_headers, "compiler_command", return_value=["cc"]), \
                mock.patch.object(ci_headers, "headers_under", return_value=["include/game/x.h"]), mock.patch.object(ci_headers, "check", fake_check):
            self.assertEqual(ci_headers.main(), 0)
        self.assertTrue(seen and seen[0].parent == ci_headers.ROOT / "build" / "REXE01")

    def test_missing_ninja_command_stops_the_run(self):
        done = mock.Mock(returncode=1, stdout="", stderr="no such target")
        with mock.patch.object(ci_headers.subprocess, "run", return_value=done):
            with self.assertRaises(SystemExit):
                ci_headers.compiler_command("src/game/app.cpp")

    def test_allow_list_parsing(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "allow.txt"
            path.write_text("include/x.h  # included inside a class body\n\n# a comment line\n")
            with mock.patch.object(ci_headers, "ALLOW", path):
                self.assertEqual(ci_headers.read_allow(), {"include/x.h": "included inside a class body"})

    def test_check_reports_the_compiler_exit_code(self):
        done = mock.Mock(returncode=1, stdout="", stderr="# Error: boom")
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(ci_headers.subprocess, "run", return_value=done) as run:
            header, code, text = ci_headers.check(["cc", "-i", "include"], "include/game/x.h", Path(tmp))
            self.assertEqual((header, code, text), ("include/game/x.h", 1, "# Error: boom"))
            self.assertEqual((Path(tmp) / "include_game_x.h.cpp").read_text(), '#include "game/x.h"\n')
            self.assertEqual(run.call_args[0][0][:3], ["cc", "-i", "include"])


class NoDiscTests(unittest.TestCase):
    def config(self):
        c = project.ProjectConfig()
        c.build_dir = Path("build")
        c.version = "REXE01"
        c.config_path = ROOT / "config" / "REXE01" / "config.yml"
        c.dtk_tag = "v1.8.0"
        c.no_disc = True
        return c

    def test_stand_in_config_lists_every_split_unit(self):
        built = project.no_disc_build_config(self.config())
        names = [u["name"] for u in built["units"]]
        splits = (ROOT / "config" / "REXE01" / "splits.txt").read_text(encoding="utf-8").splitlines()
        expected = [l[:-1] for l in splits if l and not l[0].isspace() and l.endswith(":") and l != "Sections:"]
        self.assertEqual(names, expected)
        self.assertGreater(len(names), 700)
        self.assertEqual(built["version"], "1.8.0")
        self.assertEqual((built["modules"], built["links"]), ([], []))

    def test_load_build_config_uses_the_stand_in_without_any_file(self):
        built = project.load_build_config(self.config(), Path("does/not/exist/config.json"))
        self.assertIsNotNone(built)
        self.assertEqual(built["units"][0]["autogenerated"], False)

    def test_load_build_config_is_still_none_without_a_split_normally(self):
        config = self.config()
        config.no_disc = False
        self.assertIsNone(project.load_build_config(config, Path("does/not/exist/config.json")))

    def test_configure_refuses_when_a_dol_is_present(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            shutil.copy(ROOT / "configure.py", work)
            shutil.copytree(ROOT / "tools", work / "tools", ignore=shutil.ignore_patterns("__pycache__"))
            shutil.copytree(ROOT / "config", work / "config")
            (work / "orig" / "REXE01" / "sys").mkdir(parents=True)
            (work / "orig" / "REXE01" / "sys" / "main.dol").write_bytes(b"x")
            r = subprocess.run([sys.executable, "configure.py", "--no-disc"], cwd=work, capture_output=True, text=True)
            self.assertNotEqual(r.returncode, 0)
            self.assertIn("main.dol exists", r.stderr)
            self.assertFalse((work / "build.ninja").exists())

    def test_configure_refuses_beside_a_real_build(self):
        for leftover in ("config.json", "asm", "obj"):
            with self.subTest(leftover):
                self.refuses_with(leftover)

    def refuses_with(self, leftover):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            shutil.copy(ROOT / "configure.py", work)
            shutil.copytree(ROOT / "tools", work / "tools", ignore=shutil.ignore_patterns("__pycache__"))
            shutil.copytree(ROOT / "config", work / "config")
            (work / "build" / "REXE01").mkdir(parents=True)
            target = work / "build" / "REXE01" / leftover
            target.write_text("{}") if leftover.endswith(".json") else target.mkdir()
            r = subprocess.run([sys.executable, "configure.py", "--no-disc"], cwd=work, capture_output=True, text=True)
            self.assertNotEqual(r.returncode, 0)
            self.assertIn("beside the real build", r.stderr)

    def test_datagen_zero_writes_only_zero_tables(self):
        with tempfile.TemporaryDirectory() as tmp:
            r = subprocess.run([sys.executable, str(ROOT / "tools" / "datagen.py"), "--zero", "--out", tmp], cwd=ROOT, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            tables = list(Path(tmp).glob("*.inc"))
            markers = subprocess.run([sys.executable, str(ROOT / "tools" / "datagen.py"), "--list"], cwd=ROOT, capture_output=True, text=True).stdout.splitlines()
            self.assertEqual(len(tables), len({m.split("\t")[0] for m in markers}))
            for table in tables:
                body = re.sub(r"/\*.*?\*/", "", table.read_text(encoding="utf-8"), flags=re.S)
                for token in re.findall(r"0[xX][0-9A-Fa-f]+|-?\d+(?:\.\d+)?(?:e[-+]?\d+)?f?", body):
                    self.assertRegex(token, r"^(0[xX]0+|-?0+(\.0+)?f?|0)$", table.name)

    def test_datagen_zero_refuses_the_audit_modes(self):
        r = subprocess.run([sys.executable, str(ROOT / "tools" / "datagen.py"), "--zero", "--check-relocs"], cwd=ROOT, capture_output=True, text=True)
        self.assertEqual(r.returncode, 2)

    def test_gentables_zero_writes_the_four_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            r = subprocess.run([sys.executable, str(ROOT / "tools" / "mp3" / "gentables.py"), tmp, "--zero"], cwd=ROOT, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual(sorted(p.name for p in Path(tmp).iterdir()),
                             ["mp3decode_tables.inc", "mp3dequant_tables.inc", "mp3frame_tables.inc", "mp3layer3_tables.inc"])
            for path in Path(tmp).iterdir():
                head = path.read_text(encoding="utf-8").splitlines()[0]
                self.assertIn("zeros (--zero)", head)
                self.assertNotIn("main.dol", head)


if __name__ == "__main__":
    unittest.main()
