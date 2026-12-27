#!/usr/bin/env python3
"""Compare C with the game without changing files."""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, replace
from itertools import zip_longest
from pathlib import Path

import check_source
import check_variables
import original
import psyq_object
from compile_c import CompileError, compile_with_names, compiler_for
from place_c import COMPILED, CompiledFile, Mismatch, constants_behind, read_unit
from progress import rounded_down

LOADS = {"lb", "lbu", "lh", "lhu", "lw", "sb", "sh", "sw"}
OPERAND = re.compile(r"[^\s,()]+")
NUMBER = re.compile(r"-?(0x[0-9A-Fa-f]+|\d+)$")


@dataclass
class Row:
    offset: str
    game: str
    c: str

    @property
    def kind(self):
        if not self.game or not self.c:
            return "only in C" if self.c else "only in the game"
        (one, *game), (other, *c) = OPERAND.findall(self.game), OPERAND.findall(self.c)
        if one != other:
            return "type" if {one, other} <= LOADS else "instruction"
        changed = {operand for pair in zip_longest(game, c, fillvalue="") if pair[0] != pair[1] for operand in pair}
        registers = {operand for operand in changed if operand.startswith("$")}
        if not all(NUMBER.match(operand) for operand in changed - registers):
            return "name"
        if registers:
            return "register"
        return "jump" if one[0] in "bj" else "stack" if "$sp" in game else "number"


@dataclass
class Result:
    name: str
    percent: float
    size: int
    rows: list
    identical: bool
    reason: str

    def __str__(self):
        if self.identical:
            return f"{self.name}: identical"
        kinds = Counter(row.kind for row in self.rows)
        summary = ", ".join(f"{kind} {count}" for kind, count in kinds.most_common()) or self.reason or "other bytes"
        percent = f"{rounded_down(self.percent):.2f}%"
        lines = [f"{self.name}: {percent}, {len(self.rows)} of {self.size} instructions differ: {summary}"]
        lines += [self.reason] if self.reason and self.rows else []
        width = max((len(row.game) for row in self.rows), default=0)
        lines += [f"  {row.offset:>5}  {row.game:{width}}  |  {row.c}" for row in self.rows]
        return "\n".join(lines)


def settings():
    options = json.loads(Path("objdiff.json").read_text())["options"]
    return [part for key, value in options.items() for part in ("-c", f"{key}={str(value).lower()}")]


def objdiff(split, compiled):
    """Functions of the game and of C, by name."""
    game = Path("objdiff/original", *split.relative_to(original.SPLIT).parts[1:]).with_suffix(".o")
    with tempfile.NamedTemporaryFile(suffix=".o") as obj:
        obj.write(compiled.object_for_comparison())
        obj.flush()
        command = ["objdiff-cli", "diff", "-1", game, "-2", obj.name, *settings(), "-o", "-", "--format", "json"]
        done = subprocess.run(command, capture_output=True, text=True)
    if done.returncode != 0:
        raise CompileError(f"{done.stderr}did ninja run?")
    sides = [json.loads(done.stdout)[side]["symbols"] for side in ("left", "right")]
    return [{symbol["name"]: symbol for symbol in symbols if "instructions" in symbol} for symbols in sides]


def lines_of(function):
    """Offset and text, both from the start of the function."""
    start = int(function.get("address", 0))
    for line in function["instructions"]:
        instruction = line.get("instruction", {})
        offset, text = int(instruction.get("address", 0)) - start, instruction.get("formatted", "")
        if target := instruction.get("branch_dest"):
            text = f"{text.rpartition(' ')[0]} {int(target) - start:#x}"
        yield f"{offset:#x}" if text else "", text, "diff_kind" in line


def rows_of(game, c):
    """Different instructions, objdiff has put them side by side."""
    for (offset, one, _), (_, other, is_different) in zip(lines_of(game), lines_of(c), strict=True):
        if is_different:
            yield Row(offset, one, other)


