"""The rebuilt compiler has to write the same code as Sony's.

usage: python -m unittest discover tests      (inside the build container)
"""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, "tools")
from compile_c import compile_to_assembly


class RebuiltCompiler(unittest.TestCase):
    def test_adding_the_lowest_integer(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder, "add.c")
            source.write_text("int add(int x) { return x + 0x80000000; }\n")
            assembly = compile_to_assembly(source)
        self.assertIn("\taddu\t$2,$4,$2\n", assembly)


if __name__ == "__main__":
    unittest.main()
