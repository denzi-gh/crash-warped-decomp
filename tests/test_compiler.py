"""The rebuilt compiler has to write the same code as Sony's.

usage: python -m unittest discover tests      (inside the build container)
"""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, "tools")
from compile_c import compile_to_assembly


SWITCH_THEN_STRING = """\
void print(const char *text);
int choose(int x) {
    switch (x) {
    case 0: return 3;
    case 1: return 1;
    case 2: return 4;
    case 3: return 1;
    case 4: return 5;
    }
    return x;
}
void greet(void) { print("a string in rodata"); }
"""


def assembly_of(text):
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder, "test.c")
        source.write_text(text)
        return compile_to_assembly(source)


class RebuiltCompiler(unittest.TestCase):
    def test_adding_the_lowest_integer(self):
        assembly = assembly_of("int add(int x) { return x + 0x80000000; }\n")
        self.assertIn("\taddu\t$2,$4,$2\n", assembly)

    def test_strings_come_before_jump_tables(self):
        assembly = assembly_of(SWITCH_THEN_STRING)
        self.assertLess(assembly.index(".ascii"), assembly.index(".word\t$L"))


if __name__ == "__main__":
    unittest.main()
