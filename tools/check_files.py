#!/usr/bin/env python3
"""Check the file starts."""
import re
import sys
from collections import defaultdict
from dataclasses import dataclass
from itertools import combinations
from pathlib import Path

import yaml

CONFIG = Path("config/us/scus_942.44.yaml")
SYMBOLS = Path("config/us/symbols.txt")
ASSEMBLY = Path("asm/us/main")
SDATA, SBSS = range(0x80060878, 0x80060A38), range(0x80060A38, 0x80060B60)


@dataclass
class Function:
    address: int
    through_gp: set
    stored_by_address: set
    mentioned: set


@dataclass
class Constant:
    address: int
    is_table: bool


@dataclass
class Trace:
    """What two functions show about their files."""
    first: int
    last: int
    same_file: bool
    reason: str

    def crossed_by(self, starts):
        return any(self.first < start <= self.last for start in starts)

    def contradicts(self, starts):
        return self.crossed_by(starts) == self.same_file


class MissingEvidence(Exception):
    pass


def read_split(text, kinds):
    """Name, start and end."""
    main = yaml.safe_load(text)["segments"][1]
    parts = [part if isinstance(part, list) else [part.get("start"), None, None] for part in main["subsegments"]]
    split = []
    for part, following in zip(parts, parts[1:]):
        if part[1] in kinds and part[2].startswith("game/"):
            split.append((part[2], *(main["vram"] + offset - main["start"] for offset in (part[0], following[0]))))
    if any(one[2] != other[1] for one, other in zip(split, split[1:])):
        raise MissingEvidence("the files of the game do not follow each other")
    return split


def read_all_functions(split, names):
    functions = []
    for name, start, end in split:
        text = read(ASSEMBLY / f"{name}.s")
        if re.findall(r"/\* \w+ (\w{8}) \w{8} \*/", text) != [f"{address:08X}" for address in range(start, end, 4)]:
            raise MissingEvidence(f"{name}: instructions are missing")
        functions += read_functions(text, names)
    return functions


def read_all_constants(split):
    constants = []
    for name, start, end in split:
        text = read(ASSEMBLY / f"data/{name}.rodata.s")
        if len("".join(re.findall(r"/\* (?:\w+ \w{8} )?([0-9A-F]{8,}) \*/", text))) != 2 * (end - start):
            raise MissingEvidence(f"{name}: constants are missing")
        constants += read_constants(text)
    return constants


def read(path):
    if not path.exists():
        raise MissingEvidence(f"{path} is missing, run configure.py")
    return path.read_text()


def read_functions(text, names):
    functions = []
    for body in re.split(r"^glabel ", text, flags=re.M)[1:]:
        function = Function(int(re.search(r"/\* \w+ (\w{8}) ", body)[1], 16), set(), set(), set())
        accesses = re.findall(r"\*/ +(\w+) .*%(gp_rel|lo)\((\w+).*?\)(\(\$\w+\))?", body)
        expected = re.findall(r"(?<!\(0x1F80\w{4} & 0xFFFF\))(\(\$(?:gp|at)\))", body)
        if expected != [access[3] for access in accesses if access[3] in ("($gp)", "($at)")]:
            raise MissingEvidence(f"{function.address:08X}: unknown access through $gp or $at")
        for operation, kind, symbol, register in accesses:
            address = int(names.get(symbol) or symbol[-8:], 16)
            function.mentioned.add(address)
            if kind == "gp_rel":
                function.through_gp.add(address)
            elif operation.startswith("s") and register == "($at)":
                function.stored_by_address.add(address)
        functions.append(function)
    return functions


def read_constants(text):
    constants = []
    bodies = re.findall(r"^dlabel (\w+)\n\s+/\* \w+ (\w{8})(.*?)^enddlabel", text, re.M | re.S)
    if len(bodies) != text.count("\ndlabel "):
        raise MissingEvidence("a constant has no end")
    for name, address, body in bodies:
        constants.append(Constant(int(address, 16), ".word .L" in body))
        if constants[-1].is_table != name.startswith("jtbl_"):
            raise MissingEvidence(f"{name}: unknown kind of constant")
    return constants


