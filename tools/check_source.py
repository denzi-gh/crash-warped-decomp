#!/usr/bin/env python3
"""Search for fake matches."""
import argparse
import json
import re
import sys
import tempfile
import zlib
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from dataclasses import astuple, dataclass
from pathlib import Path

import c_rules
import leave_out
from c_tree import Unreadable, directives_of, original_path, outermost, read, squeezed, tree_of
from compile_c import CompileError, compiler_for, psyq, used_files
from original import EXPLAINED, address_of, section_at

FORBIDDEN = {
    **c_rules.FORBIDDEN,
    "branch": "code for the preprocessor only",
    "comment": "comment is too long",
    "conflict": "declared differently",
    "syntax": "cannot be read",
}
QUESTIONABLE = {**c_rules.QUESTIONABLE, **leave_out.QUESTIONABLE, "warning": "warning of the original compiler"}
KNOWN_OTHERWISE = re.compile(
    r"unused (parameter|variable)|statement with no effect|comparison between signed and unsigned|enumeration value"
)
TEXT = r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\''
COMMENT = r"/\*.*?\*/|//(?:\\\n|[^\n])*"
CONTROL = r"[\0-\x08\v\f\x0e-\x1f\x7f]|\r(?!\n)"  # they can hide directives
NO_REASON = re.compile(
    r"\b(match\w*|compiler|needed|permut\w*|fake\w*|regalloc|register allocation"
    r"|(the|same|right|original|identical) (bytes?|code|assembly|output))\b", re.I,
)  # fmt: skip
HIDDEN = (  # rule, text, nodes that show it
    ("assembly", r"\b(__)?asm(__)?\b", {"GCCAsmStmt", "FileScopeAsmDecl", "AsmLabelAttr"}),
    ("assembly", r"\b__attribute(__)?\b.*?\b(__)?section(__)?\s*\(", {"SectionAttr"}),
    ("extension", r"\(\s*\{", {"StmtExpr"}),
    ("extension", r"[(,]\s*((const|volatile)\s+)*(struct|union|enum)\b\s*\w*\s*\{", set()),
)
LENGTH = 100


@dataclass(frozen=True)
class Finding:
    file: str
    line: int
    column: int
    owner: str
    rule: str
    text: str

    @property
    def key(self):
        return f"{self.file}: {self.owner}: {self.rule}: {self.text}"

    def __str__(self):
        meaning = FORBIDDEN.get(self.rule) or QUESTIONABLE[self.rule]
        return f"{self.file}:{self.line}: {self.owner}: {self.rule}: {self.text}\n    {meaning}"


# Findings in the tree


def owner_of(tree, node):
    """Function or type around it."""
    around = outermost(node)
    if not around.name:
        for other in tree.root.children:
            if other.kind == "TypedefDecl" and any(
                part.data.get("decl", {}).get("id") == around.data["id"] for part in other.walk()
            ):
                return other.name
    return around.name or "-"


def finding_at(tree, rule, node, more=""):
    macro, text = node.macro, more + tree.shown(node)
    if macro and macro.is_library and rule not in leave_out.QUESTIONABLE:
        return Finding(macro.file.as_posix(), macro.line, 0, macro.name, rule, shortened(f"{more}{macro.body}"))
    file, line = node.place
    if macro:
        name = re.match(r"\w*", tree.shown(node))[0]
        others = [other for other in tree.macros if other.name == name != macro.name]
        text += f" -> {[*others, macro][0].body}"
    return Finding(file.as_posix(), line, node.written[1], owner_of(tree, node), rule, shortened(text))


def position_of(text, line):
    return sum(len(part) + 1 for part in text.split("\n")[: line - 1])


def shortened(text):
    """A checksum replaces the rest."""
    text = re.sub(r"\s+", " ", text).strip()
    return text if len(text) <= LENGTH else f"{text[: LENGTH - 9]}#{zlib.crc32(text.encode('latin-1')):08x}"


def is_inside(node, other):
    return other.start <= node.start and node.end <= other.end


