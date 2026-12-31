"""Compare code without its parts."""
import re
import tempfile
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from functools import partial
from itertools import zip_longest
from pathlib import Path

from c_calculations import CALCULATIONS, is_only_sum, shorter, without_guests
from c_rules import (
    COMPARISONS, CONDITIONS, LOOPS, STEPS, base_of, condition_of, decided, index_of, is_expression, is_logical,
    is_named, is_number, is_ram, numbers_in, same,
)  # fmt: skip
from c_tree import bare, clang, closing_bracket, code_of, compile_lines, outermost, squeezed
from c_variables import is_assignment, is_statement, is_void_cast, part_of, variables_at
from compile_c import psyq

QUESTIONABLE = {
    "trick": "only the original compiler needs it",
    "superfluous": "nothing changes without it",
    "constant": "variable that is a constant, the bytes need it",
    "copy": "copy of a variable, the bytes need it",
}
# Without undefined behaviour
MODERN = ["-O2", "-emit-llvm", "-discard-value-names", "-fwrapv", "-relaxed-aliasing", "-fno-inline",
          "-fno-delete-null-pointer-checks", "-o", "-"]  # fmt: skip
NOT_LEFT_OUT = ("NullStmt", "DeclStmt", "LabelStmt", "CaseStmt", "DefaultStmt", "BreakStmt", "CompoundStmt")
NEIGHBOURS = 4
CHARACTERS = 100_000  # for one run


@dataclass(frozen=True)
class Change:
    kind: str
    node: object
    parts: tuple  # start, end and new text
    note: str = ""
    is_proven: bool = False


def whole(kind, node, text="", note="", is_proven=False):
    return Change(kind, node, ((node.start, node.end, text),), note, is_proven)


# What can be left out


def changes(tree, function):
    nodes = list(living(tree, code_of(function)))
    for node in nodes:
        yield from without_statement(tree, node)
        yield from without_pair(tree, node)
        yield from with_one_round(tree, node)
        yield from with_fixed_condition(tree, node)
        yield from without_case(node)
        yield from with_other_index(tree, node)
        yield from without_operation(node)
        yield from without_detour(node)
        yield from without_cast(node)
        yield from without_first_value(tree, node)
        yield from without_macro_loop(node)
    for node in nodes:
        yield from with_shorter_calculation(tree, node)
    yield from without_variables(tree, function)


def living(tree, node):
    """Without switched off code."""
    yield node
    result, dead = decided(tree, condition_of(node)) if node.kind in CONDITIONS else None, []
    if result is not None and node.kind in ("IfStmt", "ConditionalOperator"):
        dead = node.children[2:] if result else node.children[1:2]
    elif result is False and node.kind in ("WhileStmt", "ForStmt"):
        dead = node.children[-1:]
    for child in node.children:
        if child not in dead:
            yield from living(tree, child)


def is_whole_statement(node):
    around = node.parent.kind in ("CompoundStmt", "LabelStmt", "DefaultStmt", *CONDITIONS)
    if node.kind in NOT_LEFT_OUT or node.kind.endswith("Decl") or not node.end or is_void_cast(bare(node)):
        return False
    if node.kind == "ReturnStmt" and not node.children and node is node.parent.children[-1]:
        return False
    return is_statement(node) if is_expression(node) else around or node is node.parent.children[-1]


def is_empty(node):
    return node.kind == "CompoundStmt" and not node.children


def without_statement(tree, node):
    if node.kind == "IfStmt" and len(node.children) == 3 and is_empty(node.children[2]):
        yield Change("statement", node.children[2], ((node.children[1].end, node.children[2].end, ""),))
    if is_whole_statement(node):
        has_end = tree.text[node.end :].lstrip().startswith(";")
        yield whole("statement", node, "" if has_end else ";")


def without_pair(tree, block):
    """Statements that cancel each other."""
    if block.kind != "CompoundStmt":
        return
    for number, one in enumerate(block.children):
        for other in block.children[number + 1 : number + 1 + NEIGHBOURS]:
            if stored := changed_by(other) and value_for(tree, changed_by(other), one):
                without_other = other.start, other.end, ""
                if one.kind != "DeclStmt":
                    yield Change("two statements", one, ((one.start, one.end, ""), without_other))
                for operand in bare(stored).children:
                    parts = (stored.start, operand.start, "("), (operand.end, stored.end, ")"), without_other
                    yield Change("two statements", one, parts)


