"""Measure which data of the game is in C."""
from dataclasses import dataclass
from itertools import groupby

import original
from place_c import COMPILED, CONSTANTS, read_unit

LIBRARIES = "psyq"
DATA_OF_LIBRARIES = range(0x80010880, 0x8001101C), range(0x8005BBD8, 0x8005BC58), range(0x8005DDC4, 0x80060878)
DATA_OF_ASSEMBLY = range(0x8005C91C, 0x8005D370)
CODE = range(0x8005D370, 0x8005DDC4)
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


def category_at(address):
    if any(address in addresses for addresses in DATA_OF_LIBRARIES):
        return LIBRARIES
    if address in DATA_OF_ASSEMBLY:
        return "assembly"
    return "warpscus" if original.section_at(address)[0] == "warpscus" else "game"


def data_addresses():
    for (_, section), addresses in original.SECTIONS.items():
        if section in CONSTANTS:
            yield from (address for address in addresses if not any(address in other for other in (CODE, *REST)))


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