def is_write(node, variable):
    """It only changes this variable."""
    place = leave_out.changed_by(node)
    while place and place.kind in ("ArraySubscriptExpr", "MemberExpr", "ParenExpr", "ImplicitCastExpr"):
        place = place.children[0]
    return bool(place) and place.refers_to.get("id") == variable.data["id"]


def is_decided(tree, node, constant):
    """The statement with this condition."""
    while c_rules.is_expression(constant.parent) and c_rules.decided(tree, constant.parent) is not None:
        constant = constant.parent
    return node is constant.parent


def softened(tree, rule, node):
    """Sony's macros reach fields by number."""
    if rule != "offset" or not node.macro or not node.macro.is_library:
        return rule
    numbers = [number for step in c_rules.steps_of(tree, node) for number in c_rules.numbers_in(step.node)]
    return "pointer" if all(is_from_library(number, node.macro) for number in numbers) else rule


def is_from_library(number, macro):
    """Not chosen by the game."""
    around = number.macro
    return not c_rules.is_argument(number, macro) or around and around.is_library and around.has_arguments


def is_stored(tree, copy, compiler):
    return leave_out.is_on_stack(tree, copy, compiler) and leave_out.has_stores(tree, copy, compiler)


def in_tree(tree, compiler):
    found = [(softened(tree, rule, node), node, "") for rule, node in c_rules.findings(tree)]
    forbidden = [node for rule, node, _ in found if rule in FORBIDDEN]
    copies = [node for rule, node, _ in found if rule == "dead"]
    options = [node for rule, node, _ in found if rule == "option"]
    unstored = [copy for copy in copies if not is_stored(tree, copy, compiler)]
    found = [("unused", node, "never stored: ") if node in unstored else (rule, node, "") for rule, node, _ in found]
    for rule, node, kind in leave_out.leave_out(tree, compiler):
        if any(is_decided(tree, node, option) for option in options):
            continue
        if any(node is copy or is_write(node, copy) for copy in copies):
            continue
        if not any(is_inside(node, other) or is_inside(other, node) or is_write(node, other) for other in forbidden):
            found.append((rule, node, f"{kind}: "))
    for rule, node, more in found:
        yield finding_at(tree, rule, node, more)


def without_node(tree):
    """The modern compiler loses some types."""
    allowed = {node for node in tree.root.walk() if c_rules.is_for_coprocessor(tree, node)}
    kinds = {node.kind for node in tree.root.walk() if node not in allowed}
    text = tree.text
    for start, end in (place for node in allowed for place in c_rules.around_operands(node)):
        text = text[:start] + re.sub(r"[^\n]", " ", text[start:end]) + text[end:]
    for rule, words, nodes in HIDDEN:
        found = re.search(words, text, re.S)
        if found and kinds.isdisjoint(nodes):
            file, number = tree.places[text.count("\n", 0, found.end())]
            line = tree.files[file].split("\n")[number - 1]
            yield Finding(file.as_posix(), number, 0, "-", rule, shortened(f"in a type: {line}"))


def warnings(tree, compiler):
    with tempfile.TemporaryDirectory() as folder:
        Path(folder, "out.i").write_bytes(tree.text.encode("latin-1"))
        flags = (*compiler.flags, "-Wall", "-W", f"-G{compiler.small_data}")
        output = psyq(folder, compiler.gcc, "CC1PSX", "-quiet", *flags, "out.i", "-o", "out.s")
    for line, text in re.findall(r"^out\.i:(\d+): (?:warning: )?(.*)$", output, re.M):
        if not KNOWN_OTHERWISE.search(text):
            start = position_of(tree.text, int(line))
            owner = next((node.name for node in tree.root.children if node.start <= start < node.end), "-")
            file, number = tree.places[int(line) - 1]
            line = tree.files[file].split("\n")[number - 1]
            yield Finding(file.as_posix(), number, 0, owner, "warning", shortened(f"{text}: {line}"))


# Findings in the text


def hidden(part):
    return re.sub(r"[^\n]", " " if part[0][0] == "/" else "x", part[0])


