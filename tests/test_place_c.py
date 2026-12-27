import contextlib
import re
import struct
import sys
import tempfile
import unittest
from dataclasses import replace
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import named_object
import original
import place_c
from compile_c import compile_with_names
from needs_game import needs_game
from place_c import CompiledFile, Mismatch, is_equal, number, read_unit
from test_comparison import MISTAKES, SOURCES, folder_with_mistake, source_of

SPLITS = {path: original.read_functions(path.read_text()) for path in original.SPLIT.glob("*/**/*.s")}
ELSEWHERE = " at 0x"  # comment for probe_compiler.py
LETTERS = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_!"


def split_of(name):
    return next(path for path, functions in SPLITS.items() if name in functions)


def functions_of(name):
    """All functions of the same file."""
    return SPLITS[split_of(name)]


def place(name, folder=SOURCES):
    return CompiledFile(compile_with_names(source_of(name, folder))[0], functions_of(name))


def compiled_text(text, functions, matching=()):
    program = next((original.section_at(function.address)[0] for function in functions.values()), "main")
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder, program, "test.c")
        source.parent.mkdir()
        source.write_text(text)
        return CompiledFile(compile_with_names(source)[0], functions, matching)


def as_if_original(text):
    """Functions of a game that has this code."""
    file = compiled_text(text, {})
    places = file.functions.items()
    return {name: original.Function(place.address, file.content(place, file.found)[0], {}) for name, place in places}


@needs_game
class KnownFunctions(unittest.TestCase):
    def test_they_match(self):
        for name in (file.stem for file in SOURCES.rglob("func_*.c")):
            with self.subTest(name):
                self.assertTrue(place(name).is_identical(name))

    def test_mistakes_are_noticed(self):
        for title, name, correct, mistake, _ in MISTAKES:
            if ELSEWHERE not in correct:
                with self.subTest(title), folder_with_mistake(name, correct, mistake) as folder:
                    self.assertFalse(place(name, folder).is_identical(name))

    def test_length_counts(self):
        self.assertEqual([is_equal(b"ab", b"\xFF\xFF", game) for game in (b"ab", b"abc")], [True, False])

    def test_every_changed_word_counts(self):
        name = "func_80014468"
        file = place(name)
        content, function = file.sections[".text"].content, file.functions[name]
        for position in range(function.start, function.end):
            is_address = any(patch.offset <= position < patch.offset + 4 for patch in file.patches_of(function))
            for bit in range(8):
                content[position] ^= 1 << bit
                self.assertTrue(is_address or not file.is_identical(name))
                content[position] ^= 1 << bit
        self.assertTrue(file.is_identical(name))

    def test_every_changed_address_counts(self):
        for source in SOURCES.rglob("func_*.c"):
            compiled, functions = compile_with_names(source)[0], functions_of(source.stem)
            file, code = CompiledFile(compiled, functions), functions[source.stem].code
            start = file.functions[source.stem].start
            for offset in [patch.offset - start for patch in file.patches_of(file.functions[source.stem])]:
                changed = code[:offset] + bytes([code[offset] ^ 4]) + code[offset + 1 :]
                game = {**functions, source.stem: replace(functions[source.stem], code=changed)}
                with self.subTest(source.stem, offset=offset):
                    self.assertFalse(CompiledFile(compiled, game).is_identical(source.stem))


SEEDS = """
{} void func_80032144(void) {{ {}{} = 12345; }}
{} void func_80032154(int value) {{ {}{} = value; }}
{} void func_80032240(void) {{ {}{} = 12345; }}
"""
LONGER = "{} is longer in the game, or the next name is not in config/us/symbols.txt"
COPY = """
extern int D_8005C884[32];
{}
int func_8002D8E0(void) {{
    int i;
    int *to;
    D_80060ADC = (int *)0x1F800100;
    D_80060AD8 = (int *)0x1F800180;
    D_80060AE0 = (int *)0x1F800380;
    to = (int *)0x1F800380;
    for (i = 0; i < 32; i++) to[i] = D_8005C884[i];
    return -255;
}}
"""
GAME = "typedef struct { char unk_000[0x58]; char *to; int b; char unk_060[0x450]; char area[0x100]; } Game;"
START = f"{GAME} void func_8002D8C8(void) {{ static Game game; game.to = game.area; game.b = 0; }}"
NAME = """
extern char D_80060B70[16];
extern char D_8005BC58[64];
int sprintf(char *buffer, const char *format, ...);
char *func_80011FD0(unsigned int id) {
    int i;
    if (id & 1) {
        D_80060B70[5] = '\\0';
        id >>= 1;
        for (i = 4; i >= 0; i--) {
            D_80060B70[i] = D_8005BC58[id & 0x3F];
            id >>= 6;
        }
    } else {
        sprintf(D_80060B70, "[%X]", id);
    }
    return D_80060B70;
}
"""


