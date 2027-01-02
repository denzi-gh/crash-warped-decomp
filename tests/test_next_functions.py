import unittest

from test_show_function import Tool


class NextFunctions(Tool):
    def listed(self, *arguments):
        lines = self.run_tool("next_functions", "--count", "1000", *arguments).splitlines()
        self.assertEqual(lines[-1], f"{len(lines) - 2} open functions")
        return {line.split()[0]: line.split()[1:] for line in lines[1:-1]}

    def test_open_functions(self):
        before = self.listed()
        self.assertEqual(before["func_80030A34"], ["main/game/80028D8C", "41", "2"])
        self.assertEqual(before["func_80032144"], ["main/game/80028D8C", "4", "1"])  # a variable
        self.assertEqual(before["func_80037AE4"], ["main/game/80035410", "66", "5"])  # without its table
        self.assertLess({"func_80070760", "func_80038D88"}, before.keys())
        self.assertFalse({"sprintf", "func_80038DD8"} & before.keys())  # library, proven assembly
        self.assertEqual(len(before), 497)  # as in progress.py
        (self.folder / "src/a.c").write_text("int func_80011FD0(void); int func_80032154(void (*f)(int)) { return 1; }")
        self.assertEqual(before.keys() - self.listed().keys(), {"func_80032154"})

    def test_easy_ones_first(self):
        functions = [(int(size) + 10 * int(unknown), name) for name, (_, size, unknown) in self.listed().items()]
        self.assertEqual(functions, sorted(functions))
        self.assertGreater(functions[-1], functions[0])

    def test_declarations_make_it_easier(self):
        for text, unknown in {
            "int func_8003C2F0(int angle);": "1",
            "extern int (*func_8003C2F0)(void), *func_8003C364;": "0",
            "/* func_8003C2F0(1); */ // func_8003C364": "2",
        }.items():
            with self.subTest(text):
                (self.folder / "include/angle.h").write_text(text)
                self.assertEqual(self.listed()["func_80030A34"][2], unknown)

    def test_number_of_functions(self):
        lines = self.run_tool("next_functions", "--count", "3").splitlines()
        self.assertEqual((len(lines), lines[-1]), (5, "497 open functions"))

    def test_c_that_cannot_be_read(self):
        (self.folder / "src/a.c").write_text("int f( {")
        self.assertEqual(self.run_tool("next_functions", code=1), "src/a.c:1: expected parameter declarator\n")

    def test_one_file(self):
        self.assertEqual({unit for unit, *_ in self.listed("--file", "warpscus").values()}, {"warpscus/warpscus"})


if __name__ == "__main__":
    unittest.main()
