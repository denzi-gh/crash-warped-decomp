#!/usr/bin/env python3
"""Compile the functions of tests/compiler with many compilers and compare them with the game.

usage: python tools/probe_compiler.py [--vary gcc|aspsx|small-data|flags] [function...]   (inside the container)
       python tools/probe_compiler.py --diff <function> [--gcc 2.7.2-psx] [--aspsx 2.56] [--flags=-O1]
"""
import argparse
import re
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

from compile_c import ORIGINAL, CompileError, assemble, compile_to_assembly, run

SOURCES = Path("tests/compiler")
GP = 0x80060878


@dataclass(frozen=True)
class Program:
    file: Path
    split: Path
    base: int  # address of the first byte after the header
    header: int


# The second program is loaded into the memory behind the first one.
PROGRAMS = [
    Program(Path("orig/us/SCUS_942.44"), Path("asm/us/main"), 0x80010000, 0x800),
    Program(Path("orig/us/WARPSCUS.BIN"), Path("asm/us/warpscus"), 0x8006EA78, 0),
]

GCC_VERSIONS = (
    "2.5.7-psx 2.6.0-psx 2.6.3-psx 2.7.0 2.7.1 2.7.2 2.7.2-psx 2.7.2-cdk"
    " 2.7.2.1 2.7.2.2 2.7.2.3 2.8.0-psx 2.8.1-psx 2.91.66-psx 2.95.2-psx"
).split()

# The versions whose output differs, according to maspsx.
ASPSX_VERSIONS = "2.08 2.21 2.34 2.56 2.67 2.77 2.79 2.81 2.86".split()

FLAGS = [
    (),
    ("-O1",),
    ("-O2",),
    ("-O3",),
    ("-O2", "-g"),
    ("-O2", "-funsigned-char"),
    ("-O2", "-fno-builtin"),
    ("-O2", "-mno-split-addresses"),
    ("-O2", "-fno-schedule-insns"),
    ("-O2", "-fno-schedule-insns2"),
    ("-O2", "-fno-strength-reduce"),
    ("-O2", "-fno-delayed-branch"),
    ("-O2", "-fomit-frame-pointer"),
    ("-O2", "-ffast-math"),
    ("-O2", "-mcpu=r3900"),
]

DEFINITION = re.compile(r"^\w[^;\n]*\b(func_[0-9A-F]{8})\([^;\n]*\) \{$", re.M)
ADDRESS = re.compile(r"\b(?:func|D|jtbl)_([0-9A-F]{8})\b")


def original_functions():
    """The words of every function, with the sizes that splat measured."""
    functions = {}
    for program in PROGRAMS:
        data = program.file.read_bytes()
        split = "".join(path.read_text() for path in program.split.rglob("*.s"))
        for name, size in re.findall(r"^nonmatching (func_\w+), (0x[0-9A-F]+)$", split, re.M):
            start = int(name[5:13], 16) - program.base + program.header
            functions[name] = words(data[start : start + int(size, 16)])
    return functions


def original_words(source, functions):
    """The part of the game that a source file stands for: one function, or several that follow each other."""
    names = DEFINITION.findall(source.read_text())
    addresses = [int(name[5:], 16) for name in names]
    code = []
    for name, address in zip(names, addresses):
        if address != addresses[0] + 4 * len(code):
            raise ValueError(f"{source}: {name} does not follow the function before it")
        code += functions[name]
    return code


def words(data):
    return [int.from_bytes(data[i : i + 4], "little") for i in range(0, len(data), 4)]


def link(obj, name, source_text, work):
    """Link an object at its address in the game, so that no relocation has to be ignored."""
    symbols = {m.group(0): m.group(1) for m in ADDRESS.finditer(source_text) if m.group(0) != name}
    script = [f"_gp = 0x{GP:08X};", *(f"{symbol} = 0x{address};" for symbol, address in symbols.items())]
    script.append(f"SECTIONS {{ .text 0x{name[-8:]} : SUBALIGN(4) {{ *(.text) }}")
    for section, address in re.findall(r"(\.rodata|\.sdata) at 0x([0-9A-F]{8})", source_text):
        script.append(f"{section} 0x{address} : SUBALIGN(4) {{ *({section}) }}")
    script.append("}")
    (work / "link.ld").write_text("\n".join(script))
    run(["mipsel-linux-gnu-ld", "-EL", "-T", str(work / "link.ld"), "-o", str(work / "out.elf"), str(obj)])
    run(["mipsel-linux-gnu-objcopy", "-O", "binary", "-j", ".text", str(work / "out.elf"), str(work / "out.bin")])
    return words((work / "out.bin").read_bytes())


