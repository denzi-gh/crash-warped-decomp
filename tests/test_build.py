import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path, PurePath
from unittest import mock

sys.path.insert(0, "tools")
import configure
import progress
from needs_game import needs_game

ROOT = Path.cwd()
SOURCES = ROOT / "tests/compiler"
FILES = {
    "game/80011F68": ["func_80011FD0", "func_800122E4"],
    "game/80028D8C": ["func_8002A9DC", "func_80030A34"],
    "warpscus": ["func_80070760", "func_80070F28"],
}
PARTIAL, IN_LIST = "func_80030A34", "func_8002A9DC"
MATCHING = [name for functions in FILES.values() for name in functions if name != PARTIAL]
REASON = "one file for every function"
EXTRA_FILE = "extension: included, but not a header"
EXPLAINED = ["trick: cast: (u8)letter"]
CHECKSUMS = [line.split()[0] for line in Path("config/us/checksums.sha1").read_text().splitlines()]
FUNCTION = re.compile(r"^glabel (\w+)\n(.*?)^endlabel", re.M | re.S)


@needs_game
class Project(unittest.TestCase):
    """A copy with C files."""

    @classmethod
    def setUpClass(cls):
        temporary = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temporary.cleanup)
        cls.folder = Path(temporary.name)
        for name in "config", "include", "tools":
            shutil.copytree(ROOT / name, cls.folder / name)
        for name in "configure.py", "toolchain.lock.json":
            shutil.copy(ROOT / name, cls.folder)
        (cls.folder / "orig").symlink_to(ROOT / "orig")
        shutil.copytree(SOURCES, cls.folder / "tests")
        for file, functions in FILES.items():
            source = cls.folder / f"src/{file}.c"
            source.parent.mkdir(parents=True, exist_ok=True)
            paths = [next(cls.folder.rglob(f"tests/**/{name}.c")) for name in functions]
            source.write_text("".join(f'#include "{path}"\n' for path in paths))
        (cls.folder / "config/us/matching.txt").write_text("\n".join(MATCHING))
        sources = [next(cls.folder.rglob(f"tests/**/{name}.c")) for functions in FILES.values() for name in functions]
        explained = [f"{source.relative_to(cls.folder)}: -: {EXTRA_FILE}" for source in sources]
        explained += [f"tests/warpscus/func_80070760.c: func_80070760: {finding}" for finding in EXPLAINED]
        (cls.folder / "config/us/explained.txt").write_text("".join(f"{line}\n    {REASON}\n" for line in explained))
        cls.run_in_project(sys.executable, "configure.py")
        cls.run_in_project("ninja")

    @classmethod
    def run_in_project(cls, *command, code=0):
        done = subprocess.run(command, cwd=cls.folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if done.returncode != code:
            raise AssertionError(f"{command} returned {done.returncode}\n{done.stdout[-3000:]}")
        return done.stdout

    def change(self, file, old, new):
        path = self.folder / file
        text = path.read_text()
        self.assertIn(old, text)
        path.write_text(text.replace(old, new))
        self.addCleanup(path.write_text, text)

    def expect_failure(self, message):
        self.assertIn(message, self.run_in_project("ninja", code=1))

    def progress(self):
        return self.run_in_project(sys.executable, "tools/progress.py")

    def test_both_files_are_identical(self):
        self.run_in_project("ninja")
        for checksum, name in zip(CHECKSUMS, ("scus_942.44", "warpscus")):
            content = (self.folder / f"build/us/{name}.bin").read_bytes()
            self.assertEqual(hashlib.sha1(content).hexdigest(), checksum)

    def test_only_matching_functions_come_from_c(self):
        self.run_in_project("ninja")
        for unit in configure.all_units():
            placed = self.folder / configure.BUILD / unit.split
            self.assertEqual(placed.exists(), unit.name in FILES)
            for name, body in FUNCTION.findall(placed.read_text()) if placed.exists() else ():
                self.assertEqual("$" not in body, name in MATCHING, name)

    def test_progress(self):
        lines = [" ".join(line.split()) for line in self.progress().splitlines()]
        self.assertIn("part functions open partial matching assembly bytes matching", lines)
        self.assertIn("Game code 402 398 1 3 0 161048 0.19%", lines)
        self.assertIn("WARPSCUS.BIN 77 75 0 2 0 14012 2.79%", lines)
        self.assertIn("Assembly 96 26 0 0 70 52084 0.00%", lines)
        self.assertIn("Sony's libraries 409 - - - - 92196 -", lines)
        self.assertIn("data in bytes open matching bytes matching", lines)
        self.assertIn("Game code 6332 8 6340 0.12%", lines)
        self.assertIn("WARPSCUS.BIN 238 0 238 0.00%", lines)
        self.assertIn("Assembly 2196 0 2196 0.00%", lines)
        self.assertIn("Sony's libraries - - 13008 -", lines)
        self.assertIn("Code in between - - 2644 -", lines)
        self.assertEqual(lines[-1], f"partial: {PARTIAL} 100.0%")

    def test_progress_for_the_readme(self):
        self.run_in_project(sys.executable, "tools/draw_progress.py", "objdiff/progress.svg", "main")
        texts = re.findall(r">([^<>\n]+)</text>", (self.folder / "objdiff/progress.svg").read_text())
        total = texts.index("Total")
        self.assertEqual(texts[total + 1 : total + 4], ["5", "1", "499"])
        self.assertIn("Not included: 70 functions of original assembly, 409 of Sony's libraries", texts)
        self.assertIn("Not included: 13,008 bytes of Sony's libraries, 2,644 bytes of code between the data", texts)
        self.assertEqual(texts[texts.index("Total", total + 1) + 1 :][:2], ["8", "8,766"])

    def test_progress_of_a_variable(self):
        self.change("src/game/80028D8C.c", f'{PARTIAL}.c"\n', f'{PARTIAL}.c"\nint D_800609D4 = 1;\n')
        self.assertRegex(self.progress(), r"Game code +6328 +12 +6340 +0\.18%")

    def test_new_version_next_to_the_other_files(self):
        self.run_in_project("ninja")
        source = "src/game/80028D8C.c"
        self.run_in_project(sys.executable, "tools/try_code.py", source)
        self.change(source, "#include", "char D_80060B74[12];\n#include")
        output = self.run_in_project(sys.executable, "tools/try_code.py", source, code=1)
        self.assertIn("\nD_80060B74 in 80028D8C.c and D_80060B70 in 80011F68.c overlap\n", output)

    def test_percentages_are_rounded_down(self):
        self.assertEqual([progress.rounded_down(percent) for percent in (100, 99.999, 0.019)], [100, 99.99, 0.01])
        sizes = {"matching": 99999, "open": 1}
        functions = [progress.Function(state, "game", size, 0, state) for state, size in sizes.items()]
        self.assertEqual(list(progress.table(functions, {"game": "Game"}))[1][-1], "99.99%")

    def test_original_assembly_has_no_percentage(self):
        functions = [progress.Function(state, "game", 5, 0, state) for state in ("matching", "assembly")]
        self.assertEqual(list(progress.table(functions, {"game": "Game"}))[1][-1], "100.00%")
        self.assertEqual(list(progress.table(functions[1:], {"game": "Game"}))[1][-1], "-")

    def test_assembly_with_c_is_partial(self):
        functions = [{"name": "a", "size": "4"}]
        unit = {"name": "x", "metadata": {"progress_categories": ["assembly"]}, "functions": functions}
        for compiled, state in ({}, "assembly"), ({"a": False}, "partial"):
            with self.subTest(state), mock.patch("progress.identical_functions", lambda _: compiled):
                self.assertEqual([f.state for f in progress.read_report({"units": [unit]}, [], {"a"})], [state])

    def test_missing_part_of_a_compiled_file(self):
        self.run_in_project("ninja")
        (self.folder / "build/us/src/warpscus.s").unlink()
        self.assertEqual(self.run_in_project("ninja").count(" CC "), 1)

    def test_mistake_in_a_matching_function(self):
        self.change("tests/func_8002A9DC.c", "(D_80060AA8)", "(D_80060AB8)")
        reason = "D_80060AB8 is at another address in the game"
        self.expect_failure(f"func_8002A9DC is in config/us/matching.txt, but {reason}")
        with self.assertRaisesRegex(AssertionError, "progress.py'.*returned 1"):
            self.progress()

    def test_new_names_are_used(self):
        self.run_in_project("ninja")
        self.change("config/us/symbols.txt", "// MALLOC", "// malloc")
        output = self.run_in_project("ninja")
        rules = " CC ", " COMPARE ", " PLACE ", " VARIABLES", " SOURCE src", " SOURCE config"
        self.assertEqual([output.count(rule) for rule in rules], [0, len(FILES), len(FILES), 1, 0, 1])

    def test_new_tools_are_used(self):
        self.run_in_project("ninja")
        rules = " CC ", " SOURCE src", " COMPARE ", " PLACE ", " LIST ", " VARIABLES"
        for tool, used in {
            "compile_c": rules[:4] + rules[5:],
            "psyq_object": rules[:4] + rules[5:],
            "named_object": rules[:4] + rules[5:],
            "original": rules[1:],
            "place_c": rules[2:4] + rules[5:],
            "check_list": rules[4:5],
            "check_source": rules[1:2],
            "leave_out": rules[1:2],
            "c_calculations": rules[1:2],
        }.items():
            with self.subTest(tool):
                self.change(f"tools/{tool}.py", '"""\n', '"""\n\n')
                output = self.run_in_project("ninja")
                expected = {rule: 1 if rule in rules[4:] else len(FILES) for rule in used}
                self.assertEqual({rule: output.count(rule) for rule in rules if rule in output}, expected)

    def test_fake_match(self):
        self.change(f"tests/{PARTIAL}.c", ") {\n", ") {\n    s32 padding[4];\n")
        self.expect_failure(f"{PARTIAL}: unused: s32 padding[4]")

    def test_reasons_are_checked(self):
        self.run_in_project("ninja")
        self.change("config/us/explained.txt", "(u8)letter", "(u8)other")
        output = self.run_in_project("ninja", code=1)
        self.assertEqual([output.count(rule) for rule in (" CC ", " SOURCE src")], [0, 0])
        self.expect_failure("func_80070760: trick: cast: (u8)other: nothing to explain")

    def test_one_variable_in_two_files(self):
        self.change("src/game/80011F68.c", "\n", "\nint D_80060AC0;\n")
        self.run_in_project("ninja")
        self.change("src/game/80028D8C.c", "\n", "\nint D_80060AC0;\n")
        self.expect_failure("D_80060AC0 in 80011F68.c and D_80060AC0 in 80028D8C.c overlap")

    def test_number_instead_of_a_name(self):
        self.change("tests/func_8002A9DC.c", "(D_80060AA8)", "(*(int *)0x80060AA8)")
        self.expect_failure("func_8002A9DC is in config/us/matching.txt, but C has a number for D_80060AA8")

    def test_original_has_its_constants(self):
        self.run_in_project("ninja")
        obj = self.folder / "objdiff/original/game/80011F68.o"
        self.assertIn(" .rodata ", self.run_in_project("mipsel-linux-gnu-objdump", "-h", str(obj)))

    def test_mistake_in_a_partial_function(self):
        self.change(f"tests/{PARTIAL}.c", "out->x", "out->y")
        self.assertRegex(self.progress(), rf"partial: {PARTIAL} 9\d\.\d+%")

    def test_mistake_that_objdiff_does_not_show(self):
        self.change("objdiff.json", "name_address", "none")
        self.change(f"tests/{PARTIAL}.c", "func_8003C2F0(yaw)", "func_8003C364(yaw)")
        with self.assertRaisesRegex(AssertionError, f"{PARTIAL}: 100.0% in objdiff, but other bytes"):
            self.progress()

    def test_function_without_c_in_the_list(self):
        self.change("config/us/matching.txt", IN_LIST, f"{IN_LIST}\nfunc_80028D8C")
        self.expect_failure("func_80028D8C is in config/us/matching.txt, but has no C")

    def test_list_is_checked(self):
        self.change("config/us/matching.txt", IN_LIST, f"{IN_LIST}\nfunc_80014024")
        self.expect_failure("no C file for func_80014024, or run configure.py again")
        self.change("config/us/matching.txt", "func_80014024", IN_LIST)
        self.expect_failure(f"{IN_LIST} is listed twice")

    def test_removed_c_file(self):
        source = self.folder / "src/game/80028D8C.c"
        text = source.read_text()
        self.addCleanup(self.run_in_project, sys.executable, "configure.py")
        self.addCleanup(source.write_text, text)
        source.unlink()
        self.change("config/us/matching.txt", IN_LIST, "")
        for name in FILES["game/80028D8C"]:
            self.change("config/us/explained.txt", f"tests/{name}.c: -: {EXTRA_FILE}\n    {REASON}\n", "")
        self.run_in_project(sys.executable, "configure.py")
        self.assertNotIn("partial:", self.progress())

    def test_c_is_part_of_the_game(self):
        for unit in configure.all_units():
            program = "scus_942.44" if unit.program == "main" else "warpscus"
            inputs = self.run_in_project("ninja", "-t", "inputs", f"build/us/{program}.bin.ok").splitlines()
            self.assertEqual(str(configure.BUILD / unit.split) in inputs, unit.name in FILES)

    def test_wrong_byte_in_the_assembly(self):
        self.change("asm/us/main/data/4C3D8.data.s", ".word 0x3C018006", ".word 0x3C018007")
        self.expect_failure("build/us/scus_942.44.bin orig/us/SCUS_942.44 differ")

    def test_function_of_another_file(self):
        self.change("src/warpscus.c", "F28.c\"\n", "F28.c\"\nint func_80014024(void) { return 1; }\n")
        self.expect_failure("func_80014024: not in this file of the game")

    def test_variable_with_other_content(self):
        self.change("src/game/80028D8C.c", f'{PARTIAL}.c"\n', f'{PARTIAL}.c"\nint D_800609D4 = 5;\n')
        self.expect_failure("D_800609D4 has other content than in the game")

    def test_header_is_used(self):
        shutil.copy(self.folder / "tests/common.h", self.folder / "include/other.h")
        self.change("src/warpscus.c", "\n", "\n#include <other.h>\n")
        self.run_in_project("ninja")
        for header, files in {"tests/common.h": len(FILES), "include/other.h": 1}.items():
            with self.subTest(header):
                self.change(header, "\n", "\n\n")
                self.assertEqual(self.run_in_project("ninja").count("CC src/"), files)

    def test_settings_name_every_file(self):
        units = json.loads((self.folder / "objdiff.json").read_text())["units"]
        self.assertEqual({unit["name"] for unit in units if "base_path" in unit}, set(FILES))
        self.assertEqual(len(units), len(configure.all_units()))
        without_c = {unit["name"].partition("/")[0] for unit in units if unit["metadata"]["auto_generated"]}
        self.assertEqual(without_c, {"assembly", "psyq"})

    def test_settings_build_again_after_a_change(self):
        settings = json.loads((self.folder / "objdiff.json").read_text())
        self.assertEqual([settings["custom_make"], *settings["custom_args"]], ["python", "tools/container.py", "ninja"])
        files = "src/warpscus.c", "src/game/80028D8C.c", "src/game/game.h", "include/types.h", configure.SYMBOLS
        for file in files:
            with self.subTest(file):
                self.assertTrue(any(PurePath(file).full_match(pattern) for pattern in settings["watch_patterns"]))

    def test_configure_refuses_wrong_names(self):
        source = self.folder / "src/game/80012345.c"
        source.touch()
        self.addCleanup(source.unlink)
        output = self.run_in_project(sys.executable, "configure.py", code=1)
        self.assertIn("no file of the game: src/game/80012345.c", output)
        source.unlink()
        self.run_in_project(sys.executable, "configure.py")
        source.touch()


if __name__ == "__main__":
    unittest.main()
