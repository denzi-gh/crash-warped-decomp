import contextlib
import hashlib
import http.client
import io
import os
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, "tools")
import container
import extract_disc
import setup

SECTOR = 2048
CUE = 'FILE "game.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n'
PROGRAM, OVERLAY = b"program" * 500, b"overlay"


class Folder(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)

    def stored(self, name):
        return {file.name: file.read_bytes() for file in self.folder.glob(f"{name}/*")}


class Download(Folder):
    def setUp(self):
        super().setUp()
        (self.folder / "server").mkdir()
        (self.folder / "server/tool.zip").write_bytes(b"the tool")
        self.url = (self.folder / "server/tool.zip").as_uri()
        self.entry = {"version": "1", "url": self.url, "sha256": setup.sha256(b"the tool")}
        self.enterContext(mock.patch.object(setup, "DOWNLOADS", self.folder / "downloads"))

    def test_new_file(self):
        setup.download("tool", self.entry)
        self.assertEqual(self.stored("downloads"), {"tool.zip": b"the tool"})
        self.assertTrue(os.access(setup.DOWNLOADS / "tool.zip", os.X_OK))

    def test_half_written_file_is_replaced(self):
        setup.DOWNLOADS.mkdir()
        (setup.DOWNLOADS / "tool.zip").write_bytes(b"the")
        setup.download("tool", self.entry)
        self.assertEqual(self.stored("downloads"), {"tool.zip": b"the tool"})

    def test_wrong_file_is_not_kept(self):
        (self.folder / "server/tool.zip").write_bytes(b"another tool")
        with self.assertRaisesRegex(ValueError, f"{self.url}: SHA-256"):
            setup.download("tool", self.entry)
        self.assertEqual(self.stored("downloads"), {})

    def test_missing_file_is_named(self):
        (self.folder / "server/tool.zip").unlink()
        with self.assertRaisesRegex(ValueError, self.url):
            setup.download("tool", self.entry)

    def test_lost_connection_names_the_file(self):
        with mock.patch("urllib.request.urlopen", side_effect=http.client.IncompleteRead(b"")):
            with self.assertRaisesRegex(ValueError, self.url):
                setup.download("tool", self.entry)

    def test_known_file_is_not_downloaded_again(self):
        setup.download("tool", self.entry)
        (self.folder / "server/tool.zip").unlink()
        setup.download("tool", self.entry)

    def test_interrupted_write_leaves_no_file(self):
        with mock.patch.object(Path, "replace", side_effect=OSError("disk full")), self.assertRaises(OSError):
            setup.download("tool", self.entry)
        self.assertNotIn("tool.zip", self.stored("downloads"))


class Objdiff(unittest.TestCase):
    def file_for(self, system, machine="x86_64"):
        with mock.patch("platform.system", return_value=system), mock.patch("platform.machine", return_value=machine):
            with mock.patch.object(setup, "download", side_effect=lambda name, entry: entry["version"]):
                return setup.download_objdiff().replace("\\", "/").rpartition("toolchain/")[2]

    def test_every_system_gets_its_own(self):
        self.assertEqual(self.file_for("Windows", "AMD64"), "objdiff-windows-x86_64.exe")
        self.assertEqual(self.file_for("Linux"), "objdiff-linux-x86_64")
        self.assertEqual(self.file_for("Darwin"), "objdiff-macos-x86_64")
        self.assertEqual(self.file_for("Darwin", "arm64"), "objdiff-macos-arm64")
        self.assertEqual(self.file_for("Linux", "aarch64"), "objdiff: no download for linux-aarch64")

    def test_same_version_everywhere(self):
        lock = setup.json.loads(setup.LOCK_FILE.read_text())
        entries = [lock["programs"]["objdiff-cli"], *lock["desktop"].values()]
        self.assertEqual(len({entry["version"] for entry in entries}), 1)

    def test_setup_downloads_it(self):
        with mock.patch.object(sys, "argv", ["setup.py"]), mock.patch("sys.stdout", io.StringIO()):
            with mock.patch.object(setup, "image"), mock.patch.object(setup, "download_objdiff") as download:
                setup.main()
        download.assert_called_once()

    def test_failed_download_stops_with_a_message(self):
        with mock.patch.object(setup, "download", side_effect=ValueError("wrong file")):
            with self.assertRaisesRegex(SystemExit, "wrong file"):
                setup.download_objdiff()


