import contextlib
import io
import re
import shutil
import sys
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor
from itertools import pairwise
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import probe_compiler
from needs_game import needs_game
from probe_compiler import (SOURCES, compare, difference, function_sizes, original_code, original_words, source_of,
                            variants)

SIZES = function_sizes()

# None: any number of words
MISTAKES = [
    ("another constant", "func_800140C0", "page->kind == 5", "page->kind == 6", 1),
    ("another member", "func_80014024", "return page->users;", "return page->unk_08[6];", 1),
    ("another type", "func_80014024", "s8 users;", "u8 users;", 1),
    ("another comparison", "func_80021008", "slot[1] != SLOT_END", "slot[1] == SLOT_END", None),
    ("another variable", "func_8002A9DC", "func_8001152C(D_80060AA8);", "func_8001152C(D_80060AB8);", 1),
    ("the variable next to it", "func_8002A9DC", "D_80060AA8", "D_80060AAC", 1),
    ("another function called", "func_800351EC", "func_8005321C", "func_80053220", 1),
    ("another static variable", "func_800351EC", "D_80060B1E", "D_80060B20", 1),
    ("another address of a value", "func_800351EC", ".sdata at 0x80060A08", ".sdata at 0x80060A0C", None),
    ("another address of a string", "func_8003328C", ".rodata at 0x8001052C", ".rodata at 0x80010530", None),
    ("another string", "func_8003328C", "x:%d", "X:%d", 1),
    ("another small string", "func_80011FD0", "[%X]", "[%x]", 1),
    ("another address of a jump table", "func_80037AE4", ".rodata at 0x80010868", ".rodata at 0x8001086C", None),
    ("cases exchanged", "func_80037AE4", "case 1:", "case 7:\n    case 1:", None),
    ("statements in another order", "func_8002A9DC", "func_8001152C(D_80060AB8);\n    func_8001152C(D_80060AA8);",
     "func_8001152C(D_80060AA8);\n    func_8001152C(D_80060AB8);", 2),
    ("a statement too many", "func_8002A9DC", "return RESULT_OK;", "func_8001152C(0); return RESULT_OK;", None),
    ("a statement missing", "func_8002A9DC", "func_8001152C(D_80060AA8);", "", None),
    ("another variable of WARPSCUS.BIN", "func_80071564", "D_80068E98", "D_80068E9C", 1),
    ("another operation in WARPSCUS.BIN", "func_80071564", "|= flags", "^= flags", 1),
    ("another string in WARPSCUS.BIN", "func_80071194", '"*"', '"?"', 1),
]

# As in docs/compiler.md: SCUS_942.44, WARPSCUS.BIN
MATCHING = {
    "gcc": {
        "2.7.2": (1, 1), "2.7.2 cygnus": (3, 3), "2.8.0": (29, 8), "2.8.1": (30, 8), "2.91.66": (3, 0),
        "2.95.2": (5, 1),
    },
    "aspsx": {
        "2.56": (14, 0), "2.67": (29, 8), "2.77": (30, 8), "2.79": (30, 8), "2.81": (29, 8), "2.86": (29, 8),
    },
    "small-data": {
        "-G0": (23, 8), "-G1": (23, 8), "-G2": (23, 7), "-G3": (23, 7), "-G4": (28, 2), "-G5": (29, 2), "-G6": (30, 2),
        "-G8": (30, 2), "-G9": (30, 2), "-G15": (30, 2), "-G16": (29, 2),
    },
    "flags": {
        "none": (0, 0), "-O1": (0, 1), "-O2": (30, 8), "-O3": (29, 7), "-O2 -g": (30, 8),
        "-O2 -funsigned-char": (30, 8), "-O2 -fno-builtin": (30, 8), "-O2 -mno-split-addresses": (15, 1),
        "-O2 -fno-schedule-insns": (8, 5), "-O2 -fno-schedule-insns2": (1, 2), "-O2 -fno-strength-reduce": (25, 7),
        "-O2 -fno-delayed-branch": (0, 1), "-O2 -fomit-frame-pointer": (30, 8), "-O2 -ffast-math": (30, 8),
        "-O2 -mcpu=r3900": (29, 8),
    },
}  # fmt: skip
FOLDERS = "main/game", "warpscus"
SMALL_VARIABLES = range(0x80060878, 0x80060B60)


