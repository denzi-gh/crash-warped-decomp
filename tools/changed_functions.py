#!/usr/bin/env python3
"""Show which functions compile to other code than before."""
import argparse
import contextlib
import subprocess
import sys
import tarfile
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import named_object
import original
from compile_c import CompileError, compile_with_names
from psyq_object import FormatError
from setup import ROOT

CODE = ["src", "include", original.SYMBOLS.as_posix()]


def git(*command):
    return subprocess.run(["git", *command], cwd=ROOT, stdout=subprocess.PIPE, check=True).stdout


def archive_of(commit):
    """Where this branch left the commit."""
    start = git("merge-base", "HEAD", commit).decode().strip()
    return git("archive", start, "--", *CODE)


def address_of(symbol):
    """Static variables of functions are numbered."""
    name, is_numbered, _ = symbol.name.partition(".")
    return original.address_in(name) if is_numbered else original.address_of(name)


class CompiledFile:
    def __init__(self, source):
        self.sections, self.symbols = named_object.read(*compile_with_names(source)[0])
        functions = sorted((s for s in self.symbols if s.section == ".text"), key=lambda symbol: symbol.offset)
        ends = [*(function.offset for function in functions[1:]), len(self.sections[".text"].content)]
        for function, end in zip(functions, ends):
            function.size = end - function.offset
        self.functions = functions

    def content(self, symbol):
        """Bytes, and what they point to."""
        if symbol.common_size is not None:
            return symbol.common_size
        section, end = self.sections[symbol.section], symbol.offset + symbol.size
        patches = [patch for patch in section.patches if symbol.offset <= patch.offset < end]
        targets = [(patch.offset - symbol.offset, self.target(patch)) for patch in patches]
        return symbol.section, symbol.alignment, bytes(section.content[symbol.offset : end]), targets

    def target(self, patch):
        symbol, distance = patch.symbol, patch.addend
        if symbol is None:
            symbol = [function for function in self.functions if function.offset <= distance][-1]
            distance -= symbol.offset
        if "$" in symbol.name:  # string or jump table
            return self.content(symbol), distance
        address = address_of(symbol)
        return address + distance if address else (*symbol.name.partition(".")[:2], distance)


def code_in(folder):
    """Name and content of every function and variable."""
    original.named_addresses.cache_clear()
    with contextlib.chdir(folder), ThreadPoolExecutor() as pool:
        sources = sorted(Path("src").rglob("*.c"))
        found = {}
        for source, file in zip(sources, pool.map(CompiledFile, sources)):
            for symbol in file.symbols:
                if symbol.section and "$" not in symbol.name:
                    name, is_numbered, _ = symbol.name.partition(".")
                    place = address_of(symbol) or (source, name, is_numbered)
                    found.setdefault(place, (f"{source}: {name}", []))[1].append(file.content(symbol))
    return found


def differences(before, after):
    for place, (name, content) in after.items():
        if place not in before:
            yield f"{name}: new"
        elif content != before[place][1]:
            yield f"{name}: changed"
    for place in before.keys() - after.keys():
        yield f"{before[place][0]}: removed"


def compare_with(archive):
    with tempfile.TemporaryDirectory() as folder:
        with tarfile.open(fileobj=archive, mode="r|") as files:
            files.extractall(folder, filter="data")
        before, after = code_in(folder), code_in(".")
    found = sorted(differences(before, after))
    print(*found, f"{len(found)} of {len(before.keys() | after.keys())} functions and variables differ", sep="\n")
    return bool(found)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("commit", nargs="?", default="origin/main", help="HEAD for changes without a commit")
    commit = parser.parse_args().commit
    try:
        if commit == "-":  # in the container, without git
            sys.exit(compare_with(sys.stdin.buffer))
        command = [sys.executable, "tools/container.py", "python", "tools/changed_functions.py", "-"]
        sys.exit(subprocess.run(command, cwd=ROOT, input=archive_of(commit)).returncode)
    except (CompileError, FormatError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
