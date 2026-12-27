#!/usr/bin/env python3
"""List open functions, the easiest first."""
import argparse
import re
import sys
from pathlib import Path

import original
from c_tree import Unreadable, tree_of
from check_source import COMMENT
from progress import LIBRARIES, proven_assembly
from show_function import functions, names_in


def declared_names():
    """Every word outside of comments."""
    headers = [re.sub(COMMENT, " ", path.read_text(), flags=re.S) for path in Path("include").rglob("*.h")]
    return {name for text in headers for name in re.findall(r"\w+", text)}


def functions_with_c():
    nodes = [node for path in Path("src").rglob("*.c") for node in tree_of(path).root.children]
    functions = [node for node in nodes if node.kind == "FunctionDecl"]
    return {node.name for node in functions if "CompoundStmt" in [child.kind for child in node.children]}


def candidates():
    """Name, file, instructions, names without a declaration."""
    known, done = declared_names(), functions_with_c() | proven_assembly()
    for name, path in original.files_by_function().items():
        unit = path.relative_to(original.SPLIT).with_suffix("")
        if name in done or unit.parts[1] == LIBRARIES:
            continue
        unknown = [other for other in set.union(*names_in(name)) - known if not other.startswith("jtbl_")]
        yield name, str(unit), len(functions()[name][1]), len(unknown)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--count", type=int, default=20)
    parser.add_argument("--file", default="", help="only files with this in their name")
    args = parser.parse_args()
    try:
        found = sorted((c for c in candidates() if args.file in c[1]), key=lambda c: (c[2] + 10 * c[3], c[0]))
    except Unreadable as error:
        sys.exit(f"{error.place[0]}:{error.place[1]}: {error}")
    print(f"{'function':16}{'file':24}{'instructions':>12}{'unknown names':>15}")
    for name, unit, instructions, unknown in found[: args.count]:
        print(f"{name:16}{unit:24}{instructions:>12}{unknown:>15}")
    print(f"{len(found)} open functions")


if __name__ == "__main__":
    main()
