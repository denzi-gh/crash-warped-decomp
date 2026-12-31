"""Typed syntax trees of C."""
import json
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from functools import cached_property
from pathlib import Path

from compile_c import DEFINES, ORIGINAL, CompileError, preprocessor_options, psyq

sys.setrecursionlimit(20000)  # long chains of else if
CLANG = [
    "zig", "clang", "-cc1", "-x", "c", "-triple", "mipsel-unknown-linux-gnu", "-std=gnu89", "-fno-signed-char",
    "-ffreestanding", "-ferror-limit", "0", "-Wno-everything",
    "-Werror=vla",  # their sizes are lost
]  # fmt: skip
LITERALS = ("IntegerLiteral", "CharacterLiteral", "FloatingLiteral", "StringLiteral", "UnaryExprOrTypeTraitExpr")
INSIDE_CONSTANTS = (
    "ParenExpr",
    "ImplicitCastExpr",
    "CStyleCastExpr",
    "UnaryOperator",
    "BinaryOperator",
    "ConditionalOperator",
    "ConstantExpr",
)
DIRECTIVE = re.compile(r"^[ \t]*(?:#|%:)((?:\\\r?\n|[^\n])*)", re.M)
MARKER = re.compile(r'# (\d+) "((?:[^"\\]|\\\\)*)"[ \d]*')  # the compiler copies names
POINTERS = re.compile(r"\((\*(?:[*\s]|const\b|volatile\b)*)")


class Unreadable(Exception):
    def __init__(self, place, text):
        super().__init__(text)
        self.place = place


def read(file):
    return file.read_bytes().decode("latin-1")  # positions count bytes


def squeezed(text):
    return re.sub(r"\s", "", text)


@dataclass(frozen=True)
class Macro:
    file: Path
    line: int
    start: int
    end: int
    name: str
    text: str  # without its name

    @property
    def has_arguments(self):
        return self.text.startswith("(")

    @property
    def body(self):
        text = self.text[closing_bracket(self.text, 0) + 1 :] if self.has_arguments else self.text
        return re.sub(r"/\*.*?\*/|\\?\s+", " ", text, flags=re.S).strip()

    @property
    def is_library(self):
        """Shared by the whole game."""
        return "include" in self.file.parts

    def uses(self, name):
        return re.search(rf"\b{name}\b", self.body) is not None


@dataclass(eq=False)
class Node:
    kind: str
    data: dict
    parent: object
    start: int = 0  # in the text without macros
    named: int = 0
    end: int = 0
    place: tuple = None  # file and line
    written: tuple = None  # file, start and end
    spelled: tuple = None  # the same inside of macros
    macro: Macro = None  # nothing for its arguments
    children: list = field(default_factory=list)

    @property
    def name(self):
        return self.data.get("name", "")

    @property
    def operator(self):
        return self.data.get("opcode", "")

    @property
    def type(self):
        known = self.data.get("type", {})
        return known.get("desugaredQualType", known.get("qualType", ""))

    @property
    def refers_to(self):
        return self.data.get("referencedDecl", {})

    def parents(self):
        node = self
        while node := node.parent:
            yield node

    def walk(self):
        yield self
        for child in self.children:
            yield from child.walk()

    @cached_property
    def is_constant(self):
        """A number without variables."""
        if self.kind in LITERALS or self.refers_to.get("kind") == "EnumConstantDecl":
            return True
        if self.kind == "CStyleCastExpr" and self.type.endswith("*"):
            return False
        return self.kind in INSIDE_CONSTANTS and all(child.is_constant for child in self.children)