class WithoutTheGame(unittest.TestCase):
    def test_order(self):
        for text in "int D_800609D8 = 1, D_800609D4 = 1;", "void func_80032154(void) {} void func_80032144(void) {}":
            with self.subTest(text), self.assertRaisesRegex(Mismatch, "comes before"):
                compiled_text(text, {}).check_order()

    def test_sizes(self):
        text = """
            char text[5] = "abcd"; int number = 1; static char more[2];
            char *get(void) { static short x; x++; return more; }
        """
        sizes = {place.name.split(".")[0]: place.size for place in compiled_text(text, {}).variables}
        self.assertEqual(sizes, {"text": 5, "number": 4, "more": 2, "x": 2})

    def test_unknown_name(self):
        text = "extern int D_80060B70[4]; int *func_80026018(void) { return D_80060B70; }"
        file = compiled_text(text.replace("D_80060B70", "unknown"), as_if_original(text))
        self.assertFalse(file.is_identical("func_80026018"))
        self.assertEqual(file.wrong, {"func_80026018": "unknown is not in config/us/symbols.txt"})

    def test_nameless_variable_for_two(self):
        text = "{} void func_8003079C(void) {{ {} {} = 1; func_8003079C(); {} = 2; }}"
        functions = as_if_original(text.format("int D_80060AD8, D_80060ADC;", "", "D_80060AD8", "D_80060ADC"))
        one = [False], ["one is one in C, but two in the game"]
        for names, expected in {("one", "two"): ([True], []), ("one",): one}.items():
            with self.subTest(names):
                file = compiled_text(text.format("", f"static int {', '.join(names)};", names[0], names[-1]), functions)
                self.assertEqual(([file.is_identical("func_8003079C")], list(file.wrong.values())), expected)

    def test_loops_use_what_lies_next_to_a_table(self):
        text = """
            {0} int D_80060B70[4]; {0} int D_80060BC0[4];
            void func_80026018(void) {{ int *p = D_80060B70 + 4; while (p != D_80060B70) *--p = 1; }}
            int func_80026058(int i) {{ return D_80060BC0[i - 1]; }}
            int func_80026068(int i) {{ return D_80060BC0[i]; }}
        """
        functions = as_if_original(text.format("extern"))
        for names, expected in {("D_80060B70", "D_80060BC0"): True, ("D_80060B70", "D_80060BD0"): False}.items():
            static = text.format("static").replace("D_80060BC0", names[1])
            with self.subTest(names):
                file = compiled_text(static, functions)
                self.assertEqual([file.is_identical(name) for name in functions], [True, expected, expected])