def in_text(file):
    text = read(file)
    for part in re.finditer(rf"{TEXT}|{COMMENT}", text, re.S):
        if part[0][0] == "/":
            if "\n" in part[0] or len(re.findall(r"[^\s/*]+", part[0])) > 6:
                yield "comment", part.start(), part[0]
    for part in re.finditer(CONTROL, text):
        yield "syntax", part.start(), f"control character {part[0]!r}"
    code = re.sub(rf"{TEXT}|{COMMENT}", hidden, text, flags=re.S)
    directives = [(found, name, rest.split()) for found, name, rest in directives_of(code)]
    guard = guard_of(file, directives)
    for directive, name, rest in directives:
        shown = text[directive.start() : directive.end()]
        if name in ("if", "ifdef", "ifndef", "elif", "else"):
            if directive is not guard:
                yield "branch", directive.start(), shown
        elif name == "include" and rest:
            if rest[0][0] not in "x<":
                yield "extension", directive.start(), shown
        elif name not in ("define", "undef", "endif", "include"):
            yield "extension", directive.start(), shown
        elif name == "define" and rest and c_rules.DECOMPILER_NAMES.fullmatch(re.match(r"\w*", rest[0])[0]):
            yield "name", directive.start(), shown


def guard_of(file, directives):
    """#ifndef around a whole header."""
    names = [(name, rest[:1]) for _, name, rest in directives]
    is_guard = (
        file.suffix == ".h" and len(names) > 2 and names[0][0] == "ifndef" and names[1] == ("define", names[0][1])
    )
    return directives[0][0] if is_guard and names[-1][0] == "endif" else None


def in_files(files):
    for file in files:
        text = read(file)
        if file.suffix not in (".c", ".h") or file.suffix == ".c" and file is not files[0]:
            yield Finding(file.as_posix(), 1, 0, "-", "extension", "included, but not a header")
        for rule, start, shown in in_text(file):
            yield Finding(file.as_posix(), text.count("\n", 0, start) + 1, start, "-", rule, shortened(shown))


# Same name, several files


def declarations(tree):
    """Name, meaning, file and line."""
    for node in tree.root.walk():
        is_shared = node.parent is tree.root and node.data.get("storageClass") != "static"
        is_extern = node.data.get("storageClass") == "extern"
        if is_extern or is_shared and node.kind in ("VarDecl", "FunctionDecl", "TypedefDecl", "EnumDecl"):
            for name, meaning in meanings(tree, node):
                yield name, meaning, node.place[0].as_posix(), node.place[1]
        if is_shared and node.kind == "RecordDecl" and node.children:
            name = node.name or owner_of(tree, node)
            if name != "-":
                yield f"{node.data['tagUsed']} {name}", described(tree, node), node.place[0].as_posix(), node.place[1]
    for macro in tree.macros:
        yield f"#define {macro.name}", squeezed(macro.text), macro.file.as_posix(), macro.line


def meanings(tree, node):
    if node.kind == "EnumDecl":
        value = -1
        for child in node.children:
            value = tree.value(child.children[0]) if child.children else value + 1
            yield child.name, str(value)
        return
    name = f"typedef {node.name}" if node.kind == "TypedefDecl" else node.name
    records = [other for other in tree.root.children if other.kind == "RecordDecl" and is_inside(other, node)]
    yield name, " ".join([without_place(tree.full_type(node)), *(described(tree, record) for record in records)])


def described(tree, record):
    """Its fields, also nested ones."""
    fields = []
    for child in record.children:
        if child.kind == "RecordDecl" and not child.name:
            fields.append(described(tree, child))
        elif child.kind == "FieldDecl":
            width = f" : {tree.value(child.children[0])}" if child.data.get("isBitfield") else ""
            fields.append(f"{without_place(tree.full_type(child))} {child.name}{width}")
    return f"{record.data['tagUsed']} {{ {'; '.join(fields)} }}"


def without_place(kind):
    return re.sub(r"\((unnamed|anonymous)[^)]*\)", "", kind)


def agree(one, other):
    """Sizes and parameters can miss."""
    if one == other or "()" in one + other and one.partition("(")[0] == other.partition("(")[0]:
        return True
    return "[]" in one + other and re.sub(r"\[\d*\]", "[]", one, count=1) == re.sub(r"\[\d*\]", "[]", other, count=1)


