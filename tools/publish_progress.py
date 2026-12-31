#!/usr/bin/env python3
"""Show the progress of main in the README."""
import argparse
import subprocess
import sys
from datetime import date

from setup import ROOT

BRANCH = "progress"  # pull requests never touch it
IMAGE = "progress.svg"
DRAWN = f"objdiff/{IMAGE}"
MEASURED = ["Containerfile", "config", "configure.py", "include", "src", "toolchain.lock.json", "tools"]


def git(*command, text=None):
    done = subprocess.run(["git", *command], cwd=ROOT, input=text, stdout=subprocess.PIPE, text=True, check=True)
    return done.stdout.strip()


def differences(*commits):
    return git("diff", "--name-only", *commits, "--", *MEASURED)


def is_outdated():
    shown = git("log", "-1", "--format=%s", f"origin/{BRANCH}").split()[-1]
    return bool(differences(shown, "origin/main"))


def stop_unless(commit):
    if differences(commit) or git("ls-files", "--others", "--exclude-standard", "--", *MEASURED):
        sys.exit("only the progress of main is shown, run git switch --detach origin/main")


def draw(version):
    for command in ["configure.py"], ["tools/draw_progress.py", DRAWN, version]:
        subprocess.run([sys.executable, "tools/container.py", "python", *command], cwd=ROOT, check=True)


def commit_image(file, title, *parents):
    blob = git("hash-object", "-w", file)
    tree = git("mktree", text=f"100644 blob {blob}\t{IMAGE}")
    return git("commit-tree", tree, *parents, "-m", title)


def publish():
    before = git("rev-parse", f"origin/{BRANCH}")  # refuses a newer image
    commit, short, day = git("log", "-1", "--format=%H %h %cs", "origin/main").split()
    day = date.fromisoformat(day)
    stop_unless(commit)
    draw(f"main {short}, {day.day} {day:%B %Y}")
    stop_unless(commit)
    image = commit_image(DRAWN, f"show the progress of {commit}", "-p", before)
    git("push", "--quiet", "origin", f"{image}:refs/heads/{BRANCH}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="only say if the README is outdated")
    args = parser.parse_args()
    try:
        git("fetch", "--quiet", "origin", "main", BRANCH)
        if not is_outdated():
            print("the README shows the progress of main")
        elif args.check:
            sys.exit("the README shows an old progress, run tools/publish_progress.py")
        else:
            publish()
    except subprocess.CalledProcessError as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
