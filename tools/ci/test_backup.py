"""Tests for tools/backup.py, run on a small repository.

  python -m unittest discover -s tools/ci -p "test_*.py"
"""
import contextlib
import io
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent.parent
SCRIPT = ROOT / "tools" / "backup.py"


class BackupTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(tmp.cleanup)
        self.repo = Path(tmp.name) / "repo"
        (self.repo / "tools").mkdir(parents=True)
        shutil.copy(SCRIPT, self.repo / "tools")
        for args in (("init", "-q"), ("config", "user.name", "t"), ("config", "user.email", "t@example.invalid"),
                     ("add", "."), ("commit", "-qm", "first")):
            subprocess.run(["git", *args], cwd=self.repo, check=True, capture_output=True)

    def backup(self, failing=None):
        """run the script; the git command named `failing` ends with an error. Returns (exit, output)."""
        real = subprocess.run

        def run(args, **kw):
            if failing and args[1] == failing:
                if kw.get("check"):
                    raise subprocess.CalledProcessError(128, args)
                empty = "" if kw.get("text") else b""
                return subprocess.CompletedProcess(args, 128, empty, "fatal: broken" if kw.get("text") else b"fatal: broken")
            return real(args, **kw)

        script = self.repo / "tools" / "backup.py"
        out = io.StringIO()
        code = 0
        with mock.patch.object(subprocess, "run", run), mock.patch.object(sys, "argv", [str(script)]):
            with contextlib.redirect_stdout(out):
                try:
                    exec(compile(script.read_text(encoding="utf-8"), str(script), "exec"),
                         {"__name__": "__main__", "__file__": str(script)})
                except SystemExit as e:
                    code = e.code
        return code, out.getvalue()

    def test_a_clean_tree(self):
        code, text = self.backup()
        self.assertEqual(code or 0, 0, text)
        self.assertIn("no uncommitted changes", text)
        self.assertEqual(len(list((self.repo.parent / "backups").glob("*.bundle"))), 1)

    def test_uncommitted_edits_are_saved_and_new_files_named(self):
        with (self.repo / "tools" / "backup.py").open("a") as f:
            f.write("# edit\n")
        (self.repo / "two words.txt").write_text("x")
        code, text = self.backup()
        self.assertEqual(code or 0, 0, text)
        self.assertIn("1 untracked file(s) not backed up; commit them first: two words.txt", text)
        self.assertIn(b"# edit", next((self.repo.parent / "backups").glob("*.patch")).read_bytes())

    def test_a_failed_query_is_not_a_clean_tree(self):
        for query in ("diff", "ls-files"):
            with self.subTest(query):
                code, text = self.backup(failing=query)
                self.assertEqual(code, 1, text)
                self.assertNotIn("no uncommitted changes", text)
                self.assertRegex(text, r"(?m)^history: .*\.bundle")
                self.assertIn(f"working copy: NOT CHECKED, it may hold changes that are not in the backup: git {query}", text)


if __name__ == "__main__":
    unittest.main()
