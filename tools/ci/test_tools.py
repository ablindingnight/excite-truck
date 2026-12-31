"""Tests for the pinned tool downloads (tools/download_tool.py) and for quoting tool paths in build.ninja.

  python -m unittest discover -s tools/ci -p "test_*.py"
"""
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT))

import datagen  # noqa: E402
import download_tool  # noqa: E402
from tools import project  # noqa: E402


class FakeResponse(io.BytesIO):
    pass


def sha(data):
    return hashlib.sha256(data).hexdigest()


class ChecksumTests(unittest.TestCase):
    def test_the_pins_cover_the_tools_configure_asks_for(self):
        text = (ROOT / "configure.py").read_text(encoding="utf-8")
        tags = dict(
            (key.strip(), value)
            for key, value in (line.split("=", 1) for line in text.splitlines()
            if line.startswith("config.") and line.split("=")[0].strip().endswith("_tag"))
        )
        dtk = tags["config.dtk_tag"].strip().strip('"')
        objdiff = tags["config.objdiff_tag"].strip().strip('"')
        sjis = tags["config.sjiswrap_tag"].strip().strip('"')
        self.assertTrue(download_tool.expected_sha256("dtk", dtk, "x/dtk-windows-x86_64.exe"))
        self.assertTrue(download_tool.expected_sha256("objdiff-cli", objdiff, "x/objdiff-cli-windows-x86_64.exe"))
        self.assertTrue(download_tool.expected_sha256("sjiswrap", sjis, "x/sjiswrap-windows-x86.exe"))

    def test_pins_are_64_hex_digits(self):
        table = json.loads(download_tool.CHECKSUMS_FILE.read_text(encoding="utf-8"))
        for tool, tags in table.items():
            if tool.startswith("_"):
                continue
            for tag, files in tags.items():
                for name, value in files.items():
                    self.assertRegex(value, r"^[0-9a-f]{64}$", f"{tool} {tag} {name}")

    def test_unpinned_download_has_no_expected_value(self):
        self.assertIsNone(download_tool.expected_sha256("dtk", "v0.0.0", "x/dtk-windows-x86_64.exe"))
        self.assertIsNone(download_tool.expected_sha256("wibo", "0.6.16", "x/wibo"))

    def test_matching_file_is_written(self):
        data = b"tool bytes"
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "tool.exe"
            download_tool.download("https://x/tool.exe", FakeResponse(data), out, sha(data), True)
            self.assertEqual(out.read_bytes(), data)

    def test_mismatch_fails_clearly_and_writes_nothing(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "tool.exe"
            with self.assertRaises(SystemExit) as cm:
                download_tool.download("https://x/tool.exe", FakeResponse(b"bad"), out, sha(b"good"), False)
            message = str(cm.exception)
            self.assertIn("SHA-256 mismatch", message)
            self.assertIn(sha(b"good"), message)
            self.assertIn(sha(b"bad"), message)
            self.assertFalse(out.exists())

    def test_zip_mismatch_extracts_nothing(self):
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w") as z:
            z.writestr("a.txt", "hi")
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "tools_dir"
            with self.assertRaises(SystemExit):
                download_tool.download("https://x/t.zip", FakeResponse(buf.getvalue()), out, "0" * 64, False)
            self.assertFalse(out.exists())

    def test_zip_match_extracts(self):
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w") as z:
            z.writestr("a.txt", "hi")
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "tools_dir"
            out.mkdir()
            download_tool.download("https://x/t.zip", FakeResponse(buf.getvalue()), out, sha(buf.getvalue()), True)
            self.assertEqual((out / "a.txt").read_text(), "hi")

    def test_unpinned_warns_unless_required(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "wibo"
            download_tool.download("https://x/wibo", FakeResponse(b"w"), out, None, False)
            self.assertTrue(out.exists())
            other = Path(tmp) / "wibo2"
            with self.assertRaises(SystemExit) as cm:
                download_tool.download("https://x/wibo", FakeResponse(b"w"), other, None, True)
            self.assertIn("no pinned SHA-256", str(cm.exception))
            self.assertFalse(other.exists())


def work_tree(work):
    """configure.py with its tools and config, and an empty file for every source file of the repository"""
    shutil.copy(ROOT / "configure.py", work)
    shutil.copytree(ROOT / "tools", work / "tools", ignore=shutil.ignore_patterns("__pycache__"))
    shutil.copytree(ROOT / "config", work / "config")
    for top in ("src", "libs"):
        for path in (ROOT / top).rglob("*"):
            if path.suffix in (".c", ".cp", ".cpp", ".s"):
                copy = work / path.relative_to(ROOT)
                copy.parent.mkdir(parents=True, exist_ok=True)
                copy.touch()


class UnitSourceTests(unittest.TestCase):
    def configure(self, change):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            work_tree(work)
            change(work)
            r = subprocess.run([sys.executable, "configure.py", "--no-disc"], cwd=work, capture_output=True, text=True)
            return r.returncode, r.stderr, (work / "build.ninja").exists()

    def test_the_whole_tree_configures(self):
        self.assertEqual(self.configure(lambda work: None), (0, "", True))

    def test_a_missing_source_stops_configure(self):
        code, text, written = self.configure(lambda work: (work / "src/game/bg.cpp").unlink())
        self.assertEqual((code, written), (1, False))
        self.assertRegex(text, r"game/bg\.cpp: source file .*bg\.cpp is missing")

    def test_a_unit_left_out_of_configure_or_splits_stops_it(self):
        def drop(name, old):
            def change(work):
                path = work / name
                text = path.read_text(encoding="utf-8")
                self.assertEqual(text.count(old), 1)
                path.write_text(text.replace(old, ""), encoding="utf-8")
            return change

        code, text, _ = self.configure(drop("configure.py", 'Object(Matching, "game/bg.cpp"),'))
        self.assertEqual(code, 1, text)
        self.assertIn("game/bg.cpp: in splits.txt but not in configure.py", text)
        code, text, _ = self.configure(drop("config/REXE01/splits.txt", "game/bg.cpp:\n"))
        self.assertEqual(code, 1, text)
        self.assertIn("game/bg.cpp: in configure.py but not in splits.txt", text)

    def test_only_unfinished_units_may_lack_a_source_beside_a_disc(self):
        config = project.ProjectConfig()
        config.version, config.config_path = "REXE01", ROOT / "config" / "REXE01" / "config.yml"
        names = project.split_unit_names(config)
        objects = {}
        for name in names:
            objects[name] = project.Object(name != names[0], name)
            objects[name].src_path = ROOT / "configure.py"
        objects[names[0]].src_path = ROOT / "no such file.cpp"
        project.check_unit_sources(config, objects)
        config.no_disc = True
        with self.assertRaisesRegex(SystemExit, "is missing"):
            project.check_unit_sources(config, objects)


class MarkerListTests(unittest.TestCase):
    """datagen.py --manifest: build.ninja depends on it, so it has to change exactly when the DUMP_DATA tables do."""

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        for top in ("src", "libs"):
            (self.root / top).mkdir()
        self.source("a.cpp", "// DUMP_DATA lbl_1 u8\n")
        self.source("b.cpp", "int b;\n")
        self.manifest = self.root / "build" / "markers.txt"
        patch = mock.patch.object(datagen, "ROOT", self.root)
        patch.start()
        self.addCleanup(patch.stop)

    def source(self, name, text):
        (self.root / "src" / name).write_text(text, encoding="utf-8")

    def write(self):
        datagen.write_manifest(self.manifest)
        return self.manifest.read_text(encoding="utf-8")

    def test_the_first_marker_of_a_file_changes_the_list(self):
        self.assertEqual(self.write(), "lbl_1\tsrc/a.cpp\n")
        depfile = Path(f"{self.manifest}.d").read_text(encoding="utf-8")
        self.assertIn("src/b.cpp", depfile)  # an unmarked file is watched too
        self.source("b.cpp", "int b;\n// DUMP_DATA lbl_2 {u32,f32} count=4\n")
        self.assertEqual(self.write(), "lbl_1\tsrc/a.cpp\nlbl_2\tsrc/b.cpp\n")

    def test_another_edit_leaves_the_file_untouched(self):
        self.write()
        os.utime(self.manifest, (1, 1))
        self.source("a.cpp", "int a;\n\n// DUMP_DATA lbl_1 u8\n")
        self.write()
        self.assertEqual(self.manifest.stat().st_mtime, 1)

    def test_a_marker_that_cannot_be_read_is_an_error(self):
        for bad in ("lbl_2 u8 cuont=4", "lbl_2 u8 count=", "lbl_2"):
            self.source("b.cpp", f"int b;\n// DUMP_DATA {bad}\n")
            with self.subTest(bad), self.assertRaisesRegex(SystemExit, r"b\.cpp:2: cannot read this DUMP_DATA marker"):
                datagen.find_markers()

    def test_a_source_file_that_cannot_be_read_is_an_error(self):
        with mock.patch.object(Path, "read_text", side_effect=PermissionError("in use")):
            with self.assertRaises(PermissionError):
                datagen.find_markers()


class QuoteTests(unittest.TestCase):
    def test_plain_paths_are_left_alone(self):
        self.assertEqual(project.cmd_arg("--progress"), "--progress")
        self.assertEqual(project.cmd_arg(Path("build/tools/dtk.exe")), str(Path("build/tools/dtk.exe")))
        self.assertEqual(project.cmd_arg("C:\\tools\\a-b_c.exe"), "C:\\tools\\a-b_c.exe")

    def test_a_space_is_quoted(self):
        quoted = project.cmd_arg("C:/My Tools/sjiswrap.exe")
        self.assertIn(quoted[0], "\"'")
        self.assertIn("My Tools", quoted)

    @unittest.skipUnless(project.is_windows(), "the doubled backslash is Windows quoting")
    def test_trailing_backslash_does_not_escape_the_closing_quote(self):
        self.assertEqual(project.cmd_arg("C:\\a b\\"), '"C:\\a b\\\\"')

    def test_chain_adds_a_pair_of_quotes_only_when_a_path_was_quoted(self):
        plain = project.chain("a && b", "x/a", "x/b")
        self.assertEqual(plain, project.CHAIN + "a && b")
        spaced = project.chain('"x y/a" && b', "x y/a", "b")
        if project.CHAIN:
            self.assertEqual(spaced, project.CHAIN + '""x y/a" && b"')
        else:
            self.assertEqual(spaced, '"x y/a" && b')

    @unittest.skipUnless(project.is_windows() and shutil.which("ninja"), "runs a cmd /c rule through ninja")
    def test_chained_rule_runs_with_a_spaced_path(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            spaced = work / "sp ace"
            spaced.mkdir()
            for name in ("one", "two"):
                (spaced / f"{name}.bat").write_text(f"@echo {name}>> %1\r\n")
            command = project.chain(
                f"{project.cmd_arg(spaced / 'one.bat')} $out && {project.cmd_arg(spaced / 'two.bat')} $out",
                spaced / "one.bat", spaced / "two.bat",
            )
            (work / "build.ninja").write_text(f"rule r\n  command = {command}\nbuild out.txt: r\n", encoding="utf-8")
            r = subprocess.run(["ninja"], cwd=work, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertEqual((work / "out.txt").read_text().split(), ["one", "two"])

    def test_ninja_file_quotes_spaced_tool_paths(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp) / "work"
            work.mkdir()
            work_tree(work)
            spaced = Path(tmp) / "my tools"
            for version in re.findall(r'"(GC/[^"]+)"', (work / "configure.py").read_text(encoding="utf-8")):
                (spaced / "compilers" / version).mkdir(parents=True, exist_ok=True)
                for exe in ("mwcceppc.exe", "mwldeppc.exe"):
                    (spaced / "compilers" / version / exe).write_bytes(b"")
            args = [
                "--no-disc",
                "--sjiswrap", str(spaced / "sjiswrap.exe"),
                "--compilers", str(spaced / "compilers"),
                "--binutils", str(spaced / "binutils"),
            ]
            r = subprocess.run([sys.executable, "configure.py", *args], cwd=work, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            text = (work / "build.ninja").read_text(encoding="utf-8")
            lines = re.sub(r"\$\n\s*", "", text).splitlines()  # undo ninja line wrapping
            configure_args = next(l for l in lines if l.startswith("configure_args"))
            for flag_value in ("sjiswrap.exe", "compilers", "binutils"):
                self.assertNotRegex(configure_args, r"(?<![\"'])my tools[\\/]" + flag_value + r"(?![\"'])")
            mwcc = next(l for l in lines if "sjiswrap" in l and "mwcceppc.exe" in l and "$cflags" in l)
            self.assertRegex(mwcc, r"[\"'][^\"']*my tools[^\"']*sjiswrap\.exe[\"']")
            self.assertRegex(mwcc, r"[\"'][^\"']*my tools[^\"']*mwcceppc\.exe[\"']")


if __name__ == "__main__":
    unittest.main()
