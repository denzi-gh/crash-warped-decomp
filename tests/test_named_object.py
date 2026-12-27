import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import named_object
from compile_c import compile_with_names
from psyq_object import FormatError

TEXT = """
    extern int shared, open[]; extern struct { int unk_00[9]; } large; int printf(const char *format, ...);
    static int alone; static double wide = 1.5; static long long total = 0x200000001LL; static long one = 5;
    static int table[5] = {1, 2, 3}, zeros[9]; static char text[] = "hey"; int common; unsigned short half = 3;
    int *middle = &table[2]; enum { NONE } kind = 1; long lines[3] = {1};
    int use(int x) {
        static int count = 1, list[3] = {1, 2, 3}, empty;
        printf("a long text"); printf("text");
        empty += list[x] + table[x] + large.unk_00[2] + shared + open[x] + zeros[x] + count++;
        return alone++ + wide + total + one + text[x] + common + half + *middle + kind + lines[x];
    }
    int *around(int x) { return x ? &table[5] : &table[-1]; }
"""


def compiled(program, text=TEXT):
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder, program, "test.c")
        source.parent.mkdir()
        source.write_text(text)
        return compile_with_names(source)[0]


class NamedObject(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.compiled = {program: compiled(program) for program in ("game", "warpscus")}

    def test_every_address_has_a_name(self):
        expected = {
            ("table", -4),
            ("table", 20),
            ("large", 8),
            ("total", 4),
            ("wide", 4),
            ("middle", 0),
            ("count", 0),
            ("empty", 0),
        }
        for program, files in self.compiled.items():
            with self.subTest(program):
                sections, _ = named_object.read(*files)
                patches = [patch for section in sections.values() for patch in section.patches]
                self.assertNotIn(None, [patch.symbol for patch in patches])
                found = {(patch.symbol.name.partition(".")[0].rstrip("0123456789"), patch.addend) for patch in patches}
                names = "shared open alone wide total one text common half kind lines list table zeros $LC".split()
                self.assertEqual({*expected, *((name, 0) for name in names)} - found, set())
                self.assertEqual([(p.symbol.name, p.addend) for p in patches if p.kind == 16], [("table", 8)])

    def test_sizes(self):
        sizes = {
            "alone": 4,
            "wide": 8,
            "total": 8,
            "one": 4,
            "table": 20,
            "zeros": 36,
            "text": 4,
            "half": 2,
            "middle": 4,
            "kind": 4,
            "lines": 12,
            "count": 4,
            "list": 12,
            "empty": 4,
        }
        for program, files in self.compiled.items():
            with self.subTest(program):
                _, symbols = named_object.read(*files)
                found = {symbol.name.partition(".")[0]: symbol.size for symbol in symbols}
                self.assertEqual({name: found[name] for name in sizes}, sizes)
                self.assertEqual([symbol.common_size for symbol in symbols if symbol.name == "common"], [4])

    def test_size_of_every_type(self):
        sizes = {"char": 1, "signed char": 1, "unsigned char": 1, "short": 2, "unsigned short": 2, "int": 4,
                 "unsigned": 4, "long": 4, "unsigned long": 4, "long long": 8, "float": 4, "double": 8, "char *": 4,
                 "enum { NO }": 4, "struct { char x[3]; }": 3, "union { short x; char y; }": 2}  # fmt: skip
        for value in "", " = {0}":
            text = "".join(f"static {kind} kind_{number}{value}; " for number, kind in enumerate(sizes))
            text += f"int use(void) {{ {' '.join(f'take(&kind_{number});' for number in range(len(sizes)))} }}"
            _, symbols = named_object.read(*compiled("game", text))
            found = {symbol.name: symbol.size for symbol in symbols}
            with self.subTest(value):
                self.assertEqual({kind: found[f"kind_{number}"] for number, kind in enumerate(sizes)}, sizes)
                self.assertEqual([s.name for s in symbols if s.offset % s.alignment], [])

    def test_alignment(self):
        kinds = {"char x = 1": 1, "char x": 1, "short x = 1": 2, "short x": 2, "int x = 1": 4, "char x[3]": 4,
                 'char x[3] = "ab"': 4, "double x = 1": 8, "long long x[2] = {1}": 8}  # fmt: skip
        for text, alignment in kinds.items():
            _, symbols = named_object.read(*compiled("game", f"static {text}; int use(void) {{ take(&x); }}"))
            with self.subTest(text):
                self.assertEqual([symbol.alignment for symbol in symbols if symbol.name == "x"], [alignment])

    def test_size_of_every_constant(self):
        letters = "0123456789" * 20
        for text, size in {
            "int x[4] = {5};": 16,
            "struct { int a; short b, c; int d; } x = {1, 2, 3, 4};": 12,
            'struct { int a; char b[8]; int d; } x = {1, "text", 4};': 16,
            "struct { char a; short b; char c; } x = {1, 2, 3};": 6,
            "double x[2] = {1.5};": 16,
            "short x[5] = {1};": 10,
            'char x[] = "\\001\\1777\\n\\t\\"\\\\";': 8,
            f'char *x = "{letters}";': len(letters) + 1,
            'char *x = "";': 1,
        }.items():
            _, symbols = named_object.read(*compiled("game", f"void use(void) {{ {text} take(&x); }}"))
            with self.subTest(text):
                self.assertEqual([symbol.size for symbol in symbols if "$LC" in symbol.name], [size])

    def test_wrong_sizes_are_noticed(self):
        text = "int list[8] = {1}, last[2] = {0, 0x12345678}; int use(int x) { return list[x] + last[x]; }"
        for kind in "static", "const":
            obj, assembly = compiled("game", f"{kind} {text}")
            for old, new in (".space\t28", ".space\t20"), (".space\t28", ".space\t32"), ("word\t305419896", "half\t1"):
                refused = self.assertRaisesRegex(FormatError, "the size of (list|last) is wrong")
                with self.subTest(kind, new=new), refused:
                    named_object.read(obj, assembly.replace(old.encode(), new.encode()))

    def test_static_or_not(self):
        for program, files in self.compiled.items():
            with self.subTest(program):
                _, symbols = named_object.read(*files)
                shared = {s.name for s in symbols if s.section not in (None, ".text") and s.is_global}
                self.assertEqual(shared, {"common", "half", "middle", "kind", "lines"})

    def test_sizes_in_other_files(self):
        for program, files in self.compiled.items():
            _, symbols = named_object.read(*files)
            sizes = {symbol.name: symbol.size for symbol in symbols if symbol.section is None}
            with self.subTest(program):
                self.assertEqual([sizes[name] for name in ("shared", "large", "open", "printf")], [4, 36, 0, 0])

    def test_wrong_names_are_noticed(self):
        for old, new in {
            "lw\t$4,one": "lw\t$4,alone",
            "%hi(table-4)": "%hi(table)",
            "%hi(zeros)": "%hi(table)",
            "table+8": "table+4",
            "lw\t$7,wide+4": "lw\t$7,wide",
        }.items():
            with self.subTest(old):
                obj, assembly = self.compiled["game"]
                self.assertEqual(assembly.count(old.encode()), 1)
                with self.assertRaisesRegex(FormatError, "is used at an unknown place"):
                    named_object.read(obj, assembly.replace(old.encode(), new.encode()))

    def test_names_are_checked_while_compiling(self):
        with mock.patch("named_object.read", side_effect=FormatError), self.assertRaises(FormatError):
            compiled("game", "int number = 1;")

    def test_missing_names_are_noticed(self):
        obj, assembly = self.compiled["game"]
        with self.assertRaisesRegex(FormatError, "a variable without a name is used"):
            named_object.read(obj, assembly.replace(b".word\ttable+8", b".word\t8"))


if __name__ == "__main__":
    unittest.main()
