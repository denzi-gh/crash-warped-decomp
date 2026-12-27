import os
import re
import subprocess
import sys
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import named_object
import place_c
import psyq_object
from compile_c import (ORIGINAL, TOOLCHAIN, WARPSCUS, CompileError, Compiler, compile_to_object, compile_with_names,
                       compiler_for, psyq, used_files)

SOURCES = sorted(Path("tests/compiler").rglob("func_*.c"))

MACROS = """\
int defined_by_the_driver[] = {
    __GNUC__, __OPTIMIZE__, mips, __mips__, __mips, psx, __psx__, __psx, _PSYQ, __EXTENSIONS__, _MIPSEL,
    __CHAR_UNSIGNED__, _LANGUAGE_C, LANGUAGE_C
};
"""

FIRST = """\
extern int shared; extern char *names[]; int helper(int);
int number; char letter; short pair[3]; double wide; int table[10]; int twice;
static int count; static char text[11]; static char small[8]; static int numbers[6] = {1, 2, 3};
static int start = 4; int *middle = &shared; int *before = table - 1; int *behind = &numbers[6];
int (*calls[2])(int) = {helper, 0}; int *distant[20000] = {[19999] = &shared}; char odd[11] = {1}; char *after = "end";
int one(void) { return 1; }
static int choose(int x) {
    switch (x) {
    case 0: return 3;
    case 1: return 9;
    case 2: return shared;
    case 3: return count;
    case 4: return 77;
    }
    return helper(x) + start;
}
int use(int x) {
    static int inner;
    inner++; count++; number++; letter++; pair[x]++; wide = 0; table[x]++; text[x]++; twice = x;
    return choose(x) + *names[x] + (int)&table[3] + (int)choose + calls[0](x) + *middle + small[x - 1] + pair[x - 2]
        + numbers[x - 3] + table[x - 1] + text[x - 9] + (int)&small[-1];
}
"""
SECOND = """\
int shared = 1; char *names[3] = {"a string", "another string"}; int late; char last[9]; int twice;
static char flags[4]; static int hidden[3];
int helper(int x) { flags[x - 1]++; late++; hidden[x]++; return last[x] + twice + (int)hidden; }
void __main(void) {}
"""
CONSTANT_SECTIONS = (".rodata", ".text", ".data", ".sdata")


def compile_text(text, compiler=ORIGINAL):
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder, "test.c")
        source.write_text(text)
        return compile_to_object(source, compiler)


def convert(data):
    return psyq_object.write(*psyq_object.read(data))


def compile_with_driver(source):
    with tempfile.TemporaryDirectory() as folder:
        environment = {**os.environ, "SN_PATH": str(TOOLCHAIN / "psyq-4.4"), "TMPDIR": folder}
        flags = ["-O2", f"-G{compiler_for(source).small_data}", "-c"]
        command = ["wibo", str(TOOLCHAIN / "psyq-4.4/CCPSX.EXE"), *flags, str(source.resolve())]
        command += [f"-I{Path('include').resolve()}", "-o", "out.obj"]
        for _ in range(3):
            try:
                subprocess.run(command, cwd=folder, env=environment, check=True, capture_output=True, timeout=10)
                return Path(folder, "out.obj").read_bytes()
            except subprocess.TimeoutExpired:  # CCPSX sometimes hangs
                continue
    raise TimeoutError(source)


def link_with_sony(folder):
    linker = ["wibo", str(TOOLCHAIN / "psyq-4.4/PSYLINK.EXE"), "/p", "/m", "/c", "/o$80010000"]
    subprocess.run([*linker, "a.obj+b.obj,out.bin,out.sym,out.map"], cwd=folder, check=True, capture_output=True)
    names = (folder / "out.map").read_text(encoding="latin-1").split("Names alphabetically")[1]
    symbols = {name: int(address, 16) for address, name in re.findall(r"^ ([0-9A-F]{8})  (\w+)\s*$", names, re.M)}
    return (folder / "out.bin").read_bytes(), symbols