@contextlib.contextmanager
def folder_with_mistake(name, correct, mistake):
    with tempfile.TemporaryDirectory() as temporary:
        folder = shutil.copytree(SOURCES, Path(temporary, "sources"))
        found = 0
        for file in [*folder.glob("*.h"), source_of(name, folder)]:
            text = file.read_text()
            found += text.count(correct)
            file.write_text(text.replace(correct, mistake))
        if not found:
            raise ValueError(f"{name}: {correct!r} not found")
        yield folder


def printed(*arguments):
    output = io.StringIO()
    with contextlib.redirect_stdout(output), mock.patch.object(sys, "argv", ["probe_compiler.py", *arguments]):
        probe_compiler.main()
    return output.getvalue().splitlines()


def functions_of_the_game(folder):
    """Name and instructions."""
    code = "".join(path.read_text() for path in Path("asm/us", folder).glob("*.s"))
    found = re.findall(r"^glabel (\w+)\n(.*?)^endlabel", code, re.M | re.S)
    lines = {name: re.findall(r"/\* \w+ \w{8} \w{8} \*/(.*)", body) for name, body in found}
    return {name: [" ".join(line.split()) for line in body] for name, body in lines.items()}


def has_own_register(instruction):
    """Address of a small variable."""
    access = re.fullmatch(r"([ls])\w+ (\$\w+), %lo\(D_(\w{8})\)\((\$\w+)\)", instruction)
    if not access or int(access[3], 16) not in SMALL_VARIABLES or access[4] == "$at":
        return False
    return access[1] == "s" or access[2] != access[4]


def original(name):
    return original_code(source_of(name), SIZES)


class Arguments(unittest.TestCase):
    def test_columns_do_what_they_say(self):
        for title, changes in variants("small-data", {"gcc": "4.3"}).items():
            self.assertEqual(changes, {"gcc": "4.3", "small_data": int(title.removeprefix("-G"))})

    def test_function_without_a_file(self):
        output = io.StringIO()
        with contextlib.redirect_stderr(output), mock.patch.object(sys, "argv", ["probe_compiler.py", "func_8"]):
            with self.assertRaises(SystemExit):
                probe_compiler.main()
        self.assertIn("no file in tests/compiler for func_8", output.getvalue())

    def test_options_without_effect_are_refused(self):
        for arguments in ("--flags=-O2 -G4",), ("--flags=-G4",), ("--diff", "--vary", "small-data"):
            with self.subTest(arguments), contextlib.redirect_stderr(io.StringIO()) as output:
                self.assertRaises(SystemExit, printed, *arguments)
                self.assertIn("--vary", output.getvalue().splitlines()[-1])