@dataclass
class Tree:
    text: str
    root: Node
    files: dict  # text as written
    places: list  # of every line
    macros: list
    variables: dict = field(default_factory=dict)  # by function

    def read(self, node):
        return self.text[node.start : node.end]

    def shown(self, node):
        file, start, end = node.written if node.macro else node.spelled
        return re.sub(r"\s+", " ", self.files[file][start:end])

    @cached_property
    def names_of_types(self):
        return {node.name: node.type for node in self.root.children if node.kind == "TypedefDecl"}

    def full_type(self, node):
        """Without typedef."""
        known, text = self.names_of_types, node.type
        while found := next((name for name in re.findall(r"(?<!struct )(?<!union )(?<!enum )\b[A-Za-z_]\w*", text)
                             if known.get(name, name) != name), None):  # fmt: skip
            text = re.sub(rf"(?<!struct )(?<!union )(?<!enum )\b{found}\b", known[found], text)
        return text

    def pointee(self, node):
        """Type behind a pointer."""
        kind = self.full_type(node)
        if kind.endswith("*"):
            return kind[:-1].rstrip()
        first = re.search(r"\((?!unnamed|anonymous)", kind)
        start, inside = first.start() if first else len(kind), None
        while found := POINTERS.match(kind, start):  # the innermost brackets
            start, inside = found.end(), found
        if not inside or kind[start] != ")":
            return ""
        others = inside[1].rpartition("*")[0].rstrip()
        if others:
            return f"{kind[: inside.start(1)]}{others}{kind[start:]}"
        return f"{kind[: inside.start()]}{kind[start + 1 :]}".replace(" [", "[")

    def field(self, node):
        """Declaration of a member."""
        return self.declared_fields[node.data["referencedMemberDecl"]]

    @cached_property
    def declared_fields(self):
        return {node.data["id"]: node for node in self.root.walk() if node.kind == "FieldDecl"}

    @cached_property
    def fields(self):
        """Names and types of fields."""
        records = {node.data["id"]: node for node in self.root.walk() if node.kind == "RecordDecl"}
        found = {f"{node.data['tagUsed']} {node.name}": node for node in records.values() if node.children}
        for node in self.root.children:
            if node.kind == "TypedefDecl" and node.children:
                record = records.get(node.children[0].data.get("decl", {}).get("id"))
                if record and record.children:
                    found.setdefault(node.type, record)
        return {
            name: [(child.name, self.full_type(child)) for child in node.children if child.kind == "FieldDecl"]
            for name, node in found.items()
        }

    @cached_property
    def values(self):
        """Constants by start and end."""
        found = {}
        for node in self.root.walk():
            if node.is_constant and not (node.parent and node.parent.is_constant):
                text = self.read(node).replace("\n", " ")
                found[node.start, node.end] = f"(long long)({text})"
        lines = [f"long long value_{number} = {text};" for number, text in enumerate(found.values())]
        code = compile_lines(self.text, lines, clang, "-emit-llvm", "-o", "-")
        known = {int(n): int(value) for n, value in re.findall(r"^@value_(\d+) = .*?global i64 (-?\d+)", code, re.M)}
        return {place: known.get(number) for number, place in enumerate(found)}

    def value(self, node):
        """Number of a constant expression."""
        node = bare(node)
        while node.is_constant:
            if (node.start, node.end) in self.values:
                return self.values[node.start, node.end]
            if node.kind == "IntegerLiteral":
                return int(node.data["value"])
            node = node.parent if node.parent.kind in ("ParenExpr", "ImplicitCastExpr") else Node("", {}, None)
        return None


def bare(node):
    while node.kind in ("ParenExpr", "ImplicitCastExpr", "ConstantExpr") and node.children:
        node = node.children[0]
    return node


def code_of(function):
    """Attributes can follow it."""
    return next((child for child in function.children if child.kind == "CompoundStmt"), None)


def outermost(node):
    while node.parent and node.parent.parent:
        node = node.parent
    return node


def closing_bracket(text, start):
    depth = 0
    for part in re.finditer(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[()]', text[start:]):
        depth += {"(": 1, ")": -1}.get(part[0], 0)
        if part[0] == ")" and not depth:
            return start + part.start()
    return start


def clang(text, *options):
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder, "text.c")
        source.write_bytes(text.encode("latin-1"))
        done = subprocess.run([*CLANG, *options, source], capture_output=True, encoding="latin-1")
    if done.returncode != 0:
        raise CompileError(done.stderr)
    return done.stdout


def compile_lines(text, lines, compiler, *options):
    """Leave out lines with mistakes."""
    lines, first = list(lines), text.count("\n") + 2
    while True:
        try:
            return compiler("\n".join([text, *lines]) + "\n", *options)
        except CompileError as error:
            numbers = {int(n) - first for n in re.findall(r"^[^\n:]*:(\d+):(?! warning)", str(error), re.M)}
            wrong = {number for number in numbers if 0 <= number < len(lines) and lines[number]}
            if not wrong:
                raise
            for number in wrong:
                lines[number] = ""


def original_path(name):
    path = Path(re.sub(r"^[A-Za-z]:", "", name).replace("\\", "/"))
    return path.relative_to(Path.cwd()) if path.is_relative_to(Path.cwd()) else path


def without_macros(file):
    """Preprocessed by Sony's program."""
    with tempfile.TemporaryDirectory() as folder:
        psyq(folder, ORIGINAL.gcc, "CPPPSX", *preprocessor_options(), str(file.resolve()), "out.i")
        lines = re.split(r"\r?\n", read(Path(folder, "out.i")))
    text, places, place = [], [], (file, 1)
    for line in lines:
        if marker := MARKER.fullmatch(line):
            place = (original_path(marker[2]), int(marker[1]))
        elif line.lstrip().startswith("#"):
            raise Unreadable(place, "only the original compiler reads this line")
        else:
            text.append(line)
            places.append(place)
            place = (place[0], place[1] + 1)
    return "\n".join(text), places


def directives_of(text):
    """Place, name and rest."""
    for found in DIRECTIVE.finditer(text):
        name, rest = re.match(r"\s*(\w*)\s*(.*)", re.sub(r"\\\r?\n", "", found[1]), re.S).groups()
        if name:
            yield found, name, rest


