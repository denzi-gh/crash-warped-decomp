import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, "tools")
import psyq_object
from compile_c import ORIGINAL
from test_compiler import compile_text, link_with_sony

AT, V0, GP = 1, 2, 28
ADDIU, LOADS, STORES = 9, range(32, 40), range(40, 48)

TABLE = """\
int %s(int x) {
    switch (x) { case 0: return 7; case 1: return 1; case 2: return x * 5; case 3: return 9; case 4: return 4; }
    return x;
}
"""
STRING = 'char *%s(void) { return "a string"; }\n'


def sections_of(text, size=ORIGINAL.small_data):
    return psyq_object.read(compile_text(text, ORIGINAL.but(small_data=size))[0])[0]


def base_registers(text, operations, size=ORIGINAL.small_data):
    code = sections_of(text, size)[".text"].content
    words = [int.from_bytes(code[i : i + 4], "little") for i in range(0, len(code), 4)]
    return [word >> 21 & 31 for word in words if word >> 26 in operations]


def constants(text, size=ORIGINAL.small_data):
    """Constants, offsets of jump tables."""
    section = sections_of(text, size)[".rdata"]
    entries = [patch.offset for patch in section.patches]
    return section.content, [entry for entry in entries if entry - 4 not in entries]


def link(*sources):
    with tempfile.TemporaryDirectory() as folder:
        for name, text in zip("ab", sources):
            Path(folder, f"{name}.obj").write_bytes(compile_text(text)[0])
        return link_with_sony(Path(folder))


class ProofsOfTheSplit(unittest.TestCase):
    def test_own_small_variable(self):
        for definition in "int own;", "int own = 5;", "static int own;":
            self.assertEqual(base_registers(f"{definition} void f(int x) {{ own = x; }}\n", STORES), [GP])
            self.assertEqual(base_registers(f"{definition} int f(void) {{ return own; }}\n", LOADS), [GP])

    def test_small_variable_of_another_file(self):
        self.assertEqual(base_registers("extern int other; void f(int x) { other = x; }\n", STORES), [AT])
        self.assertEqual(base_registers("extern int other; int f(void) { return other; }\n", LOADS), [V0])

    def test_full_address_of_an_own_variable(self):
        text = "extern int own[]; int f(void) { return own[0]; } int own[1];\n"
        self.assertEqual(base_registers(text, LOADS), [V0])

    def test_strings_come_first(self):
        content, tables = constants(TABLE % "a" + STRING % "b" + TABLE % "c" + STRING.replace("a s", "another s") % "d")
        self.assertEqual(len(tables), 2)
        self.assertLess(content.index(b"another string"), tables[0])

    def test_alignment_of_jump_tables(self):
        self.assertEqual({table % 8 for table in constants(STRING % "a" + TABLE % "b" + TABLE % "c")[1]}, {0})

    def test_jump_table_of_the_second_file(self):
        main = "void __main(void) {}\n"
        image, symbols = link(TABLE % "a" + main, TABLE % "b")
        first = symbols["a"] - 0x80010000
        self.assertEqual(first, 40)
        self.assertEqual([int.from_bytes(image[i : i + 4], "little") >= symbols["b"] for i in (16, 20, 36)], [0, 1, 1])

    def test_variables_follow_the_files(self):
        names = "bdfhjlnp"
        first = "int own_a = 1;" + "".join(f"int first_{name};" for name in names) + "\n"
        second = "int own_b = 2;" + "".join(f"int second_{name};" for name in names) + "void __main(void) {}\n"
        _, symbols = link(first, second)
        self.assertEqual(symbols["own_b"], symbols["own_a"] + 4)
        order = sorted((name for name in symbols if name[:-1] in ("first_", "second_")), key=symbols.get)
        self.assertEqual([name[:-1] for name in order], ["first_"] * 8 + ["second_"] * 8)


class ProofsOfTheSize(unittest.TestCase):
    """For -G in docs/compiler.md."""

    def test_register_for_a_variable_of_another_file(self):
        text = "extern int other; void f(int x) { other = x; }\n"
        registers = {size: base_registers(text, STORES, size) for size in (0, 3, 4, 8)}
        self.assertEqual(registers, {0: [V0], 3: [V0], 4: [AT], 8: [AT]})

    def test_an_array_looks_like_a_large_variable(self):
        for size, register in ("", V0), ("2", AT):
            text = f"extern int other[{size}]; void f(int x) {{ *other = x; }}\n"
            self.assertEqual(base_registers(text, STORES), [register])

    def test_start_values_get_a_register(self):
        text = 'void g(char *); void f(void) { char name[7] = "abcdef"; g(name); }\n'
        self.assertIn(V0, base_registers(text, [ADDIU]))

    def test_place_of_a_string(self):
        for size, expected in (0, ".rdata"), (8, ".rdata"), (9, ".sdata"), (10, ".sdata"):
            sections = sections_of(STRING % "f", size)
            self.assertEqual([name for name in (".rdata", ".sdata") if sections[name].content], [expected])

    def test_order_of_strings_and_jump_tables(self):
        for size, expected in (0, [0]), (1, [16]):
            self.assertEqual(constants(TABLE % "a" + STRING % "b", size)[1], expected)


if __name__ == "__main__":
    unittest.main()
