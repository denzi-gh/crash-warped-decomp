#!/usr/bin/env python3
"""Comment what a pull request changes."""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from dataclasses import asdict, fields
from pathlib import Path

import original
from draw_progress import DATA_STATES, PARTS, draw, new_data, without_others
from measure_data import HIDDEN_CODE, Data
from progress import DATA, LIBRARIES, STATES, Function, rounded_down, share
from publish_progress import IMAGE, MEASURED, commit_image, git
from setup import ROOT

MATCHING, SYMBOLS = "config/us/matching.txt", "config/us/symbols.txt"
# Taken from a fork
CODE = re.compile(r"(src|include)/[\w/]+\.[ch]|config/us/(explained|matching|symbols)\.txt", re.ASCII)
# Only names reach the assembler
LINES = {
    MATCHING: re.compile(r"(#[ -~]*|\w+)?", re.ASCII),
    SYMBOLS: re.compile(r"(//[ -~]*|\w{1,99} = 0x[0-9A-F]{8};( // (type|size|ignore):\w+)*)?", re.ASCII),
}
SYMBOL = re.compile(r"^(\w+) = (\w+);", re.ASCII | re.M)
FOLDER = ROOT / "build/pull_request"
SAVED = "objdiff/functions.json"
SAVED_DATA = f"objdiff/{DATA}"
BUILD = f"python configure.py && python tools/progress.py --save {SAVED}"
MARK = "<!-- progress -->"
BOT = "github-actions[bot]"


def api(path, *options, **fields):
    command = ["gh", "api", f"repos/{os.environ['GITHUB_REPOSITORY']}/{path}", *options]
    command += ["--input", "-"] if fields else []
    done = subprocess.run(command, input=json.dumps(fields).encode(), stdout=subprocess.PIPE, check=True)
    return done.stdout.decode()


def checked_pull_request(run):
    """The one whose newest commit was checked."""
    branch = f"{run['head_repository']['owner']['login']}:{run['head_branch']}"
    found = json.loads(api("pulls", "--method", "GET", "-f", "state=open", "-f", f"head={branch}"))
    return next((pull for pull in found if pull["head"]["sha"] == run["head_sha"]), None)


class Unmeasured(Exception):
    """Its text is a key of PROBLEMS."""


def merged(base, head):
    """Tree after the merge."""
    command = ["git", "merge-tree", "--write-tree", base, head]
    done = subprocess.run(command, cwd=ROOT, stdout=subprocess.PIPE, text=True)
    if done.returncode == 1 and done.stdout:
        raise Unmeasured("conflict")
    done.check_returncode()
    return done.stdout.split()[0]


def files_of(tree):
    """Content of every file by its name."""
    command = ["git", "ls-tree", "-r", "-z", tree]
    listed = subprocess.run(command, cwd=ROOT, stdout=subprocess.PIPE, check=True).stdout
    files = {}
    for entry in listed.decode(errors="surrogateescape").split("\0")[:-1]:
        about, name = entry.split("\t", 1)
        mode, _, blob = about.split()
        if mode not in ("100644", "100755") or {"..", ".git"} & set(name.split("/")):
            raise Unmeasured("files")
        files[name] = blob
    blobs = "\n".join(files.values()).encode()
    done = subprocess.run(["git", "cat-file", "--batch"], cwd=ROOT, input=blobs, stdout=subprocess.PIPE, check=True)
    content, position = {}, 0
    for name in files:
        end = done.stdout.index(b"\n", position) + 1
        size = int(done.stdout[position:end].split()[2])
        content[name] = done.stdout[end : end + size]
        position = end + size + 1
    return content


def from_fork(base, tree):
    """Its code with the tools of the base."""
    files = {name: content for name, content in base.items() if not CODE.fullmatch(name)}
    return files | {name: content for name, content in tree.items() if CODE.fullmatch(name)}


def stop_unless_plain(files):
    """No line may hide a second one."""
    for name, line in LINES.items():
        content = files.get(name, b"").decode("latin-1")
        if not all(map(line.fullmatch, content.split("\n"))):
            raise Unmeasured("lists")


def saved(folder, name):
    file = folder.resolve() / name
    if file.resolve() != file:
        raise ValueError(f"{name} is a link")
    return json.loads(file.read_text())