@needs_game
class OneAddress(unittest.TestCase):
    """A place in C is one place in the game."""

    def identical(self, text, functions=None):
        name = re.findall(r"func_\w+(?=\()", text)[0]
        file = compiled_text(text, functions or functions_of(name))
        return [file.is_identical(function) for function in file.functions], list(file.wrong.values())

    def test_one_variable_for_two(self):
        one = SEEDS.format("static int D_800609D4 = 1;", "", "D_800609D4", "", "", "D_800609D4", "", "", "D_800609D4")
        reasons = ["D_800609D4 is at another address in the game"]
        self.assertEqual(self.identical(one), ([True, True, False], reasons))

    def test_two_variables(self):
        two = SEEDS.format("static int D_800609D4 = 1; static int D_800609D8 = 1;", "", "D_800609D4", "", "",
                           "D_800609D4", "", "", "D_800609D8")
        self.assertEqual(self.identical(two), ([True, True, True], []))
        exchanged = two.replace("609D4", "X").replace("609D8", "609D4").replace("X", "609D8")
        self.assertEqual(self.identical(exchanged)[0], [False, False, False])

    def test_two_variables_for_one(self):
        inside = "static int seed = 1; "
        several = SEEDS.format("", inside, "seed", "", inside, "seed", "", inside, "seed")
        self.assertEqual(self.identical(several), ([True, False, True], ["seed is two in C, but one in the game"]))

    def test_name_and_no_name_for_one(self):
        both = SEEDS.format("static int D_800609D4 = 1, D_800609D8 = 1;", "static int seed = 1; ", "seed", "", "",
                            "D_800609D4", "", "", "D_800609D8")
        self.assertEqual(self.identical(both), ([False, True, True], ["seed is two in C, but one in the game"]))

    def test_equal_values_in_one_function(self):
        for static in "", "static ":
            names = "".join(f"{static}int *D_80060{name};\n" for name in ("AD8", "ADC", "AE0"))
            with self.subTest(names):
                self.assertEqual(self.identical(COPY.format(names)), ([True], []))

    def test_neighbours_do_not_replace_each_other(self):
        names = COPY.format("static int *D_80060AD8, *D_80060AE0;").replace("D_80060ADC =", "D_80060AE0 =")
        flag = """
            void func_8003529C(short sep, int vab); void func_8005321C(void);
            int D_80060A04 = 0, {} = 0; short D_80060B1E;
            void func_800351EC(void) {{ if ({}) {{ func_8003529C(D_80060B1E, 1); func_8005321C(); {} = 0; }} }}
        """
        for text, name in (names, "D_80060AE0"), (flag.format(*3 * ["D_80060A0C"]), "D_80060A0C"):
            with self.subTest(name):
                self.assertEqual(self.identical(text), ([False], [f"{name} is at another address in the game"]))
        self.assertEqual(self.identical(flag.format(*3 * ["D_80060A08"])), ([True], []))

    def test_name_with_another_address(self):
        text = "void func_80032144(void) {{ static int {} = 1; {} = 12345; }}"
        self.assertEqual(self.identical(text.format("D_800609D4", "D_800609D4")), ([True], []))
        reasons = ["D_800609D8 is at another address in the game"]
        self.assertEqual(self.identical(text.format("D_800609D8", "D_800609D8")), ([False], reasons))

    def test_static_variable_and_shared_one(self):
        for shared in "extern ", "":
            text = f"{START} {shared}Game D_80068E98; char **func_8003079C(void) {{ return &D_80068E98.to; }}"
            with self.subTest(shared):
                self.assertEqual(self.identical(text)[1], ["game is two in C, but one in the game"])

    def test_static_variable_inside_a_shared_one(self):
        text = "{} int func_80032144(int i) {{ return D_8005C654[i]; }} int func_80032154(void) {{ {} return {}; }}"
        shared = "extern int D_8005C654[13];"
        values = ", ".join(map(str, struct.unpack("<12i", original.content_at(0x8005C658, 48))))
        inside = text.format(shared, f"static int seeds[12] = {{{values}}};", "seeds[0]")
        reasons = ["seeds is two in C, but one in the game"]
        functions = as_if_original(text.format(shared, "", "D_8005C654[1]"))
        self.assertEqual(self.identical(inside, functions), ([True, False], reasons))

    def test_static_variable_inside_a_shared_one_without_a_size(self):
        text = "{} int func_80032144(int i) {{ return D_8005C654[i]; }} int func_80032154(void) {{ {} return {}; }}"
        shared = "extern int D_8005C654[];"
        values = ", ".join(map(str, struct.unpack("<12i", original.content_at(0x8005C658, 48))))
        functions = as_if_original(text.format(shared, "", "D_8005C654[1]"))
        static = text.format(shared, f"static int seeds[12] = {{{values}}};", "seeds[0]")
        reasons = ["seeds is two in C, but one in the game"]
        self.assertEqual(self.identical(static, functions), ([True, False], reasons))
        functions = as_if_original(text.format(f"{shared} extern int D_8005C690[3];", "", "D_8005C690[0]"))
        behind = text.format(shared, "static int next[3] = {0, 0, -1};", "next[0]")
        self.assertEqual(self.identical(behind, functions), ([True, True], []))

    def test_alignment_of_a_static_variable(self):
        text = "{} void func_80032144(void) {{ {} {} = 5; }}"
        functions = as_if_original(text.format("short D_80060AA8[3];", "", "D_80060AA8[2]"))
        for index, expected in {2: ([True], []), 1: ([False], ["list is not aligned like in the game"])}.items():
            with self.subTest(index):
                static = text.format("", "static short list[3];", f"list[{index}]")
                self.assertEqual(self.identical(static, functions), expected)

    def test_section_of_a_static_variable(self):
        table = "char func_80012224(int i) {{ static {}char letters[64] = \"{}\"; return letters[i]; }}"
        state = """
            typedef struct {{ int unk_0; int flags; }} State; {}
            int func_80071564(int flags) {{ {} state->flags |= flags; copy = state->flags; return 0; }}
        """
        shared = "typedef struct {int unk_0[83], copy;} Game; extern Game D_80068E98; extern State *D_80060908;"
        right = state.format(shared, "").replace("copy =", "D_80068E98.copy =").replace("state->", "D_80060908->")
        for text, expected in {
            table.format("", LETTERS): ([True], []),
            table.format("const ", LETTERS): ([False], ["letters is not in .rdata of the game"]),
            right: ([True], []),
            state.format("", "static int copy; static State *state;"): ([False], ["copy is not in .bss of the game"]),
        }.items():
            with self.subTest(text):
                self.assertEqual(self.identical(text), expected)

    def test_static_variable_with_a_known_name(self):
        text = "void func_80032144(void) { static int _96_init = 1; _96_init = 12345; }"
        self.assertEqual(self.identical(text), ([True], []))

    def test_static_pointer(self):
        text = "{} int func_80032144(void) {{ {} return *{}; }}"
        shared = "extern int D_8005C488[13]; int *D_80060924 = D_8005C488;"
        functions = as_if_original(text.format(shared, "", "D_80060924"))
        values = list(struct.unpack("<13i", original.content_at(0x8005C488, 52)))
        for change, expected in {0: ([True], []), 1: ([False], ["table has other content than in the game"])}.items():
            table = ", ".join(map(str, [*values[:-1], values[-1] + change]))
            static = f"static int table[13] = {{{table}}}; static int *pointer = table;"
            with self.subTest(change):
                self.assertEqual(self.identical(text.format("", static, "pointer"), functions), expected)

    def test_numbers_with_64_bits(self):
        text = "{} int func_80032144(void) {{ {} {} = 5; return 0; }}"
        functions = as_if_original(text.format("long long D_800609D4 = 1;", "", "D_800609D4"))
        value = number(original.content_at(0x800609D4, 8))
        for change, expected in {0: True, 1: False, 1 << 32: False}.items():
            static = text.format("", f"static long long total = {value + change}LL;", "total")
            with self.subTest(change):
                self.assertEqual(self.identical(static, functions)[0], [expected])

    def test_nameless_variables_of_a_function(self):
        for value, expected in {"": True, " = 0": False}.items():  # zero is a value
            names = "".join(f"static int *{name}{value};\n" for name in ("one", "two", "three"))
            body = COPY.format("").replace("int *to;", f"int *to;\n{names}")
            for name, address in zip(("one", "two", "three"), ("D_80060AD8", "D_80060ADC", "D_80060AE0")):
                body = body.replace(f"{address} =", f"{name} =")
            with self.subTest(value):
                self.assertEqual(self.identical(body)[0], [expected])

    def test_table_of_a_function(self):
        table = "void func_80032240(void) {{ static int seed[2] = {{{}}}; seed[{}] = 12345; }}"
        for values, position, expected in ("1, 1", 1, True), ("7, 1", 1, False), ("1, 1", 0, False), ("1", 0, False):
            with self.subTest(values, position=position):
                self.assertEqual(self.identical(table.format(values, position))[0], [expected])

    def test_table_of_a_function_is_complete(self):
        text = "int func_80032240(int i) {{ {} return D_8005C654[i]; }}"
        functions = as_if_original("extern int D_8005C654[13]; " + text.format(""))
        for size, expected in {13: True, 4: False}.items():
            values = ", ".join(map(str, struct.unpack(f"<{size}i", original.content_at(0x8005C654, 4 * size))))
            file = compiled_text(text.format(f"static int D_8005C654[] = {{{values}}};"), functions)
            with self.subTest(size):
                self.assertEqual(file.is_identical("func_80032240"), expected)

    def test_variable_behind_another(self):
        text = "{} int func_80032144(void) {{ {} return {}; }} int func_80032154(void) {{ {} return {}; }}"
        one, other = "D_800609D4", "D_800609D8"
        functions = as_if_original(text.format(f"int {one} = 1, {other} = 1;", "", one, "", other))
        first, second = struct.unpack("<2i", original.content_at(0x800609D4, 8))
        for value, expected in {second: True, second + 1: False}.items():
            seeds = f"static int one = {first};", "one", f"static int other = {value};", "other"
            with self.subTest(value):
                self.assertEqual(self.identical(text.format("", *seeds), functions)[0], [True, expected])

    def test_variable_without_its_value(self):
        text = "void func_80032144(void) { static int seed; seed = 12345; }"
        file = compiled_text(text, functions_of("func_80032144"))
        self.assertEqual(file.wrong, {"func_80032144": "seed is not in .sbss of the game"})

    def test_struct_of_a_function(self):
        for names, expected in {"*start, *middle": True, "*middle, *start": False, "*start, *end": False}.items():
            text = COPY.format("int *D_80060ADC;" if "middle" not in names else "int *D_80060AE0;")
            text = text.replace("int *to;", f"int *to; static struct {{ int {names}; }} area;")
            for field, name in ("start", "D_80060AD8"), ("end", "D_80060AE0"), ("middle", "D_80060ADC"):
                text = text.replace(f"{name} =", f"area.{field} =") if field in names else text
            with self.subTest(names):
                self.assertEqual(self.identical(text)[0], [expected])

    def test_two_ways_to_one_variable(self):
        local = "    static StereoVolume result;\n    s32 range;\n"
        with folder_with_mistake("func_8003328C", "    s32 range;\n", local) as folder:
            source = folder / "func_8003328C.c"
            text = source.read_text().replace("StereoVolume D_80060AEC;\n", "").replace("D_80060AEC", "result")
            source.write_text(text)
            self.assertTrue(place("func_8003328C", folder).is_identical("func_8003328C"))

    def test_listed_functions_come_first(self):
        text = SEEDS.format("", "static int seed = 1; ", "seed", "", "static int seed = 1; ", "seed", "", "", "")
        functions = functions_of("func_80032144")
        text = text[: text.index("void func_80032240")]
        for listed, other in ("func_80032144", "func_80032154"), ("func_80032154", "func_80032144"):
            with self.subTest(listed):
                self.assertEqual(list(compiled_text(text, functions, [listed]).wrong), [other])

    def test_functions_of_the_list_come_first_in_the_build(self):
        listed, other = "func_80032154", "func_80032144"
        text = SEEDS.format(*["", "static int seed = 1; ", "seed"] * 2, "", "", "").partition("void func_80032240")[0]
        with tempfile.TemporaryDirectory() as folder, mock.patch("place_c.COMPILED", Path(folder)):
            source = Path(folder, "game/80028D8C.c")
            source.parent.mkdir()
            source.write_text(text)
            named_object.save(source.with_suffix(".obj"), compile_with_names(source)[0])
            with mock.patch("original.matching", lambda: [listed]):
                self.assertEqual(list(read_unit("game/80028D8C").wrong), [other])

    def test_text(self):
        self.assertEqual(self.identical(NAME), ([True], []))
        for text in "[%x]", "[%X", "[%X]Z", "[%X] ", "[%X]\\0zz", "":
            with self.subTest(text):
                self.assertEqual(self.identical(NAME.replace("[%X]", text))[0], [False])

    def test_text_in_front_of_a_jump_table(self):
        shared = "extern char D_800106A0[]; int printf(const char *, ...); void func_80032144(void) {{ printf({}); }}"
        cases = " ".join(f"case {number}: return {number * number};" for number in range(8))
        table = f" int other(int x) {{ switch (x) {{ {cases} }} return 0; }}"
        text = shared.format('"-----sp-double ref\\n"') + table
        self.assertEqual(self.identical(text, as_if_original(shared.format("D_800106A0"))), ([True, False], []))

    def test_start_values_of_a_local_table(self):
        values = list(struct.unpack("<8i", original.content_at(0x80010068, 32)))
        for table, expected in (values, True), (values[:1], False), ([*values[:7], 5], False):
            values_in_c = ", ".join(map(str, table))
            text = f"void take(int *); void use(void) {{ int table[8] = {{{values_in_c}}}; take(table); }}"
            file = compiled_text(text, {})
            refused = self.assertRaisesRegex(Mismatch, "has other content than in the game")
            with self.subTest(table), contextlib.nullcontext() if expected else refused:
                file.compare(file.places[".rdata"][0], 0x80010068)

    def test_one_text_for_another(self):
        text = """
            void func_800480B0(char *text); void func_80070000(void) {{ func_800480B0({}); }}
            void func_80070100(void) {{ func_800480B0({}); }} void func_80070200(void) {{ func_800480B0({}); }}
        """
        names = "D_8006EB04", "D_8006EB08", "D_8006EB10"
        functions = as_if_original("".join(f"extern char {name}[];" for name in names) + text.format(*names))
        star, spyro, empty = '"*"', '"cdrom:\\\\DRAGON\\\\SPYRO.EXE;1"', '"EMPTY"'
        self.assertEqual(self.identical(text.format(star, empty, spyro), functions), ([True, True, True], []))
        self.assertEqual(self.identical(text.format(star, empty, empty), functions)[0], [True, True, False])

    def test_table_behind_a_cut(self):
        for end, expected in {"6] = {0, 1, 0xFF, 0xFF, 0xFF, 0xFF": True, "6] = {0, 1, 0xFF, 0xFF, 0x12, 0x34": False,
                              "7] = {0, 1, 0xFF, 0xFF, 0xFF, 0xFF, 0x12": False}.items():
            table = f"static u8 D_800608EC[{end}}};"
            with self.subTest(end), folder_with_mistake("func_80015798", "extern u8 D_800608EC[6];", table) as folder:
                file = place("func_80015798", folder)
                with contextlib.nullcontext() if expected else self.assertRaisesRegex(Mismatch, "D_800608EC has other"):
                    file.check_variables()


