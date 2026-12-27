import json
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

from needs_game import needs_game

ROOT = Path.cwd()
RIGHT = "int D_800609D4 = 1; void func_80032144(void) { D_800609D4 = 12345; }"
WAIT = "echo $$ > started; exec sleep 300"


class Service(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)
        for name in "tools", "config":
            shutil.copytree(ROOT / name, self.folder / name)
        for name in "asm", "orig", "include", "objdiff", "objdiff.json", "build.ninja", "Containerfile":
            if (ROOT / name).exists():
                (self.folder / name).symlink_to(ROOT / name)
        shutil.copy(ROOT / "toolchain.lock.json", self.folder)
        command = [sys.executable, "tools/service.py"]
        pipes = {"stdin": subprocess.PIPE, "stdout": subprocess.PIPE, "stderr": subprocess.DEVNULL}
        self.service = subprocess.Popen(command, cwd=self.folder, text=True, **pipes)
        self.addCleanup(self.end)

    def end(self):
        self.service.stdin.close()
        self.assertEqual(self.service.wait(20), 0)
        self.service.stdout.close()

    def tool(self, name, text):
        (self.folder / f"tools/{name}.py").write_text(text)

    def write(self, text):
        self.service.stdin.write(text)
        self.service.stdin.flush()

    def send(self, line):
        self.write(f"{line}\n")

    def answer(self):
        answer = json.loads(self.service.stdout.readline())
        self.assertNotIsInstance(answer["code"], bool)
        return answer

    def ask(self, *command, **more):
        self.send(json.dumps({"id": 1, "command": command, **more}))
        return self.answer()

    @needs_game
    def test_same_answer_as_without(self):
        for text in RIGHT, RIGHT.replace("12345", "1234"), "int":
            with self.subTest(text):
                source = self.folder / "a.c"
                source.write_text(text)
                alone = subprocess.run([sys.executable, "tools/try_code.py", source], capture_output=True, text=True)
                output = self.ask("try_code.py", "a.c", files={"a.c": text})
                self.assertEqual((output["code"], output["output"]), (alone.returncode, alone.stdout))

    def test_files_are_not_kept(self):
        self.tool("where", "import sys, time; print(sys.argv[1], flush=True); time.sleep(float(sys.argv[2]))")
        place = Path(self.ask("where.py", "kept.c", "0", files={"kept.c": ""})["output"].strip())
        self.assertEqual(place.name, "kept.c")
        self.assertFalse(place.parent.exists())
        before = set(place.parent.parent.iterdir())
        self.ask("where.py", "kept.c", "300", files={"kept.c": ""}, seconds=1)
        self.assertEqual({path for path in place.parent.parent.iterdir() if (path / "kept.c").exists()} - before, set())

    def test_files_stay_in_their_folder(self):
        for name in str(self.folder / "b.c"), "../b.c", "one/b.c":
            with self.subTest(name):
                answer = self.ask("show.py", files={name: "text"})
                self.assertEqual(answer["code"], 1)
                self.assertIn("is not a file name", answer["output"])
        self.assertFalse((self.folder / "b.c").exists())

    def test_changed_tool(self):
        """A module that the service has already loaded."""
        self.tool("show", "import original; print(original.RAM.start)")
        self.assertEqual(self.ask("show.py")["output"], f"{0x80010000}\n")
        text = (self.folder / "tools/original.py").read_text()
        self.tool("original", text.replace("RAM = range(0x80010000,", "RAM = range(0x80010004,"))
        self.assertEqual(self.ask("show.py")["output"], f"{0x80010004}\n")

    def test_changed_split(self):
        for name in "asm", "build.ninja":
            (self.folder / name).unlink(missing_ok=True)
        split = self.folder / "asm/us/main/game/80011F68.s"
        split.parent.mkdir(parents=True)
        self.tool("show", "import original; print(*original.files_by_function())")
        for name in "one", "two":
            with self.subTest(name):
                split.write_text(f"glabel {name}\n")
                (self.folder / "build.ninja").write_text(f"# {name * 2 if name == 'two' else name}")
                self.assertEqual(self.ask("show.py")["output"], f"{name}\n")

    def test_other_programs_need_a_new_container(self):
        self.tool("show", "print(1)")
        self.assertEqual(self.ask("show.py")["output"], "1\n")
        with (self.folder / "toolchain.lock.json").open("a") as lock:
            lock.write("\n")
        message = "RuntimeError: other programs are needed, start the service again"
        self.assertEqual(self.ask("show.py"), {"id": 1, "code": 1, "output": message})

    def test_output_of_other_programs(self):
        """They must not read the next request either."""
        script = "cat; echo 2; echo 3 >&2"
        self.tool("show", f"import subprocess; print(1); subprocess.run(['sh', '-c', {script!r}]); print(4)")
        self.assertEqual(self.ask("show.py"), {"id": 1, "code": 0, "output": "1\n2\n3\n4\n"})

    def test_output_without_characters(self):
        self.tool("show", "import sys; sys.stdout.buffer.write(bytes([255])); sys.exit(True)")
        self.assertEqual(self.ask("show.py"), {"id": 1, "code": 1, "output": "\ufffd"})

    @needs_game
    def test_changed_symbols(self):
        wrong = RIGHT.replace("D_800609D4", "counter")
        before = self.ask("try_code.py", "a.c", files={"a.c": wrong})["output"]
        self.assertIn("counter is not in config/us/symbols.txt", before)
        with (self.folder / "config/us/symbols.txt").open("a") as symbols:
            symbols.write("counter = 0x800609D4;\n")
        self.assertEqual(self.ask("try_code.py", "a.c", files={"a.c": wrong})["output"], "func_80032144: identical\n")

    @needs_game
    def test_mistakes_do_not_end_it(self):
        self.tool("crash", "import os; os._exit(3)")
        self.tool("message", "import sys; sys.exit('a message')")
        for command, code, message in (
            (["missing.py"], 1, "FileNotFoundError"),
            (["crash.py"], 1, "ended without an answer"),
            (["message.py"], 1, "a message"),
            ([], 1, "ValueError"),
        ):
            with self.subTest(command):
                answer = self.ask(*command)
                self.assertEqual(answer["code"], code)
                self.assertIn(message, answer["output"])
        for line in "no json", "[]", "{}":
            with self.subTest(line):
                self.send(line)
                self.assertEqual(self.answer()["code"], 1)
        self.assertEqual(self.ask("try_code.py", "a.c", files={"a.c": RIGHT})["code"], 0)

    def is_running(self, number):
        try:
            return b"sleep" in Path(f"/proc/{number}/cmdline").read_bytes()
        except (FileNotFoundError, ProcessLookupError):
            return False

    def test_wrong_limits(self):
        self.tool("wait", "import time; time.sleep(300)")
        for seconds in 0, -1, "a", None, float("inf"), float("nan"):
            with self.subTest(seconds):
                self.assertRegex(self.ask("wait.py", seconds=seconds)["output"], "^(ValueError|TypeError): ")
        start = time.monotonic()
        self.assertEqual(self.ask("wait.py", seconds=0.000001)["output"], "took too long")
        self.assertEqual(self.ask("wait.py", seconds="0.1")["output"], "took too long")
        self.assertLess(time.monotonic() - start, 40)

    def test_whole_time(self):
        self.tool("wait", "import time; time.sleep(6)")
        self.assertEqual(self.ask("wait.py", seconds=10)["code"], 0)

    def test_slow_tool_is_ended(self):
        self.tool("wait", f"import subprocess; subprocess.run(['sh', '-c', {WAIT!r}])")
        start = time.monotonic()
        self.assertEqual(self.ask("wait.py", seconds=8)["output"], "took too long")
        self.assertLess(time.monotonic() - start, 40)
        number = (self.folder / "started").read_text().strip()
        for _ in range(50):
            if self.is_running(number):
                time.sleep(0.1)
        self.assertFalse(self.is_running(number))

    def test_two_at_once(self):
        self.tool("wait", "from pathlib import Path; import time; Path('started').touch()\n"
                  "while not Path('go').exists(): time.sleep(0.1)")
        self.send(json.dumps({"id": "slow", "command": ["wait.py"]}))
        while not (self.folder / "started").exists():
            time.sleep(0.1)
        self.send(json.dumps({"id": "fast", "command": ["try_code.py", "a.c"], "files": {"a.c": RIGHT}}))
        self.assertEqual(self.answer()["id"], "fast")
        (self.folder / "go").touch()
        self.assertEqual(self.answer(), {"id": "slow", "code": 0, "output": ""})

    def test_request_in_two_pieces(self):
        self.tool("show", "print(1)")
        self.write('{"id": 1, "comm')
        time.sleep(0.5)
        self.write('and": ["show.py"]}\n{"id": 2, "command": ["show.py"]}\n')
        self.assertEqual({self.answer()["id"] for _ in range(2)}, {1, 2})

    def test_last_answer_comes_after_the_end_of_the_input(self):
        self.tool("wait", "import time; time.sleep(1); print(1)")
        self.send(json.dumps({"id": 1, "command": ["wait.py"]}))
        self.service.stdin.close()
        self.assertEqual(self.answer(), {"id": 1, "code": 0, "output": "1\n"})


if __name__ == "__main__":
    unittest.main()
