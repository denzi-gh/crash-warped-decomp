import contextlib
import io
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import check_files
from check_files import (Constant, Function, MissingEvidence, SBSS, SDATA, Trace, alternatives, constant_traces,
                         fewest_starts, possible_starts, read_constants, read_functions, read_split, variable_traces)
from needs_game import needs_game

A, B, C, D = 0x80011628, 0x80012000, 0x80013000, 0x80014000

CONFIG = """
segments:
  - [0x0, header]
  - vram: 0x80010000
    start: 0x800
    subsegments:
      - [0x800, rodata, game/80012000]
      - [0x1000, asm, psyq/malloc]
      - [0x1E28, asm, game/80011628]
      - [0x2800, c, game/camera]
      - {start: 0x3000, type: data, name: counter}
      - [0x4000, data]
"""

CODE = """
glabel func_80011628
    /* 1E28 80011628 0680013C */  lui        $at, %hi(gCount)
    /* 1E2C 8001162C 900A20AC */  sw         $zero, %lo(gCount)($at)
    /* 1E30 80011630 0C00828F */  lw         $v0, %gp_rel(D_80060AEC + 0x2)($gp)
    /* 1E34 80011634 0680033C */  lui        $v1, %hi(D_80060A98)
    /* 1E38 80011638 980A63AC */  sw         $v1, %lo(D_80060A98)($v1)
endlabel func_80011628

glabel main
    /* 1E3C 8001163C 0180043C */  lui        $a0, %hi(jtbl_80010000)
    /* 1E40 80011640 00008424 */  addiu      $a0, $a0, %lo(jtbl_80010000)
endlabel main
"""

CONSTANTS = """
dlabel jtbl_80010000
    /* 800 80010000 CC210180 */ .word .L800121CC
enddlabel jtbl_80010000

dlabel gMessage
    /* 868 80010068 */ .asciz "wait"
    /* 7761697400000000 */
enddlabel gMessage
"""


def function(address, through_gp=(), stored_by_address=(), mentioned=()):
    return Function(address, set(through_gp), set(stored_by_address), set(mentioned))


class Reading(unittest.TestCase):
    def test_split(self):
        code = [("game/80011628", 0x80011628, 0x80012000), ("game/camera", 0x80012000, 0x80012800)]
        self.assertEqual(read_split(CONFIG, ("asm", "c")), code)
        self.assertEqual(read_split(CONFIG, ("rodata",)), [("game/80012000", 0x80010000, 0x80010800)])
        with self.assertRaises(MissingEvidence):
            read_split(CONFIG.replace("- [0x2800", "- [0x2400, asm, other]\n      - [0x2800"), ("asm", "c"))

    def test_functions(self):
        first, second = read_functions(CODE, {"gCount": "800608a4"})
        self.assertEqual(first, function(0x80011628, {0x80060AEC}, {0x800608A4}, {0x800608A4, 0x80060AEC, 0x80060A98}))
        self.assertEqual(second, function(0x8001163C, mentioned={0x80010000}))

    def test_unknown_forms(self):
        hardware = CODE.replace("%lo(gCount)", "(0x1F800050 & 0xFFFF)")
        self.assertEqual(read_functions(hardware, {})[0].stored_by_address, set())
        for old, new in (("%gp_rel(D_80060AEC + 0x2)", "0x274"), ("%lo(gCount)", "(0x800608A4 & 0xFFFF)")):
            text = CODE.replace(old, new)
            with self.assertRaises(MissingEvidence):
                read_functions(text, {"gCount": "800608a4"})
        for old, new in ((".word .L", ".word 0x"), ("jtbl_", "D_"), ("enddlabel gMessage", "")):
            text = CONSTANTS.replace(old, new)
            with self.assertRaises(MissingEvidence):
                read_constants(text)

    def test_constants(self):
        self.assertEqual(read_constants(CONSTANTS), [Constant(0x80010000, True), Constant(0x80010068, False)])


