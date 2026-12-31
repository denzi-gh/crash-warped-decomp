import sys
import unittest
from unittest import mock

sys.path[:0] = [".", "tools"]
import original
from check_variables import Access, Variable, accesses_in, all_accesses, contradictions, problems
from needs_game import needs_game
from place_c import JUMP_TABLE
from test_comparison import SOURCES
from test_place_c import GAME, SPLITS, START, as_if_original, compiled_text, functions_of, place, split_of

FIRST = "void func_80032144(void) {}"
SECOND = "void func_80033000(void) {}"
SEED = "void func_80032144(void) { static int seed = 1; seed = 12345; }"
ACCESSES = all_accesses()
WITH_OTHER_BASE = {  # $gp is their own pointer
    "func_8003CE70", "func_8003D9DC", "func_8003F754", "func_8003F770",
    "func_8003F944", "func_80040CD4", "func_80042058", "func_80042060",
}  # fmt: skip


def problems_of(*texts, accesses=(), functions=None):
    """What the tool says about several files."""
    files = {f"file{number}": compiled_text(text, functions or {}) for number, text in enumerate(texts)}
    return list(problems(files, accesses))


def as_written(files):
    """Like above, compared with the functions of the game."""
    splits = {name: SPLITS[original.SPLIT / f"main/{name}.s"] for name in files}
    return list(problems({name: compiled_text(text, splits[name]) for name, text in files.items()}, ACCESSES))


class SeveralFiles(unittest.TestCase):
    def test_no_files(self):
        self.assertEqual(problems_of(), [])

    def test_different_variables(self):
        first = f"int D_800609D4 = 1; int D_80060AA8; {FIRST}"
        self.assertEqual(problems_of(first, f"int D_800609D8 = 1; {SECOND}"), [])

    def test_one_variable_in_two_files(self):
        for kind in "int {} = 1;", "int {};", "static int {};":
            files = [f"{kind} int func_{name}(void) {{{{ return {{}}; }}}}" for name in ("80032144", "80033000")]
            with self.subTest(kind):
                expected = ["D_80060AA8 in file0.c and D_80060AA8 in file1.c overlap"]
                self.assertEqual(problems_of(*(file.format(*2 * ["D_80060AA8"]) for file in files)), expected)

    def test_variable_over_others(self):
        files = f"char D_80060B70[100]; {FIRST}", f"char D_80060BC0[16]; {SECOND}"
        self.assertEqual(problems_of(*files), ["D_80060B70 in file0.c and D_80060BC0 in file1.c overlap"])

    def test_extern_variables(self):
        user = "int func_80033000(int i) {{ return {}; }}"
        extern = f"extern int D_80060B70[]; {user.format('D_80060B70[i]')}"
        inside = f"extern int D_80060B74; {user.format('D_80060B74')}"
        used = f"static int D_80060B70[4]; int get(int i) {{ return D_80060B70[i]; }} {FIRST}"
        for text, other, expected in (
            (f"int D_80060B70[4]; {FIRST}", extern, []),
            (f"int D_80060B70[4]; {FIRST}", inside.replace("B74", "B80"), []),
            (f"int D_80060B80[4]; {FIRST}", inside.replace("B74;", "B70[4];").replace("B74", "B70[0]"), []),
            (f"int D_80060B70[4]; {FIRST}", inside, ["D_80060B70 in file0.c and D_80060B74 in file1.c overlap"]),
            (used, extern, ["D_80060B70 in file0.c is static, but file1.c has D_80060B70"]),
            (used, inside.replace("B74", "B60[8]", 1).replace("D_80060B74", "D_80060B60[0]"),
             ["D_80060B70 in file0.c is static, but file1.c has D_80060B60"]),
            (used, inside, ["D_80060B70 in file0.c is static, but file1.c has D_80060B74"]),
            (used, f"extern int D_80060B80; {user.format('D_80060B80')}", []),
            (used, "extern int unknown; int func_80033000(void) { return unknown; }", []),
            (used, "void func_80032154(void); void func_80033000(void) { func_80032154(); }", []),
        ):
            with self.subTest(text, other=other):
                self.assertEqual(problems_of(text, other), expected)

    def test_order_of_the_files(self):
        one, other = "static int D_800609D4 = 1; int first(void) { return D_800609D4; }", "int D_800609D8 = 1;"
        self.assertEqual(problems_of(f"{one} {FIRST}", f"{other} {SECOND}"), [])
        expected = ["D_800609D4 in file1.c comes before D_800609D8 in file0.c, but its functions come later"]
        self.assertEqual(problems_of(f"{other} {FIRST}", f"{one} {SECOND}"), expected)

    def test_order_inside_a_file_and_between_sections(self):
        self.assertEqual(problems_of(f"int D_800609D4 = 1, D_800609D8 = 1; {FIRST}"), [])
        later = "static int D_80060AA8; int get(void) { return D_80060AA8; }"
        self.assertEqual(problems_of(f"{later} {FIRST}", f"int D_800609D4 = 1; {SECOND}"), [])

    def test_file_without_functions_has_no_order(self):
        self.assertEqual(problems_of(f"int D_800609D4 = 1; {FIRST}", "int D_800609D8 = 1;"), [])

    def test_order_of_uninitialized_variables(self):
        later, earlier = "D_80060AA8", "D_80060AC0"
        for kind, expected in ("", 0), ("static", 1):
            texts = [f"{kind} int {name}; int get{name}(void) {{ return {name}; }}" for name in (earlier, later)]
            with self.subTest(kind):
                self.assertEqual(len(problems_of(f"{texts[0]} {FIRST}", f"{texts[1]} {SECOND}")), expected)


