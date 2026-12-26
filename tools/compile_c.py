#!/usr/bin/env python3
"""Compile one C file the way the original build did: cpp, cc1, ASPSX (maspsx), GNU as.

usage: python tools/compile_c.py <source.c> <output.o>   (inside the build container)
"""
import os
import subprocess
import sys
from dataclasses import dataclass, replace
from pathlib import Path

TOOLCHAIN = Path(os.environ.get("TOOLCHAIN", "/opt/toolchain"))
AS_FLAGS = ["-EL", "-march=r3000", "-mtune=r3000", "-no-pad-sections", "-O1"]
# The old preprocessors are 32-bit programs that cannot read a mounted Windows folder.
CPP = ["cpp", "-nostdinc", "-undef", "-D__GNUC__=2", "-D__OPTIMIZE__", "-Iinclude"]


class CompileError(Exception):
    pass


@dataclass(frozen=True)
class Compiler:
    gcc: str = "2.8.1-psx"
    flags: tuple = ("-O2",)
    small_data: int = 8
    aspsx: str = "2.79"

    def but(self, **changes):
        return replace(self, **changes)


ORIGINAL = Compiler()


def run(command, text=None):
    done = subprocess.run(command, input=text, capture_output=True, text=True)
    if done.returncode != 0:
        raise CompileError(f"{' '.join(command)}\n{done.stderr}")
    return done.stdout


def compile_to_assembly(source, compiler=ORIGINAL):
    """What cc1 writes, before the assembler makes its own changes."""
    cc1 = TOOLCHAIN / f"gcc-{compiler.gcc}/cc1"
    text = run([*CPP, str(source)])
    return run([str(cc1), "-quiet", *compiler.flags, f"-G{compiler.small_data}", "-o", "-"], text)


def assemble(assembly, output, compiler=ORIGINAL, *extra_options):
    maspsx = [sys.executable, str(TOOLCHAIN / "maspsx/maspsx.py"), "--run-assembler", "--force-stdin"]
    options = [f"--aspsx-version={compiler.aspsx}", "--expand-div", "--use-comm-section", *extra_options]
    run([*maspsx, *options, f"-G{compiler.small_data}", *AS_FLAGS, "-o", str(output)], assembly)


def compile_file(source, output, compiler=ORIGINAL):
    assemble(compile_to_assembly(source, compiler), output, compiler)


if __name__ == "__main__":
    try:
        compile_file(*sys.argv[1:3])
    except CompileError as error:
        sys.exit(str(error))
