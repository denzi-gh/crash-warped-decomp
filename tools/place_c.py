#!/usr/bin/env python3
"""Place compiled functions at their addresses in the game."""
import argparse
import json
import re
import sys
from bisect import bisect_right
from collections import defaultdict
from dataclasses import dataclass, replace
from itertools import pairwise, product
from pathlib import Path

import named_object
import original
import psyq_object
from psyq_object import R_MIPS_26, R_MIPS_32, R_MIPS_GPREL16, R_MIPS_HI16, R_MIPS_LO16, RELOCATIONS, Symbol

COMPILED = Path("build/us/src")
GP, RAM_START = 0x80060878, 0x80000000
CONSTANTS = (".rdata", ".sdata", ".data")
UNINITIALIZED = (".sbss", ".bss")
JUMP_TABLE = "a jump table"
FIELDS = {
    R_MIPS_32: (0xFFFFFFFF, lambda address: address),
    R_MIPS_26: (0x03FFFFFF, lambda address: address >> 2),
    R_MIPS_HI16: (0xFFFF, lambda address: (address + 0x8000) >> 16),
    R_MIPS_LO16: (0xFFFF, lambda address: address),
    R_MIPS_GPREL16: (0xFFFF, lambda address: address - GP),
}


class Mismatch(Exception):
    pass


@dataclass(frozen=True)
class Place:
    """Function, variable, table or string in C."""

    section: str | None  # None in another file
    start: int
    end: int
    name: str
    alignment: int = 1

    @property
    def address(self):
        """The compiler numbers static variables of functions."""
        name, is_numbered, _ = self.name.partition(".")
        return original.address_in(name) if is_numbered else original.address_of(name)

    @property
    def is_nameless(self):
        """Strings, jump tables, static variables of functions."""
        return self.address is None and ("$" in self.name or "." in self.name)

    @property
    def size(self):
        return self.end - self.start


def signed(word):
    return (word & 0xFFFF ^ 0x8000) - 0x8000


def number(content):
    return int.from_bytes(content, "little")


def is_equal(content, known, game):
    return len(content) == len(game) and all(c == g & k for c, g, k in zip(content, game, known))


def alignment_of(size):
    """Sony's linker looks only at the size."""
    return next(alignment for alignment in (8, 4, 2, 1) if alignment <= size)


def size_in_game(name):
    """Up to the next name."""
    address = original.address_of(name)
    is_variable = original.section_at(address)[1] not in (None, ".text")
    return original.next_label(address + 1) - address if is_variable else 1