def link_with_gnu(folder, commons, addresses):
    script = "".join(f"{common.name} = {addresses[common.name]};\n" for common in commons["a"] + commons["b"])
    script += "SECTIONS { . = 0x80010000;\n"
    for section in CONSTANT_SECTIONS:
        gp = "_gp = .;" if section == ".sdata" else ""
        script += f"{section} : SUBALIGN(4) {{ {gp} *a.o({section}) *b.o({section}) }}\n"
    for section in ".sbss", ".bss":
        for file in "a", "b":
            ends = [addresses[c.name] + c.common_size for c in commons[file] if c.section == section]
            script += f". = ALIGN(8); {section}.{file} : SUBALIGN(4) {{ *{file}.o({section}) }}\n"
            script += f". = MAX(., {max(ends, default=0)});\n"
    (folder / "link.ld").write_text(script + "}")

    def run(*command):
        return subprocess.run(command, cwd=folder, check=True, capture_output=True, text=True).stdout

    run("mipsel-linux-gnu-ld", "-EL", "-nostdlib", "-T", "link.ld", "-o", "out.elf", "a.o", "b.o")
    run("mipsel-linux-gnu-objcopy", "-O", "binary", "out.elf", "gnu.bin")
    symbols = re.findall(r"^([0-9a-f]{8}) [A-Z] (\w+)$", run("mipsel-linux-gnu-nm", "out.elf"), re.M)
    return (folder / "gnu.bin").read_bytes(), {name: int(address, 16) for address, name in symbols if name != "_gp"}


class OriginalPrograms(unittest.TestCase):
    def test_same_code_as_the_driver(self):
        def same(source):
            ours, _ = compile_to_object(source)
            return convert(compile_with_driver(source)) == convert(ours)

        with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(4) as pool:
            macros = Path(folder, "macros.c")
            macros.write_text(MACROS)
            sources = [macros, *SOURCES]
            results = dict(zip(sources, pool.map(same, sources)))
        self.assertEqual([source.name for source, same in results.items() if not same], [])

    def test_same_program_as_sonys_linker(self):
        for compiler in ORIGINAL, WARPSCUS:
            with self.subTest(small_data=compiler.small_data):
                self.compare_linkers(compiler)

    def compare_linkers(self, compiler):
        commons = {}
        with tempfile.TemporaryDirectory() as temporary:
            folder = Path(temporary)
            for name, text in (("a", FIRST), ("b", SECOND)):
                obj, _ = compile_text(text, compiler)
                (folder / f"{name}.obj").write_bytes(obj)
                (folder / f"{name}.o").write_bytes(convert(obj))
                commons[name] = [s for s in psyq_object.read(obj)[1] if s.common_size is not None]
            sony, addresses = link_with_sony(folder)
            gnu, ours = link_with_gnu(folder, commons, addresses)
        self.assertEqual(sony.hex(), gnu.ljust(len(sony), b"\0").hex())
        self.assertGreater(len(ours), 10)
        self.assertEqual({name: addresses.get(name) for name in ours}, ours)

    def test_linker_aligns_variables_by_size(self):
        names = {f"size_{size}_{number}": size for size in range(1, 21) for number in range(30)}
        text = "".join(f"char {name}[{size}];\n" for name, size in names.items())
        with tempfile.TemporaryDirectory() as folder:
            for name, text in {"a": f"{text}void start(void) {{}}", "b": "void other(void) {}"}.items():
                Path(folder, f"{name}.obj").write_bytes(compile_text(text)[0])
            _, addresses = link_with_sony(Path(folder))
        for size in range(1, 21):
            places = [addresses[name] for name in names if names[name] == size]
            found = max(alignment for alignment in (1, 2, 4, 8, 16) if not any(place % alignment for place in places))
            with self.subTest(size):
                self.assertEqual(found, place_c.alignment_of(size))

    def test_symbols(self):
        obj, _ = compile_text(FIRST)
        with tempfile.NamedTemporaryFile() as file:
            Path(file.name).write_bytes(convert(obj))
            command = ["mipsel-linux-gnu-objdump", "-t", file.name]
            listing = subprocess.run(command, check=True, capture_output=True, text=True).stdout
        lines = [line for line in listing.splitlines()[4:] if line]
        found = {line.split()[-1]: tuple(line[9:].split()[:-1]) for line in lines}
        self.assertEqual({line.split()[-1]: int(line[:8], 16) for line in lines}["choose"], 8)
        self.assertEqual(found["use"][:3], ("g", "F", ".text"))
        self.assertEqual(found["choose"][:3], ("l", "F", ".text"))
        self.assertEqual(found["middle"][:3], ("g", "O", ".sdata"))
        self.assertEqual(found["shared"][:1], ("*UND*",))
        self.assertEqual(found["wide"], ("g", "O", ".scommon", "00000008"))
        self.assertEqual(found["table"][:2], ("O", "*COM*"))

    def test_older_assembler_that_writes_distances_to_gp(self):
        text = "static int first, second; int third; int f(void) { first = second; return third; }\n"
        older, newer = (compile_text(text, ORIGINAL.but(aspsx=release))[0] for release in ("4.1", "4.4"))
        self.assertNotEqual(older, newer)
        self.assertEqual(convert(older), convert(newer))

    def test_debug_information_changes_nothing(self):
        def code(source, release, *flags):
            obj, _ = compile_to_object(source, compiler_for(source).but(aspsx=release, flags=("-O2", *flags)))
            return {name: section.content for name, section in psyq_object.read(obj)[0].items() if section.content}

        jobs = [(source, release) for source in SOURCES for release in ("4.4", "4.5")]
        with ThreadPoolExecutor() as pool:
            plain = pool.map(lambda job: code(*job), jobs)
            debug = pool.map(lambda job: code(*job, "-g"), jobs)
            self.assertEqual(list(plain), list(debug))


