#!/usr/bin/env python3
"""List the functions that no C compiler wrote, with the reason for each one.

usage: python tools/find_assembly.py      (after configure.py)

A function without a reason is not listed. That does not prove that it was C.
"""
import re
from pathlib import Path

PROGRAMS = ("asm/us/main/text.s", "asm/us/warpscus/text.s")
LIBRARY_START = 0x80045750  # Sony's libraries follow, they are not part of the search

SAVED = {f"$s{i}" for i in range(8)} | {"$fp"}
ARGUMENTS = {"$a0", "$a1", "$a2", "$a3"}
TEMPORARY = {f"$t{i}" for i in range(10)}
STORES = {"sw", "sh", "sb", "swl", "swr", "swc2"}
COPROCESSOR = re.compile(r"(lwc2|swc2|mtc2|mfc2|ctc2|cfc2|cop2|rtp[st]|nclip|mvmva|avsz[34]|nc[dst]s?|ncc[st]|cdp|cc|dpc[st]|dpcl|intpl|sqr|op|gp[fl])$")


def functions(path):
    name, code = None, []
    for line in Path(path).read_text().splitlines():
        if match := re.match(r"\s*glabel (func_\w+)", line):
            name, code = match[1], []
        elif match := re.search(r"\*/\s+(\S+)\s*([^/]*)", line):
            code.append((match[1], match[2].strip()))
        elif line.startswith("endlabel") and name:
            yield name, code
            name = None


def registers(text):
    return re.findall(r"\$(?:zero|at|v[01]|a[0-3]|t\d|s\d|k[01]|gp|sp|fp|ra)", text)


def split_operands(operation, operands):
    """The register that an instruction sets, and the ones it reads."""
    found = registers(operands)
    if operation in STORES or operation.startswith(("b", "j", "mult", "div", "mtc", "ctc")) or not found:
        return None, found
    return found[0], found[1:]


def reasons(address, code):
    end = address + 4 * len(code)
    saved = {r for operation, operands in code if operation == "sw" and "($sp)" in operands for r in registers(operands)}
    written, read, known = set(), set(), {"$zero", "$sp", "$gp", "$ra", *ARGUMENTS}
    jumped = False  # up to the first jump it is certain what has been set
    for position, (operation, operands) in enumerate(code):
        target, sources = split_operands(operation, operands)
        stack = "($sp)" in operands
        for register in sources:
            if not jumped and register not in known and not (stack and register in SAVED):
                yield f"reads {register} before anything set it"
                known.add(register)
        read.update(sources)
        if target:
            known.add(target)
            if not stack:
                written.add(target)
        jumped = jumped or (position > 0 and code[position - 1][0].startswith(("b", "j")))
        if operation in ("bgez", "beqz") and "$zero" in operands:
            yield "jumps with a branch that is always taken"
        if operation in ("mfc0", "mtc0", "rfe", "syscall"):
            yield "uses the system coprocessor"
        if operation in ("lw", "lh", "lhu", "lb", "lbu", "mflo", "mfhi") and target == "$at":
            yield "uses $at as an ordinary register"
        for data in re.findall(r"%lo\(D_([0-9A-F]{8})\)", operands):
            if end <= int(data, 16) < end + 16:
                yield "keeps its data behind its code"
    if lost := sorted((written & SAVED) - saved):
        yield f"overwrites {' '.join(lost)} without saving"
    if "$gp" in written:
        yield "uses $gp as an ordinary register"
    if written & {"$k0", "$k1"}:
        yield "uses the registers of the interrupt handler"
    if results := sorted((written - read) & TEMPORARY - {"$t0"}):
        yield f"leaves results in {' '.join(results)}"
    if written and not written & {"$v0", "$v1"} and not any(o in STORES or o.startswith("jal") for o, _ in code):
        yield "only sets registers that a C function cannot return"
    if not any(operation in ("j", "jr") for operation, _ in code[-2:]):
        yield "runs on into the next function"
    if any(operation == "jr" and operands not in ("$ra", "$v0") for operation, operands in code):
        yield "jumps through an unusual register"
    if any(operation in ("add", "addi", "sub") for operation, _ in code):
        yield "uses additions that stop on overflow"
    if any(COPROCESSOR.match(operation) for operation, _ in code):
        yield "uses the geometry coprocessor"


def main():
    for path in PROGRAMS:
        for name, code in functions(path):
            address = int(name[5:13], 16)
            if "warpscus" not in path and address >= LIBRARY_START:
                break
            while code[-1][0] == "nop" and code[-2][0] not in ("j", "jr"):  # alignment
                code.pop()
            if found := list(dict.fromkeys(reasons(address, code))):
                print(f"{name} {len(code):5}  {', '.join(found)}")


if __name__ == "__main__":
    main()
