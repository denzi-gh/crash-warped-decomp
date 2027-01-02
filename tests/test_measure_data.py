import sys
import tempfile
import unittest
from collections import defaultdict
from functools import cache
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import measure_data
import original
from measure_data import (
    CODE,
    DATA_OF_ASSEMBLY,
    DATA_OF_LIBRARIES,
    LIBRARIES,
    REST,
    Data,
    category_at,
    matching_bytes,
)
from needs_game import needs_game
from place_c import Mismatch
from test_place_c import as_if_original, compiled_text, functions_of

TEXT = "int printf(const char *, ...); void func_80032144(void) {{ printf({}); }}"
STRING, BEGIN = '"-----sp-double ref\\n"', 0x800106A0
ORIGINAL = as_if_original("extern char D_800106A0[]; " + TEXT.format("D_800106A0"))


@cache
def users():
    """Parts of the game by the address they use."""
    found = defaultdict(set)
    for path in original.SPLIT.rglob("*.s"):
        part = path.relative_to(original.SPLIT).with_suffix("").parts[1]
        for function in original.functions_of(path).values():
            for name, distance in function.references.values():
                if address := original.address_of(name):
                    found[address + distance].add(part)
    return sorted(found.items())


def pieces(compiled):
    """Start and size."""
    found = []
    for address in sorted(matching_bytes(compiled)):
        if found and address == sum(found[-1]):
            found[-1][1] += 1
        else:
            found.append([address, 1])
    return found


@needs_game
class Matching(unittest.TestCase):
    def pieces(self, text, functions=None, matching=()):
        return pieces(compiled_text(text, functions or {}, matching))

    def test_variables(self):
        for text, expected in {
            "int D_800609D4 = 1;": [[0x800609D4, 4]],
            "int D_800609D4 = 1, D_800609D8 = 1;": [[0x800609D4, 8]],
            "int D_800609C0 = 62500, D_800609D8 = 1;": [[0x800609C0, 4], [0x800609D8, 4]],
            "int D_80060AA8;": [],
            "extern int D_800609D4; int *get(void) { return &D_800609D4; }": [],
            "": [],
        }.items():
            with self.subTest(text):
                self.assertEqual(self.pieces(text), expected)

    def test_padding_belongs_to_the_variable(self):
        self.assertEqual(self.pieces("short D_80060A0C = 0;"), [[0x80060A0C, 4]])

    def test_variables_of_warpscus(self):
        functions = as_if_original("void func_80070000(void) {}")
        self.assertEqual(self.pieces("int D_800721E8 = -1, D_800721EC = -1;", functions), [[0x800721E8, 8]])

    def test_other_content(self):
        with self.assertRaises(Mismatch):
            self.pieces("int D_800609D4 = 2;")

    def test_content_is_compared_again(self):
        compiled = compiled_text("int D_800609D4 = 2;", {})
        with mock.patch.object(compiled, "check_variables"):
            self.assertEqual(pieces(compiled), [])

    def test_string_of_a_function(self):
        text, expected = TEXT.format(STRING), [[BEGIN, 20]]
        self.assertEqual(self.pieces(text, ORIGINAL, ["func_80032144"]), expected)
        self.assertEqual(self.pieces(text, ORIGINAL), [])
        self.assertEqual(self.pieces(text, {}, ["func_80032144"]), [])

    def test_padding_in_front_of_a_jump_table(self):
        cases = " ".join(f"case {number}: return {number * number};" for number in range(8))
        table = f" int other(int x) {{ switch (x) {{ {cases} }} return 0; }}"
        functions = as_if_original("extern char D_800103F8[]; " + TEXT.format("D_800103F8"))
        text = TEXT.format('"ERROR CamProcessMessage():  Unknown opcode (%d)\\n"')
        for behind, size in ("", 49), (' void other(void) { printf("other text"); }', 49), (table, 56):
            self.assertEqual(self.pieces(text + behind, functions, ["func_80032144"]), [[0x800103F8, size]])

    def test_string_of_a_called_function(self):
        caller = "void func_80032154(void) { func_80032144(); }"
        text = TEXT.format(STRING) + caller
        functions = ORIGINAL | as_if_original("void func_80032144(void);" + caller)
        self.assertEqual(self.pieces(text, functions, ["func_80032154"]), [])
        self.assertEqual(self.pieces(text, functions, ["func_80032144"]), [[BEGIN, 20]])

    def test_variable_of_a_partial_function(self):
        text = "int D_800609D4 = 1; int func_80032144(void) { return D_800609D4; }"
        self.assertEqual(self.pieces(text, functions_of("func_80032144")), [[0x800609D4, 4]])


