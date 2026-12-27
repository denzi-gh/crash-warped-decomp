#!/usr/bin/env python3
"""Split and write build.ninja and objdiff.json."""
import json
import re
import shutil
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, "tools")
from original import EXPLAINED, MATCHING, SPLIT, SYMBOLS

BUILD = Path("build/us")
LOCK_FILE = Path("toolchain.lock.json")
OBJDIFF = Path("objdiff")  # visible outside of the container
TARGETS = {
    "main": ("scus_942.44", "orig/us/SCUS_942.44"),
    "warpscus": ("warpscus", "orig/us/WARPSCUS.BIN"),
}
CATEGORIES = {
    "game": "Game code",
    "warpscus": "WARPSCUS.BIN",
    "assembly": "Assembly",
    "psyq": "Sony's libraries",
}

RULES = """\
rule as
  command = mipsel-linux-gnu-as -EL -march=r3000 -mtune=r3000 -no-pad-sections -O1 -G0 -I include -o $out $in
  description = AS $out

rule cc
  command = python tools/compile_c.py $in $out
  depfile = $out.d
  deps = gcc
  description = CC $in

rule compare
  command = python tools/place_c.py compare $unit $in $out
  description = COMPARE $unit

rule place
  command = python tools/place_c.py build $unit $in $out
  description = PLACE $unit

rule list
  command = python tools/check_list.py $out $in
  description = LIST config/us/matching.txt

rule variables
  command = python tools/check_variables.py $out $units
  description = VARIABLES

rule source
  command = python tools/check_source.py --save $out $in
  depfile = $out.d
  deps = gcc
  description = SOURCE $in

rule explained
  command = python tools/check_source.py $in && touch $out
  description = SOURCE config/us/explained.txt

rule ld
  command = mipsel-linux-gnu-ld -EL -nostdlib --no-check-sections -Map $out.map $scripts -o $out
  description = LD $out

rule objcopy
  command = mipsel-linux-gnu-objcopy -O binary $in $out
  description = OBJCOPY $out

rule check
  command = cmp $in && touch $out
  description = CHECK $in
"""


def tool(name):
    """With everything that it imports."""
    found, waiting = [], [name]
    while waiting:
        path = Path("tools", f"{waiting.pop()}.py")
        if path.exists() and path not in found:
            found.append(path)
            waiting += re.findall(r"^(?:from|import) (\w+)", path.read_text(), re.M)
    return " ".join(map(str, found))


@dataclass(frozen=True)
class Unit:
    """One file of the original source."""

    program: str
    name: str

    @property
    def split(self):
        return SPLIT / self.program / f"{self.name}.s"

    @property
    def source(self):
        return Path("src", f"{self.name}.c")

    @property
    def compiled(self):
        return BUILD / f"src/{self.name}.obj"

    @property
    def checked(self):
        return BUILD / f"src/{self.name}.json"

    @property
    def target(self):
        return OBJDIFF / f"original/{self.name}.o"

    @property
    def base(self):
        return OBJDIFF / f"compiled/{self.name}.o"

    def objdiff(self):
        entry = {"name": self.name, "target_path": str(self.target)}
        if self.source.exists():
            entry["base_path"] = str(self.base)
        category = self.name.partition("/")[0]
        entry["metadata"] = {"progress_categories": [category], "auto_generated": category in ("assembly", "psyq")}
        return entry

    def ninja(self):
        constants = SPLIT / self.program / f"data/{self.name}.rodata.s"
        parts = [constants, self.split] if constants.exists() else [self.split]
        yield f"build {self.target}: as {' '.join(map(str, parts))}"
        if self.source.exists():
            yield f"build {self.compiled} | {self.compiled.with_suffix('.s')}: cc {self.source} | {tool('compile_c')}"
            yield f"build {self.checked}: source {self.source} | {tool('check_source')}"
            inputs = f"{' '.join(map(str, parts))} {tool('place_c')} {SYMBOLS} {MATCHING}"
            for rule, output in ("compare", self.base), ("place", BUILD / self.split):
                yield f"build {output}: {rule} {self.compiled} | {inputs}"
                yield f"  unit = {self.program}/{self.name}"


