#!/usr/bin/env python3
"""Show a function of the game and what belongs to it."""
import argparse
import json
import re
import sys
from functools import cache

import find_assembly
import original

LINE = re.compile(r"/\* \w+ \w{8} \w{8} \*/ {1,2}(.*)")
NAME = re.compile(r"(?<![$%.\w])[A-Za-z_]\w*")
POINTER = re.compile(r"^dlabel (\w+)$|\.word (\w+)$", re.M)
PRINTED = re.compile(r"[ -~\n\r\t]{3,}")


@cache
def functions():
    """Address and instructions by name."""
    files = set(original.files_by_function().values())
    return {name: (address, code) for file in files for name, address, code in find_assembly.functions(file)}


def names_in(function):
    """Functions that it calls, everything else."""
    called, used = set(), set()
    for instruction, operands in functions()[function][1]:
        names = called if instruction[0] in "bj" else used
        names.update(NAME.findall(operands))
    return called, used


def users_of(name):
    """Functions and data that use this name."""
    users = [user for user in functions() if name in set.union(*names_in(user))]
    return sorted(users, key=lambda user: functions()[user][0]), sorted(tables_with(name))


def tables_with(name):
    for path in original.SPLIT.rglob("data/**/*.s"):
        table = None
        for label, target in POINTER.findall(path.read_text()):
            table = label or table
            if target == name:
                yield table


def text_at(name):
    """Only if it looks like text."""
    text = original.content_at(original.address_of(name), 200).partition(b"\0")[0].decode("latin-1")
    return json.dumps(text) if PRINTED.fullmatch(text) else ""


def lines_of(name):
    path = original.files_by_function()[name]
    text = re.search(rf"^glabel {name}$(.*?)^endd?label {name}$", path.read_text(), re.M | re.S)[1]
    return [LINE.sub(r"\1", line).rstrip() for line in text.splitlines() if line.strip()]


def report(name):
    unit = original.files_by_function()[name].relative_to(original.SPLIT).with_suffix("")
    callers, tables = users_of(name)
    called, used = names_in(name)
    data = [f"{other} {text_at(other)}".strip() for other in sorted(used)]
    yield f"{name}, {len(functions()[name][1])} instructions, {unit}"
    for title, names in ("used by", callers), ("in data", tables), ("calls", sorted(called)), ("uses", data):
        if names:
            yield f"{title}: {', '.join(names)}"
    yield from ("", *lines_of(name))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name")
    args = parser.parse_args()
    if args.name not in original.files_by_function():
        sys.exit(f"{args.name} is not a function of the game")
    print("\n".join(report(args.name)))


if __name__ == "__main__":
    main()
