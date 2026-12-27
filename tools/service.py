#!/usr/bin/env python3
"""Run tools in a container that stays open."""
import contextlib
import importlib
import json
import multiprocessing
import os
import runpy
import shutil
import signal
import sys
import tempfile
import time
import traceback
from multiprocessing.connection import wait
from pathlib import Path

import setup

TOOLS = Path(__file__).parent
WATCHED = "tools/*.py", "config/us/*", "build.ninja"  # written after the split
SECONDS, MOST_SECONDS = 60, 3600


def load():
    """Everything that a tool would read again."""
    for name in [path.stem for path in TOOLS.glob("*.py")]:
        sys.modules.pop(name, None)
    try:
        importlib.import_module("try_code")
        original = importlib.import_module("original")
        for path in set(original.files_by_function().values()):
            original.functions_of(path)
        original.labels()
        importlib.import_module("check_variables").all_accesses()
    except Exception:  # the tool itself reports it
        traceback.print_exc()


def state():
    files = [path for pattern in WATCHED for path in Path().glob(pattern)]
    return {path: (path.stat().st_mtime_ns, path.stat().st_size) for path in files}


def write(folder, files):
    """Paths by name."""
    paths = {name: Path(folder, name) for name in files}
    for name, path in paths.items():
        if path.name != name:
            raise ValueError(f"{name} is not a file name")
        path.write_text(files[name])
    return paths


def run(request, folder, answer):
    os.setpgid(0, 0)
    with tempfile.TemporaryFile() as output, open(os.devnull) as nothing:
        os.dup2(nothing.fileno(), 0)
        for stream in sys.stdout, sys.stderr:  # also for other programs
            os.dup2(output.fileno(), stream.fileno())
            stream.reconfigure(line_buffering=True)
        code = 0
        try:
            files = write(folder, request.get("files", {}))
            tool, *arguments = request["command"]
            sys.argv = [tool, *(str(files.get(argument, argument)) for argument in arguments)]
            runpy.run_path(str(TOOLS / tool), run_name="__main__")
        except SystemExit as end:
            code = int(end.code if isinstance(end.code, int) else end.code is not None)
            print(end.code if isinstance(end.code, str) else "", end="")
        except BaseException:
            code = 1
            traceback.print_exc()
        sys.stdout.flush()
        sys.stderr.flush()
        output.seek(0)
        answer.send((code, output.read().decode(errors="replace")))


class Service:
    def __init__(self):
        self.context = multiprocessing.get_context("fork")
        self.running = {}  # connection: id, process, folder, end
        self.known, self.image = None, setup.tag_of_image()

    def start(self, line):
        number = None
        try:
            request = json.loads(line)
            number = request["id"]
            seconds = float(request.get("seconds", SECONDS))
            if not 0 < seconds <= MOST_SECONDS:
                raise ValueError(f"{seconds} seconds")
            if setup.tag_of_image() != self.image:
                raise RuntimeError("other programs are needed, start the service again")
            if (current := state()) != self.known:
                load()
                self.known = current
            receive, send = self.context.Pipe(duplex=False)
            folder = tempfile.mkdtemp()
            process = self.context.Process(target=run, args=(request, folder, send))
            process.start()
            with contextlib.suppress(OSError):
                os.setpgid(process.pid, process.pid)  # whoever comes first
            send.close()
            self.running[receive] = number, process, folder, time.monotonic() + seconds
        except Exception as error:
            self.answer(number, 1, f"{type(error).__name__}: {error}")

    def finish(self, connection):
        number, process, folder, _ = self.running.pop(connection)
        try:
            code, output = connection.recv() if connection.poll() else (1, "took too long")
        except EOFError:
            code, output = 1, "ended without an answer"
        with contextlib.suppress(ProcessLookupError):
            os.killpg(process.pid, signal.SIGKILL)  # also its compilers
        process.join()
        shutil.rmtree(folder)
        self.answer(number, code, output)

    def answer(self, number, code, output):
        print(json.dumps({"id": number, "code": code, "output": output}), flush=True)

    def serve(self):
        rest, is_open = b"", True
        while is_open or self.running:
            first = min((end for *_, end in self.running.values()), default=time.monotonic() + SECONDS)
            sources = [*self.running, *([sys.stdin.fileno()] if is_open else [])]
            for source in wait(sources, max(0, first - time.monotonic())):
                if source in self.running:
                    self.finish(source)
                    continue
                received = os.read(source, 1 << 16)
                is_open = bool(received)
                *lines, rest = (rest + received).split(b"\n")
                for line in lines:
                    self.start(line)
            for connection in [c for c, (*_, end) in self.running.items() if end <= time.monotonic()]:
                self.finish(connection)


if __name__ == "__main__":
    Service().serve()
