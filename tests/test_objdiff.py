import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, "tools")
import original
from place_c import Mismatch
from test_place_c import as_if_original, compiled_text


class Objdiff(unittest.TestCase):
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