def progress_of(folder, files):
    """Builds and measures them, functions and data."""
    for name, content in files.items():
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        (folder / name).write_bytes(content)
    shutil.copytree(ROOT / "orig/us", folder / "orig/us", ignore=shutil.ignore_patterns(".git"))
    # Later calls are not safe
    command = [sys.executable, "tools/container.py", "sh", "-c", BUILD]
    done = subprocess.run(command, cwd=folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if done.returncode:
        raise Unmeasured("build")
    has_data = (folder / SAVED_DATA).exists()  # not from older tools
    return read_functions(saved(folder, SAVED)), read_data(saved(folder, SAVED_DATA) if has_data else [])


def stop_unless_known(after, before, symbols):
    """The result is public."""
    names = {function.address: {function.name, f"func_{function.address:08X}"} for function in before}
    places, places_before = (sorted((f.address, f.size, f.category) for f in build) for build in (after, before))
    if places != places_before:
        raise Unmeasured("functions")
    symbols = SYMBOL.findall(symbols.decode("latin-1"))
    named = {int(address, 16): name for name, address in symbols}
    if len(named) != len(symbols):
        raise Unmeasured("lists")
    if any(function.name not in names[function.address] | {named.get(function.address)} for function in after):
        raise ValueError("unknown name")


def measure(base, head, is_fork):
    try:
        old, whole = files_of(base), files_of(merged(base, head))
    except Unmeasured as problem:
        return {"problem": str(problem)}
    new = from_fork(old, whole) if is_fork else whole
    left_out = {name.split("/")[0] for name in new | whole if new.get(name) != whole.get(name)}
    result = {"incomplete": not left_out.isdisjoint(MEASURED)}
    try:
        return result | compared(old, new, is_fork)
    except Unmeasured as problem:
        return result | {"problem": str(problem)}


def compared(old, new, is_fork):
    if is_fork:
        stop_unless_plain(new)
    shutil.rmtree(FOLDER, ignore_errors=True)
    with ThreadPoolExecutor() as pool:
        builds = [pool.submit(progress_of, FOLDER / name, files) for name, files in (("before", old), ("after", new))]
    if isinstance(builds[0].exception(), Unmeasured):
        sys.exit("the build stops without the pull request too")
    (before, data_before), (after, data) = (build.result() for build in builds)
    if is_fork:
        stop_unless_known(after, before, new.get(SYMBOLS, b""))
        if parts_of(data) != parts_of(data_before):
            raise Unmeasured("data")
    result = {
        name: [asdict(function) | {"percent": rounded_down(function.percent)} for function in functions]
        for name, functions in (("before", before), ("after", after))
    }
    return result | {"data_before": [*map(asdict, data_before)], "data": [*map(asdict, data)]}


def parts_of(data):
    """Of every byte, the result is public."""
    return [(address, item.category) for item in data for address in range(item.address, item.address + item.size)]


def read(kind, items):
    if any({*item} != {field.name for field in fields(kind)} for item in items):
        raise ValueError("unknown field")
    return [kind(**item) for item in items]


def read_data(items):
    data, end = read(Data, items), original.GAME.start
    for item in data:
        known = item.state in DATA_STATES and item.category in (*PARTS, LIBRARIES, HIDDEN_CODE)
        numbers = type(item.size) is type(item.address) is int and item.size > 0
        if not known or not numbers or not end <= item.address <= original.GAME.stop - item.size:
            raise ValueError("unknown data")
        end = item.address + item.size
    return data


def read_functions(items):
    functions = read(Function, items)
    for function in functions:
        known = function.state in STATES and function.category in (*PARTS, LIBRARIES)
        numbers = type(function.size) is type(function.address) is int and 0 <= function.percent <= 100
        numbers &= function.state == "partial" or function.percent == 100 * (function.state == "matching")
        if not known or not numbers or not re.fullmatch(r"\w{1,99}", function.name, re.ASCII):
            raise ValueError("unknown function")
    return functions


def described(function):
    if not function:
        return "-"
    if function.category == LIBRARIES:
        return "library"
    return f"partial, {function.percent:.2f}%" if function.state == "partial" else function.state


def table(before, after):
    old, new = ({function.address: function for function in functions} for functions in (before, after))
    pairs = [(old.get(address), new.get(address)) for address in sorted(old | new)]
    pairs = [(was, now) for was, now in pairs if described(was) != described(now)]
    if not pairs:
        return ["No function changes."]
    pairs.sort(key=lambda pair: (described(pair[0]) != "matching", described(pair[1]) != "matching"))
    title = f"{len(pairs)} function{'s' * (len(pairs) > 1)} changed"
    rows = [f"| `{(now or was).name}` | {described(was)} | {described(now)} |" for was, now in pairs]
    head = ["| Function | Before | After |", "| --- | --- | --- |"]
    return [f"<details><summary>{title}</summary>", "", *head, *rows, "", "</details>"]


def lost(before, after):
    kept = {function.address for function in after if function.state == "matching"}
    return sum(function.state == "matching" and function.address not in kept for function in before)


def data_text(before, after):
    if not before or not after:
        return
    before, after = without_others(before), without_others(after)
    if share(before) != share(after):
        yield from (f"Data: {share(before)} → {share(after)}", "")
    if number := new_data(before, after):
        yield from ("> [!WARNING]", f"> {number} byte{'s' * (number > 1)} of data matched before.", "")


def text_of(before, after, image, data_before=(), data=()):
    """Heading and comment."""
    code_before, code = without_others(before), without_others(after)
    title = f"{share(code_before)} → {share(code)}"
    lines = [f"### Progress: {title}", "", f"![{title}]({image})", ""]
    if number := lost(code_before, code):
        lines += ["> [!WARNING]", f"> {number} function{'s' * (number > 1)} matched before.", ""]
    return title, "\n".join([*lines, *data_text(data_before, data), *table(before, after)])


INCOMPLETE = "It also changes files that are never taken from a fork, such as tools or macros. They are not measured."
REASON = 'python tools/container.py sh -c "python configure.py && python tools/progress.py"'
PROBLEMS = {
    "build": ("the build stops", f"`{REASON}` shows the reason."),
    "conflict": ("no numbers", "The pull request has conflicts with its base."),
    "data": ("no numbers", "The pull request changes which functions use the data, for example with `ignore`."),
    "files": ("no numbers", "The pull request contains a link or a submodule."),
    "functions": ("no numbers", "The pull request changes where a function starts or ends."),
    "lists": ("no numbers", "A line in `matching.txt` or `symbols.txt` has another form than the others."),
    "stopped": ("no numbers", "The measurement stopped, this is not the fault of the pull request."),
}


def write_comment(number, text):
    chosen = f'.[] | select(.user.login == "{BOT}" and (.body | startswith("{MARK}"))) | .id'
    comments = api(f"issues/{number}/comments?per_page=100", "--paginate", "--jq", chosen).split()
    path = f"issues/comments/{comments[0]}" if comments else f"issues/{number}/comments"
    api(path, "--method", "PATCH" if comments else "POST", body=f"{MARK}\n{text}")


def comment(result):
    number, head = int(result["number"]), result["head"]
    if problem := result.get("problem"):
        title, reason = PROBLEMS[problem]
        text = f"### Progress: {title}\n\n{reason}"
    else:
        before, after = read_functions(result["before"]), read_functions(result["after"])
        data_before, data = read_data(result["data_before"]), read_data(result["data"])
        FOLDER.mkdir(parents=True, exist_ok=True)
        version = f"pull request {number}, {head[:7]} compared with {result['base'][:7]}"
        image = draw(after, data, version, before, data_before)
        (FOLDER / IMAGE).write_text(image, encoding="utf-8")
        commit = commit_image(FOLDER / IMAGE, f"show the progress of pull request {number}")
        git("push", "--quiet", "--force", "origin", f"{commit}:refs/progress/{number}")
        address = f"https://github.com/{os.environ['GITHUB_REPOSITORY']}/raw/{commit}/{IMAGE}"
        title, text = text_of(before, after, address, data_before, data)
    if incomplete := result.get("incomplete"):
        text += f"\n\n> [!NOTE]\n> {INCOMPLETE}"
    write_comment(number, text)
    state = "failure" if problem or incomplete else "success"
    log = f"https://github.com/{os.environ['GITHUB_REPOSITORY']}/actions/runs/{os.environ['GITHUB_RUN_ID']}"
    api(f"statuses/{head}", state=state, context="build", description=title, target_url=log)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("step", choices=["measure", "comment"])
    parser.add_argument("result", type=Path)
    args = parser.parse_args()
    if args.step == "comment" and args.result.exists():
        return comment(json.loads(args.result.read_text()))
    run = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_text())["workflow_run"]
    if not (pull := checked_pull_request(run)):
        return print("no open pull request with this commit")
    number, head, base = pull["number"], pull["head"]["sha"], pull["base"]["ref"]
    if args.step == "comment":
        return comment({"number": number, "head": head, "problem": "stopped"})
    git("fetch", "--quiet", "origin", f"refs/pull/{number}/head", f"+refs/heads/{base}:refs/remotes/origin/{base}")
    is_fork = (pull["head"]["repo"] or {}).get("full_name") != os.environ["GITHUB_REPOSITORY"]
    result = {"number": number, "head": head, "base": git("rev-parse", f"origin/{base}")}
    args.result.write_text(json.dumps(result | measure(result["base"], head, is_fork)))


if __name__ == "__main__":
    main()