def value_for(tree, place, statement):
    """What the statement stores there."""
    if statement.kind == "DeclStmt":
        number = place.refers_to.get("id")
        values = [one.children[-1] for one in statement.children if one.children and one.data["id"] == number]
    else:
        changed = changed_by(statement)
        values = [statement.children[-1]] if changed and same(tree, changed, place) else []
    return values[0] if values else None


def changed_by(node):
    if is_assignment(node) or node.kind == "UnaryOperator" and node.operator in STEPS:
        return node.children[0]
    return None


def with_fixed_condition(tree, node):
    condition = condition_of(node)
    fixed = [condition] if condition is not None else list(node.children) if is_logical(node) else []
    if node.kind == "BinaryOperator" and node.operator in COMPARISONS:
        fixed.append(node)
    for part in fixed:
        if part.kind and not part.is_constant:
            numbers = [case.children[0] for case in node.walk() if case.kind == "CaseStmt"][:8]
            texts = [tree.read(number) for number in numbers] + ["0x5A5A5A5A"] if node.kind == "SwitchStmt" else "10"
            for text in texts:
                yield whole("condition", part, fixed_at(tree, part, text))


def fixed_at(tree, condition, number):
    has_effect = any(
        changed_by(part) or part.kind == "CallExpr" or "volatile" in part.type for part in condition.walk()
    )
    return f"(({tree.read(condition)}), {number})" if has_effect else f"({number})"


def without_case(node):
    """Cases without own code."""
    if node.kind == "CaseStmt" and node.parent.kind == "CompoundStmt":
        last = node
        while last.kind == "CaseStmt":
            last = last.children[-1]
        if last.kind in ("BreakStmt", "DefaultStmt"):
            yield Change("case", node, ((node.start, last.end if last.kind == "BreakStmt" else last.start, ""),))


def with_other_index(tree, node):
    """i[array], (&x)[0] and (array + 1)[i - 1]"""
    if node.kind != "ArraySubscriptExpr":
        return
    base, index = base_of(tree, node), index_of(tree, node)
    if index is node.children[0]:
        yield whole("order", node, f"({tree.read(base)})[{tree.read(index)}]")
    place = bare(base)
    if place.kind == "UnaryOperator" and place.operator == "&":
        yield whole("operation", node, f"({tree.read(place.children[0])})")
    if place.kind == "BinaryOperator":
        first, moved = tree.read(base_of(tree, place)), tree.read(index_of(tree, place))
        text = f"({first})[({tree.read(index)}) {place.operator} ({moved})]"
        yield whole("operation", node, text, is_proven=not index.is_constant)
        for number in bare(index).children:
            yield whole("operation", node, f"({first})[{tree.read(number)}]")


def with_shorter_calculation(tree, node):
    for text in without_guests(tree, node):
        yield whole("operation", node, f"({text})", is_proven=is_only_sum(node))
    for text in shorter(tree, node):
        yield whole("shorter", node, f"({text})", f" as {text}", is_only_sum(node))


def with_one_round(tree, loop):
    if loop.kind not in LOOPS:
        return
    condition = condition_of(loop)
    if loop.kind == "DoStmt":
        if not condition.is_constant or tree.value(condition):
            yield Change("loop", loop, ((condition.start, condition.end, fixed_at(tree, condition, "0")),))
        return
    start = tree.text.index("(", loop.start)
    end = closing_bracket(tree.text, start)
    parts = tree.text[start + 1 : end]
    if loop.kind == "ForStmt":
        first, condition, step = split_header(parts)
    else:
        first, condition, step = "", parts, ""
    round_ = f"for ({first}; once__ && ({condition or 1}); once__ = 0{',' if step.strip() else ''} {step})"
    yield Change("loop", loop, ((loop.start, end + 1, f"{{ int once__ = 1; {round_}"), (loop.end, loop.end, ";}")))