class Image(unittest.TestCase):
    def run_with_docker(self, *results):
        return mock.patch.object(subprocess, "run", side_effect=results)

    def test_docker_is_missing(self):
        with self.run_with_docker(FileNotFoundError("docker")):
            with self.assertRaisesRegex(SystemExit, "is Docker installed"):
                setup.image()

    def test_docker_is_stopped(self):
        with tempfile.TemporaryDirectory() as folder, mock.patch.dict("os.environ", {"PATH": folder}):
            docker = Path(folder, "docker")
            docker.write_text("#!/bin/sh\nexit 1\n")
            docker.chmod(0o755)
            with mock.patch.object(setup, "download") as download, self.assertRaisesRegex(SystemExit, "docker"):
                setup.image()
        download.assert_not_called()

    def test_failed_download_stops_with_a_message(self):
        for error in ValueError("wrong file"), OSError("disk full"):
            with self.run_with_docker(mock.Mock(stdout=b"")), mock.patch.object(setup, "download", side_effect=error):
                with self.assertRaisesRegex(SystemExit, str(error)):
                    setup.image()

    def test_wrong_path_stops_before_the_download(self):
        with mock.patch.object(sys, "argv", ["setup.py", "missing.cue"]), mock.patch("sys.stderr", io.StringIO()):
            with mock.patch.object(setup, "image") as image, self.assertRaises(SystemExit):
                setup.main()
        image.assert_not_called()

    def test_everything_is_downloaded_before_the_build(self):
        lock = setup.json.loads(setup.LOCK_FILE.read_text())
        names = [name for group in ("programs", "debian", "python") for name in lock[group]]
        with self.run_with_docker(mock.Mock(stdout=b""), mock.Mock()) as run:
            with mock.patch.object(setup, "download") as download, mock.patch("sys.stdout", io.StringIO()):
                self.assertIn(setup.image(), run.call_args.args[0])
        self.assertCountEqual([call.args[0] for call in download.call_args_list], names)

    def test_every_input_changes_the_name(self):
        def name():
            with self.run_with_docker(mock.Mock(stdout=b"1")):
                return setup.image()

        original, read = name(), Path.read_bytes
        for changed in "Containerfile", "toolchain.lock.json", "install_tools.py":
            with mock.patch.object(Path, "read_bytes", lambda path: read(path) + b" " * (path.name == changed)):
                self.assertNotEqual(name(), original)


