import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from needs_game import needs_game

ROOT = Path.cwd()
TEXT = """\
func_80011FD0, 33 instructions, main/game/80011F68
calls: sprintf
uses: D_8005BC58 "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_!NONE", D_80060894 "[%X]", D_80060B70

    addiu      $sp, $sp, -0x18
"""


@needs_game
class Tool(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)
        for name in "tools", "config", "asm", "orig":
            (self.folder / name).symlink_to(ROOT / name)
        for name in "src", "include":
            (self.folder / name).mkdir()

    def run_tool(self, tool, *arguments, code=0):
        done = subprocess.run([sys.executable, f"tools/{tool}.py", *arguments], cwd=self.folder, text=True,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.assertEqual(done.returncode, code, done.stdout)
        return done.stdout


class ShowFunction(Tool):
    def test_function(self):
        self.assertTrue(self.run_tool("show_function", "func_80011FD0").startswith(TEXT))

    def test_everything_that_uses_it(self):
        for name, line in {
            "func_80032154": "used by: func_800307F4",
            "func_800163F8": "in data: D_8005BC98",
            "_patch_gte": "used by: InitGeom",  # end of a function that is hard to read
            "puts": "used by: getintr, CD_sync, CD_ready, CD_cw, CD_init, CD_datasync, cb_read, cd_read_retry, v_wait",
            "func_80041768": "used by: func_80011F68, func_80041B7C, func_800422A0, func_80042C58",  # address, branches
        }.items():
            with self.subTest(name):
                self.assertIn(line, self.run_tool("show_function", name).splitlines())

    def test_address_of_a_function_is_no_call(self):
        names = "D_80060878, D_800676B0, func_80041648, func_80041768, func_800418CC, func_80041A3C"
        self.assertEqual(self.run_tool("show_function", "func_80011F68").splitlines()[2], f"uses: {names}")

    def test_branch_to_another_function_is_a_call(self):
        names = "func_80041648, func_80041768, func_800418CC, func_80041A3C, func_80041B7C"
        self.assertIn(f"\ncalls: {names}\n", self.run_tool("show_function", "func_80041B7C"))

    def test_text_with_line_breaks(self):
        text = r'D_8001052C "x:%d y:%d z:%d dist2:%d\ndir:%d cos:%d vol:%d svol:%d   %d/%d\n", D_80060AEC, D_80068F7C'
        self.assertIn(f"\nuses: {text}\n", self.run_tool("show_function", "func_8003328C"))

    def test_numbers_are_no_text(self):
        self.assertRegex(self.run_tool("show_function", "func_80070760"), "\nuses: .*\\bD_8005C028(, .*)?\n")

    def test_code_that_is_not_disassembled(self):
        lines = self.run_tool("show_function", "exit").splitlines()
        self.assertEqual((lines[0], lines[3]), ("exit, 6 instructions, main/psyq/libraries", "    .word 0x240A00B0"))
        self.assertIn("puts, 3 instructions", self.run_tool("show_function", "puts"))

    def test_code_is_complete(self):
        code = self.run_tool("show_function", "func_80032154").partition("\n\n")[2]
        self.assertEqual(code, "    sw         $a0, %gp_rel(D_800609D4)($gp)\n    jr         $ra\n     nop\n")

    def test_unknown_function(self):
        self.assertIn("func_8 is not a function", self.run_tool("show_function", "func_8", code=1))


if __name__ == "__main__":
    unittest.main()
