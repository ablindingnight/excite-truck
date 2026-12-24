#!/usr/bin/env python3

###
# Downloads various tools from GitHub releases.
#
# Usage:
#   python3 tools/download_tool.py wibo build/tools/wibo --tag 1.0.0
#
# If changes are made, please submit a PR to
# https://github.com/encounter/dtk-template
###

import argparse
import hashlib
import io
import json
import os
import platform
import stat
import sys
import urllib.request
import zipfile
from typing import Callable, Dict
from pathlib import Path


def binutils_url(tag):
    uname = platform.uname()
    system = uname.system.lower()
    arch = uname.machine.lower()
    if system == "darwin":
        system = "macos"
        arch = "universal"
    elif arch == "amd64":
        arch = "x86_64"

    repo = "https://github.com/encounter/gc-wii-binutils"
    return f"{repo}/releases/download/{tag}/{system}-{arch}.zip"


def compilers_url(tag: str) -> str:
    return f"https://files.decomp.dev/compilers_{tag}.zip"


def dtk_url(tag: str) -> str:
    uname = platform.uname()
    suffix = ""
    system = uname.system.lower()
    if system == "darwin":
        system = "macos"
    elif system == "windows":
        suffix = ".exe"
    arch = uname.machine.lower()
    if arch == "amd64":
        arch = "x86_64"

    repo = "https://github.com/encounter/decomp-toolkit"
    return f"{repo}/releases/download/{tag}/dtk-{system}-{arch}{suffix}"


def objdiff_cli_url(tag: str) -> str:
    uname = platform.uname()
    suffix = ""
    system = uname.system.lower()
    if system == "darwin":
        system = "macos"
    elif system == "windows":
        suffix = ".exe"
    arch = uname.machine.lower()
    if arch == "amd64":
        arch = "x86_64"

    repo = "https://github.com/encounter/objdiff"
    return f"{repo}/releases/download/{tag}/objdiff-cli-{system}-{arch}{suffix}"


def sjiswrap_url(tag: str) -> str:
    repo = "https://github.com/encounter/sjiswrap"
    return f"{repo}/releases/download/{tag}/sjiswrap-windows-x86.exe"


def wibo_url(tag: str) -> str:
    repo = "https://github.com/decompals/wibo"
    return f"{repo}/releases/download/{tag}/wibo"


TOOLS: Dict[str, Callable[[str], str]] = {
    "binutils": binutils_url,
    "compilers": compilers_url,
    "dtk": dtk_url,
    "objdiff-cli": objdiff_cli_url,
    "sjiswrap": sjiswrap_url,
    "wibo": wibo_url,
}

CHECKSUMS_FILE = Path(__file__).with_name("tool_checksums.json")


def expected_sha256(tool: str, tag: str, url: str, checksums_file: Path = CHECKSUMS_FILE):
    """The pinned SHA-256 for this download, or None if it is not pinned."""
    try:
        table = json.loads(checksums_file.read_text(encoding="utf-8"))
    except FileNotFoundError:
        return None
    value = table.get(tool, {}).get(tag, {}).get(url.rsplit("/", 1)[-1])
    return value.lower() if value else None


def verify(data: bytes, url: str, expected, require: bool) -> None:
    """Stops with a clear message if the bytes are not the pinned file."""
    actual = hashlib.sha256(data).hexdigest()
    if expected is None:
        if require:
            sys.exit(f"error: no pinned SHA-256 for {url}\n  it hashes to {actual}\n  add it to tools/tool_checksums.json once you have checked it")
        print(f"warning: no pinned SHA-256 for {url} (it hashes to {actual})")
        return
    if actual != expected:
        sys.exit(
            f"error: SHA-256 mismatch for {url}\n"
            f"  expected {expected}\n"
            f"  got      {actual}\n"
            "  nothing was written; the download is not the file this repo pins"
        )
    print(f"SHA-256 ok: {actual}")


def download(url, response, output, expected=None, require=False) -> None:
    data = response.read()
    verify(data, url, expected, require)
    if url.endswith(".zip"):
        data = io.BytesIO(data)
        with zipfile.ZipFile(data) as f:
            f.extractall(output)
        # Make all files executable
        for root, _, files in os.walk(output):
            for name in files:
                os.chmod(os.path.join(root, name), 0o755)
        output.touch(mode=0o755)  # Update dir modtime
    else:
        with open(output, "wb") as f:
            f.write(data)
        st = os.stat(output)
        os.chmod(output, st.st_mode | stat.S_IEXEC)

def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("tool", help="Tool name")
    parser.add_argument("output", type=Path, help="output file path")
    parser.add_argument("--tag", help="GitHub tag", required=True)
    parser.add_argument(
        "--require-checksum",
        action="store_true",
        help="fail if the download has no pinned SHA-256 in tools/tool_checksums.json",
    )
    args = parser.parse_args()

    url = TOOLS[args.tool](args.tag)
    output = Path(args.output)
    expected = expected_sha256(args.tool, args.tag, url)

    print(f"Downloading {url} to {output}")
    req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
    try:
        with urllib.request.urlopen(req) as response:
            download(url, response, output, expected, args.require_checksum)
    except urllib.error.URLError as e:
        if str(e).find("CERTIFICATE_VERIFY_FAILED") == -1:
            raise e
        try:
            import certifi
            import ssl
        except:
            print("\"certifi\" module not found. Please install it using \"python -m pip install certifi\".")
            return
            
        with urllib.request.urlopen(req, context=ssl.create_default_context(cafile=certifi.where())) as response:
            download(url, response, output, expected, args.require_checksum)

if __name__ == "__main__":
    main()