def variable_traces(functions):
    owners = defaultdict(list)
    for function in functions:
        for variable in function.through_gp:
            owners[variable].append(function.address)
    for variable, users in owners.items():
        yield Trace(min(users), max(users), True, f"{variable:08X} is reached through $gp")
    for section in SDATA, SBSS:
        for one, other in combinations(sorted(owners.keys() & set(section)), 2):
            if max(owners[one]) > min(owners[other]):
                yield Trace(min(owners[other]), max(owners[one]), True, f"{one:08X} comes before {other:08X}")
    for function in functions:
        for variable in function.stored_by_address & owners.keys():
            for owner in owners[variable]:
                first, last = sorted((function.address, owner))
                yield Trace(first, last, False, f"{variable:08X} is stored without $gp")


def constant_traces(functions, constants):
    users = [[f.address for f in functions if c.address in f.mentioned] for c in constants]
    for i, j in combinations(range(len(constants)), 2):
        one, other = constants[i], constants[j]
        if users[i] and users[j] and max(users[i]) > min(users[j]):
            yield Trace(min(users[j]), max(users[i]), True, f"{one.address:08X} comes before {other.address:08X}")
        following = next((u for u in users[j:] if u), None)
        if one.is_table and following:
            if not other.is_table:
                reason = f"string {other.address:08X} follows jump table {one.address:08X}"
                yield Trace(users[i][0], following[0], False, reason)
            elif (other.address - one.address) % 8:
                reason = f"jump tables {one.address:08X} and {other.address:08X} are aligned differently"
                yield Trace(users[i][0], following[0], False, reason)


def possible_starts(functions, traces):
    together = [trace for trace in traces if trace.same_file]
    return [f.address for f in functions if not any(trace.crossed_by([f.address]) for trace in together)]


def fewest_starts(possible, traces):
    starts = []
    for trace in sorted((t for t in traces if not t.same_file), key=lambda t: t.last):
        if not trace.crossed_by(starts):
            starts.append(max(a for a in possible if trace.first < a <= trace.last))
    return starts


def alternatives(start, starts, possible, traces):
    others = [other for other in starts if other != start]
    before = max((other for other in others if other < start), default=possible[0])
    after = min((other for other in others if other > start), default=1 << 32)
    apart = [trace for trace in traces if not trace.same_file and not trace.crossed_by(others)]
    return [a for a in possible if before < a < after and all(trace.crossed_by([a]) for trace in apart)], bool(apart)


def main():
    names = dict(re.findall(r"^(\w+)\s*=\s*0x(\w+)", SYMBOLS.read_text(), re.M))
    try:
        code = read_split(CONFIG.read_text(), ("asm", "c"))
        functions = read_all_functions(code, names)
        constants = read_all_constants(read_split(CONFIG.read_text(), ("rodata", ".rodata")))
    except MissingEvidence as error:
        sys.exit(str(error))

    starts = [start for _, start, _ in code][1:]
    traces = [*variable_traces(functions), *constant_traces(functions, constants)]
    if found := [trace for trace in traces if trace.contradicts(starts)]:
        sys.exit("\n".join(f"{t.first:08X} and {t.last:08X}: {t.reason}" for t in found))
    possible = possible_starts(functions, traces)
    for start in starts:
        places, needed = alternatives(start, starts, possible, traces)
        gaps = [f.address for f in functions if places[0] < f.address < places[-1] and f.address not in places]
        print(f"{start:08X}  {places[0]:08X} to {places[-1]:08X}{'' if needed else ', assumed'}")
        for gap in gaps:
            print(f"          not {gap:08X}")
    print(f"{len(starts) + 1} files, at least {len(fewest_starts(possible, traces)) + 1}")


if __name__ == "__main__":
    main()
