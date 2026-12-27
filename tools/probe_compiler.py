#!/usr/bin/env python3
"""Compare compilers with the game."""
import argparse
import re
import tempfile
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from functools import cache
from pathlib import Path

import psyq_object
from compile_c import ORIGINAL, WARPSCUS, CompileError, compile_to_object, compiler_for, run

SOURCES = Path("tests/compiler")
GP = 0x80060878


@dataclass(frozen=True)
class Program:
    file: Path
    split: Path
    base: int
    header: int

    @cache
    def words(self):
        data = words(self.file.read_bytes()[self.header :])
        return {self.base + 4 * position: word for position, word in enumerate(data)}


PROGRAMS = [
    Program(Path("orig/us/SCUS_942.44"), Path("asm/us/main"), 0x80010000, 0x800),
    Program(Path("orig/us/WARPSCUS.BIN"), Path("asm/us/warpscus"), 0x8006EA78, 0),
]

# PsyQ release: version
GCC_VERSIONS = {"4.0": "2.7.2", "4.1": "2.7.2 cygnus", "4.3": "2.8.0", "4.4": "2.8.1", "4.5": "2.91.66", "4.6": "2.95.2"}
ASPSX_VERSIONS = {"4.0": "2.56", "4.1": "2.67", "4.3": "2.77", "4.4": "2.79", "4.5": "2.81", "4.6": "2.86"}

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


class MissingAddress(Exception):
    pass


def words(data):
    data += bytes(-len(data) % 4)
    return [int.from_bytes(data[i : i + 4], "little") for i in range(0, len(data), 4)]


def original_words(address, count):
    game = next(program.words() for program in PROGRAMS if address in program.words())
    return [game[address + 4 * position] for position in range(count)]


def function_sizes():
    split = "".join(path.read_text() for program in PROGRAMS for path in program.split.rglob("*.s"))
    return {name: int(size, 16) for name, size in re.findall(r"^nonmatching (func_\w+), (0x[0-9A-F]+)$", split, re.M)}


