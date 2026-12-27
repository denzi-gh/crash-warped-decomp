"""Turn an object file of ASPSX into ELF."""
import struct
from dataclasses import dataclass, field

PROGBITS, SYMTAB, STRTAB, RELA, NOBITS = 1, 2, 3, 4, 8
WRITE, ALLOC, EXECUTE, GP_RELATIVE = 1, 2, 4, 0x10000000
SECTIONS = {
    ".rdata": (".rodata", PROGBITS, ALLOC),
    ".text": (".text", PROGBITS, ALLOC | EXECUTE),
    ".data": (".data", PROGBITS, ALLOC | WRITE),
    ".sdata": (".sdata", PROGBITS, ALLOC | WRITE | GP_RELATIVE),
    ".sbss": (".sbss", NOBITS, ALLOC | WRITE | GP_RELATIVE),
    ".bss": (".bss", NOBITS, ALLOC | WRITE),
}
COMMON_SECTIONS = {".sbss": 0xFF03, ".bss": 0xFFF2}
R_MIPS_32, R_MIPS_26, R_MIPS_HI16, R_MIPS_LO16, R_MIPS_GPREL16 = 2, 4, 5, 6, 7
DISTANCE_TO_GP = 30
RELOCATIONS = {
    16: R_MIPS_32, 74: R_MIPS_26, 82: R_MIPS_HI16, 84: R_MIPS_LO16, 100: R_MIPS_GPREL16, DISTANCE_TO_GP: R_MIPS_GPREL16
}
END, BYTES, SWITCH, ZEROS, PATCH, EXPORT, IMPORT, SECTION, LOCAL = 0, 2, 6, 8, 10, 12, 14, 16, 18
FILE_NAME, PROCESSOR, COMMON = 28, 46, 48
FUNCTION_START, VARIABLE, ARRAY = 74, 82, 84
DEBUG_SIZES = {50: 2, 52: 3, 56: 6, 58: 8, 60: 2, 76: 10, 78: 10, 80: 10}


class FormatError(Exception):
    pass


@dataclass
class Symbol:
    name: str
    section: str | None = None
    offset: int = 0
    is_global: bool = True
    common_size: int | None = None


@dataclass
class Patch:
    offset: int
    kind: int
    symbol: Symbol | None
    section: str | None
    addend: int


@dataclass
class Section:
    content: bytearray = field(default_factory=bytearray)
    patches: list = field(default_factory=list)


class Reader:
    def __init__(self, data):
        self.data, self.position = data, 0

    def bytes(self, size):
        self.position += size
        if self.position > len(self.data):
            raise FormatError("the file ends too early")
        return self.data[self.position - size : self.position]

    def number(self, size, signed=False):
        return int.from_bytes(self.bytes(size), "little", signed=signed)

    def text(self):
        return self.bytes(self.number(1)).decode("ascii")

    def address(self):
        """Symbol, section and number."""
        operation = self.number(1)
        if operation == 0:
            return None, None, self.number(4, signed=True)
        if operation == 2:
            return self.number(2), None, 0
        if operation == 4:
            return None, self.number(2), 0
        if operation == 44:
            left, right = self.address(), self.address()
            if left[:2] == (None, None) or right[:2] == (None, None):
                return left[0] or right[0], left[1] or right[1], left[2] + right[2]
        if operation == 46:
            subtracted, address = self.address(), self.address()
            if subtracted[:2] == (None, None):
                return *address[:2], address[2] - subtracted[2]
        raise FormatError(f"unknown address at {self.position}")


def read_variable(reader, record):
    """Name, section and offset."""
    section, offset, _type = reader.number(2), reader.number(4), reader.bytes(8)
    if record == ARRAY:
        reader.bytes(4 * reader.number(2)), reader.text()
    return reader.text(), section, offset


def add_variables(symbols, variables):
    known = {(symbol.name, symbol.section) for symbol in symbols}
    for name, section, offset in variables:
        if section != ".text" and section in SECTIONS and (name, section) not in known:
            symbols.append(Symbol(name, section, offset, is_global=False))


