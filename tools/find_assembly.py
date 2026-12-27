#!/usr/bin/env python3
"""List functions that look handwritten."""
import re
from pathlib import Path

FOLDERS = ("asm/us/main/game", "asm/us/main/assembly", "asm/us/warpscus")

SAVED = {f"$s{i}" for i in range(8)} | {"$fp"}
ARGUMENTS = {"$a0", "$a1", "$a2", "$a3"}
TEMPORARY = {f"$t{i}" for i in range(10)}
STORES = {"sw", "sh", "sb", "swl", "swr", "swc2"}
COPROCESSOR = re.compile(r"(lwc2|swc2|mtc2|mfc2|ctc2|cfc2|cop2|rtp[st]|nclip|mvmva|avsz[34]|nc[dst]s?|ncc[st]|cdp|cc|dpc[st]|dpcl|intpl|sqr|op|gp[fl])$")
PROOF, HINT = "proven", "hint"


def functions(path):
    name, address, code = None, None, []
    for line in path.read_text().splitlines():
        if match := re.match(r"\s*glabel (\w+)", line):
            name, address, code = match[1], None, []
        elif name and (match := re.search(r"/\* \w+ (\w{8}) \w+ \*/\s+(\S+)\s*([^/]*)", line)):
            address = address or int(match[1], 16)
            code.append((match[2], match[3].strip()))
        elif line.startswith(("endlabel", "enddlabel")) and name:
            yield name, address, code
            name = None


def registers(text):
    return re.findall(r"\$(?:zero|at|v[01]|a[0-3]|t\d|s\d|k[01]|gp|sp|fp|ra)", text)


def split_operands(operation, operands):
    found = registers(operands)
    if operation in STORES or operation.startswith(("b", "j", "mult", "div", "mtc", "ctc")) or not found:
        return None, found
    return found[0], found[1:]


def always_taken(code, position):
    operation, operands = code[position]
    # 64-bit shifts of GCC
    is_shift = position >= 4 and code[position - 4][0] == "sll" and code[position - 4][1].endswith(", 26")
    return (operation == "b" or operation == "bgez" and "$zero" in operands) and not is_shift


def reasons(address, code):
    end = address + 4 * len(code)
    saved = {r for operation, operands in code if operation == "sw" and "($sp)" in operands for r in registers(operands)}
    written, read, known = set(), set(), {"$zero", "$sp", "$gp", "$ra", *ARGUMENTS}
    jumped = False
    for position, (operation, operands) in enumerate(code):
        target, sources = split_operands(operation, operands)
        stack = "($sp)" in operands
        for register in sources:
            if not jumped and register not in known and not (stack and register in SAVED):
                yield PROOF if register == "$at" else HINT, f"reads {register} before anything set it"
                known.add(register)
        read.update(sources)
        if target:
            known.add(target)
            if not stack:
                written.add(target)
        jumped = jumped or (position > 0 and code[position - 1][0].startswith(("b", "j")))
        if always_taken(code, position):
            yield PROOF, "jumps with a branch that is always taken"
        if operation in ("lw", "lh", "lhu", "lb", "lbu", "mflo", "mfhi") and target == "$at":
            yield PROOF, "uses $at as an ordinary register"
        if operation in ("add", "addi", "sub", "neg"):
            yield PROOF, "calculates with a stop on overflow"
        if operation == "addiu" and operands.endswith("$zero, 0x0"):
            yield HINT, "loads zero with addiu"
        for data in re.findall(r"%lo\(D_([0-9A-F]{8})\)", operands):
            if end <= int(data, 16) < end + 16:
                yield HINT, "keeps its data behind its code"
    if lost := sorted((written & SAVED) - saved):
        yield HINT, f"overwrites {' '.join(lost)} without saving"
    if "$gp" in written:
        yield HINT, "uses $gp as an ordinary register"
    if written & {"$k0", "$k1"}:
        yield HINT, "uses the registers of the interrupt handler"
    if results := sorted((written - read) & TEMPORARY - {"$t0"}):
        yield HINT, f"leaves results in {' '.join(results)}"
    if written and not written & {"$v0", "$v1"} and not any(o in STORES or o.startswith("jal") for o, _ in code):
        yield HINT, "only sets registers that a C function cannot return"
    last = range(max(0, len(code) - 2), len(code))
    if not any(code[i][0] in ("j", "jr", "jal", "jalr") or always_taken(code, i) for i in last):
        yield PROOF, "runs on into the next function"
    if any(operation == "jr" and operands not in ("$ra", "$v0") for operation, operands in code):
        yield HINT, "jumps through an unusual register"
    if any(COPROCESSOR.match(operation) for operation, _ in code):
        yield HINT, "uses the geometry coprocessor"


def survey(folder):
    for path in sorted(Path(folder).glob("*.s")):
        for name, address, code in functions(path):
            while code[-1][0] == "nop" and code[-2][0] not in ("j", "jr"):  # alignment
                code.pop()
            yield name, len(code), list(dict.fromkeys(reasons(address, code)))


def main():
    for name, length, found in (row for folder in FOLDERS for row in survey(folder)):
        if found:
            kind = PROOF if any(kind == PROOF for kind, _ in found) else HINT
            print(f"{name} {length:5}  {kind:6}  {', '.join(reason for _, reason in found)}")


if __name__ == "__main__":
    main()
