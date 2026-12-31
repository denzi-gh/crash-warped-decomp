#!/usr/bin/env python3
"""Compare the variables of all C files with each other."""
import argparse
import re
import sys
from dataclasses import dataclass
from functools import cache
from itertools import groupby, pairwise, product
from pathlib import Path

import original
from place_c import JUMP_TABLE, read_unit

LINE = re.compile(r"^glabel (\w+)$|\*/ +(\w+) +(?:\$(\w+))?(.*)$", re.M)
ACCESS = re.compile(r", %(lo|gp_rel)\((\w+)(?: ([+-]) (0x[0-9A-F]+))?\)\(\$(\w+)\)")
WIDTHS = {"lb": 1, "lbu": 1, "lh": 2, "lhu": 2, "lw": 4, "sb": 1, "sh": 2, "sw": 4}
STORES = ("sb", "sh", "sw", "swl", "swr")


@dataclass(frozen=True)
class Variable:
    address: int
    end: int
    name: str
    section: str
    file: int  # address of its first function
    unit: str
    has_order: bool
    users: frozenset | None  # None for all functions

    def __str__(self):
        return f"{self.name} in {Path(self.unit).stem}.c"


@dataclass(frozen=True)
class Access:
    """Load or store in the game."""

    function: str
    start: int
    end: int
    is_direct: bool  # without an index


def users_of(place, compiled):
    """Functions that can see a variable."""
    if next(symbol for symbol in compiled.symbols if symbol.name == place.name).is_global:
        return None
    if "." not in place.name:
        return frozenset(compiled.original)
    used = {
        f.name: [compiled.target(patch)[0] for patch in compiled.patches_of(f)] for f in compiled.functions.values()
    }
    return frozenset(name for name, places in used.items() if place in places)


def variables_of(unit, compiled):
    file = min((place.address for place in compiled.functions.values() if place.address), default=0)
    for place in compiled.variables:
        if address := compiled.found.get(place):
            name = compiled.shown(place)
            has_order = place in compiled.places.get(place.section, ())  # the linker sorts the others
            users = users_of(place, compiled)
            yield Variable(address, address + place.size, name, place.section, file, unit, has_order, users)


def extern_variables_of(unit, compiled):
    for place in compiled.named.values():
        if place.section is None and place.address:
            yield Variable(place.address, place.address + place.size, place.name, None, 0, unit, False, None)


def overlaps(variables):
    for one, other in pairwise(sorted(variables, key=lambda variable: variable.address)):
        if one.end > other.address:
            yield f"{one} and {other} overlap"


def is_loaded_over(one, other):
    """The main program loads WARPSCUS.BIN there."""
    is_table = one.unit == "warpscus" and one.name == JUMP_TABLE
    return is_table and other.unit != "warpscus" and other.address >= one.address


def contradictions(variables, extern_variables):
    """A shared variable has one address."""
    for one, other in product(variables, extern_variables):
        if one.address < other.end and other.address < one.end and not is_loaded_over(one, other):
            if one.users is not None:
                yield f"{one} is static, but {Path(other.unit).stem}.c has {other.name}"
            elif one.address != other.address:
                yield f"{one} and {other} overlap"


def wrong_order(variables):
    """Files keep their order in every section."""
    ordered = sorted((v for v in variables if v.has_order and v.file), key=lambda v: v.address)
    for _, group in groupby(ordered, key=lambda v: v.section):
        for one, other in pairwise(group):
            if one.file > other.file:
                yield f"{one} comes before {other}, but its functions come later"


def too_small(variables, accesses):
    for variable in variables:
        if any(variable.address <= access.start < variable.end < access.end for access in accesses):
            yield f"{variable} is smaller than in the game"


def hidden(variables, accesses):
    """Only some functions see static variables."""
    for variable in variables:
        found = {a.function for a in accesses if a.is_direct and variable.address <= a.start < variable.end}
        if variable.users is not None and (others := found - variable.users):
            yield f"{variable} is static, but {min(others)} uses it"


def accesses_in(text, is_compiled=True):
    """Assembly uses $gp for something else."""
    function, high = "", set()  # registers with half an address
    for name, instruction, register, rest in LINE.findall(text):
        if name:
            function, high = name, set()
        access = ACCESS.match(rest)
        is_ours = access and (is_compiled or access[1] == "lo")
        if is_ours and instruction in WIDTHS and (address := original.address_of(access[2])):
            start = address + int((access[3] or "") + (access[4] or "0"), 16)
            is_direct = access[1] == "gp_rel" or access[5] in high
            yield Access(function, start, start + WIDTHS[instruction], is_direct)
        if instruction == "lui" and "%hi(" in rest:
            high.add(register)
        elif instruction not in STORES:
            high.discard(register)


@cache
def all_accesses():
    files = original.SPLIT.rglob("*.s")
    return {access for path in files for access in accesses_in(path.read_text(), path.parent.name != "assembly")}


def problems(files, accesses):
    """Compiled files by unit."""
    variables = [variable for unit, compiled in files.items() for variable in variables_of(unit, compiled)]
    extern_variables = [other for unit, compiled in files.items() for other in extern_variables_of(unit, compiled)]
    yield from overlaps(variables)
    yield from contradictions(variables, extern_variables)
    yield from wrong_order(variables)
    yield from too_small(variables, accesses)
    yield from hidden(variables, accesses)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("units", nargs="*", help="C files, such as game/80011F68")
    args = parser.parse_args()
    files = {unit: read_unit(unit) for unit in args.units}
    if found := list(problems(files, all_accesses())):
        sys.exit("\n".join(found))
    args.output.touch()


if __name__ == "__main__":
    main()