def build(name, compiler=ORIGINAL, folder=SOURCES):
    source = folder / f"{name}.c"
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        assembly = compile_to_assembly(source, compiler)
        # Static variables become common symbols, so that the linker can put them at their address in the game.
        assemble(assembly, work / "out.o", compiler, "--use-comm-for-lcomm")
        text = source.read_text() + "".join(header.read_text() for header in folder.glob("*.h"))
        return link(work / "out.o", name, text, work)


def difference(built, original):
    """Number of differing words; a different length counts too."""
    return sum(a != b for a, b in zip(built, original)) + abs(len(built) - len(original))


def disassemble(code, address):
    with tempfile.NamedTemporaryFile() as file:
        file.write(b"".join(w.to_bytes(4, "little") for w in code))
        file.flush()
        listing = run(
            ["mipsel-linux-gnu-objdump", "-D", "-b", "binary", "-m", "mips:3000", "-EL", "-z", f"--adjust-vma={address}", file.name]
        )
    return [" ".join(line.split("\t")[2:]) for line in listing.splitlines() if re.match(r"\s*[0-9a-f]+:\t", line)]


def print_diff(name, compiler, original):
    import difflib

    address = int(name[-8:], 16)
    ours, theirs = disassemble(build(name, compiler), address), disassemble(original, address)
    for tag, a0, a1, b0, b1 in difflib.SequenceMatcher(None, theirs, ours, autojunk=False).get_opcodes():
        for i in range(max(a1 - a0, b1 - b0)):
            left = theirs[a0 + i] if a0 + i < a1 else ""
            right = ours[b0 + i] if b0 + i < b1 else ""
            print(f"{'  ' if tag == 'equal' else '* '}{address + 4 * (a0 + i):08X}  {left:36}{right}")


def table(names, columns, originals):
    """One column for each compiler, with the number of words that differ from the game."""

    def score(job):
        name, title = job
        try:
            return difference(build(name, columns[title]), originals[name])
        except CompileError as error:
            errors.append(f"{name}, {title}: {error}")
            return "error"

    errors = []
    jobs = [(name, title) for name in names for title in columns]
    with ThreadPoolExecutor() as pool:
        scores = dict(zip(jobs, pool.map(score, jobs)))
    width = max(7, *(len(title) + 1 for title in columns))
    print(f"{'function':13} {'words':>5} |", *(f"{title:>{width}}" for title in columns))
    for name in names:
        print(f"{name:13} {len(originals[name]):5} |", *(f"{scores[name, title]:>{width}}" for title in columns))
    matching = [sum(scores[name, title] == 0 for name in names) for title in columns]
    print(f"{'matching':13} {len(names):5} |", *(f"{count:>{width}}" for count in matching))
    for error in errors[:3]:
        print(error)


def variants(kind, compiler):
    if kind == "gcc":
        return {version: compiler.but(gcc=version) for version in GCC_VERSIONS}
    if kind == "aspsx":
        return {version: compiler.but(aspsx=version) for version in ASPSX_VERSIONS}
    if kind == "small-data":
        return {f"-G{size}": compiler.but(small_data=size) for size in (0, 4, 8, 16)}
    return {" ".join(flags) or "none": compiler.but(flags=flags) for flags in FLAGS}


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("functions", nargs="*")
    parser.add_argument("--vary", choices=("gcc", "aspsx", "small-data", "flags"), default="gcc")
    parser.add_argument("--diff", action="store_true")
    parser.add_argument("--gcc", default=ORIGINAL.gcc)
    parser.add_argument("--aspsx", default=ORIGINAL.aspsx)
    parser.add_argument("--flags", default=" ".join(ORIGINAL.flags))
    args = parser.parse_args()

    names = args.functions or sorted(p.stem for p in SOURCES.glob("func_*.c"))
    functions = original_functions()
    originals = {name: original_words(SOURCES / f"{name}.c", functions) for name in names}
    compiler = ORIGINAL.but(gcc=args.gcc, aspsx=args.aspsx, flags=tuple(args.flags.split()))
    if args.diff:
        for name in names:
            print_diff(name, compiler, originals[name])
    else:
        table(names, variants(args.vary, compiler), originals)


if __name__ == "__main__":
    main()
