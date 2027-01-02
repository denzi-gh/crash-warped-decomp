#!/usr/bin/env python3
"""List functions that look handwritten."""
import re
from pathlib import Path

FOLDERS = ("asm/us/main/game", "asm/us/main/assembly", "asm/us/warpscus")

SAVED = {f"$s{i}" for i in range(8)} | {"$fp"}
ARGUMENTS = {"$a0", "$a1", "$a2", "$a3"}
TEMPORARY = {f"$t{i}" for i in range(10)}
LOADS = {"lw", "lh", "lhu", "lb", "lbu", "lwl", "lwr", "mflo", "mfhi"}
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


def jumps(operation):
    return operation[0] in "bj" and operation != "break"


def reads_next(code, position, register):
    """Whether it is read before it is set, up to the next jump and its slot."""
    for index, (operation, operands) in enumerate(code[position:], position):
        target, sources = split_operands(operation, operands)
        if register in sources or target == register or index > position and jumps(code[index - 1][0]):
            return register in sources
    return False


def changes_its_condition(address, code, position):
    """Whether the slot of a branch changes the tested register for both ways."""
    operation, operands = code[position]
    label = re.search(r"\.L(\w{8})$", operands)
    if operation[0] != "b" or not label or position + 2 >= len(code):
        return False
    target, sources = split_operands(*code[position + 1])
    if code[position + 1][0] in ("addu", "addiu", "subu"):  # GCC undoes them on the other way
        return False
    ways = position + 2, (int(label[1], 16) - address) // 4
    return target in registers(operands) and target in sources and all(w >= 0 and reads_next(code, w, target) for w in ways)


def low_half_first(code):
    """Whether mflo and then mfhi read the same product."""
    steps = []
    for operation, _ in code:
        if jumps(operation):
            steps = []
        elif operation in ("mult", "multu", "mflo", "mfhi"):
            steps = [*steps[-2:], operation]
        if steps in (["mult", "mflo", "mfhi"], ["multu", "mflo", "mfhi"]):
            return True
    return False


def unchecked_division(code):
    for position, (operation, _) in enumerate(code):
        if operation in ("div", "divu") and "break" not in [name for name, _ in code[position + 1 : position + 4]]:
            return True
    return False


def calls_without_frame(code):
    frame = any(re.match(r"addiu \$sp, \$sp, -|subu \$sp, \$sp, ", " ".join(line)) for line in code)
    return not frame and any(operation in ("jal", "jalr") for operation, _ in code)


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
        if changes_its_condition(address, code, position):
            yield PROOF, "changes the register of a branch for both ways"
        if position and jumps(code[position - 1][0]) and (operation in LOADS or COPROCESSOR.match(operation)):
            yield PROOF, "loads in the slot of a jump"
        if operation in LOADS and target == "$at":
            yield PROOF, "uses $at as an ordinary register"
        if operation in ("add", "addi", "sub", "neg"):
            yield PROOF, "calculates with a stop on overflow"
        if operation == "addiu" and operands.endswith("$zero, 0x0"):
            yield HINT, "loads zero with addiu"
        for data in re.findall(r"%lo\(D_([0-9A-F]{8})\)", operands):
            if end <= int(data, 16) < end + 16:
                yield HINT, "keeps its data behind its code"
    if low_half_first(code):
        yield HINT, "reads the low half of a product first"
    if unchecked_division(code):
        yield PROOF, "divides without a check for zero"
    if calls_without_frame(code):
        yield PROOF, "calls without a place on the stack"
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