class Traces(unittest.TestCase):
    def check(self, traces, same_file):
        """One trace between A and B."""
        trace, = traces
        self.assertEqual((trace.first, trace.last, trace.same_file), (A, B, same_file))
        self.assertEqual(trace.contradicts([]), not same_file)
        self.assertEqual(trace.contradicts([B]), same_file)
        self.assertEqual(trace.contradicts([A, C]), not same_file)

    def pairs(self, traces):
        return [t for t in traces if t.first != t.last]

    def test_variable_reached_through_gp_twice(self):
        self.check(variable_traces([function(A, {SBSS[0]}), function(B, {SBSS[0]})]), True)

    def test_variables_against_the_order_of_the_code(self):
        for section in SDATA, SBSS:
            early, late = section[0], section[-4]
            self.check(self.pairs(variable_traces([function(A, {late}), function(B, {early})])), True)
            self.assertFalse(self.pairs(variable_traces([function(A, {early}), function(B, {late})])))

    def test_widest_pair_of_functions_counts(self):
        early, late = SBSS[0], SBSS[4]
        cases = [({B, C}, {A}, (A, C)), ({C}, {A, B}, (A, C)), ({A, C}, {B}, (B, C)), ({B}, {A, C}, (A, B))]
        for early_users, late_users, pair in cases:
            used = {a: {v for v, users in ((early, early_users), (late, late_users)) if a in users}
                    for a in (A, B, C)}
            found = variable_traces([function(a, through_gp=used[a]) for a in used])
            self.assertIn(pair, [(t.first, t.last) for t in found if t.reason.startswith(f"{early:08X} comes")])
            constants = [Constant(early, False), Constant(late, False)]
            trace, = constant_traces([function(a, mentioned=used[a]) for a in used], constants)
            self.assertEqual((trace.first, trace.last), pair)

    def test_sections_are_ordered_on_their_own(self):
        self.assertFalse(self.pairs(variable_traces([function(A, {SBSS[0]}), function(B, {SDATA[0]})])))

    def test_variable_stored_by_address(self):
        for one, other in ((A, B), (B, A)):
            functions = [function(one, {SBSS[0]}), function(other, stored_by_address={SBSS[0]})]
            self.check(self.pairs(variable_traces(functions)), False)

    def test_string_after_a_jump_table(self):
        functions = [function(A, mentioned={0x80010000}), function(B, mentioned={0x80010008})]
        self.check(constant_traces(functions, [Constant(0x80010000, True), Constant(0x80010008, False)]), False)
        self.assertFalse([*constant_traces(functions, [Constant(0x80010000, False), Constant(0x80010008, True)])])

    def test_first_user_of_a_string_counts(self):
        functions = [function(A, mentioned={0x80010000}), *(function(a, mentioned={0x80010008}) for a in (B, C))]
        self.check(constant_traces(functions, [Constant(0x80010000, True), Constant(0x80010008, False)]), False)

    def test_string_that_no_function_uses(self):
        functions = [function(A, mentioned={0x80010000}), function(B, mentioned={0x80010010})]
        constants = [Constant(0x80010000, True), Constant(0x80010008, False), Constant(0x80010010, True)]
        self.check(constant_traces(functions, constants), False)

    def test_alignment_of_jump_tables(self):
        for address, traces in ((0x80010014, 1), (0x80010018, 0)):
            functions = [function(A, mentioned={0x80010000}), function(B, mentioned={address})]
            found = [*constant_traces(functions, [Constant(0x80010000, True), Constant(address, True)])]
            self.assertEqual(len(found), traces)
            if found:
                self.check(found, False)

    def test_constants_against_the_order_of_the_code(self):
        functions = [function(A, mentioned={0x80010008}), function(B, mentioned={0x80010000})]
        self.check(constant_traces(functions, [Constant(0x80010000, False), Constant(0x80010008, False)]), True)


