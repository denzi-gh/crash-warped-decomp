import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
from needs_game import needs_game
from test_comparison import SOURCES, folder_with_mistake
from test_place_c import SEEDS
import original
import try_code

MISTAKES = {  # function, correct, mistake, kinds of differences
    "number": ("func_80030A34", "out->y =", "out->x =", {"number"}),
    "register": ("func_80030A34", "horizontal >> 12) * func_8003C364", "horizontal / 4096) * func_8003C364",
                 {"register", "only in C"}),
    "name": ("func_80030A34", "func_8003C2F0(pitch)", "func_8003C364(pitch)", {"name"}),
    "variable": ("func_80019A38", "&D_80068EA0[i]", "&D_80068EA0[i + 1]", {"name"}),
    "type": ("func_80014024", "return page->users;", "return *(char *)&page->users;", {"type"}),
    "stack": ("func_80030A34", "    s32 horizontal;\n", "    s32 horizontal;\n    s32 other[2];\n", {"stack"}),
    "missing": ("func_800197B0", "        next = child->next;\n", "",
                {"only in the game", "register", "jump"}),
    "instruction": ("func_8001ABF8", "result == 0 &&", "result != 0 &&", {"instruction"}),
}


class Results(unittest.TestCase):
    def test_objdiff_alone_does_not_decide(self):
        for reason, end in ("", "other bytes"), ("seed is wrong", "seed is wrong"):
            text = str(try_code.Result("one", 100, 3, [], False, reason))
            self.assertEqual(text, f"one: 100.00%, 0 of 3 instructions differ: {end}")

    def test_only_the_same_is_100_percent(self):
        rows = [try_code.Row("0x0", "nop", "")]
        self.assertIn("99.99%, 1 of 556", str(try_code.Result("one", 99.999, 556, rows, False, "")))


@needs_game
class Differences(unittest.TestCase):
    def test_proven_functions(self):
        with ThreadPoolExecutor() as pool:
            for results, problems in pool.map(try_code.compare, sorted(SOURCES.rglob("func_*.c"))):
                self.assertEqual([str(result) for result in results], [f"{one.name}: identical" for one in results])
                self.assertEqual(problems, [])

    def test_kinds(self):
        for title, (name, correct, mistake, kinds) in MISTAKES.items():
            with self.subTest(title), folder_with_mistake(name, correct, mistake) as folder:
                (result,), _ = try_code.compare(folder / f"{name}.c")
                self.assertEqual({row.kind for row in result.rows}, kinds, result)
                self.assertFalse(result.identical)
                self.assertLess(result.percent, 100)

    def test_jump_targets_start_at_the_function(self):
        name, correct, mistake, _ = MISTAKES["missing"]
        with folder_with_mistake(name, correct, mistake) as folder:
            (result,), _ = try_code.compare(folder / f"{name}.c")
        self.assertIn(try_code.Row("0x60", "bnez $a0, 0x3c", "bnez $a0, 0x3c"), result.rows)