class Container(unittest.TestCase):
    def run_in(self, folder, code, *arguments):
        with mock.patch.object(container, "image", return_value="image"), mock.patch.object(container, "ROOT", folder):
            with mock.patch.object(sys, "argv", ["container.py", "ninja", *arguments]):
                with mock.patch.object(subprocess, "run", return_value=mock.Mock(returncode=code)) as run:
                    with self.assertRaises(SystemExit) as stopped:
                        container.main()
        self.assertEqual(stopped.exception.code, code)
        return " ".join(run.call_args.args[0])

    def test_exit_code_and_options(self):
        for code in 0, 3:
            self.assertRegex(self.run_in(Path("/copy"), code), r"-i --network none .*-v /copy:/work .* image ninja$")

    def test_files_of_the_project(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            file = root / "src/a.c"
            file.parent.mkdir()
            file.touch()
            (file.parent / "game/more").mkdir(parents=True)
            others = "", "game", str(root / "src/b.c"), str(Path(sys.executable).resolve()), "-v", "int a;\n" * 1000
            with contextlib.chdir(file.parent):
                command = self.run_in(root, 0, str(file), "a.c", "../src/a.c", "game/more", ".", "..", *others)
        expected = "src/a.c", "src/a.c", "src/a.c", "src/game/more", "src", ".", *others
        self.assertEqual(command.partition(" ninja ")[2], " ".join(expected))

    def test_terminal(self):
        for is_input, is_output in (True, True), (True, False), (False, True):
            streams = mock.Mock(isatty=lambda: is_input), mock.Mock(isatty=lambda: is_output)
            with mock.patch("sys.stdin", streams[0]), mock.patch("sys.stdout", streams[1]):
                self.assertEqual(" -t " in self.run_in(Path("/copy"), 0), is_input and is_output)

    def test_every_copy_has_its_own_build_folder(self):
        commands = [self.run_in(Path(folder), 0) for folder in ("/one/copy", "/two/copy")]
        one, two = (command.split(":/work/build")[0].split()[-1] for command in commands)
        self.assertNotEqual(one, two)


def record(name, sector, size):
    data = struct.pack("<BxI4xI4x7x7xB", 0, sector, size, len(name))
    data = data[:32] + bytes([len(name)]) + name
    data += bytes(len(data) % 2)
    return bytes([len(data)]) + data[1:]


def disc(files, folder):
    """Root in 18, folder in 20."""
    filler = [record(b"F%05d" % number, 0, 0) for number in range(60)]
    root = b"".join(filler[:50]).ljust(SECTOR, b"\0") + record(b"S0", 20, SECTOR)
    contents, position = {}, 21
    records = []
    for name, data in {**files, **folder}.items():
        records.append(record(name.encode() + b";1", position, len(data)))
        for offset in range(0, len(data), SECTOR):
            contents[position] = data[offset : offset + SECTOR]
            position += 1
    root += b"".join(records[: len(files)])
    contents[16] = bytes(156) + record(b"\0", 18, 2 * SECTOR)
    contents[18], contents[19], contents[20] = root[:SECTOR], root[SECTOR:], b"".join(records[len(files) :])
    sectors = [contents.get(number, b"").ljust(SECTOR, b"\0") for number in range(position)]
    return b"".join(bytes(24) + sector + bytes(280) for sector in sectors)


class DiscImage(Folder):
    def setUp(self):
        super().setUp()
        checksums = self.folder / "checksums.sha1"
        expected = {"orig/us/SCUS_942.44": PROGRAM, "orig/us/WARPSCUS.BIN": OVERLAY}
        checksums.write_text("".join(f"{hashlib.sha1(data).hexdigest()}  {name}\n" for name, data in expected.items()))
        self.enterContext(mock.patch.multiple(extract_disc, ROOT=self.folder, CHECKSUMS=checksums))
        self.good = disc({"SCUS_942.44": PROGRAM}, {"WARPSCUS.BIN": OVERLAY})

    def extract(self, image, cue=CUE):
        (self.folder / "game.cue").write_text(cue)
        if image is not None:
            (self.folder / "game.bin").write_bytes(image)
        with mock.patch("sys.stdout", io.StringIO()):
            extract_disc.extract(self.folder / "game.cue")

    def test_both_files_are_extracted(self):
        self.extract(self.good)
        self.assertEqual(self.stored("orig/us"), {"SCUS_942.44": PROGRAM, "WARPSCUS.BIN": OVERLAY})

    def test_wrong_images(self):
        cases = [
            ("another game", disc({"SCUS_941.54": PROGRAM}, {"WARP.BIN": OVERLAY}), CUE, "is not on this disc"),
            ("another version", disc({"SCUS_942.44": PROGRAM[1:]}, {"WARPSCUS.BIN": OVERLAY}), CUE, "SHA-1"),
            ("only zeros", bytes(len(self.good)), CUE, "is not on this disc"),
            ("cut off", self.good[:-3000], CUE, "ends too early"),
            ("empty", b"", CUE, "ends too early"),
            ("other sectors", self.good, CUE.replace("MODE2/2352", "MODE1/2048"), "MODE2/2352"),
            ("other name", self.good, CUE.replace("game", "other"), "does not exist"),
        ]
        for title, image, cue, message in cases:
            with self.subTest(title), self.assertRaisesRegex(SystemExit, message):
                self.extract(image, cue)
            self.assertEqual(self.stored("orig/us"), {})


if __name__ == "__main__":
    unittest.main()
