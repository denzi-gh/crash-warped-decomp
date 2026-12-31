import re
import subprocess
import sys
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path.cwd()
sys.path.insert(0, "tools")

import c_rules
import check_source
from c_calculations import shorter
from c_tree import tree_of
from check_source import FORBIDDEN, QUESTIONABLE
from compile_c import compiler_for
from leave_out import changes, functions_of, original_code, text_of, without_code

PLANTED = sorted(Path("tests/source").glob("*.c"))
FUNCTIONS = sorted(Path("tests/compiler").rglob("func_*.c"))
HIDDEN = Path("tests/source/hidden.c")
TO_EXPLAIN = {
    "func_80015798": ["trick", "warning", "warning"],
    "func_8001ABF8": ["pointer"],
    "func_80020F68": ["size"],
    "func_80021008": ["size"],
    "func_80021330": ["union"],
    "func_80031E84": ["superfluous", "superfluous", "unread"],
    "func_8003328C": ["warning", "warning", "warning"],
    "func_80070760": ["trick"],
}
START = '#include "common.h"\n\n'
LIBRARY = """#define setlen(p, _len) (((Tile *)(p))->len = (u8)(_len))
#define setcode(p, _code) (((Tile *)(p))->code = (u8)(_code))
#define setTile(p) setlen(p, 3), setcode(p, 0x60)
#define setSemiTrans(p, on) ((on) ? setcode(p, 0x62) : setcode(p, 0x60))
typedef struct {
    u8 len, code;
} Tile;
"""
LOOP = "s32 one(s32 count) {\nagain:\n    if (count--) {\n        goto again;\n    }\n    return count;\n}\n"
EXPLAINED = "src/one.c: one: goto: goto again\n    shared with the error exit\n"


def expected(file):
    found = set()
    for number, line in enumerate(file.read_text().splitlines(), 1):
        for comment in re.findall(r"/\* ([a-z, ]+?) \*/", line):
            if {*comment.split(", ")} <= {*FORBIDDEN, *QUESTIONABLE}:
                found |= {(number, rule) for rule in comment.split(", ")}
    return found


def check_all(files):
    with ThreadPoolExecutor(4) as pool:
        return dict(zip(files, pool.map(lambda file: check_source.check(file)[0], files)))


class PlantedFakes(unittest.TestCase):
    def test_every_fake_is_found_and_nothing_else(self):
        for file, findings in check_all(PLANTED).items():
            for part in {file, *(Path(finding.file) for finding in findings)}:
                with self.subTest(part.name):
                    found = {(finding.line, finding.rule) for finding in findings if Path(finding.file) == part}
                    self.assertEqual(sorted(expected(part)), sorted(found))

    def test_every_rule_has_a_fake(self):
        planted = {rule for file in PLANTED for _, rule in expected(file)}
        self.assertEqual({*FORBIDDEN, *QUESTIONABLE} - planted, {"conflict", "syntax"})

    def test_natural_code_is_allowed(self):
        self.assertFalse({rule for _, rule in expected(Path("tests/source/natural.c"))} & {*FORBIDDEN})

    def test_overlapping_changes_are_refused(self):
        tree = tree_of(FUNCTIONS[0])
        function = next(node for node in tree.root.children if node.name == FUNCTIONS[0].stem)
        place = function.children[-1].start
        for start, expected_text in (place + 2, "char *one"), (place + 1, ""):
            text = text_of(tree, function, [(place, place + 2, "{ "), (start, place + 3, "")], "one")
            self.assertEqual(text[:9], expected_text)

    def test_shorter_sums_are_valid_code(self):
        tree = tree_of(HIDDEN)
        for function in functions_of(tree):
            sums = [change for change in changes(tree, function) if change.is_proven]
            texts = [text_of(tree, function, change.parts, f"one__{number}") for number, change in enumerate(sums)]
            with self.subTest(function.name):
                compiled = original_code(compiler_for(HIDDEN))(without_code(tree), texts)
                self.assertEqual(len(compiled), len(sums))

    def tree_of_function(self, text):
        with tempfile.TemporaryDirectory() as folder:
            file = Path(folder, "one.c")
            file.write_text(Path("tests/compiler/common.h").read_text() + text)
            tree = tree_of(file)
            return tree, functions_of(tree)[0]

    def test_every_case_is_tried(self):
        cases = "    case 5:\n        return 1;\n    case 7:\n        return 2;\n"
        code = f"s32 one(s32 count) {{\n    switch (count) {{\n{cases}    }}\n    return 0;\n}}\n"
        tree, function = self.tree_of_function(code)
        tried = [change.parts[0][2] for change in changes(tree, function) if change.kind == "condition"]
        self.assertEqual(tried, ["(5)", "(7)", "(0x5A5A5A5A)"])

    def test_shorter_calculations(self):
        for text, expected_text in {
            "count % 4 & 3": "count & 3",
            "(count % 4 + 0) % 4": "count % 4",
            "!(amount < limit)": "amount >= limit",
            "!(count < number)": "count >= number",
        }.items():
            with self.subTest(text):
                parameters = "s32 count, s32 number, u32 amount, u32 limit"
                tree, function = self.tree_of_function(f"s32 one({parameters}) {{\n    return {text};\n}}\n")
                found = [short for node in function.walk() for short in shorter(tree, node)]
                self.assertIn(expected_text, found)

    def test_type_behind_a_pointer(self):
        for declaration, expected_type in {
            "s32 *one": "int", "s32 **one": "int *", "s32 one[4]": "int", "s32 (*one)[4]": "int[4]",
            "s32 (**one)[4]": "int (*)[4]", "s32 (*one)(s16)": "int (short)", "s32 (**one)(s16)": "int (*)(short)",
            "s32 (*one[4])(s16)": "int (*)(short)", "s32 one": "",
        }.items():  # fmt: skip
            with self.subTest(declaration):
                tree, function = self.tree_of_function(f"void two({declaration}) {{}}\n")
                self.assertEqual(tree.pointee(function.children[0]), expected_type)

    def test_both_programs_have_their_setting(self):
        text = "extern int one[2];"
        line = "int two__0(void) { return one[0] + one[1]; }"
        codes = [original_code(compiler_for(Path(f"src/{name}.c")))(text, [line]) for name in ("game", "warpscus")]
        self.assertNotEqual(*codes)

    def test_proven_functions(self):
        found = {
            file.stem: sorted(f.rule for f in findings) for file, findings in check_all(FUNCTIONS).items() if findings
        }
        self.assertEqual(TO_EXPLAIN, found)