def read(data):
    reader = Reader(data)
    if reader.bytes(4) != b"LNK\x02":
        raise FormatError("not an object file of ASPSX")
    names, sections, symbols, local_symbols, patches, variables = {}, {}, {}, [], [], []
    current = chunk = None
    while (record := reader.number(1)) != END:
        if record == BYTES:
            chunk = len(current.content)
            current.content += reader.bytes(reader.number(2))
        elif record == SWITCH:
            current = sections[names[reader.number(2)]]
        elif record == ZEROS:
            current.content += bytes(reader.number(4))
        elif record == PATCH:
            kind, offset = reader.number(1), chunk + reader.number(2)
            if kind == DISTANCE_TO_GP and names.get(reader.number(4) >> 16) != ".sdata":
                raise FormatError("distance to an unknown place")
            patches.append((current, offset, kind, *reader.address()))
        elif record == EXPORT:
            number, section, offset = reader.number(2), reader.number(2), reader.number(4)
            symbols[number] = Symbol(reader.text(), names[section], offset)
        elif record == IMPORT:
            number = reader.number(2)
            symbols[number] = Symbol(reader.text())
        elif record == SECTION:
            number, _group, _alignment = reader.number(2), reader.number(2), reader.number(1)
            names[number] = reader.text()
            sections[names[number]] = Section()
        elif record == LOCAL:
            section, offset = reader.number(2), reader.number(4)
            local_symbols.append(Symbol(reader.text(), names[section], offset, is_global=False))
        elif record == COMMON:
            number, section, size = reader.number(2), reader.number(2), reader.number(4)
            symbols[number] = Symbol(reader.text(), names[section], common_size=size)
        elif record == FILE_NAME:
            reader.number(2), reader.text()
        elif record == PROCESSOR:
            reader.number(1)
        elif record in DEBUG_SIZES:
            reader.bytes(DEBUG_SIZES[record])
        elif record == FUNCTION_START:
            reader.bytes(28), reader.text()
        elif record in (VARIABLE, ARRAY):
            variables.append(read_variable(reader, record))
        else:
            raise FormatError(f"unknown record {record} at {reader.position - 1}")
    if reader.position != len(data):
        raise FormatError("data after the end")
    if unknown := [name for name in sections if name not in SECTIONS and sections[name].content]:
        raise FormatError(f"unknown sections: {' '.join(unknown)}")
    for section, offset, kind, symbol, base, addend in patches:
        if kind not in RELOCATIONS or (symbol, base) == (None, None):
            raise FormatError(f"unknown kind of address: {kind}")
        section.patches.append(Patch(offset, kind, symbols.get(symbol), names.get(base), addend))
    symbols = [*local_symbols, *symbols.values()]
    add_variables(symbols, [(name, names.get(section), offset) for name, section, offset in variables])
    return sections, symbols


class Strings:
    def __init__(self):
        self.content = bytearray(1)

    def add(self, text):
        self.content += text.encode() + b"\0"
        return len(self.content) - len(text) - 1


def write(sections, symbols):
    order = [name for name in SECTIONS if name in sections]
    index = {name: number for number, name in enumerate(order, 1)}
    strings = Strings()

    entries = [struct.pack("<IIIBBH", 0, 0, 0, 0, 0, 0)]
    entries += [struct.pack("<IIIBBH", 0, 0, 0, 3, 0, index[name]) for name in order]
    numbers = {}
    for symbol in sorted(symbols, key=lambda s: s.is_global):
        numbers[id(symbol)] = len(entries)
        kind = 0 if symbol.section is None else 2 if symbol.section == ".text" else 1
        info = symbol.is_global << 4 | kind
        value, size, section = symbol.offset, 0, index.get(symbol.section, 0)
        if symbol.common_size is not None:
            value, size, section = 8, symbol.common_size, COMMON_SECTIONS[symbol.section]
        entries.append(struct.pack("<IIIBBH", strings.add(symbol.name), value, size, info, 0, section))
    first_global = 1 + len(order) + sum(not s.is_global for s in symbols)

    def relocation(patch):
        number = numbers[id(patch.symbol)] if patch.symbol else index[patch.section]
        return struct.pack("<IIi", patch.offset, number << 8 | RELOCATIONS[patch.kind], patch.addend)

    symtab = len(order) + 1
    parts = [(*SECTIONS[name], sections[name].content, 0, 0, 4, 0) for name in order]
    parts.append((".symtab", SYMTAB, 0, b"".join(entries), symtab + 1, first_global, 4, 16))
    parts.append((".strtab", STRTAB, 0, strings.content, 0, 0, 1, 0))
    for name in order:
        if patches := sections[name].patches:
            content = b"".join(map(relocation, patches))
            parts.append((".rela" + SECTIONS[name][0], RELA, 0, content, symtab, index[name], 4, 12))
    names = Strings()
    parts.append((".shstrtab", STRTAB, 0, names.content, 0, 0, 1, 0))
    name_offsets = [names.add(part[0]) for part in parts]

    body, headers = bytearray(52), [bytes(40)]
    for offset, (_, kind, flags, content, *rest) in zip(name_offsets, parts):
        body += bytes(-len(body) % 4)
        headers.append(struct.pack("<10I", offset, kind, flags, 0, len(body), len(content), *rest))
        if kind != NOBITS:
            body += content
    body += bytes(-len(body) % 4)
    identity = b"\x7fELF\1\1\1".ljust(16, b"\0")
    body[:52] = identity + struct.pack(
        "<HHIIIIIHHHHHH", 1, 8, 1, 0, 0, len(body), 0x1000, 52, 0, 0, 40, len(headers), len(headers) - 1
    )
    return bytes(body) + b"".join(headers)


def convert(data):
    return write(*read(data))