class Settings(unittest.TestCase):
    TEXT = "char one, eight[8], nine[9]; int f(int i) { return one + eight[i] + nine[i]; }\n"
    STRINGS = 'char *f(void) { return "1234567"; } char *g(void) { return "12345678"; }\n'

    def test_every_program_has_its_own(self):
        for path, small in {
            "src/game/80011628.c": {"one", "eight"},
            "src/game/warpscus.c": {"one", "eight"},
            "warpscus/src/game/80011628.c": {"one", "eight"},
            "src/warpscus.c": set(),
            "tests/compiler/warpscus/func_80070760.c": set(),
        }.items():
            with self.subTest(path), tempfile.TemporaryDirectory() as folder:
                source = Path(folder, path)
                source.parent.mkdir(parents=True)
                source.write_text(self.TEXT)
                symbols = psyq_object.read(compile_to_object(source)[0])[1]
                self.assertEqual({symbol.name for symbol in symbols if symbol.section == ".sbss"}, small)

    def test_only_the_size_differs(self):
        self.assertEqual(ORIGINAL, Compiler("4.4", "4.4", ("-O2",), 8))
        self.assertEqual(WARPSCUS, Compiler("4.4", "4.4", ("-O2",), 0))

    def test_command_uses_the_settings(self):
        with tempfile.TemporaryDirectory() as folder:
            sizes = []
            for name in "anything.c", "whatever.c", "warpscus.c":
                source, output = Path(folder, "src", name), Path(folder, "out.o")
                source.parent.mkdir(exist_ok=True)
                source.write_text(self.TEXT)
                subprocess.run([sys.executable, "tools/compile_c.py", source, output], check=True)
                sizes.append(output.stat().st_size)
        self.assertEqual(sizes[0], sizes[1])
        self.assertGreater(sizes[2], sizes[1])

    def test_size_without_the_option(self):
        with tempfile.TemporaryDirectory() as folder:
            Path(folder, "in.i").write_text(self.STRINGS)
            outputs = {}
            for option in "-O2", "-G7", "-G8", "-G9":
                psyq(folder, "4.4", "CC1PSX", "-quiet", "-O2", option, "in.i", "-o", "out.s")
                outputs.setdefault(Path(folder, "out.s").read_text(), []).append(option)
        self.assertEqual(sorted(outputs.values()), [["-G7"], ["-G9"], ["-O2", "-G8"]])


