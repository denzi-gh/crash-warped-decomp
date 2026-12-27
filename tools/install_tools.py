#!/usr/bin/env python3
"""Install the downloads."""
import json
import shutil
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path
from urllib.parse import unquote, urlsplit

SOURCE = Path(__file__).resolve().parent.parent
TARGET = Path("/opt/toolchain")
PROGRAMS = TARGET / "bin"

SN_INI = """\
[ccpsx]
compiler_path={folder}
assembler_path={folder}
linker_path={folder}
library_path={folder}
c_include_path=
cplus_include_path=
stdlib=
"""


def files(entries):
    return [SOURCE / "toolchain" / unquote(Path(urlsplit(entry["url"]).path).name) for entry in entries.values()]


def install_program(name, file):
    if file.name.endswith(".tar.gz"):
        with tarfile.open(file) as archive:
            archive.extractall(TARGET, filter="data")
            folder = archive.getnames()[0].split("/")[0]
        (TARGET / folder).rename(TARGET / name)
    elif file.suffix in (".zip", ".whl"):
        with zipfile.ZipFile(file) as archive:
            member = next(member for member in archive.namelist() if Path(member).name == name)
            (PROGRAMS / name).write_bytes(archive.read(member))
    else:
        shutil.copy(file, PROGRAMS / name)
    if (PROGRAMS / name).exists():
        (PROGRAMS / name).chmod(0o755)
    if (TARGET / name / "CCPSX.EXE").exists():
        (TARGET / name / "SN.INI").write_text(SN_INI.format(folder=TARGET / name))


def main():
    lock = json.loads((SOURCE / "toolchain.lock.json").read_text())
    PROGRAMS.mkdir(parents=True)
    for name, file in zip(lock["programs"], files(lock["programs"])):
        install_program(name, file)
    subprocess.run(["dpkg", "--install", *files(lock["debian"])], check=True)
    pip = [sys.executable, "-m", "pip", "install", "--no-index", "--no-deps", "--no-build-isolation", "--no-cache-dir"]
    for file in files(lock["python"]):  # setuptools comes first
        subprocess.run([*pip, "--root-user-action=ignore", file], check=True)


if __name__ == "__main__":
    main()