class Starts(unittest.TestCase):
    first, second = SBSS[0], SBSS[4]

    def test_one_start_can_explain_two_traces(self):
        functions = [function(A, {self.first}), function(B, {self.second}), function(C, stored_by_address={self.first}),
                     function(D, stored_by_address={self.second})]
        traces = [*variable_traces(functions)]
        possible = possible_starts(functions, traces)
        self.assertEqual(fewest_starts(possible, traces), [C])
        self.assertEqual(alternatives(C, [C], possible, traces), ([C], True))
        self.assertEqual(alternatives(D, [C, D], possible, traces), ([D], False))

    def test_start_in_the_inner_of_two_ranges(self):
        traces = [Trace(A, D, False, "outer"), Trace(B, C, False, "inner")]
        for order in traces, traces[::-1]:
            self.assertEqual(fewest_starts([A, B, C, D], order), [C])

    def test_no_start_inside_a_file(self):
        functions = [function(A, {self.first}), function(B, {self.first}), function(C, stored_by_address={self.first}),
                     function(D)]
        traces = [*variable_traces(functions)]
        self.assertEqual(possible_starts(functions, traces), [A, C, D])
        self.assertEqual(alternatives(C, [C], possible_starts(functions, traces), traces), ([C], True))

    def test_start_stays_between_its_neighbours(self):
        functions = [function(address) for address in (A, A + 4, B, C, C + 4, D, D + 4)]
        functions[0].through_gp, functions[1].through_gp = {self.first}, {self.first}
        functions[5].through_gp, functions[6].through_gp = {self.second}, {self.second}
        possible = possible_starts(functions, [*variable_traces(functions)])
        self.assertEqual(possible, [A, B, C, C + 4, D])
        self.assertEqual(alternatives(C, [B, C, D], possible, []), ([C, C + 4], False))
        self.assertEqual(alternatives(B, [B, C, D], possible, []), ([B], False))
        self.assertEqual(alternatives(D, [B, C, D], possible, []), ([C + 4, D], False))


class WrongSplit(unittest.TestCase):
    def test_gap_in_the_split(self):
        with tempfile.TemporaryDirectory() as folder:
            config = Path(folder, "split.yaml")
            config.write_text(CONFIG.replace("- [0x2800", "- [0x2400, asm, other]\n      - [0x2800"))
            with mock.patch.object(check_files, "CONFIG", config), self.assertRaisesRegex(SystemExit, "do not follow"):
                check_files.main()


@needs_game
class Game(unittest.TestCase):
    result = """\
80011F68  8001166C to 800122E4, assumed
8001235C  80012224 to 8001242C
8001549C  80015230 to 800154AC
8001B0BC  80017F98 to 8001B7A0
          not 8001A42C
          not 8001A5C8
          not 8001A844
          not 8001ACAC
          not 8001AD68
          not 8001AE64
8001D16C  8001CD28 to 8001D16C
          not 8001CD80
80020F04  8001E34C to 80027EC0
          not 80021330
          not 80021474
          not 800214B8
          not 80021530
          not 8002157C
          not 800215E8
80028D8C  80021E60 to 8002A97C
80032FC8  80032DF8 to 80033000
80035410  80035410 to 80035D08
10 files, at least 8
"""

    def test_result(self):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            check_files.main()
        self.assertEqual(output.getvalue(), self.result)

    def test_contradiction(self):
        wrong = [Trace(0x80012288, 0x8001242C, True, "one file")]
        with mock.patch.object(check_files, "constant_traces", return_value=wrong):
            with self.assertRaisesRegex(SystemExit, "80012288 and 8001242C: one file"):
                check_files.main()

    def test_missing_evidence(self):
        function = r"glabel func_8001D674.*?endlabel func_8001D674"
        table = r"dlabel jtbl_800103C4.*?enddlabel jtbl_800103C4"
        cases = {"game/8001D16C.s": function, "data/game/8001B0BC.rodata.s": table, "data/game/80032FC8.rodata.s": None}
        for name, lost in cases.items():
            with self.subTest(name), tempfile.TemporaryDirectory() as folder:
                for part in "game", "data/game":
                    shutil.copytree(check_files.ASSEMBLY / part, Path(folder, part))
                file = Path(folder, name)
                if lost:
                    file.write_text(re.sub(lost, "", file.read_text(), flags=re.S))
                else:
                    file.unlink()
                with mock.patch.object(check_files, "ASSEMBLY", Path(folder)):
                    with self.assertRaisesRegex(SystemExit, "missing"):
                        check_files.main()


if __name__ == "__main__":
    unittest.main()
