#!/usr/bin/env python3
"""Compile a C file with Sony's programs."""
import argparse
import subprocess
import sys
import tempfile
from dataclasses import dataclass, replace
from pathlib import Path

import psyq_object

TOOLCHAIN = Path("/opt/toolchain")
DEFINES = (
    "-D__GNUC__=2 -D__OPTIMIZE__ -Dmips -D__mips__ -D__mips -Dpsx -D__psx__ -D__psx -D_PSYQ -D__EXTENSIONS__"
    " -D_MIPSEL -D__CHAR_UNSIGNED__ -D_LANGUAGE_C -DLANGUAGE_C"
).split()


class CompileError(Exception):
    pass


@dataclass(frozen=True)
class Compiler:
    gcc: str = "4.4"  # PsyQ release
    aspsx: str = "4.4"  # PsyQ release
    flags: tuple = ("-O2",)
    small_data: int = 8

    def but(self, **changes):
        return replace(self, **changes)


ORIGINAL = Compiler()
WARPSCUS = ORIGINAL.but(small_data=0)


def compiler_for(source):
    is_warpscus = source.parent.name == "warpscus" or source.parts[-2:] == ("src", "warpscus.c")
    return WARPSCUS if is_warpscus else ORIGINAL


def run(command, folder=None):
    done = subprocess.run(command, cwd=folder, capture_output=True, encoding="latin-1")
    if done.returncode != 0:
        raise CompileError(f"{' '.join(command)}\n{done.stdout}{done.stderr}")
    return done.stdout + done.stderr


def psyq(folder, release, program, *arguments):
    return run(["wibo", str(TOOLCHAIN / f"psyq-{release}" / f"{program}.EXE"), *arguments], folder)


def compile_to_object(source, compiler=None):
    """Object file in Sony's format, warnings."""
    compiler = compiler or compiler_for(source)
    small_data = f"-G{compiler.small_data}"
    with tempfile.TemporaryDirectory() as folder:  # CC1PSX writes temporary files here
        options = ["-undef", "-lang-c", *DEFINES, f"-I{Path('include').resolve()}"]
        warnings = psyq(folder, ORIGINAL.gcc, "CPPPSX", *options, str(source.resolve()), "out.i")
        warnings += psyq(folder, compiler.gcc, "CC1PSX", "-quiet", *compiler.flags, small_data, "out.i", "-o", "out.s")
        warnings += psyq(folder, compiler.aspsx, "ASPSX", "-q", small_data, "out.s", "-o", "out.obj")
        return Path(folder, "out.obj").read_bytes(), warnings


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path, help="object file in ELF")
    args = parser.parse_args()
    try:
        obj, warnings = compile_to_object(args.source)
        args.output.write_bytes(psyq_object.convert(obj))
    except (CompileError, psyq_object.FormatError) as error:
        sys.exit(f"{args.source}: {error}")
    print(warnings, end="")


if __name__ == "__main__":
    main()
