import contextlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import progress
import publish_progress
import pull_request
from measure_data import Data
from progress import Function
from publish_progress import git

IDENTITY = {f"GIT_{role}_{key}": "test" for role in ("AUTHOR", "COMMITTER") for key in ("NAME", "EMAIL")}
CONFIG = {"GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1"}
GITHUB = {"GITHUB_REPOSITORY": "owner/game", "GITHUB_RUN_ID": "5"}
# Percent is number of lines
PROJECT = {
    "src/a.c": "int a;\n",
    "include/a.h": "",
    "include/macro.inc": "",
    "config/us/explained.txt": "",
    "config/us/matching.txt": "",
    "config/us/symbols.txt": "",
    "config/us/game.yaml": "",
    "configure.py": "",
    "Containerfile": "",
    "toolchain.lock.json": "",
    ".gitignore": "/orig/\n/build/\n",
    "tools/container.py": """\
import json, os, sys
print("lui $v0, 0x8003", flush=True)
print("lw $v0, 4($v0)", file=sys.stderr, flush=True)
os.makedirs("objdiff")
code = open("src/a.c").read()
state = "matching" if open("config/us/matching.txt").read() else "partial"
percent = {"matching": 100, "open": 0}.get(state, len(code.splitlines()))
item = {"name": "a", "category": "game", "size": 4, "percent": percent, "state": state, "address": 1}
if code.startswith("{"):
    item |= json.loads(code)
json.dump([item], open("objdiff/functions.json", "w"))
if os.path.exists("src/data.c"):
    data = json.loads(open("src/data.c").read())
    json.dump(data if isinstance(data, list) else [data], open("objdiff/data.json", "w"))
sys.exit("stop" in code)
""",
}


def write(file, text):
    path = publish_progress.ROOT / file
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(text.encode())


def commit(files, start="main"):
    git("switch", "--quiet", "--detach", start)
    for file, text in files.items():
        write(file, text)
    git("add", "--all")
    git("commit", "--quiet", "-m", "change")
    return git("rev-parse", "HEAD")


def data(*states, size=10):
    first = 0x80010000
    return [Data("game", size, state, first + size * number) for number, state in enumerate(states)]


def functions(*states, size=10):
    return [Function(f"f{i}", "game", size, 100 * (state == "matching"), state, i) for i, state in enumerate(states)]