def conflicts(all_declarations):
    known, places = {}, {}
    for name, meaning, file, line in all_declarations:
        address = address_of(name)
        other, *place = places.setdefault(address, (name, file, line))
        if address and name != other:
            yield Finding(file, line, 0, name, "conflict", f"same address as {other} in {place[0]}:{place[1]}")
        others = known.setdefault(name, {})
        for other, (other_file, other_line) in others.items():
            if not agree(other, meaning) and not (file == other_file and name[0] == "#"):
                yield Finding(file, line, 0, name, "conflict", f"other than in {other_file}:{other_line}")
                break
        others.setdefault(meaning, (file, line))


# Reasons


def read_explained(text):
    """Findings with a reason below."""
    reasons = Counter()
    lines = text.splitlines()
    for finding, reason in zip(lines[::2], lines[1::2] + [""]):
        rule = finding.split(": ")[2] if finding.count(": ") > 2 else ""
        words = {word.lower() for word in re.findall(r"[A-Za-z]{2,}", reason)}
        if rule not in QUESTIONABLE or not reason.startswith("    ") or len(words) < 3:
            sys.exit(f"{EXPLAINED}: {finding}: expected a questionable finding and a reason below it")
        if NO_REASON.search(reason):
            sys.exit(f"{EXPLAINED}: {finding}: say why somebody wrote it, not what the bytes need")
        reasons[finding] += 1
    return reasons


def check(file):
    """Findings, declarations and files."""
    file = original_path(str(file.resolve()))
    files, declared, found = [file], [], set()
    try:
        files = [file, *(path for path in map(original_path, used_files(file)) if path != file)]
        tree = tree_of(file)
        compiler = compiler_for(file)
        found |= {*warnings(tree, compiler), *in_tree(tree, compiler), *without_node(tree)}  # the first finds mistakes
        declared = list(declarations(tree))
    except Unreadable as error:
        found.add(Finding(error.place[0].as_posix(), error.place[1], 0, "-", "syntax", shortened(str(error))))
    except CompileError as error:
        found.add(Finding(file.as_posix(), 1, 0, "-", "syntax", shortened(" ".join(str(error).split("\n")[1:]))))
    return [*found, *in_files(files)], declared, files


def is_right(finding):
    """Constant in the game too."""
    address = address_of(finding.owner) if finding.rule == "const" else None
    return address is not None and section_at(address)[1] == ".rdata"


def problems_of(results, reasons):
    found = {finding for result in results for finding in result[0] if not is_right(finding)}
    found |= set(conflicts(sorted({declared for result in results for declared in result[1]}, key=lambda d: d[2:])))
    counted, problems = Counter(), []
    for finding in sorted(found, key=astuple):
        counted[finding.key] += 1
        if counted[finding.key] > reasons[finding.key]:
            problems.append(finding)
    return problems, reasons - counted


def load(file):
    found, declared = json.loads(file.read_text())
    return [Finding(*finding) for finding in found], [tuple(declaration) for declaration in declared]


def save(file, result):
    found, declared, files = result
    file.write_text(json.dumps([[astuple(finding) for finding in found], declared]))
    Path(f"{file}.d").write_text(f"{file}: {' '.join(map(str, files))}\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", type=Path, nargs="*", help="C files or saved results, src by default")
    parser.add_argument("--save", type=Path, metavar="RESULT", help="save what one C file contains")
    args = parser.parse_args()
    if args.save:
        save(args.save, check(*args.files))
        return
    files = args.files or sorted(Path("src").rglob("*.c"))
    with ThreadPoolExecutor(4) as pool:
        results = list(pool.map(lambda file: load(file) if file.suffix == ".json" else check(file), files))
    reasons = read_explained(EXPLAINED.read_text())
    problems, outdated = problems_of(results, reasons)
    is_complete = not args.files or files[0].suffix == ".json"
    for problem in problems:
        print(problem)
    for finding in outdated if is_complete else ():
        print(f"{EXPLAINED}: {finding}: nothing to explain")
    print(f"{len(files)} files, {len(problems)} problems, {sum(reasons.values())} explained")
    sys.exit(bool(problems or outdated and is_complete))


if __name__ == "__main__":
    main()