def split_of(obj):
    """The file of the game."""
    names = [symbol.name for symbol in psyq_object.read(obj)[1] if symbol.section == ".text"]
    if unknown := [name for name in names if name not in original.files_by_function()]:
        raise CompileError(f"not in the game: {', '.join(unknown)}")
    splits = {original.files_by_function()[name] for name in names}
    if len(splits) != 1:
        raise CompileError(f"functions of {len(splits)} files" if splits else "no function")
    return splits.pop()


def unit_of(split):
    """Its name in src."""
    return Path(*split.relative_to(original.SPLIT).parts[1:]).with_suffix("")


def compare(source):
    """Every function of a C file, problems of the whole file."""
    files, warnings = compile_with_names(source)
    split = split_of(files[0])
    if (compiler := compiler_for(split)) != compiler_for(source):
        files, warnings = compile_with_names(source, compiler)
    compiled = CompiledFile(files, original.functions_of(split), original.matching())
    game, c = objdiff(split, compiled)
    results = []
    for name in compiled.functions:
        rows, size = list(rows_of(game[name], c[name])), len(compiled.original[name].code) // 4
        reason, identical = compiled.wrong.get(name, ""), compiled.is_identical(name)
        results.append(Result(name, game[name].get("match_percent", 0), size, rows, identical, reason))
    return results, [*warnings.splitlines(), *problems_of(compiled, split)]


def problems_of(compiled, split):
    """What stops the build although the code is right."""
    checks = [compiled.check_order, compiled.check_variables]
    if not any(map(compiled.problem_of, compiled.original)):
        checks.append(lambda: compiled.check_whole_file(constants_behind(split)))
    for check in checks:
        try:
            check()
        except Mismatch as error:
            yield str(error)
    units = {str(path.relative_to(COMPILED).with_suffix("")) for path in COMPILED.rglob("*.obj")}
    files = {unit: read_unit(unit) for unit in units} | {str(unit_of(split)): compiled}
    yield from check_variables.problems(files, check_variables.all_accesses())


def tricks_in(source, functions):
    """As if it were the file in src."""
    unit = unit_of(original.files_by_function()[functions[0]])
    own = f"src/{unit}.c"
    others = [check_source.load(path) for path in COMPILED.rglob("*.json") if path != COMPILED / f"{unit}.json"]
    found, declared, (file, *_) = check_source.check(source)
    found = [replace(one, file=own) if one.file == file.as_posix() else one for one in found]
    declared = [(*one[:2], own if one[2] == file.as_posix() else one[2], one[3]) for one in declared]
    reasons = check_source.read_explained(original.EXPLAINED.read_text())
    known, _ = check_source.problems_of(others, reasons)
    problems, outdated = check_source.problems_of([(found, declared), *others], reasons)
    yield from (str(problem).replace(own, source.name) for problem in problems if problem not in known)
    for finding in outdated:
        if finding.startswith(tuple(f"{own}: {name}: " for name in functions)):
            yield f"{original.EXPLAINED}: {finding}: nothing to explain"


def report(source):
    """Is it right, average percentage, text."""
    percent = -1
    try:
        results, problems = compare(source)
        percent = sum(result.percent for result in results) / len(results)
        if is_right := all(result.identical for result in results):
            problems += tricks_in(source, [result.name for result in results])
        text = "\n".join([*map(str, results), *problems])
    except (CompileError, Mismatch, psyq_object.FormatError) as error:
        is_right, problems, text = False, [], str(error).rstrip()
    folders = "|".join(re.escape(str(folder)) for folder in (source.parent, source.resolve().parent))
    return is_right and not problems, percent, re.sub(rf"(?<![\w./])({folders})/", "", text)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, nargs="+", help="C file, the most similar one is shown first")
    args = parser.parse_args()
    with ThreadPoolExecutor() as pool:
        reports = dict(zip(args.source, pool.map(report, args.source)))
    folder = os.path.commonpath([source.resolve().parent for source in reports])
    for source, (*_, text) in sorted(reports.items(), key=lambda item: item[1][:2], reverse=True):
        print(f"{source.resolve().relative_to(folder)}\n{text}\n" if len(reports) > 1 else text)
    sys.exit(not any(is_right for is_right, *_ in reports.values()))


if __name__ == "__main__":
    main()
