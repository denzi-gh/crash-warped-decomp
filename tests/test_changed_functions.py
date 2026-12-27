import contextlib
import io
import os
import shutil
import sys
import tarfile
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import changed_functions
import original
from changed_functions import code_in, differences, git
from compile_c import TOOLCHAIN
from test_publish_progress import CONFIG, DATE, IDENTITY

PROJECT = {
    "config/us/symbols.txt": "score = 0x80060B90;\nlocal = 0x80012000;\nseed = 0x80060B98;\n",
    "include/types.h": "typedef struct { short kind; int count; } Item;\n",
    "src/game/a.c": """#include "types.h"
        extern Item D_80060B70[]; extern int score; int first(void); int second(void); int printf(char *text, ...);
        Item items[2]; int wide[2] = {1, 0}; int limits[3] = {1, 2}; int *limit = &limits[1]; int *list[2] = {0, limits};
        static int one(int x) { return printf("one", x); } static int two(int x) { return printf("two", x); }
        int kind(Item *item) { return item->kind; }
        int count(void) { return D_80060B70[1].count; }
        int call(void) { return first() + 1; }
        int local(int x) { return one(x) + 1; }
        int text(void) { return printf("a\\0b"); }
        double number(void) { return 1.5; }
        int points(void) { return score; }
        int next(void) { static int seed = 1; return seed++; } int again(void) { static int seed = 5; return seed++; }
        int jump(int x) {
            switch (x) { case 0: return 7; case 1: return 5; case 2: return 9; case 3: return 4; case 4: return 8; }
            return 0;
        }
    """,
    "src/warpscus.c": """#include "types.h"
        int last(Item *item) { static int seed = 1; return item->count + seed++; }
        int result(void) { return 1; }
    """,
}
A, B, HEADER, SYMBOLS = "src/game/a.c", "src/warpscus.c", "include/types.h", "config/us/symbols.txt"

# file, before, after, what is reported
CHANGES = {
    "nothing": (A, "", "", []),
    "other lines": (A, "Item items", "\n\nItem items", []),
    "a type that nobody uses": (HEADER, "typedef", "typedef struct { int x; } Other;\ntypedef", []),
    "other numbers of strings": (A, "x) { return one(x) + 1", 'x) { return printf("new") + one(x) + 1', ["local"]),
    "another sign": (HEADER, "short kind", "unsigned short kind", ["kind"]),
    "another size": (HEADER, "short kind", "int unused, kind", ["count", "items", "kind", "last"]),
    "another last instruction": (B, "return 1;", "return 2;", ["result"]),
    "another member": (A, "[1].count", "[1].kind", ["count"]),
    "another name for a member": (A, "int count(void) { return D_80060B70[1].count",
                                  "extern int D_80060B7C[]; int count(void) { return D_80060B7C[0]", []),
    "another index": (A, "D_80060B70[1]", "D_80060B70[2]", ["count"]),
    "another function": (A, "return first()", "return second()", ["call"]),
    "another static function": (A, "return one(x)", "return two(x)", ["local"]),
    "another string": (A, r"a\0b", r"a\0c", ["text"]),
    "another constant": (A, "1.5", "2.5", ["number"]),
    "another table": (A, "case 0: return 7; case 1: return 5", "case 1: return 7; case 0: return 5", ["jump"]),
    "another value": (A, "limits[3] = {1, 2}", "limits[3] = {1, 3}", ["limits"]),
    "another place of a pointer": (A, "{0, limits}", "{limits, 0}", ["list"]),
    "another section": (A, "int limits", "const int limits", ["limits"]),
    "another alignment": (A, "int wide[2] = {1, 0}", "long long wide = 1", ["wide"]),
    "another pointer": (A, "&limits[1]", "&limits[0]", ["limit"]),
    "another static value": (A, "seed = 1", "seed = 2", ["seed"]),
    "another address of a name": (SYMBOLS, "80060B90", "80060B94", ["points"]),
}  # fmt: skip