@needs_game
class Variables(unittest.TestCase):
    def problem(self, text):
        try:
            compiled_text(text, {}).check_variables()
        except Mismatch as error:
            return str(error)

    def test_same_content(self):
        for text in (
            f'char D_8005BC58[64] = "{LETTERS}";',
            "int D_800609D4 = 1, D_800609D8 = 1;",
            "int D_80060AA8;",
            "extern struct { int a[13]; } D_8005C488; void *D_80060924 = &D_8005C488;",
            "typedef struct { int a[13]; } S; extern S D_8005C488; S *D_80060924 = &D_8005C488;",
            "typedef struct { int a[13]; } S; S *D_80060920 = 0;",
            'int D_800609F0 = 0x2E2E; char D_800609F4[5] = "WARP"; long long D_80060A00 = 30;',
            "typedef struct { int a[13]; } S; extern S D_8005C488; S *D_80060920[2] = {0, &D_8005C488};",
            "void func_8003FC40(void), func_8003E078(void);"
            " void (*D_8005C244[3])(void) = {func_8003FC40, func_8003E078, func_8003E078};",
        ):
            with self.subTest(text):
                self.assertIsNone(self.problem(text))

    def test_other_content(self):
        for text, message in {
            f'char D_8005BC58[64] = "{LETTERS.lower()}";': "D_8005BC58 has other content than in the game",
            f'char D_8005BC58[66] = "{LETTERS}";': "D_8005BC58 has other content than in the game",
            f'char D_8005BC58[60] = "{LETTERS[:60]}";': LONGER.format("D_8005BC58"),
            f'const char D_8005BC58[64] = "{LETTERS}";': "D_8005BC58 is not in .rdata of the game",
            "int D_8005BC58 = 0;": "D_8005BC58 is not in .sdata of the game",
            "int D_800609D4 = 2;": "D_800609D4 has other content than in the game",
            "char D_8005BC58[64];": "D_8005BC58 is not in .bss of the game",
            "int D_80060AA8 = 1;": "D_80060AA8 is not in .sdata of the game",
            "char D_80060AA8[200];": "D_80060AA8 is not in .bss of the game",
            "char D_8006EA70[12];": "D_8006EA70 is not in .bss of the game",
            "char D_800721F0[12];": "D_800721F0 is not in .bss of the game",
            "char D_800721F0[12] = {1};": "D_800721F0 is not in .data of the game",
            "int D_80060AA8[2]; int D_80060AAC;": "D_80060AA8 and D_80060AAC overlap",
            "int D_8005C654[4] = {0x1001};": LONGER.format("D_8005C654"),
            'int D_800609F0 = 0x2E2E; char D_800609F4[5] = "WARP"; int D_80060A00 = 30;': LONGER.format("D_800609F4"),
            "int *D_80060924 = (int *)0x8005C488;": "D_80060924 has a number for an address",
            "typedef struct { int size, *to; } Area; Area D_80060920 = {0, (int *)0x8005C488};":
                "D_80060920 has a number for an address",
            "void func_80032144(void) { static int D_800609D4 = 2; D_800609D4 = 12345; }":
                "D_800609D4 has other content than in the game",
            "extern int nothing; int *D_800609D4 = &nothing;": "nothing is not in config/us/symbols.txt",
            "extern int D_00000001; int *D_800609D4 = &D_00000001;": "D_00000001 is not in config/us/symbols.txt",
            "void func_8003e078(void); void (*D_8005C244[3])(void) = {func_8003e078, func_8003e078, func_8003e078};":
                "func_8003e078 is not in config/us/symbols.txt",
            "int counter = 4;": "counter is not in config/us/symbols.txt",
            "static int counter; int get(void) { return counter; }": "counter is not in config/us/symbols.txt",
            "extern int D_80060AA8; int *D_80060894 = &D_80060AA8;": "D_80060894 has other content than in the game",
            'char *D_80060924 = "text";': '"text" is not in .sdata of the game',
        }.items():
            with self.subTest(text):
                self.assertEqual(self.problem(text), message)

    def test_alignment(self):
        """Sony's linker puts them there."""
        for text, is_aligned in {
            "char D_80060B1E[2];": True, "char D_80060B1E[3];": True, "char D_80060B1E[4];": False,
            "char D_80060AAC[7];": True, "char D_80060AAC[8];": False, "char D_80060AA8[8];": True,
            "char D_80060B1F[1];": True, "char D_80060B1F[2];": False,
        }.items():  # fmt: skip
            with self.subTest(text):
                expected = None if is_aligned else f"{text[5:15]} is not aligned like in the game"
                self.assertEqual(self.problem(text), expected)

    def test_numbers_that_are_addresses(self):
        for value, is_address in {0x8000FFFF: False, 0x80010000: True, 0x80072277: True, 0x80072278: False}.items():
            memory = value.to_bytes(4, "little") + bytes(100)
            content = mock.patch("original.content_at", lambda address, size: memory[address - 0x800609D4 :][:size])
            with self.subTest(hex(value)), content:
                expected = "D_800609D4 has a number for an address" if is_address else None
                self.assertEqual(self.problem(f"unsigned int D_800609D4 = {value}u;"), expected)

    def test_order_of_static_variables(self):
        text = "{} int func_80032144(void) {{ {} return {}; }} int func_80032154(void) {{ {} return {}; }}"
        names = "D_800609D8", "D_800609D4"
        functions = as_if_original(text.format("int D_800609D4 = 1, D_800609D8 = 1;", "", names[0], "", names[1]))
        file = compiled_text(text.format("", "static int one = 1;", "one", "static int other = 1;", "other"), functions)
        self.assertEqual(file.wrong, {})
        with self.assertRaisesRegex(Mismatch, "other comes before one"):
            file.check_order()

    def test_order_of_strings(self):
        """An open function uses one of them first."""
        text = """
            extern char D_80060B80[16]; int sprintf(char *buffer, const char *format, ...);
            char *func_80012054(int id) {
                if (id & 1) sprintf(D_80060B80, "p%d", id >> 1); else sprintf(D_80060B80, "[%X]", id);
                return D_80060B80;
            }
        """
        file = compiled_text(text, functions_of("func_80012054"))
        self.assertTrue(file.is_identical("func_80012054"))
        file.check_order()