@needs_game
class Split(unittest.TestCase):
    def test_every_file_counts(self):
        for path in original.SPLIT.rglob("*.s"):
            for access in accesses_in(path.read_text()):
                with self.subTest(access):
                    self.assertEqual(access not in ACCESSES, access.function in WITH_OTHER_BASE)

    def test_assembly_uses_another_base(self):
        table = "unsigned char D_800608EC[6] = {0, 1, 0xFF, 0xFF, 0xFF, 0xFF};"
        self.assertEqual(problems_of(table, accesses=ACCESSES), [])


@needs_game
class Sizes(unittest.TestCase):
    def test_extern_variables_without_a_size(self):
        user = "extern int D_80061A80[]; int func_80033000(int i) { return D_80061A80[i]; }"
        self.assertEqual(problems_of(f"int D_80065C90[4]; {FIRST}", user), [])

    def test_types_that_are_too_small(self):
        for text, is_small in {
            "int D_80060AA8;": False,
            "short D_80060AA8;": True,
            "char D_80060AA8[3];": True,
            "short D_800609D4 = 1;": True,
            "int D_800609D4 = 1;": False,
            "typedef struct { short x, y, w, h; } RECT; RECT D_800608B8;": False,
            "char D_80060AEC[3];": True,
            "char D_80060AEC[4];": False,
        }.items():
            with self.subTest(text):
                name = text.split("D_")[1][:8]
                expected = [f"D_{name} in file0.c is smaller than in the game"] if is_small else []
                self.assertEqual(problems_of(text, accesses=ACCESSES), expected)


@needs_game
class StaticVariables(unittest.TestCase):
    """Without a name, but at an address of the game."""

    def test_the_same_variable_elsewhere(self):
        for text, other in (SEED, "int D_800609D4 = 1;"), (START, f"{GAME} Game D_80068E98;"):
            with self.subTest(other):
                found = as_written({"game/80028D8C": text, "game/80011F68": other})
                self.assertRegex(found[0], r"^\w+ in 80028D8C.c and \w+ in 80011F68.c overlap$")

    def test_the_same_variable_in_warpscus(self):
        static = "int func_80019A38(void) { static int list[8]; return list[0]; }"
        functions = as_if_original("extern int D_80068EA0[8]; int func_80019A38(void) { return D_80068EA0[0]; }")
        for size, expected in (3, ["list in one.c is static, but warpscus.c has D_80068E98"]), (2, []):
            other = f"extern int D_80068E98[{size}]; int func_800716A0(void) {{ return D_80068E98[0]; }}"
            compiled = compiled_text(static, functions), compiled_text(other, functions_of("func_800716A0"))
            with self.subTest(size):
                self.assertEqual(list(problems(dict(zip(("one", "warpscus"), compiled)), ())), expected)

    def test_functions_that_do_not_see_it(self):
        for text, name, user in (
            (START, "game", "func_8001166C"),
            (SEED, "seed", "func_80032064"),
            ("static int D_80060B1C; int func_8003505C(void) { return D_80060B1C; }", "D_80060B1C", "func_80012EAC"),
        ):
            with self.subTest(name):
                found = as_written({"game/80028D8C": text})
                self.assertEqual(found, [f"{name} in 80028D8C.c is static, but {user} uses it"])

    def test_access_with_an_index_can_mean_another_variable(self):
        for is_direct, number in {True: 1, False: 0}.items():
            access = Access("func_80032154", 0x800609D4, 0x800609D8, is_direct)
            with self.subTest(is_direct):
                found = problems_of(SEED, accesses=[access], functions=functions_of("func_80032144"))
                self.assertEqual(len(found), number)

    def test_functions_that_see_it(self):
        used = [Access(name, 0x800609D4, 0x800609D8, True) for name in ("func_80032144", "func_80032154")]
        inside = "void func_80032144(void) { static int D_800609D4 = 1; D_800609D4 = 12345; }"
        for text, number in {inside: 1, "static int D_800609D4 = 1;": 2, "int D_800609D4 = 1;": 2}.items():
            with self.subTest(text):
                functions = functions_of("func_80032144")
                self.assertEqual(problems_of(text, accesses=used[:number], functions=functions), [])

    def test_proven_functions(self):
        for file in SOURCES.rglob("func_*.c"):
            with self.subTest(file.stem):
                found = problems({split_of(file.stem).stem: place(file.stem)}, ACCESSES)
                self.assertEqual([text for text in found if "static" in text], [])


