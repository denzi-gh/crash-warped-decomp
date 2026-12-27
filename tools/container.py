#!/usr/bin/env python3
"""Run a command in the container."""
import subprocess
import sys

from setup import ROOT, image, sha256


def main():
    if len(sys.argv) < 2:
        sys.exit("usage: python tools/container.py <command> [arguments...]")
    # Mounted Windows folders are slow
    build = f"crash-warped-build-{sha256(str(ROOT).encode())[:12]}"
    folders = ["-v", f"{ROOT}:/work", "-v", f"{build}:/work/build"]
    command = ["docker", "run", "--rm", "-i", "--network", "none", "--platform", "linux/amd64", *folders]
    if sys.stdin.isatty() and sys.stdout.isatty():
        command.append("-t")
    sys.exit(subprocess.run([*command, image(), *sys.argv[1:]]).returncode)


if __name__ == "__main__":
    main()