def split(name):
    result = subprocess.run(
        [sys.executable, "-m", "splat", "split", f"config/us/{name}.yaml"],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    if result.returncode != 0:
        sys.exit(result.stdout)


def units_of(program):
    folder = SPLIT / program
    files = [path.relative_to(folder) for path in sorted(folder.rglob("*.s"))]
    return [Unit(program, str(f.with_suffix(""))) for f in files if f.parts[0] not in ("data", "header.s")]


def all_units():
    return [unit for program in TARGETS for unit in units_of(program)]


def check_sources(units):
    if unknown := set(Path("src").rglob("*.c")) - {unit.source for unit in units}:
        sys.exit(f"no file of the game: {', '.join(map(str, sorted(unknown)))}")


def objects_of(linker_script):
    objects = []
    for line in linker_script.read_text().splitlines():
        path = line.strip().partition("(")[0]
        if path.endswith(".o") and path not in objects:
            objects.append(path)
    return objects


def program_rules(name, original, compiled):
    script = BUILD / f"{name}.ld"
    objects = objects_of(script)
    for obj in objects:
        source = Path(obj).relative_to(BUILD).with_suffix("")
        yield f"build {obj}: as {BUILD / source if source in compiled else source}"
    scripts = [script, BUILD / f"{name}.funcs.ld", BUILD / f"{name}.syms.ld"]
    elf, image = BUILD / f"{name}.elf", BUILD / f"{name}.bin"
    yield f"build {elf}: ld {' '.join(objects)} | {' '.join(map(str, scripts))}"
    yield f"  scripts = {' '.join(f'-T {s}' for s in scripts)}"
    yield f"build {image}: objcopy {elf}"
    yield f"build {image}.ok: check {image} {original}\n"


def objdiff_settings(units):
    return {
        "min_version": json.loads(LOCK_FILE.read_text())["programs"]["objdiff-cli"]["version"],
        "custom_make": "python",
        "custom_args": ["tools/container.py", "ninja"],
        "watch_patterns": ["src/**/*.c", "src/**/*.h", "include/**/*.h", str(SYMBOLS)],
        "options": {
            "functionRelocDiffs": "name_address",
            "mips.instrCategory": "r3000gte",
            "mips.registerPrefix": True,
        },
        "progress_categories": [{"id": category, "name": title} for category, title in CATEGORIES.items()],
        "units": [unit.objdiff() for unit in units],
    }


def main():
    subprocess.run(["sha1sum", "--quiet", "-c", "config/us/checksums.sha1"], check=True)
    for folder in SPLIT, OBJDIFF, BUILD / "src", BUILD / SPLIT:
        shutil.rmtree(folder, ignore_errors=True)  # old files would stay
    for name, _ in TARGETS.values():
        split(name)
    units = all_units()
    check_sources(units)
    with_c = [unit for unit in units if unit.source.exists()]
    compiled = [unit.split for unit in with_c]
    ninja = [RULES, *(line for unit in units for line in unit.ninja())]
    ninja.append(f"build {BUILD}/matching.ok: list {' '.join(map(str, compiled))} | {MATCHING} {tool('check_list')}")
    inputs = " ".join(map(str, [*(unit.compiled for unit in with_c), *(unit.split for unit in units)]))
    ninja.append(f"build {BUILD}/variables.ok: variables | {inputs} {SYMBOLS} {MATCHING} {tool('check_variables')}")
    ninja.append(f"  units = {' '.join(unit.name for unit in with_c)}\n")
    checked = " ".join(str(unit.checked) for unit in with_c)
    ninja.append(f"build {BUILD}/source.ok: explained {checked} | {EXPLAINED} {SYMBOLS} {tool('check_source')}\n")
    for target in TARGETS.values():
        ninja += program_rules(*target, compiled)
    Path("build.ninja").write_text("\n".join(ninja))
    Path("objdiff.json").write_text(json.dumps(objdiff_settings(units), indent=2))


if __name__ == "__main__":
    main()