@needs_game
class WholeFile(unittest.TestCase):
    """As if one function was all."""

    NAME = "func_80015798"  # has a jump table

    def only(self, name):
        return re.search(rf"^glabel {name}$.*?^endlabel {name}$", split_of(name).read_text(), re.M | re.S)[0]

    def setUp(self):
        self.text = self.only(self.NAME)
        obj = compile_with_names(SOURCES / f"{self.NAME}.c")[0]
        self.file = CompiledFile(obj, original.read_functions(self.text), [self.NAME])
        table = next(name for name, _ in self.file.original[self.NAME].references.values() if name.startswith("jtbl_"))
        self.table = original.address_of(table)
        self.constants = original.content_at(self.table, len(self.file.sections[".rdata"].content))

    def test_code_comes_from_c(self):
        placed = self.file.put_into(self.text, (self.table, self.constants))
        words = [int(word, 16).to_bytes(4, "little") for word in re.findall(r"\.word 0x(\w{8})$", placed, re.M)]
        self.assertEqual(b"".join(words), self.file.original[self.NAME].code)
        self.assertNotIn("$", placed)

    def test_partial_function_stays_assembly(self):
        self.file.matching = []
        self.assertEqual(self.file.put_into(self.text, (0, b"")), self.text)

    def test_constants_have_to_be_complete(self):
        for constants in (self.table, self.constants[:-4]), (self.table, self.constants + b"\1"), (0, b""), \
                (self.table - 4, self.constants):
            with self.subTest(constants), self.assertRaisesRegex(Mismatch, "but the constants do not"):
                self.file.put_into(self.text, constants)

    def test_constants_with_a_name(self):
        name = "func_8003328C"
        text = self.only(name)
        source = (SOURCES / f"{name}.c").read_text()
        words = re.search(r'"x:%d.*?"', source)[0]
        named = f"static const char D_8001052C[] = {words};\nStereoVolume D_"
        source = source.replace(words, "D_8001052C").replace("StereoVolume D_", named, 1)
        source = source.replace('#include "common.h"', (SOURCES / "common.h").read_text())
        file = compiled_text(source, original.read_functions(text), [name])
        content = original.content_at(0x8001052C, 62)
        file.put_into(text, (0x8001052C, content))
        with self.assertRaisesRegex(Mismatch, "but the constants do not"):
            file.put_into(text, (0x80010528, content))

    def test_padding_behind_the_last_string(self):
        name = "func_80072194"
        text = self.only(name)
        source = """
            typedef struct { int unk_00[9]; } Tables; extern Tables D_80061030;
            void func_80015110(Tables *tables); void func_80015658(void); void _96_remove(void); void _96_init(void);
            void LoadExec(const char *name, unsigned int stack, unsigned int size);
            void func_80072194(void) {
                func_80015110(&D_80061030); func_80015658(); _96_remove(); _96_init();
                LoadExec("cdrom:\\\\DRAGON\\\\SPYRO.EXE;1", 0x801FFF00, 0);
            }
        """
        file = compiled_text(source, original.read_functions(text), [name])
        file.put_into(text, (0x8006EB10, original.content_at(0x8006EB10, 28)))
        with self.assertRaisesRegex(Mismatch, "but the constants do not"):
            file.put_into(text, (0x8006EB10, original.content_at(0x8006EB10, 29)))

    def test_variable_that_nobody_uses(self):
        text = self.only("func_80032144")
        functions = original.read_functions(text)
        for value, expected in {1: True, 7: False}.items():
            source = f"void func_80032144(void) {{ static int seed = 1; static int unused = {value}; seed = 12345; }}"
            file = compiled_text(source, functions, list(functions))
            refused = self.assertRaisesRegex(Mismatch, "unused has other content")
            problem = contextlib.nullcontext() if expected else refused
            with self.subTest(value), problem:
                file.put_into(text, (0, b""))

    def test_only_things_that_nobody_uses(self):
        text = 'int func_80032154(void) { if (0) return *"-----sp-double ref\\n"; return 5; }'
        for address, expected in {0x800106A0: True, 0x8001069C: False}.items():
            file = compiled_text(text, as_if_original(text), ["func_80032154"])
            refused = self.assertRaisesRegex(Mismatch, "has other content than in the game")
            with self.subTest(address), contextlib.nullcontext() if expected else refused:
                file.check_whole_file((address, original.content_at(address, 20)))
        text = "int func_80032154(void) { static int unused[3] = {5, 6, 7}; return 5; }"
        with self.assertRaisesRegex(Mismatch, ".data has no clear place"):
            compiled_text(text, as_if_original(text), ["func_80032154"]).check_whole_file((0, b""))

    def test_constants_come_from_the_split(self):
        ends = self.table, self.table + len(self.constants) - 4
        name, listed = "game/part", mock.patch("original.matching", lambda: [self.NAME])
        with tempfile.TemporaryDirectory() as folder, mock.patch("original.SPLIT", Path(folder)), listed:
            obj, output = Path(folder, "part.obj"), Path(folder, "output.s")
            named_object.save(obj, compile_with_names(SOURCES / f"{self.NAME}.c")[0])
            for path, content in (f"main/{name}.s", self.text), (f"main/data/{name}.rodata.s", ""):
                Path(folder, path).parent.mkdir(parents=True)
                Path(folder, path).write_text(content)
            for last, expected in {ends[1]: True, ends[1] - 4: False, None: False}.items():
                lines = [f"    /* 0 {address:08X} 00000000 */ .word 0x0\n" for address in (ends[0], last or 0)]
                constants = Path(folder, f"main/data/{name}.rodata.s")
                constants.write_text("".join(lines)) if last else constants.unlink()
                refused = self.assertRaisesRegex(SystemExit, "main/game/part: .* the constants do not")
                arguments = mock.patch("sys.argv", ["", "build", f"main/{name}", str(obj), str(output)])
                with self.subTest(last), arguments, contextlib.nullcontext() if expected else refused:
                    place_c.main()
            self.assertIn(".word", output.read_text())

    def test_missing_variable_between_two_others(self):
        text = self.only("func_80032144")
        functions = original.read_functions(text)
        source = """
            short D_8005FF68[{}] = {{{}}}; int D_8005FF98[5] = {{0}};
            void func_80032144(void) {{ static int seed = 1; seed = 12345; }}
        """
        for size, expected in {24: True, 23: False}.items():
            file = compiled_text(source.format(size, ", ".join(["-0x4000"] * size)), functions, list(functions))
            refused = self.assertRaisesRegex(Mismatch, ".data has other content")
            with self.subTest(size), contextlib.nullcontext() if expected else refused:
                file.put_into(text, (0, b""))

    def test_static_variables_are_one_block(self):
        name = "func_8002D8E0"
        text = self.only(name)
        complete = "static int *D_80060AD8, *D_80060ADC, *D_80060AE0;"
        for variables, problem in {
            complete: None,
            "static int *D_80060ADC, *D_80060AD8, *D_80060AE0;": "D_80060AD8 comes before D_80060ADC in the game",
            "static int *D_80060AD8, *D_80060AE0; int *D_80060ADC;": ".sbss has no clear place",
        }.items():
            file = compiled_text(COPY.format(variables), original.read_functions(text), [name])
            refused = self.assertRaisesRegex(Mismatch, problem) if problem else contextlib.nullcontext()
            with self.subTest(variables), refused:
                file.put_into(text, (0, b""))


if __name__ == "__main__":
    unittest.main()