def original_code(source, sizes):
    names = DEFINITION.findall(source.read_text())
    address = start = int(names[0][5:], 16)
    for name in names:
        if int(name[5:], 16) != address:
            raise ValueError(f"{source}: {name} does not follow the function before it")
        address += sizes[name]
    return original_words(start, (address - start) // 4)


def link(obj, name, source_text):
    """Words of each section."""
    sections, symbols = psyq_object.read(obj)
    places = {".text": name[-8:], **dict(re.findall(r"(\.rodata|\.sdata) at 0x([0-9A-F]{8})", source_text))}
    filled = {psyq_object.SECTIONS[section][0] for section, part in sections.items() if part.content}
    if unplaced := filled - places.keys():
        raise MissingAddress(f"{name}: no address for {', '.join(sorted(unplaced))}")
    addresses = {m[0]: m[1] for m in ADDRESS.finditer(source_text) if m[0] != name}
    script = [f"_gp = 0x{GP:08X};", *(f"{symbol} = 0x{address};" for symbol, address in addresses.items())]
    script.append("SECTIONS {")
    script += [f"{section} 0x{address} : SUBALIGN(4) {{ *({section}) }}" for section, address in places.items()]
    script.append("}")
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        (work / "in.o").write_bytes(psyq_object.write(sections, symbols))
        (work / "link.ld").write_text("\n".join(script))
        run(["mipsel-linux-gnu-ld", "-EL", "-T", f"{work}/link.ld", "-o", f"{work}/out.elf", f"{work}/in.o"])
        built = {}
        for section in filled:
            run(["mipsel-linux-gnu-objcopy", "-O", "binary", "-j", section, f"{work}/out.elf", f"{work}/out.bin"])
            built[int(places[section], 16)] = words((work / "out.bin").read_bytes())
        return built


def source_of(name, folder=SOURCES):
    return next(folder.rglob(f"{name}.c"))


def build(name, compiler=None, folder=SOURCES):
    source = source_of(name, folder)
    return link(compile_to_object(source, compiler)[0], name, source.read_text())


def difference(built, original):
    return sum(a != b for a, b in zip(built, original)) + abs(len(built) - len(original))


def compare(name, code, compiler=None, folder=SOURCES):
    """Differing words, constants included."""
    built = build(name, compiler, folder)
    wrong = difference(built.pop(int(name[-8:], 16)), code)
    return wrong + sum(difference(part, original_words(address, len(part))) for address, part in built.items())


def disassemble(code, address):
    with tempfile.NamedTemporaryFile() as file:
        file.write(b"".join(w.to_bytes(4, "little") for w in code))
        file.flush()
        options = ["-D", "-b", "binary", "-m", "mips:3000", "-EL", "-z", f"--adjust-vma={address}"]
        listing = run(["mipsel-linux-gnu-objdump", *options, file.name])
    return [" ".join(line.split("\t")[2:]) for line in listing.splitlines() if re.match(r"\s*[0-9a-f]+:\t", line)]


def print_diff(name, compiler, original):
    import difflib

    address, built = int(name[-8:], 16), build(name, compiler)
    ours, theirs = disassemble(built.pop(address), address), disassemble(original, address)
    for tag, a0, a1, b0, b1 in difflib.SequenceMatcher(None, theirs, ours, autojunk=False).get_opcodes():
        for i in range(max(a1 - a0, b1 - b0)):
            left = theirs[a0 + i] if a0 + i < a1 else ""
            right = ours[b0 + i] if b0 + i < b1 else ""
            print(f"{'  ' if tag == 'equal' else '* '}{address + 4 * (a0 + i):08X}  {left:36}{right}")
    for start, constants in built.items():
        for i, (left, right) in enumerate(zip(original_words(start, len(constants)), constants)):
            print(f"{'  ' if left == right else '* '}{start + 4 * i:08X}  {left:<36X}{right:X}")


def table(names, columns, originals):
    def score(job):
        name, title = job
        try:
            compiler = compiler_for(source_of(name)).but(**columns[title])
            return compare(name, originals[name], compiler)
        except (CompileError, psyq_object.FormatError, MissingAddress) as error:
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
    for title, compiler in ("SCUS_942.44", ORIGINAL), ("WARPSCUS.BIN", WARPSCUS):
        if not (part := [name for name in names if compiler_for(source_of(name)) == compiler]):
            continue
        matching = [sum(scores[name, column] == 0 for name in part) for column in columns]
        print(f"{title:13} {len(part):5} |", *(f"{count:>{width}}" for count in matching))
    for error in errors[:3]:
        print(error)


def variants(kind, changes):
    if kind == "gcc":
        return {version: {**changes, "gcc": release} for release, version in GCC_VERSIONS.items()}
    if kind == "aspsx":
        return {version: {**changes, "aspsx": release} for release, version in ASPSX_VERSIONS.items()}
    if kind == "small-data":
        return {f"-G{size}": {**changes, "small_data": size} for size in (0, 1, 2, 3, 4, 5, 6, 8, 9, 15, 16)}
    return {" ".join(flags) or "none": {**changes, "flags": flags} for flags in FLAGS}


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("functions", nargs="*")
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--vary", choices=("gcc", "aspsx", "small-data", "flags"), default="gcc")
    output.add_argument("--diff", action="store_true")
    parser.add_argument("--gcc", default=ORIGINAL.gcc, choices=GCC_VERSIONS)
    parser.add_argument("--aspsx", default=ORIGINAL.aspsx, choices=ASPSX_VERSIONS)
    parser.add_argument("--flags", default=" ".join(ORIGINAL.flags))
    args = parser.parse_args()
    if "-G" in args.flags:
        parser.error("--vary small-data tries other sizes")

    known = sorted(p.stem for p in SOURCES.rglob("func_*.c"))
    if unknown := [name for name in args.functions if name not in known]:
        parser.error(f"no file in {SOURCES} for {', '.join(unknown)}")
    names = args.functions or known
    sizes = function_sizes()
    originals = {name: original_code(source_of(name), sizes) for name in names}
    changes = {"gcc": args.gcc, "aspsx": args.aspsx, "flags": tuple(args.flags.split())}
    if args.diff:
        for name in names:
            print_diff(name, compiler_for(source_of(name)).but(**changes), originals[name])
    else:
        table(names, variants(args.vary, changes), originals)


if __name__ == "__main__":
    main()
