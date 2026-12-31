# Back up the whole project history to ../backups as a single git bundle file, plus a copy of any
# uncommitted changes. Restore with: git clone <bundle> excite-truck-restored
# Usage: python tools/backup.py [label]
# Prints one line for the history and one for the working copy. Exit 1 if either could not be saved or read.
import datetime, os, subprocess, sys

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def git(*args):
    r = subprocess.run(["git", *args], cwd=root, capture_output=True)
    if r.returncode:
        why = r.stderr.decode("utf-8", "replace").strip().splitlines()
        raise RuntimeError(f"git {args[0]} failed (exit {r.returncode}): {why[-1] if why else 'no message'}")
    return r.stdout


def save_history(dest, label):
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H%M")
    head = git("rev-parse", "--short", "HEAD").decode().strip()
    bundle = os.path.join(dest, f"excite-truck_{stamp}_{head}{label}.bundle")
    git("bundle", "create", bundle, "--all")
    git("bundle", "verify", bundle)
    print(f"history: {bundle} ({os.path.getsize(bundle) / 1e6:.1f} MB)")
    return bundle


def save_working_copy(bundle):
    """uncommitted work (tracked edits), if any; new files are only named"""
    diff = git("diff", "HEAD", "--binary")
    new = [name.decode("utf-8", "replace") for name in git("ls-files", "-z", "--others", "--exclude-standard").split(b"\0") if name]
    if diff:
        patch = bundle.replace(".bundle", "_uncommitted.patch")
        with open(patch, "wb") as f:
            f.write(diff)
        print(f"working copy: uncommitted edits saved in {patch}")
    if new:
        print(f"working copy: warning: {len(new)} untracked file(s) not backed up; commit them first: {', '.join(new[:5])}")
    if not diff and not new:
        print("working copy: no uncommitted changes")


def main():
    dest = os.path.join(os.path.dirname(root), "backups")
    os.makedirs(dest, exist_ok=True)
    try:
        bundle = save_history(dest, f"_{sys.argv[1]}" if len(sys.argv) > 1 else "")
    except (RuntimeError, OSError) as e:
        print(f"history: NOT SAVED: {e}")
        return 1
    try:
        save_working_copy(bundle)
    except (RuntimeError, OSError) as e:
        print(f"working copy: NOT CHECKED, it may hold changes that are not in the backup: {e}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