class LoadedFile(unittest.TestCase):
    """The main program loads WARPSCUS.BIN there."""

    def test_extern_variables_in_a_jump_table(self):
        start, end = 0x8006EA78, 0x8006EA98
        main, other_main = "game/8001549C", "game/80035410"
        for name, unit, user, first, is_wrong in (
            (JUMP_TABLE, "warpscus", main, start, False),
            (JUMP_TABLE, "warpscus", main, start + 8, False),
            (JUMP_TABLE, "warpscus", main, start - 4, True),
            (JUMP_TABLE, "warpscus", "warpscus", start, True),
            (JUMP_TABLE, other_main, main, start, True),
            (JUMP_TABLE, other_main, "warpscus", start, True),
            ("list", "warpscus", main, start, True),
        ):
            table = Variable(start, end, name, ".rdata", 0, unit, True, frozenset())
            other = Variable(first, start + 9, "extern", None, 0, user, False, None)
            with self.subTest(name, unit=unit, user=user, first=first):
                self.assertEqual(len(list(contradictions([table], [other]))), is_wrong)


class Accesses(unittest.TestCase):
    def test_index_or_not(self):
        for lines, expected in {
            ("lui $v0, %hi(D_80061054)", "lw $v0, %lo(D_80061054 + 0x4)($v0)"): (4, 4, True),
            ("lui $at, %hi(D_80061054)", "addu $at, $at, $v0", "lhu $v0, %lo(D_80061054 - 0x2)($at)"): (-2, 2, False),
            ("lui $a0, %hi(D_80061054)", "sw $a0, 0x10($sp)", "sb $zero, %lo(D_80061054)($a0)"): (0, 1, True),
            ("lui $a0, %hi(D_80061054)", "swl $a0, 0x3($sp)", "sb $zero, %lo(D_80061054)($a0)"): (0, 1, True),
            ("lui $a0, %hi(D_80061054)", "swr $a0, 0x0($sp)", "sb $zero, %lo(D_80061054)($a0)"): (0, 1, True),
        }.items():
            text = "glabel func_80014024\n" + "".join(f"    /* 0 80014024 00000000 */  {line}\n" for line in lines)
            start, size, is_direct = expected
            start += 0x80061054
            with self.subTest(lines):
                self.assertEqual(list(accesses_in(text)), [Access("func_80014024", start, start + size, is_direct)])

    def test_every_function_starts_without_addresses(self):
        line = "glabel func_{0}\n    /* 0 {0} 00000000 */  {1}\n"
        text = line.format(80014024, "lui $a0, %hi(D_80061054)") + line.format(80014028, "lw $v0, %lo(D_80061054)($a0)")
        self.assertEqual([access.is_direct for access in accesses_in(text)], [False])

    def test_names_from_the_list(self):
        text = "glabel func_80014024\n    /* 0 80014024 00000000 */  sh $v0, %gp_rel(counter)($gp)\n"
        with mock.patch("original.named_addresses", lambda: {"counter": 0x80060AA8}):
            found = list(accesses_in(text))
        self.assertEqual(found, [Access("func_80014024", 0x80060AA8, 0x80060AAA, True)])

    def test_small_variables(self):
        text = "glabel func_80014024\n    /* 0 80014024 00000000 */  sh $v0, %gp_rel(D_80060AA8)($gp)\n"
        self.assertEqual(list(accesses_in(text)), [Access("func_80014024", 0x80060AA8, 0x80060AAA, True)])

    def test_own_pointer_of_assembly(self):
        line = "    /* 0 80014024 00000000 */  {}\n"
        lines = "lui $v0, %hi(D_80061054)", "lw $v0, %gp_rel(D_80060AA8)($gp)", "lw $v1, %lo(D_80061054)($v0)"
        text = "glabel func_80014024\n" + "".join(map(line.format, lines))
        last = Access("func_80014024", 0x80061054, 0x80061058, False)
        self.assertEqual(list(accesses_in(text, is_compiled=False)), [last])
        self.assertEqual(list(accesses_in(text))[1:], [last])


if __name__ == "__main__":
    unittest.main()