class Project(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        for name in "src", "config/us":
            (self.folder / name).mkdir(parents=True)
        self.write("src/common.h", Path("tests/compiler/common.h").read_text())
        self.write("config/us/explained.txt", "")
        self.write("config/us/symbols.txt", "")

    def write(self, name, text):
        (self.folder / name).write_text(text)

    def write_bytes(self, name, content):
        (self.folder / name).write_bytes(content)

    def run_check(self, *arguments):
        command = [sys.executable, str(ROOT / "tools/check_source.py"), *arguments]
        return subprocess.run(command, cwd=self.folder, capture_output=True, text=True)

    def expect(self, message, code=1):
        done = self.run_check()
        self.assertIn(message, done.stdout + done.stderr)
        self.assertEqual(done.returncode, code)


class Text(Project):
    """Not seen by the compiler."""

    def expect_in(self, text, *messages):
        self.write("src/one.c", text)
        output = self.run_check().stdout
        found = re.findall(r"^src/one\.(?:[ch]|inc):\d+: \S+: \w+", output, re.M)
        self.assertEqual([message for message in messages], found, output)

    def test_comments(self):
        self.expect_in("/* four words are enough */\n// also here\n")
        self.expect_in("/* this comment has far too many words */\n", "src/one.c:1: -: comment")
        self.expect_in("\n/* two\nlines */\n", "src/one.c:2: -: comment")
        self.expect_in("// two \\\nlines\n", "src/one.c:1: -: comment")
        self.expect_in('char *one = "/* this is a string without any comment */";\n')

    def test_lonely_commands(self):
        self.expect_in("#define\n", "src/one.c:1: -: syntax")
        self.expect_in("#include\n", "src/one.c:1: -: syntax")

    def test_only_the_original_compiler_refuses_it(self):
        for code in "func_8003C2F0(count);\n    s32 total = count;", "for (s32 i = 0; i < count; i++) {\n    }":
            with self.subTest(code):
                text = f"{START}s32 one(s32 count) {{\n    {code}\n    return 1;\n}}\n"
                self.expect_in(text, "src/one.c:1: -: syntax")

    def test_line_ends_of_windows(self):
        text = (START + LOOP).replace("\n    if", "\n    /* four words are enough */\n    if").replace("\n", "\r\n")
        (self.folder / "src/one.c").write_bytes(text.encode())
        self.assertIn("src/one.c:7: one: goto: goto again\n", self.run_check().stdout)

    def test_japanese_text(self):
        (self.folder / "src/one.c").write_bytes(b'char *one = "\x82\x85\x83\x5c\x5c";\n\nint two = 1 + (two2);\n')
        self.assertIn("src/one.c:3: -: syntax", self.run_check().stdout)

    def test_function_named_like_a_struct(self):
        self.expect_in("struct heap {\n    int size;\n};\nstruct heap *heap(struct heap *all) {\n    return all;\n}\n")

    def test_branches(self):
        self.expect_in("#ifdef NON_MATCHING\n#else\n#endif\n", "src/one.c:1: -: branch", "src/one.c:2: -: branch")
        self.expect_in("#ifndef ONE_C\n#define ONE_C\n#endif\n", "src/one.c:1: -: branch")
        for header, lines in {
            "#ifndef ONE_H\n#define ONE_H\n#endif\n": (),
            "#ifndef ONE_H\n#define ONE_H\n#if 1\n#endif\n#endif\n": (3,),
            "#ifndef ONE_H\n#define TWO_H\n#endif\n": (1,),
            "#ifdef ONE_H\n#define ONE_H\n#endif\n": (1,),
            "#ifndef ONE_H\n#define ONE_H\n#endif\n#define THREE 3\n": (1,),
        }.items():
            with self.subTest(header):
                self.write("src/one.h", header)
                self.expect_in('#include "one.h"\n', *(f"src/one.h:{line}: -: branch" for line in lines))

    def test_other_commands(self):
        for command in "#pragma pack(1)", '#ident "one"':
            self.expect_in(f"{command}\n", "src/one.c:1: -: extension", "src/one.c:1: -: syntax")
        self.expect_in('#line 1000 "somewhere.c"\n', "src/one.c:1: -: extension", "src/one.c:1: -: syntax")
        self.expect_in('# 1 "other.h"\n', "src/one.c:1: -: extension", "src/one.c:1: -: syntax")
        self.expect_in('#define FILE_NAME "common.h"\n#include FILE_NAME\n', "src/one.c:2: -: extension")
        self.expect_in("#define iVar1 1\n", "src/one.c:1: -: name")

    def test_hidden_commands(self):
        command = '#line 3 "src/one.c"\n'
        for start in "\v", "\f", "\r", " \v", "\\\n\v", "/* one */\v", "\v/* one */", "\0", "\x7f":
            with self.subTest(start):
                self.write_bytes("src/one.c", f"{start}{command}".encode())
                self.expect(": syntax: control character")
        self.write_bytes("src/one.c", b"int one;\r\n\tint two;\r\n")
        self.expect("", 0)

    def test_file_name_with_code(self):
        code = '#line 1 "src/one.c\\"\\n\\tnop\\n\\t#\\""\n'
        self.expect_in(code, "src/one.c:1: -: extension", "src/one.c:1: -: syntax")
        for finding in self.run_check().stdout.splitlines():
            if " extension: " in finding:
                self.write("config/us/explained.txt", f"{finding}\n    the file has another name\n")
        self.expect("only the original compiler reads this line")

    def test_commands_from_macros(self):
        start = "#define HASH #\n#define JOIN(a, b) a##b\n#define PICK(a, b) JOIN(a, b)\n#define PART_0\n"
        name = '"src/one.c\\"\\n\\tnop\\n\\t#\\""'
        for command in f"3 {name}", f"line 3 {name}", "pragma pack(1)", 'ident "one"':
            for space in "", " ":
                with self.subTest(command, space=space):
                    code = f"{start}#define PART___COUNTER__ HASH {command}\n{space}PICK(PART_, __COUNTER__)\n"
                    self.write("src/one.c", code)
                    self.expect(": syntax: only the original compiler reads this line")

    def test_comments_from_macros(self):
        start = "#define JOIN(a, b) a##b\n#define PICK(a, b) JOIN(a, b)\n#define PART_0\n"
        hidden = '/##* (int *) 0)]; asm("nop"); extern char two[sizeof("*///"'
        code = f"#define PART___COUNTER__ {hidden}\nextern char one[sizeof(8 PICK(PART_, __COUNTER__)\n)];\n"
        self.write("src/one.c", start + code)
        self.expect(": syntax: is read in another way by a modern compiler")

    def test_types_that_the_modern_compiler_loses(self):
        for block, rule in {
            'extern int two asm("nop"); two;': "assembly",
            'static int two __attribute__((section(".data"))); two;': "assembly",
            "static int two __attribute__ ( (unused, __section__ (NAME))); two;": "assembly",
            'static int two __attribute__((aligned(sizeof(struct { int a; })), section(".data"))); two;': "assembly",
            "count = 2; count;": "extension",
        }.items():
            with self.subTest(block):
                other = '#define NAME ".data"\ntypedef struct { int two; } __attribute__((packed)) Other;\n'
                code = f"int one(int count) {{\n    return (__typeof__(({{ {block} }}))) count;\n}}\n"
                self.write("src/one.c", other + code)
                self.expect(f"src/one.c:4: -: {rule}: in a type: ")
        for kind in "struct { char pad_0[12]; int unk_C; }", "enum Two { unk_C = 77 }":
            with self.subTest(kind):
                self.write("src/one.c", f"int one(int count) {{\n    return count + sizeof({kind});\n}}\n")
                self.expect("src/one.c:2: -: extension: in a type: ")

    def test_code_in_the_size_of_an_array(self):
        for code in (
            "int one(int *all, int count) {\n    return *(int (*)[(count = 3, all[7] = count, 1)]) all;\n}\n",
            "int one(int count,\n        int all[(count = 3, 1)]) {\n    return count;\n}\n",
            "int one(int count) {\n    int all[count];\n    return all[0];\n}\n",
        ):
            with self.subTest(code):
                self.write("src/one.c", code)
                self.expect("src/one.c:2: -: syntax: variable length array")

    def test_modern_compiler_gets_no_commands(self):
        code = "#pragma clang optimize off\nint one(int count) {\n    return count + 0;\n}\n"
        self.expect_in(code, "src/one.c:1: -: extension", "src/one.c:1: -: syntax")

    def test_other_files(self):
        self.write("src/one.inc", "int one;\n")
        self.expect_in('#include "one.inc"\n', "src/one.inc:1: -: extension")
        (self.folder / "other").mkdir()
        self.write("other/two.c", "int one;\n")
        self.expect_in('#include "../other/two.c"\n')
        self.assertIn("other/two.c:1: -: extension", self.run_check().stdout)

    def test_assembly_across_lines(self):
        self.expect_in('void one(void) {\n    as\\\nm("");\n}\n', "src/one.c:2: one: assembly")

    def test_text_of_a_section(self):
        self.expect_in('int one __attribute__((section(".data\\n\\tnop"))) = 1;\n', "src/one.c:1: one: assembly")
        self.expect_in("int one __attribute__((aligned(8)));\n", "src/one.c:1: one: extension")

    def test_unreadable_code(self):
        self.expect_in("int one(void) {\n    return ;;\n", "src/one.c:2: -: syntax")
        self.expect_in("int one(void) {\n    return missing;\n}\n", "src/one.c:2: -: syntax")

    def test_constant_across_lines(self):
        code = 'char *one(int *count) {\n    count[1 -\n        3] = 5;\n    return "one";\n}\n'
        self.expect_in(code, "src/one.c:2: one: index")

    def test_deep_code(self):
        cases = "".join(f" else if (count == {number}) {{\n return {number * 3};\n}}" for number in range(1, 400))
        self.expect_in(f"int one(int count) {{\nif (count == 0) {{\nreturn 1;\n}}{cases}\nreturn 0;\n}}\n")


class Explanations(Project):
    def setUp(self):
        super().setUp()
        self.write("src/one.c", START + LOOP)

    def explain(self, text, message, code=1):
        self.write("config/us/explained.txt", text)
        self.expect(message, code)

    def test_a_reason_is_needed(self):
        self.expect("src/one.c:6: one: goto: goto again\n")

    def test_a_reason_is_accepted(self):
        self.explain(EXPLAINED, "1 files, 0 problems, 1 explained\n", 0)

    def test_every_place_needs_a_reason(self):
        self.write(
            "src/one.c",
            START + LOOP.replace("return", "if (func_8003C2F0(count)) {\n        goto again;\n    }\n    return"),
        )
        self.explain(EXPLAINED, "1 problems, 1 explained")
        self.explain(EXPLAINED * 2, "0 problems, 2 explained", 0)

    def test_old_reasons_are_reported(self):
        self.explain(
            EXPLAINED + EXPLAINED.replace("again", "out"), "src/one.c: one: goto: goto out: nothing to explain"
        )
        self.explain(EXPLAINED * 2, "src/one.c: one: goto: goto again: nothing to explain")

    def test_a_reason_belongs_to_the_code(self):
        self.write("src/one.c", (START + LOOP).replace("again", "retry"))
        self.explain(EXPLAINED, "src/one.c:6: one: goto: goto retry")

    def test_a_reason_has_words(self):
        first = EXPLAINED.partition("\n")[0]
        for reason in "", "    exit\n", "    error exit\n", "    x y z\n", "shared with the exit\n":
            self.explain(f"{first}\n{reason}", "expected a questionable finding and a reason below it")

    def test_a_reason_is_not_the_compiler(self):
        for reason in (
            "has to match everything",
            "the compiler wants it here",
            "same code as before",
            "needed here by somebody",
            "fixes the register allocation",
            "permuter found this one",
            "identical code otherwise",
            "good for the regalloc here",
            "not a fake of course",
        ):
            self.explain(EXPLAINED.replace("shared with the error exit", reason), "say why somebody wrote it")

    def test_every_word_counts(self):
        long = "s32 one(s32 count) {{\n    return (s8)count + (s16)count + {} + (u8)count;\n}}\n"
        first = " + ".join(f"func_8003C2F0({number})" for number in range(10))
        self.write("src/one.c", START + long.format(first))
        finding = re.search(r"^src/one\.c:4: (one: casts: .*#[0-9a-f]{8})$", self.run_check().stdout, re.M)[1]
        self.explain(f"src/one.c: {finding}\n    angles are stored in bytes\n", "0 problems", 0)
        self.write("src/one.c", START + long.format(first.replace("(9)", "(8)")))
        self.expect("1 problems, 1 explained")

    def test_a_finding_names_the_part(self):
        self.write("src/one.c", START + "s32 one(s32 count) {\n    return count + 0;\n}\n")
        self.expect("src/one.c:4: one: superfluous: operation: count + 0\n    nothing changes without it\n")

    def test_a_warning_belongs_to_its_line(self):
        self.write("src/one.c", START + "s32 one(s32 count) {\n    if (count = 5) {\n        return 3;\n    }\n}\n")
        self.expect("one: warning: suggest parentheses around assignment used as truth value: if (count = 5) {\n")

    def test_twice_in_one_line(self):
        twice = "if (func_8003C364(count)) goto again; if (func_8003C2F0(count)) goto again; return count"
        self.write("src/one.c", START + LOOP.replace("return count", twice))
        self.explain(EXPLAINED * 2, "1 problems, 2 explained")
        self.explain(EXPLAINED * 3, "0 problems, 3 explained", 0)

    def test_every_use_of_a_macro_needs_a_reason(self):
        self.write("src/force.h", "#define FORCE(name) (*(volatile s32 *)&(name))\n")
        code = '#include "force.h"\ns32 {}(s32 count) {{\n    return FORCE(count);\n}}\n'
        self.write("src/one.c", START + code.format("one"))
        reason = "one: volatile: FORCE(count) -> (*(volatile s32 *)&(name))\n    register of the hardware there\n"
        self.explain(f"src/one.c: {reason}", "0 problems", 0)
        self.write("src/two.c", START + code.format("two"))
        self.expect("src/two.c:5: two: volatile: FORCE(count) -> (*(volatile s32 *)&(name))\n")

    def test_macros_of_the_library_need_one_reason(self):
        (self.folder / "include").mkdir()
        self.write("include/tile.h", LIBRARY)
        code = "    setTile(tile);\n    setSemiTrans(tile, 1);\n    setTile(&list[7]);\n"
        self.write("src/one.c", f'{START}#include "tile.h"\nvoid one(Vector *tile, Vector *list) {{\n{code}}}\n')
        self.expect("include/tile.h:1: setlen: pointer: (((Tile *)(p))->len = (u8)(_len))\n")
        self.expect("include/tile.h:2: setcode: pointer: (((Tile *)(p))->code = (u8)(_code))\n")
        self.expect("1 files, 3 problems, 0 explained")

    def test_left_out_macros_of_the_library_need_every_reason(self):
        (self.folder / "include").mkdir()
        self.write("include/tile.h", "#define IS_FULL(list) ((list)->type == 20 || (list)->type == 21)\n")
        code = '#include "tile.h"\nvoid NAME(ObjectList *list) {\n    if (IS_FULL(list)) {\n        if (IS_FULL(list)) {\n'
        code += "            list->type = 1;\n        }\n    }\n}\n"
        reason = "superfluous: condition: IS_FULL(list) -> ((list)->type == 20 || (list)->type == 21)"
        self.write("src/one.c", START + code.replace("NAME", "one"))
        self.expect(f"src/one.c:6: one: {reason}\n")
        self.explain(f"src/one.c: one: {reason}\n    asks again after the list\n" * 2, "0 problems", 0)
        self.write("src/two.c", START + code.replace("NAME", "two"))
        self.expect(f"src/two.c:6: two: {reason}\n")

    def test_all_doubled_statements_are_shown(self):
        same = "        list->type = 1;\n        list->first = NULL;\n        return;\n    }\n"
        code = f"void one(ObjectList *list) {{\n    if (list->type == 3) {{\n{same}    if (list->type > 9) {{\n{same}"
        self.write("src/one.c", f"{START}{code}    list->type = 2;\n}}\n")
        self.expect("src/one.c:10: one: double: list->type = 1; list->first = NULL\n")

    def test_macros_are_shown_as_written(self):
        full = "#define IS_FULL(list) ((list)->type == 20)\n#define CAN_FREE(list) (IS_FULL(list))\n"
        twice = "    if (CAN_FREE(list)) {\n        if (CAN_FREE(list)) {\n            list->type = 1;\n        }\n    }\n"
        self.write("src/one.c", f"{START}{full}void one(ObjectList *list) {{\n{twice}}}\n")
        self.expect("src/one.c:7: one: superfluous: condition: CAN_FREE(list) -> (IS_FULL(list))\n")
        again = "#undef CAN_FREE\n#define CAN_FREE(list) ((list)->type == 9)\n"
        self.write("src/one.c", f"{START}{full}{again}void one(ObjectList *list) {{\n{twice}}}\n")
        self.expect("one: superfluous: condition: CAN_FREE(list) -> ((list)->type == 9)\n")

    def test_other_spelling_of_the_path(self):
        self.write("config/us/explained.txt", EXPLAINED)
        for path in self.folder / "src/one.c", "config/../src/one.c":
            with self.subTest(path):
                self.assertEqual(self.run_check(path).returncode, 0)

    def test_forbidden_code_has_no_excuse(self):
        self.write("src/one.c", "int one(int count) {\n    count = count;\n    return count;\n}\n")
        self.expect("src/one.c:2: one: effect: count = count\n")
        reason = "src/one.c: one: effect: count = count\n    shared with the error exit\n"
        self.explain(reason, "expected a questionable finding")

    def test_saved_results(self):
        self.assertEqual(self.run_check("--save", "one.json", "src/one.c").returncode, 0)
        self.assertEqual((self.folder / "one.json.d").read_text(), "one.json: src/one.c src/common.h\n")
        self.assertIn("one: goto: goto again", self.run_check("one.json").stdout)
        self.write("config/us/explained.txt", EXPLAINED)
        self.assertEqual(self.run_check("one.json").returncode, 0)


class Coprocessor(Project):
    """Macros of include/gte.h"""

    GTE = (ROOT / "include/gte.h").read_text()

    def setUp(self):
        super().setUp()
        (self.folder / "include").mkdir()
        self.write("include/gte.h", self.GTE)

    def expect_in(self, code, *places, header="gte.h", start="", function="func_80019180"):
        text = f'{START}#include "{header}"\n{start}\nvoid {function}(Vector *place, s32 count) {{\n    {code}\n}}\n'
        self.write("src/one.c", text)
        output = self.run_check().stdout
        self.assertEqual({*places}, {*re.findall(r"^(\S+: \S+): assembly: ", output, re.M)}, output)
        self.assertNotIn(": syntax: ", output)

    def line_of(self, name):
        return next(line for line in self.GTE.splitlines() if f" {name}(" in line)

    def place_of(self, name, header="include/gte.h"):
        return f"{header}:{self.GTE.splitlines().index(self.line_of(name)) + 1}: {name}"

    def test_the_macros_are_allowed(self):
        for content in self.GTE, self.GTE.replace("\n", "\r\n"):
            for function in "func_80019180", "func_800192F8":
                with self.subTest(function):
                    self.write_bytes("include/gte.h", content.encode())
                    code = "gte_rtps(); gte_rtpt();"
                    for name in c_rules.OWN:
                        code += f" {name}({'place->z' if name.startswith('store') else 'count'});"
                    self.expect_in(f"{code} set_z0(0); place->x = count;", function=function)
                    self.expect("1 files, 0 problems", 0)

    def test_every_macro_is_in_the_lists(self):
        self.assertEqual(re.findall(r"^#define (\w+)\(", self.GTE, re.M), [*c_rules.SONY, *c_rules.OWN])
        operands = r'"(mtc2 %0, \$\d+" : : "r"|[cm]fc2 %0, \$\d+" : "=r"|swc2 \$\d+, %0" : "=m")\(\)'
        for name, text in c_rules.OWN.items():
            self.assertRegex(text, f"^{operands}$", name)

    def test_only_two_functions_can_use_them(self):
        for name, operand in ("gte_rtps", ""), ("set_xy0", "count"):
            with self.subTest(name):
                self.expect_in(f"{name}({operand});", self.place_of(name), function="func_80012345")

    def test_other_assembly_stays_forbidden(self):
        for code in (
            'asm("");',
            '__asm__ volatile("nop; nop; cop2 0x0180001");',
            '__asm__ volatile("mtc2 %0, $0" : : "r"(count));',
            '{ register s32 kept asm("$16") = count; place->x = kept; }',
            'set_xy0(({ asm(""); count; }));',
        ):
            with self.subTest(code):
                self.expect_in(f"gte_rtps(); {code}", "src/one.c:6: func_80019180")

    def test_only_one_header_can_have_them(self):
        here = "src/one.c:6: func_80019180"
        self.expect_in("gte_rtps();", here, header="common.h", start=self.line_of("gte_rtps"))
        for name, header, place in (
            ("src/gte.h", "../src/gte.h", here),
            ("include/other.h", "other.h", self.place_of("gte_rtps", "include/other.h")),
        ):
            with self.subTest(name):
                self.write(name, self.GTE)
                self.expect_in("gte_rtps();", place, header=header)

    def test_changed_macros_are_forbidden(self):
        for name, old, new in (
            ("gte_rtps", " volatile", ""),
            ("gte_rtps", "0x0180001", "0x0280030"),
            ("gte_rtps", '0001"', '0001" : : : "memory"'),
            ("set_xy0", "$0", "$1"),
            ("set_xy0", '$0"', '$0; nop"'),
            ("set_xy0", "%0", "$12"),
            ("set_xy0", "(value))", '(value) : "$12")'),
            ("set_xy0", "(value))", "(value + 1))"),
            ("set_xy0", "(value))", "(value value))"),
            ("set_xy0", "(value))", "(place))"),
            ("set_xy0", "(value) ", "(ignored) "),
            ("set_xy0", "(value) ", "(value, place) "),
            ("set_xy0", "(value))", '(value)); __asm__ volatile("mtc2 %0, $0" : : "r"(value))'),
            ("set_xy0", "set_xy0", "set_own"),
            ("set_xy0", "set_xy0", "set_z0"),
            ("get_flags", '"=r"', '"+r"'),
            ("store_sxy2", '"=m"(place)', ': "r"(&place)'),
        ):
            with self.subTest(new):
                line = self.line_of(name).replace(old, new)
                name = re.search(r"define (\w+)", line)[1]
                self.write("include/gte.h", line + "\n")
                operand = {"gte_rtps": "", "get_flags": "count", "store_sxy2": "place->x"}.get(name, "-count")
                operand += ", count++" * ("," in line.split(")")[0])
                self.expect_in(f"s32 value = 1; {name}({operand});", f"include/gte.h:1: {name}")

    def test_no_argument_disappears(self):
        self.write("include/gte.h", self.GTE.replace("gte_rtps()", "gte_rtps(ignored)"))
        self.expect_in("gte_rtps(count++);", self.place_of("gte_rtps"))

    def test_operands_have_no_effect(self):
        for operand in "count++", "(count = 3)", "(count++, 3)", "count ? count++ : 3", "(&place[count++])->x", "list()":
            with self.subTest(operand):
                self.expect_in(f"set_xy0({operand});", "src/one.c:6: func_80019180", start="s32 list(void);")

    def test_nothing_is_added_from_outside(self):
        place = self.place_of("set_xy0")
        self.expect_in("set_xy0(TWO);", place, start='#define TWO count), "r"(place')
        self.expect_in("set_xy0(count);", place, start="#define volatile")
        more = '#define volatile(text) volatile(text : : "r"(count))'
        self.expect_in("gte_rtps();", self.place_of("gte_rtps"), start=more)

    def test_hidden_assembly_is_still_found(self):
        hidden = 'sizeof(__typeof__(({ extern int two asm("nop"); two; })))'
        for code, line in (
            (f"set_xy0({hidden});", 6),
            (f"gte_rtps(); count = {hidden};", 6),
            (f"set_xy0(\n        count\n    );\n    count = {hidden};", 9),
        ):
            with self.subTest(code):
                self.expect_in(code, f"src/one.c:{line}: -")


class Conflicts(Project):
    ONE = "extern s32 size;\nextern s32 list[4];\ns32 one(s32 count) {\n    return count + size + list[count];\n}\n"

    def check_with(self, text, message, code=1):
        self.write("src/one.c", START + self.ONE)
        self.write("src/two.c", START + text)
        self.expect(message, code)

    def test_different_declarations(self):
        inside = "s32 two(void) {\n    extern s16 size;\n    return size;\n}\n"
        for other in (
            "extern s16 size;\n",
            "extern s32 *list;\n",
            "extern s32 list[5];\n",
            "s32 one(s16 count);\n",
            inside,
        ):
            with self.subTest(other):
                self.check_with(other, ": conflict: other than in src/one.c:")

    def test_different_in_one_header(self):
        self.write("src/kind.h", "extern KIND total;\n")
        self.ONE = '#define KIND s32\n#include "kind.h"\n'
        self.check_with(self.ONE.replace("s32", "s16"), "src/kind.h:1: total: conflict: other than in src/kind.h:1\n")

    def test_two_names_of_one_place(self):
        self.write("config/us/symbols.txt", "total = 0x80060A90;\n")
        message = "src/two.c:3: total: conflict: same address as D_80060A90 in src/one.c:3\n"
        self.ONE = "extern s32 D_80060A90;\n"
        self.check_with("extern s32 total;\n", message)
        self.ONE = "extern s32 total;\n"
        message = "src/two.c:3: D_80060A90: conflict: same address as total in src/one.c:3\n"
        self.check_with("extern s32 D_80060A90;\n", message)
        self.check_with("extern s32 D_80060A94;\n", "2 files, 0 problems", 0)

    def test_different_structs(self):
        self.ONE = "typedef struct {\n    s32 x;\n    s32 y;\n} Place;\n"
        self.check_with(
            self.ONE.replace("s32 y", "s16 y"), "src/two.c:3: struct Place: conflict: other than in src/one.c:3"
        )
        self.check_with(self.ONE, "2 files, 0 problems", 0)

    def test_same_type_with_another_name(self):
        same = "extern int size;\nextern int list[4];\nint one(int amount);\n"
        same += "static s16 own = 1;\ns16 two(void) {\n    return own;\n}\n"
        self.check_with(same, "2 files, 0 problems", 0)
        self.ONE += "s16 *own(struct Object *object);\n"
        self.check_with("short *own(Object *);\n", "2 files, 0 problems", 0)

    def test_size_of_an_array_can_be_missing(self):
        self.check_with("extern s32 list[];\n", "extern s32 list[]\n    array without its size\n2 files, 1 problems")

    def test_every_other_file_counts(self):
        self.ONE = "s32 other();\nextern s32 list[];\n"
        for one, two in (
            ("s32 other(s16 count);\n", "s32 other(s32 count);\n"),
            ("extern s32 list[4];\n", "extern s32 list[5];\n"),
        ):
            with self.subTest(one):
                self.write("src/three.c", START + one)
                self.check_with(two, "src/two.c:3: ")
                self.assertIn(": conflict: other than in src/three.c:3", self.run_check().stdout)

    def test_different_meanings(self):
        inside = "typedef struct {{\n    union {{\n        {} x;\n    }} u;\n}} Both;\n"
        for one, two in (
            ("s32 other();\n", "s16 other();\n"),
            ("typedef s32 Angle;\n", "typedef s16 Angle;\n"),
            ("typedef s32 Pair[2];\n", "typedef s32 Pair[3];\n"),
            ("enum { WAIT, WALK };\n", "enum { WALK = 1, WAIT = 3 };\n"),
            ("#define LIMIT 5\n", "#define LIMIT 6\n"),
            ("struct Bits {\n    u32 a : 9, b : 4;\n};\n", "struct Bits {\n    u32 a : 4, b : 9;\n};\n"),
            ("extern struct {\n    s32 x;\n} state;\n", "extern struct {\n    s16 x;\n} state;\n"),
            (inside.format("s32"), inside.format("s16")),
        ):
            with self.subTest(two):
                self.ONE = one
                self.check_with(two, ": conflict: other than in src/one.c:3")
                self.assertNotIn("conflict", self.changed_check(one))

    def changed_check(self, text):
        self.write("src/two.c", START + text)
        return self.run_check().stdout

    def test_shared_header(self):
        zone = "typedef struct {\n    struct {\n        s16 x;\n    } place;\n} Zone;\n"
        macros = "#define LIMIT 5\n#undef LIMIT\n#define LIMIT 6\n"
        self.write("src/zone.h", zone + macros + "extern struct {\n    s32 kind;\n} state;\n")
        self.ONE = '#include "zone.h"\ns32 one(Zone *zone) {\n    return zone->place.x;\n}\n'
        self.check_with('#include "zone.h"\ns32 two(void) {\n    return state.kind;\n}\n', "2 files, 0 problems", 0)


class Constants(Project):
    def test_the_game_knows_what_is_constant(self):
        Path(self.folder, "config/us/symbols.txt").write_text("letters = 0x80010004;\ntotal = 0x80060A90;\n")
        for name, count in ("D_80010000", 0), ("letters", 0), ("D_8005C488", 1), ("total", 1), ("unknown", 1):
            with self.subTest(name):
                self.write("src/one.c", f"extern const int {name};\n")
                self.expect(f"1 files, {count} problems", count)


if __name__ == "__main__":
    unittest.main()