@needs_game
class Comparison(unittest.TestCase):
    def test_known_functions_match(self):
        names = [file.stem for file in SOURCES.rglob("func_*.c")]
        with ThreadPoolExecutor() as pool:
            results = dict(zip(names, pool.map(lambda name: compare(name, original(name)), names)))
        self.assertEqual({name: count for name, count in results.items() if count}, {})

    def test_mistakes_are_noticed(self):
        for title, name, correct, mistake, expected in MISTAKES:
            with self.subTest(title):
                with folder_with_mistake(name, correct, mistake) as folder:
                    count = compare(name, original(name), folder=folder)
                self.assertGreater(count, 0)
                if expected is not None:
                    self.assertEqual(count, expected)

    def test_results_in_the_document(self):
        for setting, expected in MATCHING.items():
            lines = printed("--vary", setting)
            titles = lines[0].split("|")[1]
            self.assertEqual("".join(titles.split()), "".join(expected).replace(" ", ""))
            for program, counts in zip(("SCUS_942.44", "WARPSCUS.BIN"), zip(*expected.values())):
                matching = next(line for line in lines if line.startswith(program))
                self.assertEqual(tuple(int(count) for count in matching.split("|")[1].split()), counts)

    def test_only_one_program_has_small_variables(self):
        for folder, expected in {"main/game": (296, 31), "warpscus": (0, 0)}.items():
            code = "".join(path.read_text() for path in Path("asm/us", folder).glob("*.s"))
            self.assertEqual((code.count("%gp_rel("), len(re.findall(r"%lo\(\w+\)\(\$at\)", code))), expected)

    def test_small_variables_with_their_own_register(self):
        for folder, expected in zip(FOLDERS, (("", "", 0), ("func_8006F64C", "func_80072094", 30))):
            functions = functions_of_the_game(folder).items()
            names = sorted(name for name, function in functions if any(map(has_own_register, function)))
            self.assertEqual((min(names, default=""), max(names, default=""), len(names)), expected)

    def test_strings_at_the_limit(self):
        for text, address, begin, end in (
            ("fwc %d\n", 0x800608F8, 0x80060878, 0x80060A38),  # .sdata
            ("%d p l%c\n", 0x800100A8, 0x80010000, 0x8001101C),  # .rodata
            ("*", 0x8006EB04, 0x8006EA78, 0x8006EB2C),  # .rodata of WARPSCUS.BIN
        ):
            expected = text.encode() + b"\0"
            found = b"".join(word.to_bytes(4, "little") for word in original_words(address, len(expected) // 4 + 1))
            self.assertEqual(found[: len(expected)], expected)
            self.assertIn(address, range(begin, end))

    def test_every_function_frees_its_stack_after_the_jump(self):
        for folder, expected in zip(FOLDERS, (277, 57)):
            pairs = [pair for function in functions_of_the_game(folder).values() for pair in pairwise(function)]
            before = [first for first, second in pairs if second.startswith("addiu $sp, $sp, 0x")]
            self.assertEqual(before, ["jr $ra"] * expected)

    def test_differences_are_shown(self):
        for arguments, differs in {
            ("func_80015798",): False,
            ("func_80071564",): False,
            ("func_80015798", "--gcc", "4.3"): True,
            ("func_8003328C", "--aspsx", "4.1"): True,
            ("func_80015798", "--flags=-O1"): True,
        }.items():
            with self.subTest(arguments):
                self.assertEqual(any(line.startswith("* ") for line in printed("--diff", *arguments)), differs)

    def test_different_constants_are_shown(self):
        name, table = "func_80037AE4", 0x80010868
        code, right = original(name), original_words(table, 6)
        for position, word in enumerate(right):
            words = {table: [*right[:position], 5, *right[position + 1 :]], 0x80037AE4: code}
            changed = mock.patch("probe_compiler.original_words", lambda address, count: words[address])
            with self.subTest(position), changed:
                lines = printed("--diff", name)
                expected = [f"* {table + 4 * position:08X}  {'5':36}{word:X}"]
                self.assertEqual([line for line in lines if line[0] == "*"], expected)
                self.assertEqual(len(lines), len(code) + 6)
                self.assertEqual(compare(name, code), 1)

    def test_every_option_counts(self):
        titles = {"gcc": "2.8.1", "aspsx": "2.79", "small-data": "-G8", "flags": "-O2"}
        for name, option, value in (
            ("func_80015798", "gcc", "4.3"), ("func_8003328C", "aspsx", "4.1"), ("func_80015798", "flags", "-O1"),
        ):  # fmt: skip
            for setting in titles.keys() - {option}:
                with self.subTest(option, vary=setting):
                    lines = printed(name, "--vary", setting, f"--{option}={value}")
                    position = re.split(r" {2,}", lines[0].split("| ")[1].strip()).index(titles[setting])
                    self.assertNotEqual(lines[1].split("|")[1].split()[position], "0")

    def test_every_changed_word_counts(self):
        words = original("func_80014468")
        for position in range(len(words)):
            for bit in range(32):
                changed = [*words]
                changed[position] ^= 1 << bit
                self.assertEqual(difference(changed, words), 1)

    def test_functions_have_to_follow_each_other(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, "test.c")
            source.write_text("s32 func_8002A9DC(void) {\n}\ns32 func_80030A34(void) {\n}\n")
            with self.assertRaisesRegex(ValueError, "does not follow"):
                original_code(source, SIZES)

    def test_length_counts(self):
        words = original("func_8002A9DC")
        self.assertEqual(difference(words[:-1], words), 1)
        self.assertEqual(difference([*words, 0], words), 1)


if __name__ == "__main__":
    unittest.main()
