"""Read an object file with the names in the compiler's assembly."""
import re
from itertools import pairwise

import psyq_object
from psyq_object import R_MIPS_HI16, RELOCATIONS, FormatError

SECTION = re.compile(r"\t(\.(?:text|r?data|sdata))")
USE = re.compile(r"\t(?:\.word|[a-z]\w*)\t([^#]*).*")
DATA = re.compile(r"\t\.(word|half|byte|space|ascii)\t(.*)\n")
CHARACTER = re.compile(r"\\[0-7]{3}|\\?.")
NAME = re.compile(r"(?<![\w$.%])([A-Za-z_$][\w$.]*)([+-]\d+)?")


def save(path, compiled):
    """Object file and the compiler's assembly."""
    for name, content in zip((path, path.with_suffix(".s")), compiled):
        name.write_bytes(content)


def load(path):
    return path.read_bytes(), path.with_suffix(".s").read_bytes()


def uses_in(lines, known):
    """Section, half of an address, name, distance."""
    section = ".text"
    for line in lines:
        if start := SECTION.fullmatch(line):
            section = start[1]
        elif use := USE.fullmatch(line):
            for name, distance in NAME.findall(use[1]):
                if name in known:
                    yield section, "%" in use[1], name, int(distance or 0)


def name_patches(sections, variables, lines):
    """The assembler only knows distances in a section."""
    hidden = {
        name: sorted((p for p in section.patches if p.section not in (None, ".text")), key=lambda p: -p.offset)
        for name, section in sections.items()
    }
    for section, is_half, name, distance in uses_in(lines, variables):
        waiting, variable = hidden[section], variables[name]
        is_pair = waiting and not is_half and RELOCATIONS[waiting[-1].kind] == R_MIPS_HI16
        for patch in [waiting.pop() for _ in range(1 + is_pair) if waiting] or [None]:
            if not patch or (patch.section, patch.addend) != (variable.section, variable.offset + distance):
                raise FormatError(f"{name} is used at an unknown place")
            patch.symbol, patch.section, patch.addend = variable, None, distance
    if any(hidden.values()):
        raise FormatError("a variable without a name is used")


def size_and_alignment(assembly, name):
    if empty := re.search(rf"^\t\.lcomm\t{re.escape(name)},(\d+)$", assembly, re.M):
        size = int(empty[1])
        return size, 4 if size > 2 else size
    label = rf"^(?:\t\.align\t(\d)\n)?{re.escape(name)}:\n((?:{DATA.pattern})*)"
    power, content, *_ = re.search(label, assembly, re.M).groups()
    return sum(bytes_of(*line) for line in DATA.findall(content)), 1 << int(power or 0)


def bytes_of(kind, value):
    if kind == "space":
        return int(value)
    if kind == "ascii":
        return len(CHARACTER.findall(value[1:-1]))
    return {"word": 4, "half": 2, "byte": 1}[kind]


def check_sizes(sections, variables):
    """Only padding belongs to nobody."""
    for section in {".rdata", ".data", ".sdata"} & sections.keys():
        content = sections[section].content
        places = sorted((v.offset, v.offset + v.size, v.name) for v in variables if v.section == section)
        for (_, end, name), (following, *_) in pairwise([*places, (len(content), 0, "")]):
            if following - end not in range(8) or any(content[end:following]):
                raise FormatError(f"the size of {name} is wrong")


def read(obj, assembly):
    """Sections and symbols."""
    sections, symbols = psyq_object.read(obj)
    assembly = assembly.decode("latin-1").replace("\r\n", "\n")
    shared = set(re.findall(r"^\t\.globl\t(\S+)$", assembly, re.M))
    others = dict(re.findall(r"^\t\.extern\t(\S+), (\d+)$", assembly, re.M))
    variables = {s.name: s for s in symbols if s.section not in (None, ".text") and s.common_size is None}
    for name, variable in variables.items():
        variable.is_global = name in shared
        variable.size, variable.alignment = size_and_alignment(assembly, name)
    for symbol in symbols:
        if symbol.section is None:
            symbol.size = int(others.get(symbol.name, 0))
    check_sizes(sections, variables.values())
    name_patches(sections, variables, assembly.splitlines())
    return sections, symbols
