#!/usr/bin/env python3
"""Split the original files and write build.ninja. Run inside the build container."""
import shutil
import subprocess
import sys
from pathlib import Path

BUILD = Path("build/us")
TARGETS = {
    "scus_942.44": "orig/us/SCUS_942.44",
    "warpscus": "orig/us/WARPSCUS.BIN",
}

RULES = """\
rule as
  command = mipsel-linux-gnu-as -EL -march=r3000 -mtune=r3000 -no-pad-sections -O1 -G0 -I include -o $out $in
  description = AS $in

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


def split(name):
    result = subprocess.run(
        [sys.executable, "-m", "splat", "split", f"config/us/{name}.yaml"],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    if result.returncode != 0:
        sys.exit(result.stdout)


def objects_of(linker_script):
    """The object files a linker script names, in link order."""
    objects = []
    for line in linker_script.read_text().splitlines():
        path = line.strip().partition("(")[0]
        if path.endswith(".o") and path not in objects:
            objects.append(path)
    return objects


def main():
    subprocess.run(["sha1sum", "--quiet", "-c", "config/us/checksums.sha1"], check=True)
    shutil.rmtree("asm/us", ignore_errors=True)  # old files would stay
    ninja = [RULES]
    for name, original in TARGETS.items():
        split(name)
        script = BUILD / f"{name}.ld"
        objects = objects_of(script)
        for obj in objects:
            source = Path(obj).relative_to(BUILD).with_suffix("")
            ninja.append(f"build {obj}: as {source}")
        scripts = [script, BUILD / f"{name}.funcs.ld", BUILD / f"{name}.syms.ld"]
        elf, image = BUILD / f"{name}.elf", BUILD / f"{name}.bin"
        ninja.append(f"build {elf}: ld {' '.join(objects)} | {' '.join(map(str, scripts))}")
        ninja.append(f"  scripts = {' '.join(f'-T {s}' for s in scripts)}")
        ninja.append(f"build {image}: objcopy {elf}")
        ninja.append(f"build {image}.ok: check {image} {original}\n")
    Path("build.ninja").write_text("\n".join(ninja))


if __name__ == "__main__":
    main()
