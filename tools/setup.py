#!/usr/bin/env python3
"""Download, check and install everything."""
import argparse
import hashlib
import http.client
import json
import platform
import subprocess
import sys
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from urllib.parse import unquote, urlsplit

import extract_disc

ROOT = Path(__file__).resolve().parent.parent
LOCK_FILE = ROOT / "toolchain.lock.json"
DOWNLOADS = ROOT / "toolchain"
INPUTS = ["Containerfile", "toolchain.lock.json", "tools/install_tools.py"]


def place_of(entry):
    return DOWNLOADS / unquote(Path(urlsplit(entry["url"]).path).name)


def download(name, entry):
    file = place_of(entry)
    if not file.exists() or sha256(file.read_bytes()) != entry["sha256"]:
        try:
            with urllib.request.urlopen(entry["url"], timeout=60) as response:
                data = response.read()
        except (OSError, http.client.HTTPException) as error:
            raise ValueError(f"{entry['url']}: {error}") from error
        if sha256(data) != entry["sha256"]:
            raise ValueError(f"{entry['url']}: SHA-256 is {sha256(data)}, expected {entry['sha256']}")
        DOWNLOADS.mkdir(exist_ok=True)
        partial = file.with_name(file.name + ".part")
        partial.write_bytes(data)
        partial.chmod(0o755)
        partial.replace(file)
    return f"{name} {entry['version']}: OK"


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def image():
    try:
        return find_or_build_image()
    except FileNotFoundError as error:
        sys.exit(f"{error}; is Docker installed?")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))


def download_objdiff():
    system = platform.system().lower()
    system = system if system == "windows" else f"{system}-{platform.machine()}"
    entry = json.loads(LOCK_FILE.read_text())["desktop"].get(system)
    if not entry:
        return f"objdiff: no download for {system}"
    try:
        return f"{download('objdiff', entry)}, {place_of(entry).relative_to(ROOT)}"
    except (OSError, ValueError) as error:
        sys.exit(str(error))


def tag_of_image():
    return f"crash-warped:{sha256(b''.join((ROOT / name).read_bytes() for name in INPUTS))[:12]}"


def find_or_build_image():
    tag = tag_of_image()
    if not subprocess.run(["docker", "images", "-q", tag], stdout=subprocess.PIPE, check=True).stdout:
        lock = json.loads(LOCK_FILE.read_text())
        entries = {name: entry for group in ("programs", "debian", "python") for name, entry in lock[group].items()}
        with ThreadPoolExecutor(8) as pool:
            for line in pool.map(download, entries, entries.values()):
                print(line, flush=True)
        options = ["--platform", "linux/amd64", "--build-arg", f"IMAGE={lock['image']}"]
        subprocess.run(["docker", "build", "-f", "Containerfile", "-t", tag, *options, "."], cwd=ROOT, check=True)
    return tag


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("cue", type=Path, nargs="?", help="your own disc image")
    args = parser.parse_args()
    if args.cue and not args.cue.is_file():
        parser.error(f"{args.cue} does not exist")
    print(f"container {image()}: OK")
    print(download_objdiff())
    if args.cue:
        extract_disc.extract(args.cue)


if __name__ == "__main__":
    main()
