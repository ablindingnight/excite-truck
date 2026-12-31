"""Tests for the git hooks (tools/hooks), run in a small repository with a stand-in build.

  python -m unittest discover -s tools/ci -p "test_*.py"
"""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
GIT = shutil.which("git")
# Git for Windows keeps its sh out of PATH
SH = shutil.which("sh") or (GIT and shutil.which("sh", path=str(Path(GIT).parent.parent / "bin")))


@unittest.skipUnless(GIT and SH, "needs git and sh")
class PreCommitTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(tmp.cleanup)
        self.repo = Path(tmp.name) / "repo"
        fake = Path(tmp.name) / "bin"
        fake.mkdir()
        # a build that passes whenever src/a.c and src/b.h agree
        self.program(fake / "python", "exit 0")
        self.program(fake / "ninja", 'mkdir -p build/REXE01; cmp -s src/a.c src/b.h && touch build/REXE01/ok && exit 0\nexit 1')
        self.env = {**os.environ, "PATH": f"{fake}{os.pathsep}{os.environ['PATH']}"}
        self.repo.mkdir()
        self.git("init", "-q")
        for key, value in (("user.name", "t"), ("user.email", "t@example.invalid"), ("core.autocrlf", "false")):
            self.git("config", key, value)
        self.write("src/a.c", "1\n")
        self.write("src/b.h", "1\n")
        self.write("notes.txt", "1\n")
        self.write(".gitignore", "build/\n")
        self.git("add", ".")
        self.git("commit", "-qm", "first")
        hook = self.repo / ".git" / "hooks" / "pre-commit"
        hook.parent.mkdir(exist_ok=True)
        self.program(hook, (ROOT / "tools" / "hooks" / "pre-commit").read_text(encoding="utf-8"))

    def program(self, path, text):
        path.write_text(text if text.startswith("#!") else f"#!/bin/sh\n{text}\n", encoding="utf-8", newline="\n")
        path.chmod(0o755)

    def write(self, name, text):
        path = self.repo / name
        path.parent.mkdir(exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="\n")

    def git(self, *args):
        return subprocess.run([GIT, *args], cwd=self.repo, env=self.env, check=True, capture_output=True, text=True)

    def commit(self, *args):
        r = subprocess.run([GIT, "commit", "-qm", "x", *args], cwd=self.repo, env=self.env, capture_output=True, text=True)
        return r.returncode, r.stdout + r.stderr

    def test_a_complete_commit_passes(self):
        for name in ("src/a.c", "src/b.h"):
            self.write(name, "2\n")
        self.git("add", "src")
        code, text = self.commit()
        self.assertEqual(code, 0, text)
        self.assertIn("main.dol matches", text)

    def test_commit_a_passes(self):
        for name in ("src/a.c", "src/b.h"):
            self.write(name, "2\n")
        self.assertEqual(self.commit("-a")[0], 0)

    def test_an_edit_left_out_of_the_commit_stops_it(self):
        for name in ("src/a.c", "src/b.h"):
            self.write(name, "2\n")
        self.git("add", "src/a.c")
        code, text = self.commit()
        self.assertNotEqual(code, 0, text)
        self.assertIn("src/b.h", text)

    def test_a_partly_staged_file_stops_it(self):
        self.write("src/a.c", "3\n")
        self.git("add", "src/a.c")
        self.write("src/a.c", "1\n")
        code, text = self.commit()
        self.assertNotEqual(code, 0, text)
        self.assertIn("src/a.c", text)

    def test_a_new_file_that_was_not_added_stops_it(self):
        for name in ("src/a.c", "src/b.h"):
            self.write(name, "2\n")
        self.git("add", "src")
        self.write("include/new.h", "\n")
        code, text = self.commit()
        self.assertNotEqual(code, 0, text)
        self.assertIn("include/new.h", text)

    def test_other_changed_files_do_not_matter(self):
        self.write("notes.txt", "2\n")
        self.write("scratch.txt", "2\n")
        self.git("commit", "--allow-empty", "-qm", "x")

    def test_a_failed_build_still_stops_it(self):
        self.write("src/a.c", "2\n")
        self.git("add", "src/a.c")
        code, text = self.commit()
        self.assertNotEqual(code, 0, text)
        self.assertIn("build or DOL hash check FAILED", text)