@needs_game
class Owners(unittest.TestCase):
    """Fixed addresses against the instructions of the game."""

    @classmethod
    def setUpClass(cls):
        addresses = set(measure_data.data_addresses())
        cls.used = {address: parts for address, parts in users() if address in addresses}

    def test_libraries_use_only_their_data(self):
        shared = {0x80010000, 0x80060880, 0x80060884, 0x8006EA78}  # borders and sizes for __SN_ENTRY_POINT
        for address, parts in self.used.items():
            is_inside = any(address in addresses for addresses in DATA_OF_LIBRARIES)
            with self.subTest(hex(address)):
                self.assertEqual("psyq" in parts, is_inside or address in shared)

    def test_borders_of_the_libraries(self):
        """A used address on both sides."""
        starts = {address for addresses in original.SECTIONS.values() for address in (addresses.start, addresses.stop)}
        for addresses in DATA_OF_LIBRARIES:
            self.assertIn(addresses.start, self.used.keys() | starts)
            self.assertIn(addresses.stop, self.used.keys() | starts)

    def test_data_of_the_assembly(self):
        objects = {0x800608DC, 0x800608F0}  # $gp is an object there
        used = {address for address, parts in self.used.items() if parts == {"assembly"}} - objects
        table = {0x8005D120, 0x8005D268}  # its start and its end
        self.assertEqual(used | table, {address for address in self.used if address in DATA_OF_ASSEMBLY})
        self.assertEqual(min(used), DATA_OF_ASSEMBLY.start)
        self.assertEqual(DATA_OF_ASSEMBLY.stop, CODE.start)

    def test_functions_are_no_data(self):
        functions = [f for path in original.SPLIT.rglob("*.s") for f in original.functions_of(path).values()]
        code = {address for f in functions for address in range(f.address, f.address + len(f.code))}
        self.assertLessEqual(set(CODE), code)
        self.assertFalse(code.intersection(measure_data.data_addresses()))

    def test_nothing_uses_the_rest(self):
        stops = {addresses.stop for addresses in original.SECTIONS.values()}
        for rest in REST:
            self.assertIn(rest.stop, stops)
            used = {address for address, _ in users() if address in rest}
            self.assertLessEqual(used, {0x80072230})  # free memory starts there

    def test_checksum_of_warpscus(self):
        """Like func_80012634 calculates it."""
        content = Path("orig/us/WARPSCUS.BIN").read_bytes()
        checksum = 0x12345678
        for byte in content[:-4] + bytes(4):
            checksum = checksum + byte & 0xFFFFFFFF
            checksum = (checksum << 3 | checksum >> 29) & 0xFFFFFFFF
        self.assertEqual(checksum, int.from_bytes(content[-4:], "little"))

    def test_users(self):
        line = "glabel func_{0}\n    /* 0 {0} 00000000 */  lw $v0, %lo(D_80060AA8 + 0x{1})($v0)\nendlabel func_{0}\n"
        with tempfile.TemporaryDirectory() as folder, mock.patch("original.SPLIT", Path(folder)):
            files = ("main/game/a", "80012000", 4), ("main/psyq/b", "80050000", 4), ("warpscus/warpscus", "80070000", 0)
            for name, *function in files:
                Path(folder, name).parent.mkdir(parents=True, exist_ok=True)
                Path(folder, f"{name}.s").write_text(line.format(*function))
            found = users.__wrapped__()
        self.assertEqual(found, [(0x80060AA8, {"warpscus"}), (0x80060AAC, {"game", "psyq"})])

    def test_categories(self):
        for address, expected in {
            0x80010000: "game", 0x80010880: LIBRARIES, 0x8005BBD8: LIBRARIES, 0x8005BC58: "game",
            0x8005C91B: "game", 0x8005C91C: "assembly", 0x8005D11F: "assembly", 0x8005D120: "assembly",
            0x8005D268: "assembly", 0x8005D36F: "assembly", 0x8005DDC4: LIBRARIES,
            0x80060878: "game", 0x80060880: "game", 0x800608C0: "game", 0x800608DC: "game",
            0x8006EA78: "warpscus", 0x80072220: "warpscus",
        }.items():  # fmt: skip
            with self.subTest(hex(address)):
                self.assertEqual(category_at(address), expected)


@needs_game
class Measure(unittest.TestCase):
    def measured(self, files):
        with mock.patch("measure_data.COMPILED") as folder, mock.patch("measure_data.read_unit", files.get):
            (folder / "").exists.return_value = True
            return list(measure_data.measure_data(files))

    def test_everything_once(self):
        for files in {}, {"a": compiled_text("int D_800609D4 = 1;", {})}:
            data = self.measured(files)
            covered = [address for item in data for address in range(item.address, item.address + item.size)]
            self.assertEqual(covered, list(measure_data.data_addresses()))
        self.assertEqual(len(covered), 4124 + 19616 - 2644 + 448 + 180 + 144 - 2 - 84)

    def test_only_c_is_matching(self):
        self.assertEqual({item.state for item in self.measured({})}, {"open"})
        files = {"a": compiled_text("int D_800609D4 = 1;", {}), "b": compiled_text("int D_800609C0 = 62500;", {})}
        found = [item for item in self.measured(files) if item.state == "matching"]
        self.assertEqual(found, [Data("game", 4, "matching", 0x800609C0), Data("game", 4, "matching", 0x800609D4)])

    def test_matching_data_of_warpscus(self):
        functions = as_if_original("void func_80070000(void) {}")
        data = self.measured({"a": compiled_text("int D_800721E8 = -1, D_800721EC = -1;", functions)})
        self.assertIn(Data("warpscus", 8, "matching", 0x800721E8), data)

    def test_units_without_c(self):
        self.assertEqual(list(measure_data.measure_data(["assembly/8003AE90"])), self.measured({}))


if __name__ == "__main__":
    unittest.main()