class Names(unittest.TestCase):
    TEXT = """
        extern int shared; int printf(const char *format, ...);
        typedef struct { int unk_00[9]; } Large; static int alone; static double wide = 1.5; static Large *to, all[2];
        int choose(int x) {
            static int count = 1, list[3] = {1, 2, 3}, empty;
            static const char names[2][4] = {"ab", "c"};
            switch (x) {
            case 1: return 5; case 2: return 7; case 3: return 1; case 4: return count++; case 5: return list[x];
            }
            printf("a long text"); printf("text");
            return empty++ + names[x][1] + alone++ + shared + wide + to->unk_00[x] + all[x].unk_00[1];
        }
    """

    def compiled(self, folder):
        source = Path(folder, "test.c")
        source.write_text(self.TEXT)
        return compile_with_names(source)[0]

    def test_everything_has_a_name(self):
        with tempfile.TemporaryDirectory() as folder:
            sections, symbols = named_object.read(*self.compiled(folder))
        found = {re.sub(r"\d+$", "", s.name): (s.section, s.size) for s in symbols if s.section}
        sizes = {"count.": (".sdata", 4), "list.": (".data", 12), "names.": (".sdata", 8), "empty.": (".sbss", 4),
                 "alone": (".sbss", 4), "wide": (".sdata", 8), "to": (".sbss", 4), "all": (".bss", 72)}
        self.assertEqual({name: found.get(name) for name in sizes}, sizes)
        texts = [sections[s.section].content[s.offset :] for s in symbols if s.name.startswith("$LC")]
        self.assertEqual({bytes(text).partition(b"\0")[0] for text in texts}, {b"a long text", b"text"})
        self.assertEqual(len([s for s in symbols if s.name.startswith("$L") and s.section == ".rdata"]), 2)

    def test_names_must_not_change_the_code(self):
        def other(assembly):
            return assembly.replace(b"\tlw\t", b"\tnop\r\n\tlw\t", 1)

        with tempfile.TemporaryDirectory() as folder, mock.patch("compile_c.export_names", other):
            with self.assertRaisesRegex(CompileError, "the names change the code"):
                self.compiled(folder)


class Errors(unittest.TestCase):
    def test_mistakes_in_c(self):
        for text in "int f(void) { return 1 }", "#include <missing.h>", "#error stop", "int a = unknown;":
            with self.subTest(text), self.assertRaises(CompileError):
                compile_text(text + "\n")

    def test_mistake_stops_the_build(self):
        with tempfile.TemporaryDirectory() as folder:
            source, output = Path(folder, "in.c"), Path(folder, "out.o")
            unknown_section = 'int a __attribute__((section(".other"))) = 1;\n'
            for text, code in (("int a = ;\n", 1), (unknown_section, 1), ("int a = 1;\n", 0)):
                source.write_text(text)
                command = [sys.executable, "tools/compile_c.py", source, output]
                done = subprocess.run(command, capture_output=True, text=True)
                self.assertEqual((done.returncode, output.exists()), (code, not code))
                self.assertNotIn("Traceback", done.stderr)

    def test_warnings_are_returned(self):
        self.assertIn("warning", compile_text("char *f(void) { return 1; }\n")[1])
        self.assertEqual(compile_text("char *f(void) { return 0; }\n")[1], "")

    def test_broken_object_files(self):
        obj, _ = compile_text(FIRST)
        cut_off = [obj[:size] for size in range(len(obj))]
        unknown_kind = obj.replace(bytes([psyq_object.PATCH, 74]), bytes([psyq_object.PATCH, 75]))
        unknown_operation = obj.replace(bytes([44, 4]), bytes([45, 4]))
        self.assertTrue(obj != unknown_kind and obj != unknown_operation)
        too_long, unknown_record = obj + b"\x00", obj[:-1] + b"\x63\x00"
        for broken in (b"ELF" + obj[3:], too_long, unknown_record, unknown_kind, unknown_operation, *cut_off):
            with self.assertRaises(psyq_object.FormatError):
                convert(broken)

    def test_unknown_section(self):
        obj, _ = compile_text('int value __attribute__((section(".other"))) = 5;\n')
        with self.assertRaisesRegex(psyq_object.FormatError, "unknown sections: .other"):
            convert(obj)


class UsedFiles(unittest.TestCase):
    def test_any_name(self):
        with tempfile.TemporaryDirectory() as temporary:
            folder = Path(temporary, "a b $1")
            Path(folder, "more").mkdir(parents=True)
            source, *headers = (folder / name for name in ("c d.c", "more/d e.h", "empty.h", "f.h"))
            lines = ['#include "more\\d e.h"', *['#include "empty.h"'] * 2, '#line 1 "g.c"', '# 1 "h.h" 1', "int one;"]
            source.write_text("\n".join(lines) + "\n")
            for header, text in zip(headers, ('#include "../f.h"\n', "", "#define ONE 1\n")):
                header.write_text(text)
            files = [Path(name).resolve() for name in used_files(source)]
            self.assertEqual(files, [source, headers[0], headers[2], headers[1]])

    def test_other_letters(self):
        for file in "src/ü.c", "ü/a.c":
            with self.assertRaisesRegex(CompileError, f"^{file}: only ASCII letters in files and folders$"):
                compile_to_object(Path(file))


if __name__ == "__main__":
    unittest.main()
