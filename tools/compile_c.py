#!/usr/bin/env python3
"""Compile a C file with Sony's programs."""
import argparse
import os
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass, replace
from pathlib import Path

import named_object
import psyq_object

TOOLCHAIN = Path("/opt/toolchain")
EXTERN = re.compile(rb"^\t\.extern\t.*\n", re.M)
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


def preprocessor_options():
    return ["-undef", "-lang-c", *DEFINES, f"-I{Path('include').resolve()}"]


def used_files(source):
    with tempfile.TemporaryDirectory() as folder:
        psyq(folder, ORIGINAL.gcc, "CPPPSX", *preprocessor_options(), str(source.resolve()), "out.i")
        headers = re.findall(r'^# 1 "(.*)" 1$', Path(folder, "out.i").read_text("latin-1"), re.M)
    names = (re.sub(r"\\+", "/", name) for name in dict.fromkeys(headers))
    return [str(source.resolve()), *filter(os.path.isfile, names)]


def compile_to_object(source, compiler=None, change=lambda assembly: assembly):
    """Object file in Sony's format, warnings."""
    if not str(source).isascii():
        raise CompileError(f"{source}: only ASCII letters in files and folders")
    compiler = compiler or compiler_for(source)
    small_data = f"-G{compiler.small_data}"
    with tempfile.TemporaryDirectory() as folder:  # CC1PSX writes temporary files here
        warnings = psyq(folder, ORIGINAL.gcc, "CPPPSX", *preprocessor_options(), str(source.resolve()), "out.i")
        warnings += psyq(folder, compiler.gcc, "CC1PSX", "-quiet", *compiler.flags, small_data, "out.i", "-o", "out.s")
        assembly = Path(folder, "out.s")
        assembly.write_bytes(change(assembly.read_bytes()))
        warnings += psyq(folder, compiler.aspsx, "ASPSX", "-q", small_data, "out.s", "-o", "out.obj")
        return Path(folder, "out.obj").read_bytes(), warnings


def export_names(assembly):
    """The assembler hides strings and static variables."""
    more, in_code = [], True
    for line in assembly.decode("latin-1").splitlines():
        if section := re.fullmatch(r"\t\.(text|r?data|sdata)", line):
            in_code = section[1] == "text"
        elif (label := re.match(r"([\w$.]+):", line)) and not in_code:
            more.append(f"\t.globl\t{label[1]}")
        elif size := re.fullmatch(r"\t\.def\t\w+;\t\.val\t(\w+\.\d+);(\t\.scl\t3;.*)", line):
            more.append(f"\t.def\t{size[1]};\t.val\t{size[1]};{size[2]}")
    return assembly + "".join(f"{line}\r\n" for line in more).encode("latin-1")


def extern_lines(source, compiler):
    lines = []
    compile_to_object(source, compiler.but(small_data=8), lambda text: lines.extend(EXTERN.findall(text)) or text)
    return b"".join(lines)


def compile_with_names(source, compiler=None):
    """Object file and assembly, warnings."""
    compiler, assembly = compiler or compiler_for(source), []
    obj, warnings = compile_to_object(source, compiler)

    def change(text):
        assembly.append(text)
        return export_names(text)

    named = compile_to_object(source, compiler.but(flags=(*compiler.flags, "-g")), change)[0]
    if not compiler.small_data:  # hides sizes of other files
        assembly = [assembly[0] + extern_lines(source, compiler)]
    if psyq_object.read(obj)[0] != psyq_object.read(named)[0]:
        raise CompileError("the names change the code")
    named_object.read(named, *assembly)
    return (named, *assembly), warnings


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path, help="object file in Sony's format")
    args = parser.parse_args()
    try:
        compiled, warnings = compile_with_names(args.source)
        Path(f"{args.output}.d").write_text(f"{args.output}: {' '.join(used_files(args.source))}\n")
        named_object.save(args.output, compiled)
    except (CompileError, psyq_object.FormatError) as error:
        sys.exit(f"{args.source}: {error}")
    print(warnings, end="")


if __name__ == "__main__":
    main()
