#!/usr/bin/env python3
"""Run a command in the container."""
import os
import re
import subprocess
import sys
from pathlib import Path

from setup import ROOT, image, sha256


def in_container(argument):
    """Files of the project, also with a path of Windows."""
    path = Path(argument).resolve()
    is_file = re.search(r"[./\\]", argument) and path.is_relative_to(ROOT) and os.path.exists(path)
    return path.relative_to(ROOT).as_posix() if is_file else argument


def main():
    if len(sys.argv) < 2:
        sys.exit("usage: python tools/container.py <command> [arguments...]")
    # Mounted Windows folders are slow
    build = f"crash-warped-build-{sha256(str(ROOT).encode())[:12]}"
    folders = ["-v", f"{ROOT}:/work", "-v", f"{build}:/work/build"]
    command = ["docker", "run", "--rm", "-i", "--network", "none", "--platform", "linux/amd64", *folders]
    if sys.stdin.isatty() and sys.stdout.isatty():
        command.append("-t")
    sys.exit(subprocess.run([*command, image(), *map(in_container, sys.argv[1:])]).returncode)


if __name__ == "__main__":
    main()
