"""The comparison has to accept the known functions and to notice every kind of mistake.

usage: python -m unittest discover tests      (inside the build container)
"""
import shutil
import sys
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, "tools")
from probe_compiler import SOURCES, build, difference, original_functions, original_words

FUNCTIONS = original_functions()

# Function, correct text, mistake, number of words that have to differ (None: any).
MISTAKES = [
    ("another constant", "func_800140C0", "page->kind == 5", "page->kind == 6", 1),
    ("another member", "func_80014024", "return page->users;", "return page->unk_08[6];", 1),
    ("another type", "func_80014024", "/* 0x0F */ s8 users;", "/* 0x0F */ u8 users;", 1),
    ("another comparison", "func_80021008", "slot[1] != SLOT_END", "slot[1] == SLOT_END", None),
    ("another variable", "func_8002A9DC", "func_8001152C(D_80060AA8);", "func_8001152C(D_80060AB8);", 1),
    ("the variable next to it", "func_8002A9DC", "D_80060AA8", "D_80060AAC", 1),
    ("another function called", "func_800351EC", "func_8005321C", "func_80053220", 1),
    ("another static variable", "func_800351EC", "D_80060A08", "D_80060A0C", 2),
    ("another string", "func_8003328C", ".rodata at 0x8001052C", ".rodata at 0x80010530", None),
    ("another jump table", "func_80037AE4", ".rodata at 0x80010868", ".rodata at 0x8001086C", 1),
    ("statements in another order", "func_8002A9DC", "func_8001152C(D_80060AB8);\n    func_8001152C(D_80060AA8);",
     "func_8001152C(D_80060AA8);\n    func_8001152C(D_80060AB8);", 2),
    ("a statement too many", "func_8002A9DC", "return RESULT_OK;", "func_8001152C(0); return RESULT_OK;", None),
    ("a statement missing", "func_8002A9DC", "func_8001152C(D_80060AA8);", "", None),
]


def build_with_mistake(name, correct, mistake):
    with tempfile.TemporaryDirectory() as temporary:
        folder = Path(temporary)
        for file in [*SOURCES.glob("*.h"), SOURCES / f"{name}.c"]:
            shutil.copy(file, folder)
        found = 0
        for file in folder.iterdir():
            text = file.read_text()
            found += text.count(correct)
            file.write_text(text.replace(correct, mistake))
        if not found:
            raise ValueError(f"{name}: {correct!r} not found")
        return build(name, folder=folder)


def original(name):
    return original_words(SOURCES / f"{name}.c", FUNCTIONS)


class Comparison(unittest.TestCase):
    def test_known_functions_match(self):
        names = [file.stem for file in SOURCES.glob("func_*.c")]
        with ThreadPoolExecutor() as pool:
            results = dict(zip(names, pool.map(lambda name: difference(build(name), original(name)), names)))
        self.assertEqual({name: count for name, count in results.items() if count}, {})

    def test_mistakes_are_noticed(self):
        for title, name, correct, mistake, expected in MISTAKES:
            with self.subTest(title):
                count = difference(build_with_mistake(name, correct, mistake), original(name))
                self.assertGreater(count, 0)
                if expected is not None:
                    self.assertEqual(count, expected)

    def test_every_changed_word_counts(self):
        words = original("func_80014468")
        for position in range(len(words)):
            for bit in range(32):
                changed = [*words]
                changed[position] ^= 1 << bit
                self.assertEqual(difference(changed, words), 1)

    def test_length_counts(self):
        words = original("func_8002A9DC")
        self.assertEqual(difference(words[:-1], words), 1)
        self.assertEqual(difference([*words, 0], words), 1)


if __name__ == "__main__":
    unittest.main()
