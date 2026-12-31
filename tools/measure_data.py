"""Measure which data of the game is in C."""
from bisect import bisect_right
from collections import defaultdict
from dataclasses import dataclass
from functools import cache
from itertools import groupby

import original
from place_c import COMPILED, CONSTANTS, read_unit

LIBRARIES, HIDDEN_CODE = "psyq", "code"
WITHOUT_C = {
    range(0x80010880, 0x8001101C): LIBRARIES,
    range(0x8005BBD8, 0x8005BC58): LIBRARIES,
    range(0x8005D370, 0x8005DDC4): HIDDEN_CODE,
    range(0x8005DDC4, 0x80060878): LIBRARIES,
}
REST = range(0x8006EB2A, 0x8006EB2C), range(0x80072224, 0x80072278)  # behind the last string and variable


@dataclass
class Data:
    category: str
    size: int
    state: str
    address: int


def matching_places(compiled):
    """Variables, and the data of matching functions."""
    functions = [place for name, place in compiled.functions.items() if name in compiled.matching]
    used = {compiled.target(patch)[0] for function in functions for patch in compiled.patches_of(function)}
    used |= {place for place in compiled.variables if not place.is_nameless}
    return {place for place in used & compiled.found.keys() if place.section in CONSTANTS}


def matching_bytes(compiled):
    """Their addresses, with the padding behind them."""
    compiled.check_variables()
    for place in matching_places(compiled):
        address = compiled.found[place]
        end = address + place.size
        if compiled.content(place, compiled.found)[0] == original.content_at(address, place.size):
            is_longer = original.is_longer(end, 4 * (compiled.alignment_behind(place) == 8))
            yield from range(address, end if is_longer else original.next_label(end))


@cache
def users():
    """Parts of the game by the address they use."""
    found = defaultdict(set)
    for path in original.SPLIT.rglob("*.s"):
        part = path.relative_to(original.SPLIT).with_suffix("").parts[1]
        for function in original.functions_of(path).values():
            for name, distance in function.references.values():
                if address := original.address_of(name):
                    found[address + distance].add(part)
    return sorted(found.items())


def category_at(address):
    for addresses, category in WITHOUT_C.items():
        if address in addresses:
            return category
    if original.section_at(address)[0] == "warpscus":
        return "warpscus"
    _, parts = users()[bisect_right(users(), address, key=lambda item: item[0]) - 1]
    return "assembly" if parts == {"assembly"} else "game"


def data_addresses():
    for (_, section), addresses in original.SECTIONS.items():
        if section in CONSTANTS:
            yield from (address for address in addresses if not any(address in rest for rest in REST))


def measure_data(units):
    """Everything that has a value in the two files."""
    compiled = [read_unit(unit) for unit in units if (COMPILED / f"{unit}.obj").exists()]
    done = {address for file in compiled for address in matching_bytes(file)}

    def about(item):
        position, address = item
        return address - position, category_at(address), "matching" if address in done else "open"

    for (_, category, state), group in groupby(enumerate(data_addresses()), about):
        addresses = [address for _, address in group]
        yield Data(category, len(addresses), state, addresses[0])
