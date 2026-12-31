#!/usr/bin/env python3
"""Show which functions are open, partial or matching."""
import argparse
import json
import math
import subprocess
import sys
from dataclasses import asdict, dataclass
from pathlib import Path

import original
from find_assembly import FOLDERS, PROOF, survey
from place_c import COMPILED, read_unit

REPORT = Path("objdiff/report.json")
STATES = ("open", "partial", "matching", "assembly")
LIBRARIES = "psyq"


@dataclass
class Function:
    name: str
    category: str
    size: int
    percent: float
    state: str
    address: int = 0


def identical_functions(unit):
    """Compiled functions, True for the same bytes."""
    if not (COMPILED / f"{unit}.obj").exists():
        return {}
    compiled = read_unit(unit)
    return {name: compiled.is_identical(name) for name in compiled.functions}


def proven_assembly():
    return {name for folder in FOLDERS for name, _, reasons in survey(folder) if PROOF in dict(reasons)}


def read_report(report, matching, assembly):
    functions = []
    for unit in report["units"]:
        identical = identical_functions(unit["name"])
        for item in unit["functions"]:
            name, percent = item["name"], item.get("fuzzy_match_percent", 0)
            if name in identical and identical[name] != (percent == 100):
                content = "the same" if identical[name] else "other"
                raise ValueError(f"{name}: {percent}% in objdiff, but {content} bytes")
            state = "matching" if name in matching else "partial" if name in identical else "open"
            state = "assembly" if state == "open" and name in assembly else state
            category = unit["metadata"]["progress_categories"][0]
            address = original.address_of(name)
            functions.append(Function(name, category, int(item["size"]), percent, state, address))
    return functions


def rounded_down(percent):
    return math.floor(100 * percent) / 100


def matching_percent(functions):
    """Of the bytes, without the original assembly."""
    code = [function for function in functions if function.state != "assembly"]
    done = sum(function.size for function in code if function.state == "matching")
    return rounded_down(100 * done / sum(function.size for function in code)) if code else 0


def share(functions):
    return f"{matching_percent(functions):.2f}%" if any(function.state != "assembly" for function in functions) else "-"


def table(functions, titles):
    yield "part", "functions", *STATES, "bytes", "matching"
    for category, title in titles.items():
        part = [function for function in functions if function.category == category]
        size = sum(function.size for function in part)
        if category == LIBRARIES:
            yield title, len(part), *"----", size, "-"
            continue
        counts = [sum(function.state == state for function in part) for state in STATES]
        yield title, len(part), *counts, size, share(part)


def measure():
    """Every function, and the titles of the parts."""
    try:
        subprocess.run(["ninja", "--quiet"], check=True)
        subprocess.run(["objdiff-cli", "report", "generate", "-o", str(REPORT)], check=True, stderr=subprocess.PIPE)
        report = json.loads(REPORT.read_text())
        functions = read_report(report, original.matching(), proven_assembly())
    except (subprocess.CalledProcessError, ValueError) as error:
        sys.exit(str(error))
    return functions, {category["id"]: category["name"] for category in report["categories"]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--save", type=Path, help="also write every function into this file")
    args = parser.parse_args()
    functions, titles = measure()
    if args.save:
        args.save.write_text(json.dumps([asdict(function) for function in functions]))
    for part, *numbers in table(functions, titles):
        print(f"{part:18}", *(f"{number:>9}" for number in numbers))
    for function in functions:
        if function.state == "partial":
            print(f"partial: {function.name} {rounded_down(function.percent)}%")


if __name__ == "__main__":
    main()
