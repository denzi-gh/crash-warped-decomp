import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import publish_progress
from publish_progress import git

IDENTITY = {f"GIT_{role}_{key}": "test" for role in ("AUTHOR", "COMMITTER") for key in ("NAME", "EMAIL")}
DATE = {"GIT_COMMITTER_DATE": "2027-01-07T12:00:00Z"}
CONFIG = {"GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1"}


CONFIGURE = "open('objdiff.json', 'w').close()\n"
PROJECT = {
    "src/a.c": "int a;\n",
    "configure.py": CONFIGURE,
    "tools/container.py": "import subprocess, sys; sys.exit(subprocess.run([sys.executable, *sys.argv[2:]]).returncode)\n",
    "tools/draw_progress.py": """\
import os, sys
os.remove("objdiff.json")
os.makedirs("objdiff", exist_ok=True)
open(sys.argv[1], "w").write(sys.argv[2])
""",
}
CURRENT = "the README shows the progress of main\n"
OLD = "exit 1: the README shows an old progress, run tools/publish_progress.py"
OTHER = "exit 1: only the progress of main is shown, run git switch --detach origin/main"
draw = publish_progress.draw


def write(file, text):
    path = publish_progress.ROOT / file
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)


def commit(file, text="int b;\n"):
    write(file, text)
    git("add", file)
    git("commit", "--quiet", "-m", f"change {file}")


def merge(*change):
    commit(*change)
    git("push", "--quiet", "origin", "main")


def push_image(*parents):
    image = git(
        "commit-tree", git("mktree", text=""), *parents, "-m", f"show the progress of {git('rev-parse', 'main')}"
    )
    git("push", "--quiet", "origin", f"{image}:refs/heads/progress")
    return image


def run_tool(*arguments):
    output = io.StringIO()
    with mock.patch("sys.argv", ["publish_progress.py", *arguments]), contextlib.redirect_stdout(output):
        try:
            publish_progress.main()
        except SystemExit as stop:
            return f"exit 1: {stop.code}" if isinstance(stop.code, str) else f"exit {stop.code}"
    return output.getvalue()


@unittest.skipUnless(shutil.which("git"), "needs git, the container has none")
class Publish(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temporary = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        cls.addClassCleanup(temporary.cleanup)
        cls.temporary = Path(temporary.name)
        environment = mock.patch.dict(os.environ, IDENTITY | DATE | CONFIG)
        environment.start()
        cls.addClassCleanup(environment.stop)
        start = cls.temporary / "start"
        subprocess.run(["git", "init", "--quiet", "--bare", "--initial-branch=main", start / "server"], check=True)
        subprocess.run(["git", "init", "--quiet", "--initial-branch=main", start / "project"], check=True)
        with mock.patch("publish_progress.ROOT", start / "project"):
            git("remote", "add", "origin", "../server")
            for file, text in PROJECT.items():
                write(file, text)
            git("add", ".")
            merge("README.md")
            push_image()

    def setUp(self):
        folder = self.temporary / self.id().rpartition(".")[2]
        shutil.copytree(self.temporary / "start", folder)
        self.server = folder / "server"
        patch = mock.patch("publish_progress.ROOT", folder / "project")
        patch.start()
        self.addCleanup(patch.stop)

    def shown(self):
        command = ["git", "-C", self.server, "show", "progress:progress.svg"]
        return subprocess.run(command, capture_output=True, text=True).stdout

    def test_every_measured_file_counts(self):
        names = "Containerfile", "config/a", "configure.py", "include/a", "src/a", "toolchain.lock.json", "tools/a"
        for name in names:
            with self.subTest(name):
                commit(name)
                self.assertEqual(publish_progress.differences("HEAD~1", "HEAD"), name)

    def test_other_files_do_not(self):
        merge("docs/a.md")
        self.assertEqual((run_tool("--check"), run_tool(), self.shown()), (CURRENT, CURRENT, ""))

    def test_merge_from_another_computer(self):
        other = self.server.with_name("other")
        shutil.copytree(publish_progress.ROOT, other)
        with mock.patch("publish_progress.ROOT", other):
            merge("src/a.c")
        self.assertEqual(run_tool("--check"), OLD)

    def test_new_image(self):
        before = git("rev-parse", "origin/progress")
        merge("src/a.c")
        self.assertEqual(run_tool(), "")
        self.assertEqual(self.shown(), f"main {git('rev-parse', '--short', 'main')}, 7 January 2027")
        self.assertEqual(run_tool("--check"), CURRENT)
        self.assertEqual(git("ls-tree", "--name-only", "origin/progress"), "progress.svg")
        self.assertEqual(git("rev-parse", "origin/progress~1"), before)

    def test_check_changes_nothing(self):
        merge("src/a.c")
        before = git("ls-remote", "origin")
        self.assertEqual((run_tool("--check"), git("ls-remote", "origin")), (OLD, before))

    def test_only_main_is_shown(self):
        merge("src/a.c")
        for title, change in {
            "changed": lambda: write("src/a.c", "int c;\n"),
            "new file": lambda: write("src/b.c", "int c;\n"),
            "commit": lambda: commit("src/b.c"),
        }.items():
            with self.subTest(title):
                change()
                self.assertEqual((run_tool(), self.shown()), (OTHER, ""))
                self.assertFalse((publish_progress.ROOT / publish_progress.DRAWN).exists())
                git("reset", "--quiet", "--hard", "origin/main")
                git("clean", "--quiet", "--force", "src")

    def test_change_while_drawing(self):
        merge("configure.py", f"{CONFIGURE}open('src/a.c', 'w').write('int c;')\n")
        self.assertEqual((run_tool(), self.shown()), (OTHER, ""))

    def test_other_image_while_drawing(self):
        merge("src/a.c")
        images = []

        def slow(version):
            draw(version)
            images.append(push_image("-p", "origin/progress"))

        with mock.patch("publish_progress.draw", slow):
            self.assertIn("push", run_tool())
        self.assertEqual(git("ls-remote", "origin", "progress").split()[0], images[0])

    def test_branch_with_the_content_of_main(self):
        merge("src/a.c")
        git("switch", "--quiet", "--create", "other")
        commit("docs/a.md")
        self.assertEqual(run_tool(), "")
        self.assertEqual(self.shown(), f"main {git('rev-parse', '--short', 'main')}, 7 January 2027")

    def test_failed_build_is_not_shown(self):
        for file in "configure.py", "tools/draw_progress.py":
            with self.subTest(file):
                merge(file, f"{PROJECT[file]}raise SystemExit(1)\n")
                self.assertIn(f"{file}'", run_tool())
                self.assertEqual(self.shown(), "")
                merge(file, PROJECT[file])


if __name__ == "__main__":
    unittest.main()