@needs_game
class Files(unittest.TestCase):
    ONE = "int D_800609D4 = {}; void func_80032144(void) {{ D_800609D4 = {}; }}"
    RIGHT = ONE.format(1, 12345)
    TWO = """int D_800609D4 = 1;
        void func_80032154(int value) { D_800609D4 = value; } void func_80032144(void) { D_800609D4 = 12345; }"""

    def report(self, *texts, tool="tools/try_code.py", code=1):
        """One file per folder."""
        with tempfile.TemporaryDirectory() as folder:
            files = [Path(folder, f"{number}/a.c") for number in range(len(texts))]
            for file, text in zip(files, texts):
                file.parent.mkdir()
                file.write_text(text)
            done = subprocess.run([sys.executable, tool, *files], capture_output=True, text=True)
        self.assertEqual((done.returncode, done.stderr), (code, ""))
        return done.stdout

    def order(self, *texts, code=1):
        return [line[0] for line in self.report(*texts, code=code).splitlines() if line.endswith("/a.c")]

    def test_wrong_variable_with_equal_instructions(self):
        text = self.report(SEEDS.format("static int D_800609D4 = 1;", "", "D_800609D4", *["", "", "D_800609D4"] * 2))
        self.assertIn("D_800609D4 is at another address in the game", text)
        self.assertEqual(text.count("identical"), 2)

    def test_warpscus_in_any_folder(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(shutil.copytree(SOURCES / "warpscus", Path(folder, "other")), "func_80071564.c")
            shutil.copy(SOURCES / "common.h", folder)
            results, _ = try_code.compare(source)
        self.assertEqual({str(result) for result in results}, {"func_80071564: identical", "func_80071590: identical"})

    def test_right(self):
        self.assertEqual(self.report(self.RIGHT, code=0), "func_80032144: identical\n")

    def test_everything_that_stops_the_build(self):
        name = "D_800609D4"
        for text, message in {
            self.ONE.format(2, 12345): f"{name} has other content than in the game",
            f"int D_80060A08 = 0; {self.RIGHT}": "D_800609D4 comes before D_80060A08 in the game",
            self.TWO: "func_80032144 comes before func_80032154 in the game",
            "void func_80032144(void) { static int seed = 1; seed = 12345; }":
                "seed in 80028D8C.c is static, but func_80032064 uses it",
            f"short {name} = 1; void func_80032144(void) {{ *(int *)&{name} = 12345; }}":
                f"{name} in 80028D8C.c is smaller than in the game",
            self.RIGHT.replace("{", '{ __asm__("");'): 'a.c:1: func_80032144: assembly: __asm__("")',
        }.items():
            with self.subTest(text):
                lines = self.report(text).splitlines()
                self.assertIn("func_80032144: identical", lines)
                self.assertTrue(any(line.endswith(message) for line in lines), lines)

    def tricks(self, text, *declared, found=(), unit="game/80011F68", explained=""):
        """Next to another file that ninja has checked."""
        with tempfile.TemporaryDirectory() as folder:
            source, saved, reasons = (Path(folder, name) for name in ("a.c", f"{unit}.json", "explained.txt"))
            saved.parent.mkdir(exist_ok=True)
            saved.write_text(json.dumps([[*found], [[*one, f"src/{unit}.c", 3] for one in declared]]))
            source.write_text(text)
            reasons.write_text(explained)
            with mock.patch("try_code.COMPILED", Path(folder)), mock.patch("original.EXPLAINED", reasons):
                is_right, _, output = try_code.report(source)
        lines = output.splitlines()
        problems = [line for line in lines if not line.endswith(": identical")]
        self.assertIn("func_80032144: identical", lines)
        self.assertEqual(is_right, not problems)
        return [line for line in problems if not line.startswith("    ")]

    def test_other_files(self):
        text, other = f"extern int D_80068E98; {self.RIGHT}", ("D_80068E98", "short")
        for unit, message in {
            "game/80011F68": ["a.c:1: D_80068E98: conflict: other than in src/game/80011F68.c:3"],
            "game/80035410": ["src/game/80035410.c:3: D_80068E98: conflict: other than in a.c:1"],
            "warpscus": ["src/warpscus.c:3: D_80068E98: conflict: other than in a.c:1"],
            "game/80028D8C": [],  # the older version
        }.items():
            with self.subTest(unit):
                self.assertEqual(self.tricks(text, other, unit=unit), message)
        found = [("src/game/80011F68.c", 1, 0, "-", "branch", "#if ONE")]
        self.assertEqual(self.tricks(text, ("D_80068E98", "int"), found=found), [])

    def test_reasons_of_the_file_in_src(self):
        text = self.RIGHT.replace("{", "{ goto end; end:")
        found = [line.partition(": ")[2] for line in self.tricks(text)]
        self.assertTrue(found)
        reasons = "".join(f"src/game/80028D8C.c: {line}\n    leaves early like the others\n" for line in found)
        self.assertEqual(self.tricks(text, explained=reasons), [])
        outdated = [f"explained.txt: src/game/80028D8C.c: {one}: nothing to explain" for one in found]
        of_other = reasons.replace("func_80032144", "func_80032154")
        self.assertEqual(self.tricks(self.RIGHT, explained=reasons + of_other), outdated)
        both = f"{self.RIGHT} void func_80032154(int value) {{ D_800609D4 = value; }}"
        for name, text in ("func_80032144", reasons), ("func_80032154", of_other):
            wanted = [line.replace("func_80032144", name) for line in outdated]
            self.assertEqual(self.tricks(both, explained=text), wanted)

    def test_any_name(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, "a b $1", "c d.c")
            source.parent.mkdir()
            source.write_text(self.RIGHT)
            self.assertEqual(try_code.report(source)[::2], (True, "func_80032144: identical"))

    def test_order(self):
        better, worse = (self.ONE.format(1, text) for text in ("1234", "1234 * D_800609D4"))
        other_content, trick = self.ONE.format(2, 12345), self.RIGHT.replace("{", '{ __asm__("");')
        self.assertEqual(self.order("int", worse, better, other_content, self.RIGHT, code=0), [*"43210"])
        self.assertEqual(self.order(trick, self.RIGHT, code=0), [*"10"])
        self.assertEqual(self.order(better, worse), [*"01"])

    def test_every_function_counts(self):
        wrong_first, wrong_second = self.TWO.replace("= value", "= value + 1"), self.TWO.replace("= 12345", "= value()")
        self.assertEqual(self.order(wrong_second, wrong_first), [*"10"])
        self.assertEqual(self.order(wrong_first, wrong_second), [*"01"])
        self.report(f"{self.RIGHT} void func_80032154(int value) {{ D_800609D4 = value + 1; }}", code=1)

    def test_relative_path(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(os.path.relpath(folder), "a.c")
            for text, message in (
                (self.RIGHT.replace("{", '{ __asm__("");'), "\na.c:1: func_80032144: assembly"),
                ("#error stop", "\na.c:1: #error"),
            ):
                source.write_text(text)
                self.assertIn(message, try_code.report(source)[2])

    def compare(self, text):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, "a.c")
            source.write_text(text)
            return try_code.compare(source)

    def test_finished_file(self):
        """As if the game had a file with one function."""
        function = original.functions_of(original.files_by_function()["func_80032144"])["func_80032144"]
        nothing, message = (0, b""), "all functions match, but {}"
        with mock.patch("original.functions_of", lambda _: {"func_80032144": function}):
            for text, constants, problems in (
                (self.RIGHT, nothing, []),
                (f"int D_800609C0 = 62500; {self.RIGHT}", nothing, [message.format(".sdata has no clear place")]),
                (self.RIGHT, (0x80010000, b"text"), [message.format("the constants do not")]),
                (self.RIGHT.replace("12345", "1234"), (0x80010000, b"text"), []),
            ):
                with self.subTest(text), mock.patch("try_code.constants_behind", lambda _: constants):
                    self.assertEqual(self.compare(text)[1], problems)

    def test_listed_functions_come_first(self):
        names = "func_80032144", "func_80032154"
        text = SEEDS.format(*["", "static int seed = 1; ", "seed"] * 2, "", "", "").partition("void func_80032240")[0]
        for listed in names:
            with self.subTest(listed), mock.patch("original.matching", lambda: [listed]):
                self.assertEqual([result.name for result in self.compare(text)[0] if result.identical], [listed])

    def test_warnings_of_the_compiler(self):
        problems = self.compare("extern char *D_800609D4; void func_80032154(int value) { D_800609D4 = value; }")[1]
        self.assertRegex("\n".join(problems), "a.c:1: warning: assignment makes pointer from integer without a cast$")

    def test_split_without_its_object(self):
        with mock.patch("try_code.settings", lambda: ["-c", "none"]):
            with self.assertRaisesRegex(try_code.CompileError, r"--config.*\ndid ninja run\?"):
                self.compare(self.RIGHT)

    def test_messages(self):
        for text, message in {
            "void func_80032154(void) { return }": "parse error before `}'",
            "void other(void) {}": "not in the game: other",
            "void func_80032154(void) {} void func_80070760(void) {}": "functions of 2 files",
            "int D_800609D4 = 1;": "no function",
        }.items():
            with self.subTest(text):
                self.assertIn(message, self.report(text))


if __name__ == "__main__":
    unittest.main()