def split_header(text):
    """Parts of a for loop."""
    parts, start, depth = [], 0, 0
    for found in re.finditer(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[{};]', text):
        depth += {"{": 1, "}": -1}.get(found[0], 0)
        if found[0] == ";" and not depth:
            parts.append(text[start : found.start()])
            start = found.end()
    return *parts, text[start:]


def without_operation(node):
    if node.is_constant or not is_number(node.type):
        if node.kind == "BinaryOperator" and node.type.endswith("*") and node.operator in ("+", "-"):
            place = next(side for side in node.children if side.type.endswith("*"))
            yield Change("operation", node, ((node.start, place.start, "("), (place.end, node.end, ")")))
        return
    if node.kind == "BinaryOperator" and node.operator in CALCULATIONS:
        operands = [part for side in node.children for part in (side, *bare(side).children)]
        for operand in operands:
            if is_number(operand.type):
                yield Change("operation", node, ((node.start, operand.start, "("), (operand.end, node.end, ")")))
        yield whole("operation", node, "0")
    if node.kind == "UnaryOperator" and node.operator in ("-", "~", "!"):
        inner = bare(node.children[0])
        if inner.kind == "UnaryOperator" and inner.operator == node.operator:
            inner = inner.children[0]
        yield Change("operation", node, ((node.start, inner.start, "("), (inner.end, node.end, ")")))


def without_detour(node):
    """*&x and &*x"""
    inner = bare(node.children[0]) if node.kind == "UnaryOperator" and node.operator in ("*", "&") else node
    if inner.kind == "UnaryOperator" and {node.operator, inner.operator} == {"*", "&"}:
        value = inner.children[0]
        yield Change("operation", node, ((node.start, value.start, "("), (value.end, node.end, ")")))


def without_cast(node):
    if node.kind == "CStyleCastExpr" and not is_void_cast(node):
        yield Change("cast", node, ((node.start, node.children[0].start, ""),))


def without_first_value(tree, node):
    if node.kind == "VarDecl" and node.data.get("init") and node.data.get("storageClass") != "static":
        name_end = node.start + tree.text[node.start : node.children[0].start].rindex("=")
        yield Change("first value", node, ((name_end, node.end, ""),))


def without_macro_loop(node):
    if node.kind == "DoStmt" and node.macro and node.children[1].is_constant:
        yield Change(
            "macro loop", node, ((node.start, node.children[0].start, ""), (node.children[0].end, node.end, ""))
        )


def without_variables(tree, function):
    for variable in variables_at(tree, function).values():
        if not variable.is_static:
            yield from without_array(tree, variable)
            texts = {squeezed(tree.read(bare(value))) if value else "" for value in variable.values}
            if len(texts) == 1:
                yield from without_variable(tree, variable, variable.writes, variable.reads)
            elif len(texts) > 1:
                yield from without_each_value(tree, variable)


def without_array(tree, variable):
    """Variables instead of elements."""
    node, ways = variable.node, [part_of(use) for use in (*variable.reads, *variable.uses)]
    written = tree.text[node.named : node.end]
    has_type_name = tree.full_type(node).endswith("]") and re.fullmatch(r"\w+\s*(=.*)?", written, re.S)
    is_simple = has_type_name or re.fullmatch(r"\w+\s*\[[^\[\]]*\]\s*(=.*)?", written, re.S)
    if is_simple and ways and all(len(way) == 1 and way[0] for _, way in ways):
        values = [tree.read(value) for value in node.children[0].children] if node.children else []
        stars = re.search(r"[*\s]*$", tree.text[: node.named])[0]
        size = max(len(values), *(int(way[0]) + 1 for _, way in ways))
        names = [f"{node.name}__{number}" for number in range(size)]
        if node.children:
            names = [f"{name} = {value}" for name, value in zip_longest(names, values, fillvalue="0")]
        parts = [(part.start, part.end, f"{node.name}__{way[0]}") for part, way in ways]
        first = f"{node.name}; __typeof__({node.name}[0]) " if has_type_name else ""
        yield Change("array", node, ((node.named, node.end, first + f", {stars}".join(names)), *parts))


def without_each_value(tree, variable):
    """One variable for several things."""
    for write, value in zip(variable.writes, variable.values):
        after = [other.start for other in variable.writes if other.start > write.start]
        reads = [read for read in variable.reads if write.end <= read.start < min(after, default=read.start + 1)]
        if value and reads:
            yield from without_variable(tree, variable, [write], reads)


def without_variable(tree, variable, writes, reads):
    write = writes[0]
    if len(write.children) != (1 if write.kind == "VarDecl" else 2) or write.operator not in ("", "="):
        return
    source, known = bare(write.children[-1]), variables_at(tree, write)
    kind = "constant" if source.is_constant or is_address(source, known) else "copy"
    if kind == "copy" and source.refers_to.get("id") not in known:
        return
    parts = [(use.start, use.end, f"({tree.read(source)})") for use in reads]
    for write in writes:
        if write.kind == "VarDecl":
            parts.append((write.start + tree.text[write.start : write.children[0].start].rindex("="), write.end, ""))
        elif is_statement(write):
            parts.append((write.start, write.end, "0"))
        else:
            parts.append((write.start, write.children[1].start, ""))
    yield Change(kind, variable.node if len(writes) == len(variable.writes) else writes[0], tuple(parts))


def is_address(node, variables):
    if node.kind == "UnaryOperator" and node.operator == "&":
        return bare(node.children[0]).refers_to.get("id") in variables
    return node.type.endswith("]") and node.refers_to.get("id") in variables


# Compare


def without_code(tree):
    """Only the declarations."""
    text, last = [], 0
    for node in tree.root.children:
        if node.kind == "FunctionDecl" and code_of(node):
            start = code_of(node).start
            parameters = [child for child in node.children if child.kind == "ParmVarDecl"]
            is_typed = all(tree.text[one.start : one.end] != one.name for one in parameters)
            if is_typed and tree.text[:start].rstrip().endswith(")") and not node.data.get("inline"):
                text += [tree.text[last:start], ";", "\n" * tree.text.count("\n", start, node.end)]
                last = node.end
    return "".join([*text, tree.text[last:]])


def text_of(tree, function, parts, name):
    """Changed function in one line."""
    start = function.named
    text, last = [re.sub(r"\b(static|extern)\b", "", tree.text[function.start : start])], start
    for part in sorted([(start, start + len(function.name), name), *parts]):
        if part[0] < last:
            return ""
        text += [tree.text[last : part[0]], part[2]]
        last = part[1]
    text.append(tree.text[last : function.end])
    return "".join(text).replace("\n", " ")


def modern_code(text, lines, fill="pattern"):
    """Functions by name."""
    code = compile_lines(text, lines, clang, *MODERN, f"-ftrivial-auto-var-init={fill}")
    contents = dict(re.findall(r"^(@[\w.$]+) = (?:private|internal) (.*)$", code, re.M))
    found = {}
    for name, body in re.findall(r"^define [^\n]*?@(\w+__\d+)\((.*?)^}", code, re.M | re.S):
        body = re.sub(r"(, )?![\w.]+ !\d+|#\d+|; preds = .*", "", body)
        body = re.sub(r"\[ [^\]]* \](, \[ [^\]]* \])+", lambda m: ", ".join(sorted(re.findall(r"\[ [^\]]* \]", m[0]))), body)
        body = re.sub(r"@[\w.$]+", lambda m: contents.get(m[0], m[0]) if is_shared(m[0]) else m[0], body)
        found[name] = body.replace(name, name.rpartition("__")[0])
    return found


def is_shared(name):
    """Text and tables get numbers."""
    return name.startswith(("@.str", "@switch.table", "@__const"))


def original_code(compiler):
    def compile_text(text):
        with tempfile.TemporaryDirectory() as folder:
            Path(folder, "out.i").write_bytes(text.encode("latin-1"))
            flags = (*compiler.flags, f"-G{compiler.small_data}")
            psyq(folder, compiler.gcc, "CC1PSX", "-quiet", *flags, "out.i", "-o", "out.s")
            return Path(folder, "out.s").read_text(encoding="latin-1")

    def functions(text, lines):
        assembly = compile_lines(text, lines, compile_text)
        found = {}
        for name, body in re.findall(r"^\t\.ent\t(\w+__\d+)\n(.*?)^\t\.end\t\1$", assembly, re.M | re.S):
            labels = {}
            body = re.sub(r"\$L\d+", lambda m: labels.setdefault(m[0], f"$L{len(labels)}"), body)
            found[name] = re.sub(r"\b(\w+)\.\d+\b", r"\1", body).replace(name, name.rpartition("__")[0])
        return found

    return functions


def fixed_addresses(code):
    """Calculated by the modern compiler."""
    return {int(number) for number in re.findall(r"inttoptr \(i32 (-?\d+) to ptr\)", code) if is_ram(int(number))}


def equal_changes(tree, function, tried, code_of):
    """Changes with the same code."""
    text = without_code(tree)
    lines = [
        text_of(tree, function, change.parts, f"{function.name}__{number}") for number, change in enumerate(tried, 1)
    ]
    unchanged = text_of(tree, function, (), f"{function.name}__0")
    size = max(CHARACTERS // len(unchanged), 10)

    def equal_from(start):
        code = code_of(text, [unchanged, *lines[start : start + size]])
        return [
            change
            for number, change in enumerate(tried[start : start + size], start + 1)
            if code.get(f"{function.name}__{number}") == code[f"{function.name}__0"]
        ]

    with ThreadPoolExecutor(4) as pool:
        return [change for found in pool.map(equal_from, range(0, len(lines), size)) for change in found]


def functions_of(tree):
    return [node for node in tree.root.children if node.kind == "FunctionDecl" and node.end and code_of(node)]


def leave_out(tree, compiler):
    """Parts without a meaning."""
    for function in functions_of(tree):
        yield from without_meaning(tree, function, compiler)


def without_meaning(tree, function, compiler):
    tried = list(changes(tree, function))
    same_meaning = equal_changes(tree, function, tried, modern_code)
    same_meaning = equal_changes(tree, function, same_meaning, partial(modern_code, fill="zero"))
    same_meaning = [change for change in tried if change in same_meaning or change.is_proven]
    same_bytes = {id(change) for change in equal_changes(tree, function, same_meaning, original_code(compiler))}
    unchanged = text_of(tree, function, (), f"{function.name}__0")
    if fixed_addresses(modern_code(without_code(tree), [unchanged]).get(f"{function.name}__0", "")):
        yield "address", function, "calculated"
    as_short = {change.node for change in same_meaning if change.kind == "shorter" and id(change) in same_bytes}
    found = []
    for change in same_meaning:
        node = change.node
        if any(is_inside(node, other) for other in found) or change.kind == "shorter" and node in as_short:
            continue
        rule = change.kind if change.kind in QUESTIONABLE else "trick"
        if change.kind == "loop":
            rule = "option" if any(is_named(number) for number in numbers_in(condition_of(node))) else "once"
        elif id(change) in same_bytes:
            if is_harmless(tree, change):
                continue
            rule = "superfluous"
        if rule != "option":  # more can be inside
            found.append(node)
        yield rule, node, change.kind + change.note


def is_on_stack(tree, copy, compiler):
    """Alone in a function."""
    kind = copy.data["type"]["qualType"]
    has_own_types = any(node.kind in ("RecordDecl", "TypedefDecl") for node in outermost(copy).walk())
    if "(" in kind or has_own_types:
        return False
    code = original_code(compiler)(without_code(tree), [f"void alone__0(void) {{ __typeof__({kind}) copy; }}"])
    return "vars= 0" not in code["alone__0"]


def has_stores(tree, copy, compiler):
    """Every write of an unread variable."""
    function = outermost(copy)
    texts = [text_of(tree, function, (), f"{function.name}__0")]
    for number, write in enumerate(variables_at(tree, copy)[copy.data["id"]].writes, 1):
        start, text = write.start, "0" if is_statement(write) else ""
        if write.kind == "VarDecl":
            start += tree.text[write.start : write.children[0].start].rindex("=")
        end = write.end if text or write.kind == "VarDecl" else write.children[1].start
        texts.append(text_of(tree, function, ((start, end, text),), f"{function.name}__{number}"))
    code = original_code(compiler)(without_code(tree), texts)
    names = [f"{function.name}__{number}" for number in range(len(texts))]
    unchanged, *others = [len(re.findall(r"^\ts[bhw][lr]?\t", code[name], re.M)) for name in names]
    return all(stores < unchanged for stores in others)


def is_inside(node, other):
    return other.start <= node.start and node.end <= other.end


def is_harmless(tree, change):
    node = change.node
    if change.kind == "cast":
        return node.macro or tree.full_type(node) != tree.full_type(node.children[0])
    if node.operator in ("<<", ">>") and tree.value(node.children[1]) == 0:
        return True
    from_macro = node.macro or any(
        leaf.macro or leaf.refers_to.get("kind") == "EnumConstantDecl" for leaf in node.walk()
    )
    always = "constant", "copy", "macro loop", "case", "array"
    return change.kind in always or change.kind == "operation" and from_macro