@unittest.skipUnless(shutil.which("git"), "needs git")
class Project(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temporary = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        cls.addClassCleanup(temporary.cleanup)
        cls.temporary = Path(temporary.name)
        environment = mock.patch.dict(os.environ, IDENTITY | CONFIG | GITHUB)
        environment.start()
        cls.addClassCleanup(environment.stop)
        start = cls.temporary / "start"
        subprocess.run(["git", "init", "--quiet", "--bare", "--initial-branch=main", start / "server"], check=True)
        subprocess.run(["git", "init", "--quiet", "--initial-branch=main", start / "project"], check=True)
        with mock.patch("publish_progress.ROOT", start / "project"):
            git("remote", "add", "origin", "../server")
            for file, text in PROJECT.items():
                write(file, text)
            write("orig/us/GAME", "")
            git("add", "--all")
            git("commit", "--quiet", "-m", "start")

    def setUp(self):
        folder = self.temporary / self.id().rpartition(".")[2]
        shutil.copytree(self.temporary / "start", folder)
        self.server = folder / "server"
        for name in "publish_progress", "pull_request":
            self.patch(mock.patch(f"{name}.ROOT", folder / "project"))
        self.patch(mock.patch("pull_request.FOLDER", folder / "project/build/pull_request"))

    def patch(self, patch):
        self.addCleanup(patch.stop)
        return patch.start()


class Measure(Project):
    def measured(self, files, is_fork):
        result = pull_request.measure("main", commit(files), is_fork)
        return [(f["percent"], f["state"]) for name in ("before", "after") for f in result[name]]

    def problem(self, head, is_fork=True):
        problem = pull_request.measure("main", head, is_fork)["problem"]
        self.assertIn(problem, pull_request.PROBLEMS)
        return problem

    def test_change_of_c_and_lists(self):
        files = {"src/a.c": "int a;\nint b;\n", "config/us/matching.txt": "a\n"}
        for is_fork in False, True:
            with self.subTest(is_fork=is_fork):
                self.assertEqual(self.measured(files, is_fork), [(1, "partial"), (100, "matching")])

    def test_only_own_tools_run(self):
        tools = PROJECT["tools/container.py"].replace('"partial"', '"open"')
        for file in "tools/container.py", "tools/progress.py", "configure.py", "config/us/game.yaml":
            commit({file: tools})
            self.assertEqual(self.measured({file: tools}, True), [(1, "partial")] * 2)
            self.assertEqual((pull_request.FOLDER / "after" / file).exists(), file in PROJECT)
        self.assertEqual(self.measured({"tools/container.py": tools}, False), [(1, "partial"), (0, "open")])

    def test_other_changes_of_a_fork(self):
        build = "tools/container.py", "configure.py", "config/us/game.yaml", "Containerfile", "toolchain.lock.json"
        build += "include/macro.inc", "src/.gitattributes", "src/b c.c", "src/\u00e4.c"
        for file in "src/b.c", "docs/a.md", *build:
            changed = PROJECT.get(file, "") + "\n"
            with self.subTest(file):
                head = commit({file: changed})
                self.assertEqual(pull_request.measure("main", head, True)["incomplete"], file in build)
                path = pull_request.FOLDER / "after" / file
                self.assertEqual(path.exists() and path.read_text() == changed, file == "src/b.c")
        self.assertFalse(pull_request.measure("main", head, False)["incomplete"])
        self.assertEqual(path.read_text(), changed)

    def test_name_in_another_encoding(self):
        blob = git("hash-object", "-w", "--stdin", text="")
        command = ["git", "-C", publish_progress.ROOT, "mktree"]
        entry = f"100644 blob {blob}\t\u00e4.c\n".encode("latin-1")
        tree = subprocess.run(command, input=entry, stdout=subprocess.PIPE)
        git("read-tree", "--prefix=src/other", tree.stdout.decode().strip())
        head = git("commit-tree", git("write-tree"), "-p", "main", "-m", "name")
        self.assertTrue(pull_request.measure("main", head, True)["incomplete"])

    def test_problem_with_other_changes_of_a_fork(self):
        for files, problem in ({"src/a.c": "stop"}, "build"), ({"config/us/matching.txt": "a b"}, "lists"):
            result = pull_request.measure("main", commit(files | {"configure.py": "#"}), True)
            self.assertEqual(result, {"incomplete": True, "problem": problem})

    def test_every_list_is_taken(self):
        for name, line in ("explained", "a: b"), ("matching", "a"), ("symbols", "// a"):
            pull_request.measure("main", commit({f"config/us/{name}.txt": line}), True)
            self.assertEqual((pull_request.FOLDER / f"after/config/us/{name}.txt").read_text(), line)

    def test_attributes_hide_nothing(self):
        self.measured({"src/b.c": "int b;\n", ".gitattributes": "src/b.c export-ignore\n"}, True)
        self.assertTrue((pull_request.FOLDER / "after/src/b.c").exists())

    def test_removed_files_are_gone(self):
        git("rm", "--quiet", "include/a.h")
        write("include/b.h", "")
        git("add", "--all")
        head = git("commit-tree", git("write-tree"), "-p", "main", "-m", "rename")
        for is_fork in False, True:
            pull_request.measure("main", head, is_fork)
            names = sorted(path.name for path in (pull_request.FOLDER / "after/include").iterdir())
            self.assertEqual(names, ["b.h", "macro.inc"])

    def test_links(self):
        blob = git("hash-object", "-w", "--stdin", text="../orig/us/GAME")
        for mode, target in ("120000", blob), ("160000", git("rev-parse", "main")):
            git("update-index", "--add", "--cacheinfo", f"{mode},{target},src/b.c")
            head = git("commit-tree", git("write-tree"), "-p", "main", "-m", "link")
            self.assertEqual(self.problem(head), "files")

    def test_only_the_files_of_the_game_are_copied(self):
        write("orig/us/.git/config", "")
        self.measured({"src/b.c": ""}, True)
        names = [path.name for path in (pull_request.FOLDER / "after/orig/us").iterdir()]
        self.assertEqual(names, ["GAME"])

    def test_link_instead_of_the_result(self):
        files = {name: text.encode() for name, text in PROJECT.items()}
        files["src/data.c"] = json.dumps(vars(data("open")[0])).encode()
        pull_request.progress_of(self.server.parent / "a", files)
        for name in "functions.json", "data.json":

            def resolved(path, link=name):
                return path.with_name("other") if path.name == link else path

            with mock.patch("pathlib.Path.resolve", resolved), self.assertRaisesRegex(ValueError, f"{name} is a link"):
                pull_request.progress_of(self.server.parent / f"b{name}", files)

    def test_lists_with_other_lines(self):
        for file, line, is_right in (
            ("symbols", "// LIBC", True),
            ("symbols", "b = 0x80010000; // type:func", True),
            ("symbols", "b; .macro lw = 0x80010000;", False),
            ("symbols", "b = 0x80010000; // visibility:macro", False),
            ("symbols", "b = 0x80010000; // type:func\x0b.macro lw", False),
            ("symbols", "b = 0x80010000;\x0b// visibility:macro", False),
            ("symbols", 'b = 0x80010000; // visibility:include\t"evil.h"', False),
            ("symbols", "// LIBC\rb = 0x80010000; // visibility:macro", False),
            ("symbols", "// LIBC\x85b = 0x80010000;", False),
            ("symbols", "b = 0x80010000;\nc = 0x80010000; // ignore:True", False),
            ("symbols", "a" * 100 + " = 0x80010000;", False),
            ("matching", "# note", True),
            ("matching", "b\nc; .macro lw", False),
        ):
            with self.subTest(line):
                head = commit({f"config/us/{file}.txt": line + "\n"})
                if is_right:
                    self.assertNotIn("problem", pull_request.measure("main", head, True))
                else:
                    self.assertEqual(self.problem(head), "lists")

    def test_result_with_other_content(self):
        others = {"config/us/symbols.txt": "// lw_v0\nlw_v0 = 0x80010000;\n"}
        states = {"state": "open"}, {"state": "assembly"}, {"state": "matching"}
        for change in *states, {"name": "lw_v0"}, {"name": "a" * 100}, {"percent": 101}, {"size": "4"}, {"lw_v0": 1}:
            with self.subTest(change), self.assertRaisesRegex(ValueError, "^unknown (name|field|function)$"):
                self.measured(others | {"src/a.c": json.dumps(change)}, True)
        for change in {"size": 8}, {"category": "psyq"}, {"address": 2, "name": "func_00000002"}:
            self.assertEqual(self.problem(commit({"src/a.c": json.dumps(change)})), "functions")
        symbols = {"config/us/symbols.txt": "b = 0x00000001;\n"}
        self.measured(symbols | {"src/a.c": json.dumps({"name": "b"})}, True)
        self.measured({"src/a.c": json.dumps({"name": "func_00000001"})}, True)

    def test_data(self):
        item = vars(data("matching")[0])
        git("branch", "--force", "main", commit({"src/data.c": json.dumps(item | {"state": "open"})}))
        head = commit({"src/data.c": json.dumps(item)})
        for is_fork in False, True:
            result = pull_request.measure("main", head, is_fork)
            self.assertEqual([result[name][0]["state"] for name in ("data_before", "data")], ["open", "matching"])

    def test_other_data_from_a_fork(self):
        first, second = map(vars, data("open", "open"))
        git("branch", "--force", "main", commit({"src/data.c": json.dumps([first, second])}))
        for name, *after in (
            ("moved", first, second | {"address": 0x80020000}),
            ("longer", first, second | {"size": 11}),
            ("missing", first),
            ("more", first, second, second | {"address": 0x80020000}),
            ("other part", first, second | {"category": "warpscus"}),
        ):
            head = commit({"src/data.c": json.dumps(after)})
            with self.subTest(name):
                self.assertNotIn("problem", pull_request.measure("main", head, False))
                self.assertEqual(self.problem(head), "data")
        joined = commit({"src/data.c": json.dumps([first | {"size": 20}])})
        self.assertNotIn("problem", pull_request.measure("main", joined, True))

    def test_base_without_data(self):
        item = vars(data("matching")[0])
        result = pull_request.measure("main", commit({"src/data.c": json.dumps(item)}), False)
        self.assertEqual((result["data_before"], result["data"]), ([], [item]))

    def test_rounded_down(self):
        files = {"src/a.c": json.dumps({"percent": 99.999})}
        self.assertEqual(self.measured(files, True)[1], (99.99, "partial"))
        git("branch", "--force", "main", "HEAD")
        self.assertEqual(self.measured({"docs/a.md": ""}, True), [(99.99, "partial")] * 2)

    def test_output_stays_hidden(self):
        with tempfile.TemporaryFile() as log:
            streams = {stream: os.dup(stream) for stream in (1, 2)}
            for stream in streams:
                os.dup2(log.fileno(), stream)
            try:
                self.measured({"src/b.c": ""}, True)
            finally:
                for stream, saved in streams.items():
                    os.dup2(saved, stream)
                    os.close(saved)
            log.seek(0)
            self.assertNotIn(b"$v0", log.read())

    def test_build_that_stops(self):
        self.assertEqual(self.problem(commit({"src/a.c": "stop"})), "build")
        git("branch", "--force", "main", "HEAD")
        with self.assertRaisesRegex(SystemExit, "without the pull request too"):
            self.measured({"src/a.c": "int a;"}, True)

    def test_missing_list(self):
        git("switch", "--quiet", "--detach", "main")
        git("rm", "--quiet", "config/us/matching.txt")
        git("commit", "--quiet", "-m", "remove")
        self.assertEqual(self.problem(git("rev-parse", "HEAD")), "build")

    def test_after_the_merge(self):
        head = commit({"src/b.c": "", "include/b.h": ""})
        git("branch", "--force", "main", commit({"config/us/matching.txt": "a\n"}))
        result = pull_request.measure("main", head, True)
        self.assertEqual([result[name][0]["state"] for name in ("before", "after")], ["matching"] * 2)

    def test_conflict(self):
        head = commit({"src/a.c": "int b;\n"})
        git("branch", "--force", "main", commit({"src/a.c": "int c;\n"}))
        self.assertEqual(self.problem(head), "conflict")
        with self.assertRaises(subprocess.CalledProcessError):
            pull_request.measure("main", "unknown", True)

    def test_lists_of_the_project(self):
        lists = {name: Path(name).read_bytes().replace(b"\r\n", b"\n") for name in pull_request.LINES}
        self.assertGreater(min(map(len, lists.values())), 100)
        pull_request.stop_unless_plain(lists)


class Run(Project):
    """Both steps like in the workflow."""

    def run_step(self, step, owner="someone", newest=None):
        self.patch(mock.patch("sys.argv", ["pull_request.py", step, str(self.server.parent / "result.json")]))
        head = {"sha": newest or self.head, "repo": owner and {"full_name": f"{owner}/game"}}
        pull = {"number": 7, "head": head, "base": {"ref": "main"}}
        self.calls = []

        def api(path, *options, **fields):
            self.calls.append((path, fields))
            return json.dumps([pull]) if path == "pulls" else "11"

        with mock.patch("pull_request.api", api):
            pull_request.main()
        return [call for call in self.calls if call[1]]

    def setUp(self):
        super().setUp()
        tools = PROJECT["tools/container.py"].replace('"partial"', '"open"')
        self.head = commit({"tools/container.py": tools, "src/a.c": "int a;\nint b;\n"})
        git("push", "--quiet", "origin", "main", f"{self.head}:refs/pull/7/head")
        event = {"head_repository": {"owner": {"login": "someone"}}, "head_branch": "fix", "head_sha": self.head}
        file = self.server.parent / "event.json"
        file.write_text(json.dumps({"workflow_run": event}))
        self.patch(mock.patch.dict(os.environ, {"GITHUB_EVENT_PATH": str(file)}))

    def test_tools_of_a_fork_never_run(self):
        for owner, state, incomplete in ("someone", "partial", True), (None, "partial", True), ("owner", "open", False):
            self.run_step("measure", owner)
            result = json.loads((self.server.parent / "result.json").read_text())
            self.assertEqual((result["after"][0]["state"], result["incomplete"]), (state, incomplete))
            commits = self.head, git("rev-parse", "main")
            self.assertEqual((result["number"], result["head"], result["base"]), (7, *commits))

    def test_newest_base(self):
        newest = commit({"docs/a.md": ""})
        git("push", "--quiet", self.server, f"{newest}:main")
        self.assertNotEqual(git("rev-parse", "origin/main"), newest)
        self.run_step("measure")
        self.assertEqual(json.loads((self.server.parent / "result.json").read_text())["base"], newest)

    def test_problem(self):
        git("push", "--quiet", "--force", "origin", f"{commit({'src/a.c': 'int c;'})}:main")
        self.run_step("measure")
        self.assertIn("conflicts", self.run_step("comment")[0][1]["body"])

    def test_measurement_that_stopped(self):
        comment, status = self.run_step("comment")
        self.assertIn("The measurement stopped", comment[1]["body"])
        self.assertEqual((status[0], status[1]["state"]), (f"statuses/{self.head}", "failure"))

    def test_newer_commit(self):
        for step in "measure", "comment":
            self.assertEqual(self.run_step(step, newest="1"), [])
        self.assertFalse((self.server.parent / "result.json").exists())


class Comment(Project):
    def setUp(self):
        super().setUp()
        self.calls, self.comments = [], ""
        self.api = self.patch(mock.patch("pull_request.api", side_effect=self.answer))

    def answer(self, path, *options, **fields):
        self.calls.append((path, *options[1:2], fields))
        return self.comments if "comments?" in path else ""

    def comment(self, **result):
        self.calls.clear()
        pull_request.comment({"number": 7, "head": "1234567890", "base": "0987654321"} | result)
        return self.calls[1:]

    def measured(self, before, after, data_before=(), data=()):
        lists = {"before": before, "after": after, "data_before": data_before, "data": data}
        return {name: [vars(item) for item in items] for name, items in lists.items()}

    def test_image_and_text(self):
        self.comment(**self.measured(functions("open"), functions("matching")))
        result = self.measured(functions("open", "open"), functions("matching", "open"))
        (path, method, fields), status = self.comment(**result)
        command = ["git", "-C", self.server, "rev-parse", "refs/progress/7"]
        image = subprocess.run(command, capture_output=True, text=True)
        address = f"https://github.com/owner/game/raw/{image.stdout.strip()}/progress.svg"
        self.assertEqual((path, method), ("issues/7/comments", "POST"))
        self.assertIn(f"### Progress: 0.00% → 50.00%\n\n![0.00% → 50.00%]({address})", fields["body"])
        self.assertIn("| `f0` | open | matching |\n\n</details>", fields["body"])
        self.assertTrue(fields["body"].startswith(pull_request.MARK))
        log = "https://github.com/owner/game/actions/runs/5"
        expected = {"state": "success", "context": "build", "description": "0.00% → 50.00%", "target_url": log}
        self.assertEqual((status[0], status[-1]), ("statuses/1234567890", expected))
        drawn = subprocess.run(["git", "-C", self.server, "show", "refs/progress/7:progress.svg"], capture_output=True)
        self.assertIn(b"pull request 7, 1234567 compared with 0987654<", drawn.stdout)
        self.assertIn(b">+50.00%<", drawn.stdout)

    def test_data_in_image_and_text(self):
        same = functions("open"), functions("open")
        (_, _, fields), _ = self.comment(**self.measured(*same, data("open", "open"), data("matching", "open")))
        self.assertIn("\n\nData: 0.00% → 50.00%\n\nNo function changes.", fields["body"])
        drawn = subprocess.run(["git", "-C", self.server, "show", "refs/progress/7:progress.svg"], capture_output=True)
        self.assertIn(b">data in bytes<", drawn.stdout)
        self.assertIn(b">+50.00%<", drawn.stdout)

    def test_same_comment_again(self):
        self.comments = "11\n12\n"
        for result in self.measured(functions("open"), functions("open")), {"problem": "build"}:
            self.assertEqual(self.comment(**result)[0][:2], ("issues/comments/11", "PATCH"))
        self.comment(**self.measured(functions("open"), functions("matching")))
        *_, pages, _, chosen = self.api.call_args_list[-3].args
        self.assertEqual(pages, "--paginate")
        self.assertIn(f'.user.login == "{pull_request.BOT}"', chosen)
        self.assertIn(f'startswith("{pull_request.MARK}")', chosen)

    def test_problems(self):
        for problem in pull_request.PROBLEMS:
            text, status = self.comment(problem=problem)
            self.assertNotIn("![", text[-1]["body"])
            self.assertEqual(status[-1]["state"], "failure")

    def test_changes_that_are_not_measured(self):
        text, status = self.comment(incomplete=True, **self.measured(functions("open"), functions("matching")))
        self.assertIn(pull_request.INCOMPLETE, text[-1]["body"])
        self.assertEqual(status[-1]["state"], "failure")

    def test_names_that_are_text(self):
        names = {"name": "a` @someone"}, {"name": ""}
        for change in *names, {"state": "<b>"}, {"category": "x"}, {"size": "1"}, {"more": 1}:
            result = self.measured(functions("open"), functions("matching"))
            result["after"][0] |= change
            with self.subTest(change), self.assertRaises((TypeError, ValueError)):
                self.comment(**result)
            self.assertEqual(self.calls, [])

    def test_data_that_is_text(self):
        changes = {"state": "<b>"}, {"state": "partial"}, {"category": "x"}, {"size": "1"}, {"size": 0}
        changes += {"size": True}, {"size": 1.0}, {"size": 1 << 40}, {"address": 0}, {"address": "1"}
        for change in *changes, {"address": 0x80010000 + 0.0}, {"more": 1}:
            result = self.measured(functions("open"), functions("open"), data("open"), data("open"))
            result["data"][0] |= change
            with self.subTest(change), self.assertRaises((TypeError, ValueError)):
                self.comment(**result)
            self.assertEqual(self.calls, [])


class Text(unittest.TestCase):
    def table(self, before, after):
        return pull_request.table(functions(*before), functions(*after))

    def test_only_changes(self):
        self.assertEqual(self.table(["open", "matching"], ["open", "matching"]), ["No function changes."])
        rows = self.table(["open", "open", "matching"], ["partial", "matching", "open"])
        expected = ["| `f2` | matching | open |", "| `f1` | open | matching |", "| `f0` | open | partial, 0.00% |"]
        self.assertEqual((rows[0], rows[4:7]), ("<details><summary>3 functions changed</summary>", expected))

    def test_changed_percentage(self):
        before, after = ([Function("a", "game", 10, percent, "partial", 0)] for percent in (50, 60.5))
        self.assertIn("| `a` | partial, 50.00% | partial, 60.50% |", pull_request.table(before, after))

    def test_new_name(self):
        before, after = functions("open"), [Function("name", "game", 10, 0, "matching", 0)]
        self.assertIn("| `name` | open | matching |", pull_request.table(before, after))

    def test_functions_that_leave_the_numbers(self):
        self.assertIn("| `f0` | matching | assembly |", self.table(["matching"], ["assembly"]))
        self.assertIn("| `f1` | matching | - |", self.table(["open", "matching"], ["open"]))
        self.assertIn("| `f1` | - | open |", self.table(["open"], ["open", "open"]))
        library = [Function("f0", "psyq", 10, 0, "open", 0)]
        self.assertIn("| `f0` | open | library |", pull_request.table(functions("open"), library))

    def test_libraries_do_not_count(self):
        library = [Function("l", "psyq", 1000, 0, "open", 9)]
        title, _ = pull_request.text_of(functions("open") + library, functions("matching") + library, "")
        self.assertEqual(title, "0.00% → 100.00%")

    def test_lost_functions(self):
        for after, number in (("open", "matching"), "1 function matched"), (("open", "partial"), "2 functions matched"):
            text = pull_request.text_of(functions("matching", "matching"), functions(*after), "")[1]
            self.assertIn(f"> [!WARNING]\n> {number} before.", text)
        self.assertNotIn("WARNING", pull_request.text_of(functions("open"), functions("matching"), "")[1])

    def data_text(self, before, after):
        return pull_request.text_of([], [], "", data(*before), data(*after))[1]

    def test_data(self):
        self.assertIn("Data: 50.00% → 100.00%\n", self.data_text(["open", "matching"], ["matching", "matching"]))
        for before, after in ((["open"], ["open"]), ([], ["matching"]), (["matching"], [])):
            self.assertNotIn("ata", self.data_text(before, after))
        library = [Data("psyq", 1000, "open", 0x80020000)]
        text = pull_request.text_of([], [], "", data("open") + library, data("matching") + library)[1]
        self.assertIn("Data: 0.00% → 100.00%", text)

    def test_parts_of_data(self):
        for category in "game", "warpscus", "assembly", "psyq":
            item = Data(category, 10, "open", 0x80010000)
            self.assertEqual(pull_request.read_data([vars(item)]), [item])

    def test_places_of_data(self):
        start, stop = 0x80010000, 0x80072278
        for is_right, *places in (
            (True, (start, 10), (start + 10, 10), (stop - 10, 10)),
            (False, (start, 11), (start + 10, 10)),
            (False, (start, 10), (start, 10)),
            (False, (start + 10, 10), (start, 10)),
            (False, (start - 1, 10)),
            (False, (stop - 9, 10)),
        ):
            items = [vars(Data("game", size, "open", address)) for address, size in places]
            expected = contextlib.nullcontext() if is_right else self.assertRaisesRegex(ValueError, "unknown data")
            with self.subTest(places), expected:
                pull_request.read_data(items)

    def test_lost_data(self):
        text = self.data_text(["matching", "open"], ["open", "matching"])
        self.assertIn("> [!WARNING]\n> 10 bytes of data matched before.", text)
        self.assertNotIn("Data: ", text)
        self.assertNotIn("WARNING", self.data_text(["open"], ["matching"]))


class PullRequest(unittest.TestCase):
    def test_newest_commit(self):
        run = {"head_repository": {"owner": {"login": "someone"}}, "head_branch": "fix", "head_sha": "2"}
        pulls = [{"number": 1, "head": {"sha": "1"}}, {"number": 2, "head": {"sha": "2"}}]
        with mock.patch("pull_request.api", return_value=json.dumps(pulls)) as api:
            self.assertEqual(pull_request.checked_pull_request(run)["number"], 2)
            self.assertIsNone(pull_request.checked_pull_request(run | {"head_sha": "3"}))
        self.assertLessEqual({"head=someone:fix", "state=open"}, set(api.call_args.args))


class Workflow(unittest.TestCase):
    def test_rights_and_failures(self):
        parts = Path(".github/workflows/progress.yml").read_text().split("\n\n  ")
        measure, comment = (next(part for part in parts if part.startswith(name)) for name in ("measure:", "comment:"))
        self.assertNotIn("write", measure)
        self.assertNotIn("GAME_KEY", comment)
        self.assertIn("if: always() && needs.measure.result != 'skipped'", comment)
        self.assertIn("event == 'pull_request' && github.event.workflow_run.conclusion == 'success'", measure)
        self.assertRegex(comment, r"- if: failure\(\)\n +run: >-\n +gh api .*state=error")
        self.assertEqual(measure.count("persist-credentials: false"), measure.count("GAME_KEY"))


class Saved(unittest.TestCase):
    def test_file_of_progress(self):
        with tempfile.TemporaryDirectory() as folder:
            file = Path(folder, "functions.json")
            measured = functions("open", "matching"), data("open", "matching"), {"game": "Game code"}
            with mock.patch("progress.measure", return_value=measured), mock.patch("builtins.print"):
                with mock.patch("sys.argv", ["progress.py", "--save", str(file)]):
                    progress.main()
            self.assertEqual(pull_request.read_functions(json.loads(file.read_text())), measured[0])
            self.assertEqual(pull_request.read_data(json.loads(file.with_name("data.json").read_text())), measured[1])


if __name__ == "__main__":
    unittest.main()