@unittest.skipUnless(TOOLCHAIN.exists(), "needs the container")
class Changes(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.addClassCleanup(original.named_addresses.cache_clear)
        cls.before = cls.code(PROJECT)

    @staticmethod
    def code(project):
        with tempfile.TemporaryDirectory() as folder:
            for name, text in project.items():
                Path(folder, name).parent.mkdir(parents=True, exist_ok=True)
                Path(folder, name).write_text(text)
            return code_in(folder)

    def changes(self, *replaced):
        project = dict(PROJECT)
        for file, old, new in replaced:
            self.assertIn(old, project[file])
            project[file] = project[file].replace(old, new)
        return sorted(differences(self.before, self.code(project)))

    def test_changes(self):
        for title, (*change, expected) in CHANGES.items():
            with self.subTest(title):
                lines = [f"{B if name in ('last', 'result') else A}: {name}: changed" for name in expected]
                self.assertEqual(self.changes(change), lines)

    def test_new_name_for_the_same_address(self):
        for name in "score", "local":
            with self.subTest(name):
                self.assertEqual(self.changes((A, name, "new_name"), (SYMBOLS, name, "new_name")), [])
        named = SYMBOLS, "score", "table = 0x80060B70;\nscore"
        self.assertEqual(self.changes((A, "D_80060B70", "table"), named), [])

    def test_new_and_removed(self):
        changes = self.changes(
            (A, "call(", "call_first("), (A, "{ return D_8", "{ static int calls = 1; return calls++ + D_8")
        )
        expected = "call: removed", "call_first: new", "calls: new", "count: changed"
        self.assertEqual(changes, [f"{A}: {line}" for line in expected])

    def test_two_files_with_the_same_static_name(self):
        self.assertEqual(self.changes((B, "seed = 1", "seed = 2")), [f"{B}: seed: changed"])

    def test_archive(self):
        changes = "src/a.c: a: removed\nsrc/a.c: b: new\n2 of 2"
        for text, code, expected in ("int a;", False, "0 of 1"), ("int b;", True, changes):
            with self.subTest(text), tempfile.TemporaryDirectory() as folder, contextlib.chdir(folder):
                for name in "src", "config/us":
                    Path(name).mkdir(parents=True)
                Path(original.SYMBOLS).write_text("")
                Path("src/a.c").write_text("int a;")
                archive = io.BytesIO()
                with tarfile.open(fileobj=archive, mode="w") as files:
                    files.add("src"), files.add(original.SYMBOLS)
                archive.seek(0)
                Path("src/a.c").write_text(text)
                with contextlib.redirect_stdout(io.StringIO()) as output:
                    self.assertEqual(changed_functions.compare_with(archive), code)
                self.assertEqual(output.getvalue(), f"{expected} functions and variables differ\n")


CONTAINER = """import sys, tarfile
with tarfile.open(fileobj=sys.stdin.buffer, mode="r|") as files, open("received", "w") as received:
    print(*sys.argv[1:], file=received)
    for file in files:
        if file.isfile():
            print(file.name, files.extractfile(file).read().decode(), file=received)
sys.exit(3)
"""
COMMAND = "python tools/changed_functions.py -"
NAMES = f"{SYMBOLS} score"


@unittest.skipUnless(shutil.which("git"), "needs git, the container has none")
class Commits(unittest.TestCase):
    def commit(self, text):
        Path(self.folder, "src/a.c").write_text(text)
        git("add", ".")
        git("commit", "--quiet", "-m", text)

    def sent(self, *arguments):
        """What the container gets."""
        with mock.patch("sys.argv", ["changed_functions.py", *arguments]), self.assertRaises(SystemExit) as stop:
            changed_functions.main()
        self.assertEqual(stop.exception.code, 3)
        return Path(self.folder, "received").read_text().splitlines()

    def test_versions(self):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as self.folder:
            environment = mock.patch.dict(os.environ, IDENTITY | DATE | CONFIG)
            with environment, mock.patch("changed_functions.ROOT", Path(self.folder)):
                git("init", "--quiet", "--initial-branch=main")
                for name, text in {"include/a.h": "", SYMBOLS: "score", "tools/container.py": CONTAINER}.items():
                    Path(self.folder, name).parent.mkdir(parents=True, exist_ok=True)
                    Path(self.folder, name).write_text(text)
                Path(self.folder, "src").mkdir()
                self.commit("start")
                git("switch", "--quiet", "--create", "branch")
                self.commit("mine")
                git("switch", "--quiet", "main")
                self.commit("other")
                git("update-ref", "refs/remotes/origin/main", "main")
                git("switch", "--quiet", "branch")
                Path(self.folder, "src/a.c").write_text("not committed")
                self.assertEqual(self.sent(), [COMMAND, NAMES, "include/a.h ", "src/a.c start"])
                self.assertEqual(self.sent("HEAD"), [COMMAND, NAMES, "include/a.h ", "src/a.c mine"])


if __name__ == "__main__":
    unittest.main()
