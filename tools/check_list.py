#!/usr/bin/env python3
"""Check that every function in matching.txt has a C file."""
import argparse
import sys
from pathlib import Path

from original import MATCHING, matching, read_functions


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("split", type=Path, nargs="*", help="files of the split that have C")
    args = parser.parse_args()
    names = matching()
    if repeated := {name for name in names if names.count(name) > 1}:
        sys.exit(f"{MATCHING}: {', '.join(sorted(repeated))} is listed twice")
    if missing := set(names) - {name for path in args.split for name in read_functions(path.read_text())}:
        sys.exit(f"{MATCHING}: no C file for {', '.join(sorted(missing))}, or run configure.py again")
    args.output.touch()


if __name__ == "__main__":
    main()