def macros_of(file, text):
    for directive, command, rest in directives_of(text):
        if command == "define":
            name = re.match(r"\w*", rest)[0]
            line = text.count("\n", 0, directive.start()) + 1
            yield Macro(file, line, directive.start(), directive.end(), name, rest[len(name) :])


@dataclass
class Place:
    file: Path
    line: int
    start: int
    end: int
    spelled: object = None  # inside of macros


class Places:
    """Files and lines are repeated."""

    def __init__(self, macros=()):
        self.macros, self.file, self.line = macros, None, 0

    def read(self, place):
        if "expansionLoc" in place:
            spelled, used = self.read(place["spellingLoc"]), self.read(place["expansionLoc"])
            used.spelled = spelled
            return used
        if "file" in place:
            self.file = original_path(place["file"])
        self.line = place.get("line", self.line)
        start = place.get("offset", 0)
        return Place(self.file, self.line, start, start + place.get("tokLen", 0))

    def macro_around(self, first, last, text):
        """The macro around both ends."""
        one, other = self.macro_at(first.spelled), self.macro_at(last.spelled)
        for inner, outer in (one, other), (other, one):
            if outer and (inner == outer or (outer.uses(inner.name) if inner else outer.has_arguments)):
                return outer
        return next((macro for macro in self.macros if macro.name == text), None)

    def end_of(self, place, files):
        """Behind the macro's arguments."""
        text = files.get(place.file, "")
        has_arguments = place.spelled and re.match(r"\s*\(", text[place.end :])
        if has_arguments and any(m.has_arguments for m in self.macros if m.name == text[place.start : place.end]):
            return closing_bracket(text, place.end) + 1
        return place.end

    def macro_at(self, place):
        return next((m for m in self.macros if m.file == place.file and m.start <= place.start < m.end), None)


def nodes_of(data, parent, places, files):
    node = Node(data.get("kind", ""), data, parent)
    for key, place in data.items():
        if key == "loc":
            node.named = places.read(place).start
        elif key == "range" and place["begin"]:
            first, last = places.read(place["begin"]), places.read(place["end"])
            node.start, node.end = first.start, last.end
            node.place = first.file, first.line
            node.written = node.spelled = first.file, first.start, places.end_of(last, files)
            if first.spelled and last.spelled and (first.file, first.start) == (last.file, last.start):
                node.macro = places.macro_around(first, last, files[first.file][first.start : first.end])
                if first.spelled.file == last.spelled.file in files:
                    node.spelled = first.spelled.file, first.spelled.start, last.spelled.end
        elif key in ("inner", "array_filler"):  # too few values
            written = [c for c in place if not c.get("isImplicit") and c.get("kind") != "ImplicitValueInitExpr"]
            node.children = [nodes_of(child, node, places, files) for child in written]
    return node


def tree_of(file):
    """Preprocessed code with original places."""
    text, lines = without_macros(file)
    try:
        if squeezed(clang(text, "-E", "-P", "-o", "-")) != squeezed(text):
            raise Unreadable((file, 1), "is read in another way by a modern compiler")
        dump = json.loads(clang(text, "-ast-dump=json"))
        written = subprocess.run(
            [*CLANG, "-undef", *DEFINES, "-I", "include", "-ast-dump=json", file],
            capture_output=True, encoding="latin-1", check=True,
        ).stdout  # fmt: skip
    except (CompileError, subprocess.CalledProcessError) as error:
        found = re.search(r":(\d+):\d+: (?:fatal )?error: (.*)", str(error))
        if isinstance(error, CompileError) and found:
            raise Unreadable(lines[int(found[1]) - 1], found[2]) from None
        raise Unreadable((file, 1), "is read in another way by a modern compiler") from None
    paths = dict.fromkeys([file, *(place[0] for place in lines)])
    if missing := next((path for path in paths if not path.is_file()), None):
        raise Unreadable((file, 1), f"{missing} does not exist")
    files = {path: read(path) for path in paths}
    macros = [macro for path, content in files.items() for macro in macros_of(path, content)]
    root, original = nodes_of(dump, None, Places(), {}), nodes_of(json.loads(written), None, Places(macros), files)
    for one, other in zip(root.walk(), original.walk()):
        if one.kind != other.kind or len(one.children) != len(other.children):
            raise Unreadable(other.place or (file, 1), "is read in another way by a modern compiler")
        one.place, one.written, one.spelled, one.macro = other.place, other.written, other.spelled, other.macro
        if one.macro and is_written(files, one, text):
            one.macro = None
    return Tree(text, root, files, lines, macros)


def is_written(files, node, text):
    """Comes from a macro argument."""
    file, start, end = node.spelled
    in_definition = file == node.macro.file and node.macro.start <= start < node.macro.end
    return not in_definition and squeezed(files[file][start:end]) == squeezed(text[node.start : node.end])
