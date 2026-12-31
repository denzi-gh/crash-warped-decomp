import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import original
from needs_game import needs_game

CODE = """
glabel func_80012000
    /* 2800 80012000 0680023C */  lui        $v0, %hi(D_80060AA8 + 0x8)
    /* 2804 80012004 B00A4224 */  addiu      $v0, $v0, %lo(D_80060AA8 - 0x4)
    /* 2808 80012008 0A80000C */  jal        func_80012028
    /* 280C 8001200C 00000000 */   nop
endlabel func_80012000
"""


class Split(unittest.TestCase):
    def test_functions(self):
        function = original.read_functions(CODE)["func_80012000"]
        self.assertEqual((function.address, function.code.hex()), (0x80012000, "0680023cb00a42240a80000c00000000"))
        references = {0: ("D_80060AA8", 8), 4: ("D_80060AA8", -4), 8: ("func_80012028", 0)}
        self.assertEqual(function.references, references)

    def test_new_code(self):
        changed = original.replace_code(CODE, "func_80012000", bytes(range(16)))
        self.assertEqual(changed.count(".word 0x"), 4)
        self.assertIn(".word 0x03020100", changed)

    def test_list_of_functions(self):
        with tempfile.NamedTemporaryFile() as file, mock.patch("original.MATCHING", Path(file.name)):
            Path(file.name).write_text("// no comment\n# comment\n\nfunc_80012000\n")
            self.assertEqual(original.matching(), ["// no comment", "func_80012000"])

    def test_addresses(self):
        for name, address in {
            "D_80060AA8": 0x80060AA8, "func_80012000": 0x80012000, "malloc": 0x800112F8, "D_1F7FFFFF": 0x1F7FFFFF,
            "D_00000001": None, "D_80060aa8": None, "D_80060AA8x": None, "unknown": None,
        }.items():  # fmt: skip
            with self.subTest(name):
                self.assertEqual(original.address_of(name), address)


@needs_game
class Game(unittest.TestCase):
    def test_contents(self):
        self.assertEqual(original.content_at(0x80060A34, 100), bytes(4))
        self.assertEqual(original.content_at(0x8006EB10, 7), b"cdrom:\\")
        self.assertEqual(original.content_at(0x80060A38, 4), b"")

    def test_sections_follow_each_other(self):
        ends = [(addresses.start, addresses.stop) for addresses in original.SECTIONS.values()]
        self.assertEqual([stop for _, stop in ends[:-1]], [start for start, _ in ends[1:]])
        for address, expected in {
            0x80010000: ("main", ".rdata"), 0x80060A37: ("main", ".sdata"), 0x80060A38: ("main", ".sbss"),
            0x80072277: ("warpscus", ".data"), 0x80072278: (None, None),
        }.items():  # fmt: skip
            self.assertEqual(original.section_at(address), expected)

    def test_only_three_functions_are_outside_of_the_code(self):
        found = [item for path in original.SPLIT.rglob("*.s") for item in original.functions_of(path).items()]
        others = [name for name, function in found if original.section_at(function.address)[1] != ".text"]
        self.assertEqual(others, ["func_8005D370", "func_8005D898", "func_8005D968"])

    def test_constants_of_a_file(self):
        for file, start, end in ("main/data/game/8001235C", 0x80010068, 0x80010230), \
                ("warpscus/data/warpscus", 0x8006EA78, 0x8006EB2C):
            with self.subTest(file):
                begin, content = original.constants_of(original.SPLIT / f"{file}.rodata.s")
                self.assertEqual((begin, begin + len(content)), (start, end))
        with tempfile.NamedTemporaryFile() as file:
            Path(file.name).write_text('dlabel D_8001052C\n    /* D2C 8001052C */ .asciz "x:%d"\n')
            self.assertEqual(len(original.constants_of(Path(file.name))[1]), 62)

    def test_what_follows(self):
        for end, expected in {
            0x8005BC58 + 64: False, 0x8005BC58 + 60: True, 0x8005BC58 + 61: True,
            0x800608AE: False, 0x8005C654 + 4: True, 0x8005C638: True,  # zeros behind
            0x8006090C: False,  # only WARPSCUS uses it
            0x80060878: False, 0x8006EB2C: False,
            0x8005D370: False, 0x8005D36C: True,  # in front of a function
        }.items():  # fmt: skip
            with self.subTest(hex(end)):
                self.assertEqual(original.is_longer(end), expected)
        self.assertEqual([original.is_longer(0x80060A34, more) for more in (0, 4)], [True, False])

    def test_names_of_the_list_are_borders(self):
        for names, expected in ({}, True), ({"next": 0x800608BC}, False):
            with self.subTest(names), mock.patch("original.named_addresses", lambda: names):
                original.labels.cache_clear()
                self.assertEqual(original.is_longer(0x800608BC), expected)
        original.labels.cache_clear()


if __name__ == "__main__":
    unittest.main()
