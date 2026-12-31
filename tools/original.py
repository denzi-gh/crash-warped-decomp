"""Read the game and its split."""
import re
import struct
from bisect import bisect_left
from dataclasses import dataclass
from functools import cache
from pathlib import Path

SPLIT = Path("asm/us")
SYMBOLS = Path("config/us/symbols.txt")
MATCHING = Path("config/us/matching.txt")
EXPLAINED = Path("config/us/explained.txt")
IMAGES = {  # without uninitialized variables
    Path("orig/us/SCUS_942.44"): range(0x8000F800, 0x80060A38),
    Path("orig/us/WARPSCUS.BIN"): range(0x8006EA78, 0x80072278),
}
SECTIONS = {
    ("main", ".rdata"): range(0x80010000, 0x8001101C),
    ("main", ".text"): range(0x8001101C, 0x8005BBD8),
    ("main", ".data"): range(0x8005BBD8, 0x80060878),
    ("main", ".sdata"): range(0x80060878, 0x80060A38),
    ("main", ".sbss"): range(0x80060A38, 0x80060B60),
    ("main", ".bss"): range(0x80060B60, 0x8006EA78),
    ("warpscus", ".rdata"): range(0x8006EA78, 0x8006EB2C),
    ("warpscus", ".text"): range(0x8006EB2C, 0x800721E8),
    ("warpscus", ".data"): range(0x800721E8, 0x80072278),
}
RAM = range(0x80010000, 0x80200000)
GAME = range(SECTIONS["main", ".rdata"].start, SECTIONS["warpscus", ".data"].stop)
INSTRUCTION = re.compile(r"/\* \w+ \w{8} (\w{8}) \*/.*")
REFERENCE = re.compile(r"(?:%(?:hi|lo|gp_rel)\(|\bjal +)(\w+)(?: ([+-]) (0x[0-9A-F]+))?")
VALUE = re.compile(r"/\* \w+ (\w{8}) .*?\*/ \.(\w+) ")
LABEL = re.compile(r"^[dg]label \w+\n\s+/\* (?:\w+ )?(\w{8}) |\bD_([0-9A-F]{8})\b", re.M)
SIZES = {"byte": 1, "short": 2, "word": 4}


@dataclass
class Function:
    address: int
    code: bytes
    references: dict  # offset: name, distance


def content_at(address, size):
    for path, addresses in IMAGES.items():
        if address in addresses:
            return path.read_bytes()[address - addresses.start : min(address + size, addresses.stop) - addresses.start]
    return b""


def section_at(address):
    """Program and section."""
    return next((names for names, addresses in SECTIONS.items() if address in addresses), (None, None))


def read_functions(text):
    functions = {}
    for name, address, body in re.findall(r"^glabel (\w+)\n\s+/\* \w+ (\w{8})(.*?)^endlabel", text, re.M | re.S):
        instructions = list(INSTRUCTION.finditer(f"/* 0 {address}{body}"))
        code = bytes.fromhex("".join(instruction[1] for instruction in instructions))
        found = {4 * i: reference for i, line in enumerate(instructions) if (reference := REFERENCE.search(line[0]))}
        references = {i: (r[1], int((r[2] or "") + (r[3] or "0"), 16)) for i, r in found.items()}
        functions[name] = Function(int(address, 16), code, references)
    return functions


@cache
def files_by_function():
    """File of the split for every function."""
    found = {}
    for path in SPLIT.rglob("*.s"):
        if "data" not in path.relative_to(SPLIT).parts:
            found |= dict.fromkeys(re.findall(r"^glabel (\w+)", path.read_text(), re.M), path)
    return found


@cache
def functions_of(path):
    return read_functions(path.read_text())


def replace_code(text, name, code):
    before, function, after = re.split(rf"(^glabel {name}\n.*?^endlabel {name}$)", text, maxsplit=1, flags=re.M | re.S)
    words = iter(struct.unpack(f"<{len(code) // 4}I", code))
    return before + INSTRUCTION.sub(lambda _: f".word 0x{next(words):08X}", function) + after


def constants_of(split):
    """Address and content of a file's constants."""
    values = [(int(address, 16), kind) for address, kind in VALUE.findall(split.read_text())]
    start, (last, kind) = values[0][0], values[-1]
    end = last + (SIZES.get(kind) or content_at(last, 1000).index(0) + 1)
    return start, content_at(start, end - start)


@cache
def labels():
    """Where something begins or ends."""
    found = {int("".join(address), 16) for path in SPLIT.rglob("*.s") for address in LABEL.findall(path.read_text())}
    ends = {addresses.stop for addresses in SECTIONS.values()}
    return sorted(found | ends | set(named_addresses().values()))


def next_label(address):
    return labels()[bisect_left(labels(), address)]


def is_longer(end, more_padding=0):
    """Something other than padding follows."""
    rest = content_at(end, next_label(end) - end)
    return any(rest) or len(rest) > -end % 4 + more_padding


def matching():
    return [line for line in MATCHING.read_text().splitlines() if line and not line.startswith("#")]


@cache
def named_addresses():
    return {name: int(address, 16) for name, address in re.findall(r"^(\w+) = 0x(\w+);", SYMBOLS.read_text(), re.M)}


def address_of(name):
    return named_addresses().get(name) or address_in(name)


def address_in(name):
    """Names of the split contain their address."""
    automatic = re.fullmatch(r"(?:func|D|jtbl)_([0-9A-F]{8})", name)
    return int(automatic[1], 16) if automatic and int(automatic[1], 16) in RAM else None