class CompiledFile:
    """Strings, tables and some variables have no address of their own."""

    def __init__(self, compiled, functions, matching=()):
        self.original, self.matching = functions, matching
        self.sections, self.symbols = named_object.read(*compiled)
        self.places = {section: list(self.places_in(section)) for section in self.sections}
        self.functions = {place.name: place for place in self.places[".text"]}
        self.variables = [place for section in self.places if section != ".text" for place in self.places[section]]
        self.variables += [
            Place(s.section, 0, s.common_size, s.name, alignment_of(s.common_size))
            for s in self.symbols if s.common_size
        ]  # fmt: skip
        others = [Place(None, 0, s.size or size_in_game(s.name), s.name) for s in self.symbols if s.section is None]
        self.named = {place.name: place for place in [*others, *self.functions.values(), *self.variables]}
        self.certain = {place: place.address for place in self.named.values() if place.address}
        self.found = {place: address for place, address in self.certain.items() if "." not in place.name}
        self.wrong = {}  # function: reason
        for name in sorted(self.functions, key=lambda name: name not in matching):
            if self.has_same_code(name):
                try:
                    self.follow(self.uses_of(name))
                except Mismatch as error:
                    self.wrong[name] = str(error)

    # What the object file says

    def places_in(self, section):
        symbols = [symbol for symbol in self.symbols if symbol.section == section and symbol.common_size is None]
        symbols = sorted(symbols, key=lambda symbol: symbol.offset)
        for symbol, following in pairwise([*symbols, Symbol("", offset=len(self.sections[section].content))]):
            end = symbol.offset + symbol.size if symbol.size else following.offset
            yield Place(section, symbol.offset, end, symbol.name, symbol.alignment)

    def patches_of(self, place):
        return [patch for patch in self.sections[place.section].patches if place.start <= patch.offset < place.end]

    def target(self, patch):
        """Place and distance."""
        if patch.symbol:
            return self.named[patch.symbol.name], patch.addend
        functions = self.places[".text"]
        place = functions[bisect_right(functions, patch.addend, key=lambda place: place.start) - 1]
        return place, patch.addend - place.start

    def content(self, place, addresses):
        """Bytes with these addresses, mask of the known bits."""
        content = self.sections[place.section].content[place.start : place.end]
        known = bytearray(b"\xff" * len(content))
        for patch in self.patches_of(place):
            word = slice(patch.offset - place.start, patch.offset - place.start + 4)
            target, distance = self.target(patch)
            mask, value = FIELDS[RELOCATIONS[patch.kind]]
            if target in addresses:
                filled = number(content[word]) & ~mask | value(addresses[target] + distance) & mask
                content[word] = filled.to_bytes(4, "little")
            else:
                known[word] = (0xFFFFFFFF & ~mask).to_bytes(4, "little")
        return bytes(content), known

    # What the game says about places

    def has_same_code(self, function):
        if function not in self.original:
            return False
        return is_equal(*self.content(self.functions[function], {}), self.original[function].code)

    def uses_of(self, function):
        """Places with their addresses in the game."""
        high, low, patches = defaultdict(list), defaultdict(list), self.patches_of(self.functions[function])
        named = {patch.offset - self.functions[function].start for patch in patches}
        if numbers := {name for at, (name, _) in self.original[function].references.items() if at not in named}:
            raise Mismatch(f"C has a number for {', '.join(sorted(numbers))}")
        for patch in patches:
            kind, use = RELOCATIONS[patch.kind], self.target(patch)
            word = number(self.original[function].code[patch.offset - self.functions[function].start :][:4])
            if kind == R_MIPS_26:
                yield *use, RAM_START | (word & 0x03FFFFFF) << 2
            elif kind == R_MIPS_GPREL16:
                yield *use, GP + signed(word)
            else:
                (high if kind == R_MIPS_HI16 else low)[use].append(word)
        for use, words in low.items():
            for first, second in product(high[use], words):
                yield *use, ((first & 0xFFFF) << 16) + signed(second)

    def follow(self, uses):
        """Accept addresses if everything behind them is right."""
        found, waiting = dict(self.found), list(uses)
        while waiting:
            place, distance, address = waiting.pop()
            start = address - distance
            if place.address is None and not place.is_nameless:
                raise Mismatch(f"{place.name} is not in {original.SYMBOLS}")
            if place in self.certain and place.address != start:
                raise Mismatch(f"{self.shown(place)} is at another address in the game")
            if found.setdefault(place, start) != start:
                raise Mismatch(f"{self.shown(place)} is one in C, but two in the game")
            if place not in self.found:
                if any(self.overlap(place, start, *other) for other in found.items()):
                    raise Mismatch(f"{self.shown(place)} is two in C, but one in the game")
                waiting += self.compare(place, start)
        self.found = found

    def overlap(self, one, start, other, begin):
        return one != other and start < begin + other.size and begin < start + one.size

    def compare(self, place, address):
        """What this content points to."""
        program = original.section_at(next(iter(self.original.values())).address)[0] if self.original else "main"
        ends = {original.section_at(address), original.section_at(address + place.size - 1)}
        if ends != {(program, place.section)}:
            raise Mismatch(f"{self.shown(place)} is not in {place.section} of the game")
        in_file = place in self.places.get(place.section, ())
        if address % (min(4, place.alignment) if in_file else place.alignment):  # files begin at words
            raise Mismatch(f"{self.shown(place)} is not aligned like in the game")
        if place.section not in CONSTANTS:
            return []
        game = original.content_at(address, place.size)
        if not is_equal(*self.content(place, self.certain), game):
            raise Mismatch(f"{self.shown(place)} has other content than in the game")
        if self.has_number_for_address(place, game):
            raise Mismatch(f"{self.shown(place)} has a number for an address")
        more_padding = 4 * (self.alignment_behind(place) == 8)
        if place.name[0] not in "$." and original.is_longer(address + place.size, more_padding):
            raise Mismatch(f"{self.shown(place)} is longer in the game, or the next name is not in {original.SYMBOLS}")
        patches = self.patches_of(place)
        return [(*self.target(patch), number(game[patch.offset - place.start :][:4])) for patch in patches]

    def has_number_for_address(self, place, game):
        words = {*range(place.start, place.end, 4)} - {patch.offset for patch in self.patches_of(place)}
        return any(number(game[offset - place.start :][:4]) in original.GAME for offset in words)

    def alignment_behind(self, place):
        return next((p.alignment for p in self.places[place.section] if p.start > place.start), 1)

    def shown(self, place):
        if "$" not in place.name:
            return re.sub(r"\.\d+$", "", place.name)
        if self.patches_of(place):
            return JUMP_TABLE
        return json.dumps(self.sections[place.section].content[place.start :].partition(b"\0")[0].decode("latin-1"))

    # Checks

    def is_identical(self, function):
        if function not in self.original or function in self.wrong:
            return False
        return self.content(self.functions[function], self.found)[0] == self.original[function].code

    def check_order(self):
        """Unfinished functions can move strings."""
        for places in self.places.values():
            for one, other in pairwise(place for place in places if place in self.found and "$" not in place.name):
                if self.found[one] > self.found[other]:
                    raise Mismatch(f"{self.shown(other)} comes before {self.shown(one)} in the game")

    def check_variables(self):
        for place in self.variables:
            if place.is_nameless:
                continue
            if place.address is None:
                raise Mismatch(f"{place.name} is not in {original.SYMBOLS}")
            uses = self.compare(place, place.address)
            if other := next(
                (p for p, start in self.found.items() if self.overlap(place, place.address, p, start)), None
            ):
                raise Mismatch(f"{self.shown(place)} and {self.shown(other)} overlap")
            self.follow(uses)

    def check_whole_file(self, constants):
        """Every section is one piece of the game."""
        begin, content = constants
        for section in (*CONSTANTS, *UNINITIALIZED):
            whole = Place(section, 0, len(self.sections[section].content) if section in self.sections else 0, section)
            starts = {self.found[place] - place.start for place in self.places.get(section, ()) if place in self.found}
            if section == ".rdata":
                missing = len(content) - whole.size
                starts |= {begin} if content else set()
                if len(starts) > 1 or not 0 <= missing <= -whole.size % 4:  # padding
                    raise Mismatch("all functions match, but the constants do not")
            if whole.size and len(starts) != 1:
                raise Mismatch(f"all functions match, but {section} has no clear place")
            if whole.size:
                self.follow([(place, -place.start, *starts) for place in self.places[section]])  # also unused ones
                self.compare(whole, *starts)

    def put_into(self, text, constants):
        """Split file with compiled functions."""
        if unknown := self.functions.keys() - self.original.keys():
            raise Mismatch(f"{', '.join(sorted(unknown))}: not in this file of the game")
        self.check_variables()
        self.check_order()
        used = [name for name in self.original if name in self.matching]
        for name in used:
            if reason := self.problem_of(name):
                raise Mismatch(f"{name} is in {original.MATCHING}, but {reason}")
            text = original.replace_code(text, name, self.content(self.functions[name], self.found)[0])
        if len(used) == len(self.original):
            self.check_whole_file(constants)
        return text

    def problem_of(self, function):
        if function not in self.functions:
            return "has no C"
        return "" if self.is_identical(function) else self.wrong.get(function, "differs from the game")

    # Comparison in objdiff

    def object_for_comparison(self):
        """ELF with the names of the split."""
        others, patches = {}, []  # objdiff accepts equal offsets otherwise
        code = self.sections[".text"].content[:]
        for function, place in self.functions.items():
            references = self.original[function].references if function in self.original else {}
            spelling = self.spelling(references)
            content, _ = self.content(place, self.found)
            same_code = self.has_same_code(function)
            for patch in self.patches_of(place):
                offset = patch.offset - place.start
                target, distance = self.target(patch)
                if target != place and offset not in references and self.is_identical(function):
                    code[patch.offset : patch.offset + 4] = content[offset : offset + 4]  # number in the split
                    continue
                address = self.found[target] + distance if target in self.found else None
                if address is None and not same_code:
                    address = self.guess(target, distance, spelling)
                name, distance = spelling.get(address, (self.shown(target), distance))
                if name != function:
                    patch = replace(patch, symbol=others.setdefault(name, Symbol(name)), addend=distance)
                patches.append(patch)
        sections = {**self.sections, ".text": psyq_object.Section(code, patches)}
        return psyq_object.write(sections, [*self.symbols, *others.values()])

    def spelling(self, references):
        """Names of the split by address."""
        if unknown := {name for name, _ in references.values() if original.address_of(name) is None}:
            raise Mismatch(f"{', '.join(sorted(unknown))}: old name, run configure.py again")
        return {original.address_of(name) + more: (name, more) for name, more in references.values()}

    def guess(self, place, distance, addresses):
        """Equal content, as long as the code differs."""
        for address in addresses if place.section in CONSTANTS else ():
            try:
                self.compare(place, address - distance)
                return address
            except Mismatch:
                continue
        return None


def constants_behind(split):
    program, *names = split.relative_to(original.SPLIT).with_suffix("").parts
    path = original.SPLIT.joinpath(program, "data", *names).with_suffix(".rodata.s")
    return original.constants_of(path) if path.exists() else (0, b"")


def read_unit(unit):
    """A C file of the build, such as game/80011F68."""
    split = next(original.SPLIT.glob(f"*/{unit}.s"))
    functions = original.read_functions(split.read_text())
    return CompiledFile(named_object.load(COMPILED / f"{unit}.obj"), functions, original.matching())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("use", choices=("compare", "build"))
    parser.add_argument("unit", help="file of the split, such as main/game/80011F68")
    parser.add_argument("object", type=Path, help="from Sony's assembler")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    split = original.SPLIT / f"{args.unit}.s"
    text = split.read_text()
    compiled = CompiledFile(named_object.load(args.object), original.read_functions(text), original.matching())
    try:
        if args.use == "compare":
            args.output.write_bytes(compiled.object_for_comparison())
        else:
            args.output.write_text(compiled.put_into(text, constants_behind(split)))
    except Mismatch as error:
        sys.exit(f"{args.unit}: {error}")


if __name__ == "__main__":
    main()
