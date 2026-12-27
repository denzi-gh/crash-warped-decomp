import json
import subprocess
import sys
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path[:0] = [".", "tools"]
import configure
import original
from needs_game import needs_game
from place_c import Mismatch
from test_comparison import MISTAKES, SOURCES, folder_with_mistake
from test_place_c import ELSEWHERE, as_if_original, compiled_text, functions_of, place, split_of

SETTINGS = [f"{name}={str(value).lower()}" for name, value in configure.objdiff_settings([])["options"].items()]


def target_of(name):
    return next(unit.target for unit in configure.all_units() if unit.split == split_of(name))


def objdiff_percent(name, compiled):
    with tempfile.TemporaryDirectory() as folder:
        base = Path(folder, "base.o")
        base.write_bytes(compiled.object_for_comparison())
        files = ["-1", target_of(name), "-2", base]
        settings = [part for setting in SETTINGS for part in ("-c", setting)]
        command = ["objdiff-cli", "diff", *files, *settings, "-o", "-", "--format", "json", name]
        symbols = json.loads(subprocess.run(command, check=True, capture_output=True).stdout)["left"]["symbols"]
    return next(symbol["match_percent"] for symbol in symbols if symbol["name"] == name)


@needs_game
class Objdiff(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        names = [file.stem for file in SOURCES.rglob("func_*.c")]
        targets = {str(target_of(name)) for name in names}
        subprocess.run(["ninja", "--quiet", *targets], check=True, capture_output=True)
        with ThreadPoolExecutor() as pool:
            cls.compiled = dict(zip(names, pool.map(place, names)))

    def test_known_functions_match(self):
        with ThreadPoolExecutor() as pool:
            self.assertEqual(set(pool.map(objdiff_percent, *zip(*self.compiled.items()))), {100})

    def test_mistakes_are_noticed(self):
        for title, name, correct, mistake, _ in MISTAKES:
            if ELSEWHERE not in correct:
                with self.subTest(title), folder_with_mistake(name, correct, mistake) as folder:
                    compiled = place(name, folder)
                    self.assertLess(objdiff_percent(name, compiled), 100)

    def test_strings_count_in_a_partial_function(self):
        with folder_with_mistake("func_8003328C", "range = 5", "range = 6") as folder:
            compiled = place("func_8003328C", folder)
            self.assertFalse(compiled.is_identical("func_8003328C"))
            self.assertGreater(objdiff_percent("func_8003328C", compiled), 99.99)

    def test_same_code_with_another_variable(self):
        name, seed = "func_80032154", "static int seed = 1; seed ="
        text = f"void func_80032144(void) {{ {seed} 12345; }} void {name}(int value) {{ {seed} value; }}"
        compiled = compiled_text(text, functions_of(name))
        self.assertEqual(compiled.wrong, {name: "seed is two in C, but one in the game"})
        self.assertLess(objdiff_percent(name, compiled), 100)

    def test_numbers_of_the_split(self):
        text = "extern int D_80060B70[4]; int *func_80026018(void) { return D_80060B70; }"
        functions = as_if_original(text)
        with tempfile.TemporaryDirectory() as folder:
            obj = Path(folder, "test.o")
            obj.write_bytes(compiled_text(text, functions).object_for_comparison())
            command = ["mipsel-linux-gnu-objdump", "--disassemble", "--reloc", obj]
            listing = subprocess.run(command, check=True, capture_output=True, text=True).stdout
            self.assertNotIn("R_MIPS", listing)
            self.assertIn("0x8006", listing)

    def test_old_name_in_the_split(self):
        functions = {"func_80026018": original.Function(0x80026018, bytes(8), {0: ("renamed", 0)})}
        with self.assertRaisesRegex(Mismatch, "renamed: old name, run configure.py again"):
            compiled_text("void func_80026018(void) {}", functions).object_for_comparison()

    def test_equal_offsets_are_no_excuse(self):
        with tempfile.TemporaryDirectory() as folder:
            obj = Path(folder, "test.o")
            text = "int other(void) { return 1; } int func_80026018(void) { return other(); }"
            obj.write_bytes(compiled_text(text, {}).object_for_comparison())
            command = ["mipsel-linux-gnu-readelf", "--relocs", "--symbols", "--wide", obj]
            lines = subprocess.run(command, check=True, capture_output=True, text=True).stdout.splitlines()
            self.assertEqual([line.split()[4] for line in lines if "R_MIPS_26" in line], ["other"])
            self.assertIn("UND other", [" ".join(line.split()[-2:]) for line in lines])


if __name__ == "__main__":
    unittest.main()
