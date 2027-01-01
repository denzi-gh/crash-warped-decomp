"""Forbidden and questionable C code."""
import re
from dataclasses import dataclass, replace
from itertools import takewhile
from pathlib import Path

from c_tree import bare, code_of, outermost, squeezed
from c_variables import STEPS, is_assignment, is_statement, is_void_cast, part_of, target_of, variables_at

FORBIDDEN = {
    "assembly": "inline assembly",
    "once": "loop that runs once",
    "condition": "condition with a fixed result",
    "effect": "statement without effect",
    "unused": "variable that nobody needs",
    "offset": "offset instead of a field",
    "address": "fixed RAM address",
    "name": "name from a decompiler",
}
QUESTIONABLE = {
    "goto": "goto",
    "volatile": "volatile",
    "const": "promise that nobody changes it",
    "register": "register",
    "union": "union",
    "void": "result thrown away",
    "extension": "extension of the compiler",
    "casts": "more than two casts",
    "pointer": "calculated pointer",
    "index": "number instead of a field",
    "size": "array without its size",
    "hardware": "number that looks like an address",
    "option": "switched by a constant",
    "unread": "result that nobody needs",
    "rest": "part of a variable that nobody needs",
    "dead": "copy that nobody needs",
    "assignment": "assignment inside an expression",
    "comma": "comma between expressions",
    "truth": "calculation with a comparison",
    "block": "block without a reason",
    "switch": "switch with one case",
    "prototype": "function without parameter list",
    "unknown": "struct with unknown fields",
    "number": "variable with a number for a name",
    "double": "same statements before the same end",
}

REGISTER = r"(v[01]|a[0-3]|t\d|s[0-8]|k[01]|f\d+|zero|at|ra|gp|sp|fp|hi|lo)"
DECOMPILER_NAMES = re.compile(
    # Ghidra
    r"([a-z]{1,4}Var\d+|[a-z]{0,3}local_(res)?([0-9a-f]|(?=\w*\d)[0-9a-f]{2,4})|param_\d+|astruct)(_\d*)?"
    r"|_?(DAT|FUN|LAB|SUB)_[0-9a-f]{4,}|(register|stack)0x\w+|field\d+_0x\w+"
    r"|switchD_\w+|caseD_\w+"
    rf"|[a-z]{{1,3}}Stack_?[0-9a-f]+|[a-z]{{1,4}}Ram[0-9a-f]+|in_({REGISTER}|stack_\w+)|(extraout|unaff)_\w+"
    r"|(CONCAT|SUB|SEXT|ZEXT)\d\d|PTR_\w+_[0-9a-f]{8}|(joined|code)_r0x\w+|undefined\d*"
    # m2c
    rf"|(temp|var|phi)_({REGISTER}|ret|cc|cond)(_\w+)?|sp[0-9A-F]{{1,3}}|arg[0-9A-F](_\d+)?|arg_sp\w+|saved_reg_\w+"
    r"|M2C_\w+|unksp\w*|(block|loop|dummy_label)_\d+"
    # permuter
    r"|new_var\d*|PERM_\w+"
    # IDA
    r"|(sub|loc|locret|dword|word|byte|off|asc|stru)_[0-9A-F]{4,8}|unk_[0-9A-F]{5,8}|_(BYTE|WORD|DWORD)"
    # any other
    r"|(?!func_|D_|jtbl_)\w+_80[0-9A-Fa-f]{6}"
)
DECOMPILER_TYPES = re.compile(r"code|uint|ushort|uchar|byte|sbyte|word|dword")
HEX = r"_?(0x)?(?=[0-9a-f]*\d)[0-9a-f]+"  # with a digit
NUMBERED_NAMES = re.compile(
    rf"[vatskf]\d|ra|gp|fp|sp|(reg|tmp|temp|ret|val|result)_{REGISTER}|[vatskf]\d+_\w+|[rv]\d+|unk\d*"
    rf"|[a-z]*(var|tmp|temp|local|stack)({HEX}|_?[a-f])|(reg|ret|val){HEX}|tmp|temp|var|new_?var", re.I,
)  # fmt: skip
UNKNOWN_NAMES = re.compile(
    r"_?((unk|unknown|unused|pad)_?(0x)?[0-9A-F]*|(field|word|byte|half|f|x)_?(0x)?[0-9A-F]+)"
    rf"|_?(unk|unknown|unused|pad|field\d*|word|byte|half|f|x|m|off|offset){HEX}|_{HEX}"
)
LOOPS = ("WhileStmt", "DoStmt", "ForStmt")
CONDITIONS = {"IfStmt": 0, "SwitchStmt": 0, "WhileStmt": 0, "ConditionalOperator": 0, "DoStmt": 1, "ForStmt": 2}
ASSEMBLY = ("GCCAsmStmt", "FileScopeAsmDecl", "AsmLabelAttr", "SectionAttr")  # the compiler copies their text
COPROCESSOR = Path("include/gte.h")
USERS = "func_80019180", "func_800192F8"
SONY = {
    "gte_rtps": '"nop; nop; cop2 0x0180001"',
    "gte_rtpt": '"nop; nop; cop2 0x0280030"',
}
OWN = {  # one instruction each
    "set_xy0": '"mtc2 %0, $0" : : "r"()',
    "set_z0": '"mtc2 %0, $1" : : "r"()',
    "set_xy1": '"mtc2 %0, $2" : : "r"()',
    "set_z1": '"mtc2 %0, $3" : : "r"()',
    "set_xy2": '"mtc2 %0, $4" : : "r"()',
    "set_z2": '"mtc2 %0, $5" : : "r"()',
    "get_flags": '"cfc2 %0, $31" : "=r"()',
    "get_sz1": '"mfc2 %0, $17" : "=r"()',
    "get_sz2": '"mfc2 %0, $18" : "=r"()',
    "get_sz3": '"mfc2 %0, $19" : "=r"()',
    "store_sxy0": '"swc2 $12, %0" : "=m"()',
    "store_sxy1": '"swc2 $13, %0" : "=m"()',
    "store_sxy2": '"swc2 $14, %0" : "=m"()',
}
EXTENSIONS = ("StmtExpr", "AddrLabelExpr", "IndirectGotoStmt", "BinaryConditionalOperator", "CompoundLiteralExpr")
DOUBLED = 2  # before the same end
LABELS = ("CaseStmt", "DefaultStmt", "LabelStmt")
LEFT_AWAY = {"FunctionDecl": "return", "SwitchStmt": "break", **dict.fromkeys(LOOPS, "continue")}
ENDS = {
    "ReturnStmt": ("FunctionDecl",),
    "GotoStmt": ("FunctionDecl",),
    "BreakStmt": ("SwitchStmt", *LOOPS),
    "ContinueStmt": LOOPS,
}
COMPARISONS = ("==", "!=", "<", ">", "<=", ">=")
TEXTS = ("char", "void")
BYTES = (*TEXTS, "signed char", "unsigned char")
DECLARATIONS = (
    "VarDecl",
    "ParmVarDecl",
    "FunctionDecl",
    "FieldDecl",
    "TypedefDecl",
    "RecordDecl",
    "EnumDecl",
    "EnumConstantDecl",
    "LabelStmt",
)


def same(tree, one, other):
    return squeezed(tree.read(bare(one))) == squeezed(tree.read(bare(other)))


def condition_of(node):
    return node.children[CONDITIONS[node.kind]] if node.kind in CONDITIONS else None


def statements(block):
    return [child for child in block.children if child.kind != "NullStmt"] if block.kind == "CompoundStmt" else [block]


def is_logical(node):
    return node.kind == "BinaryOperator" and node.operator in ("&&", "||")


def numbers_in(node):
    return [leaf for leaf in node.walk() if leaf.is_constant and not leaf.children]


def is_named(number):
    """Somebody can change it elsewhere."""
    macro = number.macro
    if macro and not macro.has_arguments and not re.search(r"\b(if|do|while|for|switch)\b|[;{}]", macro.body):
        return macro.name not in ("NULL", "TRUE", "FALSE")
    return bool(number.refers_to)


def is_argument(node, macro):
    """Chosen by the macro's user."""
    return node.macro is None or node.macro != macro and not macro.uses(node.macro.name)


# Assembly and extensions


def assembly(tree, node):
    if node.kind in ASSEMBLY:
        if is_for_coprocessor(tree, node):
            operands = (part for part in node.children if any(does_something(inner) for inner in part.walk()))
            yield from (("assembly", operand) for operand in operands)
        else:
            yield "assembly", node


def is_for_coprocessor(tree, node):
    """Exactly a macro of the lists."""
    macro = node.macro
    if not macro or macro.file != COPROCESSOR or outermost(node).name not in USERS:
        return False
    text = (SONY | OWN).get(macro.name)
    around = "".join(tree.text[start:end] for start, end in around_operands(node))
    parameter = re.match(r"\((\w*)\)", macro.text)
    if not parameter or bool(parameter[1]) != bool(node.children):
        return False
    body = re.sub(rf"\b{parameter[1]}\b", "", macro.body, count=1)
    return text and squeezed(around) == squeezed(body) == squeezed(f"__asm__ volatile({text})")


def around_operands(node):
    ends = [node.start, *(operand.end for operand in node.children)]
    return zip(ends, [*(operand.start for operand in node.children), node.end])


def extensions(tree, node):
    declared = node.data.get("type", {}).get("qualType", "") if node.kind in DECLARATIONS else ""
    if node.kind in EXTENSIONS or node.kind.endswith("Attr") and node.kind not in ASSEMBLY:
        yield "extension", node
    elif "typeof" in declared or re.search(r"\[[A-Za-z(]", declared) or node.data.get("isGNURange"):
        yield "extension", node
    elif node.data.get("inline") or re.match(r"__builtin|alloca$", node.refers_to.get("name", "")):
        yield "extension", node


# Conditions and loops


def conditions(tree, node):
    condition = condition_of(node)
    found = []
    if condition is not None and condition.is_constant and node.kind != "DoStmt":
        if node.kind not in ("WhileStmt", "ForStmt") or not tree.value(condition):
            found.append(condition)
    if is_logical(node) and not node.is_constant:
        found += [side for side in node.children if side.is_constant]
    for constant in found:
        if any(is_named(number) for number in numbers_in(constant)):
            yield "option", constant
        elif not is_chosen(node, constant):
            yield "condition", constant


def decided(tree, condition):
    """Result without any variable."""
    condition = bare(condition)
    if condition.is_constant:
        return bool(tree.value(condition))
    if is_logical(condition):
        is_enough = condition.operator == "||"
        return is_enough if is_enough in [decided(tree, side) for side in condition.children] else None
    if condition.kind == "UnaryOperator" and condition.operator == "!":
        result = decided(tree, condition.children[0])
        return None if result is None else not result
    return None


def is_chosen(node, constant):
    """Decided by a macro argument."""
    macro = node.macro
    if not macro or not any(is_argument(number, macro) for number in numbers_in(constant)):
        return False
    if is_argument(bare(constant), macro):
        return not any(is_argument(child, macro) for child in node.children if child is not constant)
    return True


def one_round(tree, node):
    if node.kind == "DoStmt" and node.children[1].is_constant and not tree.value(node.children[1]):
        if not (node.macro and holds_together(node)):
            yield "once", node
    elif node.kind in LOOPS and not {"next", "continue"} & exits(tree, body_of(node)):
        yield "once", node


def body_of(loop):
    return loop.children[0 if loop.kind == "DoStmt" else -1]


def exits(tree, node):
    """Where a statement goes on."""
    if node.kind in ("BreakStmt", "ContinueStmt"):
        return {node.kind.removesuffix("Stmt").lower()}
    if node.kind in ("ReturnStmt", "GotoStmt", "IndirectGotoStmt"):
        return set()
    if node.kind in ("LabelStmt", "CaseStmt", "DefaultStmt"):
        return exits(tree, node.children[-1])
    if node.kind == "IfStmt":
        other = exits(tree, node.children[2]) if len(node.children) > 2 else {"next"}
        return exits(tree, node.children[1]) | other
    if node.kind == "SwitchStmt":
        return exits(tree, node.children[-1]) - {"break"} | {"next"}
    if node.kind != "CompoundStmt":
        return {"next"}
    found = {"next"}
    for child in node.children:
        if "next" in found or any(part.kind in ("LabelStmt", "CaseStmt", "DefaultStmt") for part in child.walk()):
            found = found - {"next"} | exits(tree, child)
    return found


def holds_together(loop):
    """Macros with several statements."""
    inside = statements(loop.children[0])
    return (
        len(inside) > 1
        and all(statement.macro for statement in inside)
        or any(statement.kind in CONDITIONS or statement.kind == "DeclStmt" for statement in inside)
    )


# Code without effect


def does_something(node):
    node = bare(node)
    if "volatile" in node.type or is_assignment(node) or node.kind in ("CallExpr", "StmtExpr", "GCCAsmStmt"):
        return True
    if node.kind == "UnaryOperator" and node.operator in STEPS:
        return True
    if is_void_cast(node):
        return does_something(node.children[0])
    if node.kind == "BinaryOperator" and node.operator == ",":
        return True  # its sides are statements
    if is_logical(node):
        return does_something(node.children[1])
    if node.kind == "ConditionalOperator":
        return any(does_something(side) for side in node.children[1:])
    return False


def is_expression(node):
    return "type" in node.data and not node.kind.endswith("Decl")


def is_nothing(tree, node):
    """Macro that is switched off."""
    return node.macro and squeezed(tree.read(bare(node))) == "(void)0"


def effects(tree, node):
    if is_nothing(tree, node):
        return
    if is_expression(node) and is_statement(node) and not does_something(node):
        yield "void" if is_void_cast(bare(node)) and not bare(bare(node).children[0]).is_constant else "effect", node
    if is_assignment(node) and node.operator == "=" and same(tree, node.children[0], uncast(tree, node.children[1])):
        yield "effect", node
    if node.kind == "IfStmt" and len(node.children) == 2 and not statements(node.children[1]):
        yield "effect", node


def uncast(tree, node):
    """Without casts that change nothing."""
    node = bare(node)
    while node.kind == "CStyleCastExpr" and tree.full_type(node) == tree.full_type(node.children[0]):
        node = bare(node.children[0])
    return node


# Addresses


def is_calculation(tree, node):
    """Changes an address."""
    if node.kind == "CStyleCastExpr":
        return bool(tree.pointee(node))
    if node.kind in ("BinaryOperator", "CompoundAssignOperator"):
        return node.operator in ("+", "-", "+=", "-=") and bool(tree.pointee(node))
    return node.kind == "ArraySubscriptExpr"


def base_of(tree, node):
    return next(child for child in node.children if tree.pointee(child))


def index_of(tree, node):
    return next(child for child in node.children if child is not base_of(tree, node))


def goes_on(tree, node):
    """The address changes further outside."""
    while True:
        parent = node.parent
        if is_calculation(tree, parent) and (parent.kind == "CStyleCastExpr" or base_of(tree, parent) is node):
            return True
        is_loaded = parent.data.get("castKind") == "LValueToRValue"
        if is_loaded or parent.kind not in ("ParenExpr", "ImplicitCastExpr") and parent.operator != "&":
            return False
        node = parent


@dataclass(frozen=True)
class Step:
    kind: str
    node: object
    source: str = ""  # type before it
    target: str = ""
    is_near: bool = True  # not behind a variable


def unqualified(kind):
    return re.sub(r"\b(const|volatile) ", "", kind)


def steps_of(tree, node, known=()):
    """Casts and sums, outermost first."""
    while True:
        while node.kind in ("ParenExpr", "ImplicitCastExpr"):
            if node.data.get("castKind") == "BitCast":
                yield Step("void", node, *types_of(tree, node))
            node = node.children[0]
        if node.kind == "CStyleCastExpr" and node.data["castKind"] == "IntegralToPointer":
            yield Step("number" if node.children[0].is_constant else "integer", node)
            yield from terms(tree, node.children[0], known)
            return
        if node.kind == "CStyleCastExpr" and tree.pointee(node):
            source, target = types_of(tree, node)
            if source != target and not (source in BYTES and target in BYTES):
                yield Step("cast", node, source, target)
            node = node.children[0]
        elif is_calculation(tree, node):
            yield from step_over(tree, node)
            node = base_of(tree, node)
        elif node.kind == "UnaryOperator" and node.operator == "&":
            node = node.children[0]
        else:
            break
    for value, others in values_of(tree, node, known):
        yield from (replace(step, is_near=False) for step in steps_of(tree, value, others))


def types_of(tree, cast):
    return unqualified(tree.pointee(cast.children[0])), unqualified(tree.pointee(cast))


def values_of(tree, node, known):
    """Values of a local variable."""
    variable = variables_at(tree, node).get(node.refers_to.get("id"))
    if variable and variable not in known:
        for value in variable.values:
            if value:
                yield value, (*known, variable)


def fixed_value(tree, node):
    """Also of a local variable."""
    variable = variables_at(tree, node).get(bare(node).refers_to.get("id"))
    is_fixed = variable and not variable.is_parameter and len(variable.values) == 1 and variable.values[0]
    return variable.values[0] if is_fixed and variable.values[0].is_constant else node


def step_over(tree, node):
    index, kind = fixed_value(tree, index_of(tree, node)), unqualified(tree.pointee(base_of(tree, node)))
    if index.is_constant and "sizeof" not in tree.read(index):
        if tree.value(index):
            is_far = is_outside(tree, bare(base_of(tree, node)), index, node)
            yield Step("outside" if is_far else "constant", index, kind)
    elif kind in BYTES:
        yield from (replace(term, source=kind) for term in terms(tree, index))
    else:
        yield Step("variable", index, kind)


def terms(tree, node, known=()):
    """Parts of a sum."""
    node = bare(node)
    if node.is_constant:
        is_segment = (tree.value(node) or 0) & 0xFFFFFF == 0
        yield Step("variable" if is_segment or "sizeof" in tree.read(node) else "constant", node)
    elif node.kind == "BinaryOperator" and node.operator in ("+", "-", "|"):
        for child in node.children:
            yield from terms(tree, child, known)
    elif node.kind == "CStyleCastExpr" and node.data["castKind"] == "PointerToIntegral":
        yield Step("variable", node)
        yield from steps_of(tree, node.children[0], known)
    elif node.kind == "CStyleCastExpr":
        yield from terms(tree, node.children[0], known)
    elif len(found := list(values_of(tree, node, known))) == 1:
        yield Step("variable", node)
        yield from (replace(step, is_near=False) for step in terms(tree, *found[0]))
    else:
        is_scaled = node.kind == "BinaryOperator" and node.operator in ("*", "<<")
        yield Step("variable" if is_scaled else "amount", node)


def elements(node):
    """Written size of an array."""
    size = re.match(r"[^\[(]*\[(\d*)\]", node.type)
    return size and size[1]


def is_outside(tree, base, index, node):
    """Behind an array or field."""
    size = elements(base)
    position = tree.value(index) * (-1 if node.operator.startswith("-") else 1)
    if size in ("0", "1") and is_open_end(tree, base):
        return position < 0
    if size:
        is_end = position == int(size) and is_only_address(tree, node)
        return not is_end and not 0 <= position < max(int(size), 2)
    return base.operator == "&" and base.kind == "UnaryOperator" and bare(base.children[0]).kind != "ArraySubscriptExpr"


def user_of(node):
    parent = node.parent
    while parent.kind in ("ParenExpr", "ImplicitCastExpr"):
        parent = parent.parent
    return parent


def is_open_end(tree, node):
    """Behind all other fields, can be longer."""
    has_others = False
    while node.kind == "MemberExpr":
        record = tree.field(node).parent
        fields = [child for child in record.children if child.kind == "FieldDecl"]
        if record.data["tagUsed"] == "struct":
            if fields[-1] is not tree.field(node):
                return False
            has_others |= len(fields) > 1
        if node.data.get("isArrow"):
            return has_others
        node = bare(node.children[0])
    return False


def is_used_directly(node):
    user = user_of(node)
    is_loaded = user.kind == "UnaryOperator" and user.operator == "*" or user.kind == "ArraySubscriptExpr"
    return node.kind == "ArraySubscriptExpr" or user.data.get("isArrow") or is_loaded


def is_only_address(tree, node):
    """The end of an array."""
    user = user_of(node)
    if user.kind == "UnaryOperator" and user.operator == "&":
        return is_only_address(tree, user)
    if node.kind == "ArraySubscriptExpr":
        if not tree.full_type(node).endswith("]"):
            return False
        if user.kind == "ArraySubscriptExpr" and tree.value(index_of(tree, user)) == 0:  # first of a row
            return is_only_address(tree, user)
    return not any(is_loaded_there(tree, one) for one in (node, *reads_of(tree, user)))


def reads_of(tree, user):
    """Of a variable with only this value."""
    place = user if user.kind == "VarDecl" else bare(user.children[0]) if is_assignment(user) else None
    number = place and (place.refers_to or place.data).get("id")
    variable = variables_at(tree, user).get(number)
    return variable.reads if variable and len(variable.values) == 1 else []


def is_loaded_there(tree, node):
    """Not in front of it."""
    user = user_of(node)
    if user.kind == "ArraySubscriptExpr":
        position = tree.value(index_of(tree, user))
        return node.kind == "ArraySubscriptExpr" if position is None else position >= 0
    if user.data.get("isArrow"):
        return not has_address_taken(user)
    return user.kind == "UnaryOperator" and user.operator == "*"


def has_address_taken(node):
    user = user_of(node)
    if user.kind == "MemberExpr" and not user.data.get("isArrow"):
        return has_address_taken(user)
    return user.kind == "UnaryOperator" and user.operator == "&"


def addresses(tree, node):
    if node.kind == "CallExpr" and bare(node.children[0]).kind == "CStyleCastExpr":
        yield "pointer", node
    if node.kind == "ImplicitCastExpr" and node.data["castKind"] == "BitCast" and bare(node).kind == "DeclRefExpr":
        yield from hidden_cast(tree, node)
    if node.operator in ("++", "--") and tree.pointee(node) and node.parent.kind == "CompoundStmt":
        position = node.parent.children.index(node)
        if position and same(tree, node, node.parent.children[position - 1]):
            yield "index", node
    if not is_calculation(tree, node) or goes_on(tree, node):
        return
    steps = list(steps_of(tree, node))
    near = [step for step in steps if step.is_near]
    kinds = [step.kind for step in near]
    if "number" in kinds:
        yield from fixed(tree, node, near)
    elif "outside" in kinds or is_offset(tree, steps) and not is_next(tree, near, node):
        yield "offset", node
    elif "integer" in kinds or "cast" in kinds and (len(set(kinds) - {"void"}) > 1 or is_used_directly(node)):
        if {"integer", "variable", "amount"} & {*kinds} or "constant" not in kinds or not is_next(tree, near, node):
            yield "pointer", node
    elif "cast" not in kinds:
        for step in near:
            if step.kind == "constant" and is_calculation(tree, step.node.parent):
                if is_numbered(tree, step.node) and not is_row(tree, step.node):
                    yield "index", node


def hidden_cast(tree, node):
    """Through a void pointer."""
    steps = list(steps_of(tree, node))
    if steps[0].source == "void" and steps[0].target not in BYTES:
        if any(step.kind == "constant" and step.source in BYTES for step in steps):
            yield "offset", node
        elif any(is_struct(step.source) and step.source != steps[0].target for step in steps):
            yield "pointer", node


def is_struct(kind):
    return re.fullmatch(r"(struct|union) .*[^*\]]", kind) is not None


def is_offset(tree, steps):
    """A field could replace it."""
    amounts = [step.kind for step in steps].count("amount")
    if "integer" in [step.kind for step in steps]:
        has_base = any(step.node.data.get("castKind") == "PointerToIntegral" for step in steps)
        numbers = [tree.value(step.node) or 0 for step in steps if step.kind == "constant"]
        return bool(numbers) and not any(map(is_hardware, numbers)) and amounts <= (not has_base)
    for position, step in enumerate(steps):
        if step.kind == "constant" and step.is_near and not amounts:
            casts = [other for other in steps if other.kind in ("cast", "void")]
            inside = {cast.source for cast in casts if cast in steps[position + 1 :]} - {step.source}
            outside = {cast.target for cast in casts if cast in steps[:position]} - {*BYTES}
            if any(is_struct(kind) for kind in inside):
                return True
            if outside if step.source in BYTES else inside & {*BYTES} - {"void"}:
                return True
    return False


def is_numbered(tree, index):
    """A name could replace it."""
    start = base_of(tree, index.parent)
    if (size := elements(bare(start))) is not None:
        return not size
    kind = tree.pointee(start)
    return unqualified(kind) not in TEXTS and (
        is_number(kind) or kind.endswith(("]", "*")) or tree.value(index) < 0
    )


def is_row(tree, index):
    """The first elements in order."""
    base, numbers, step = squeezed(tree.read(bare(base_of(tree, index.parent)))), set(), 0
    for node in outermost(index).walk():
        if node.kind == "UnaryOperator" and node.operator == "*":
            numbers |= {0} if squeezed(tree.read(bare(node.children[0]))) == base else set()
        elif is_calculation(tree, node) and node.kind != "CStyleCastExpr" and index_of(tree, node).is_constant:
            if squeezed(tree.read(bare(base_of(tree, node)))) == base:
                if node.kind == "CompoundAssignOperator":
                    step = tree.value(index_of(tree, node))
                else:
                    numbers.add(tree.value(index_of(tree, node)))
    return len(numbers) in (2, 3, 4) and numbers == {*range(len(numbers))} and step in (0, len(numbers))


def is_number(kind):
    return re.fullmatch(r"(const |volatile )*(unsigned |signed )?(char|short|int|long)", kind) is not None


def is_next(tree, steps, node):
    """Right before or behind structs."""
    numbers = [step for step in steps if step.kind == "constant"]
    if len(numbers) > 1 or "integer" in [step.kind for step in steps] or is_used_directly(node):
        return False
    return tree.value(numbers[0].node) in (1, -1) and is_struct(numbers[0].source)


def is_ram(number):
    return number & 0xDFFFFFFF in range(0x80010000, 0x80200000)


def is_address(number):
    """Also the mirrors of RAM."""
    return number & 0x5FFFFFFF in range(0x800000) and number & 0xFFFFFFFF > 0xFFFF


def is_hardware(number):
    return number & 0x5FFFFFFF in range(0x1F800000, 0x1F803000)


def fixed(tree, node, steps):
    position = [step.kind for step in steps].index("number")
    number, written = tree.value(steps[position].node.children[0]), steps[position + 1].node
    if number is None or is_address(number):
        yield "address", node
    elif not is_hardware(number):
        if number:
            yield "pointer", node
    elif not (steps[position].node.macro or written.macro):
        yield "hardware", node
    elif "constant" in [step.kind for step in steps[:position]]:
        yield "index", node


def numbers(tree, node):
    if (
        not node.is_constant
        or node.parent.is_constant
        or node.type.endswith("*")
        or (value := tree.value(node)) is None
    ):
        return
    parent = user_of(node)
    is_mask = (
        parent.operator.rstrip("=") in ("&", "|", "^", "~", "<<", ">>", "=", "!", "<", ">") and parent.operator != "="
    )
    in_pointer = any(is_calculation(tree, around) for around in (parent, *parent.parents()) if is_expression(around))
    if not is_mask and not in_pointer and (is_ram(value) or is_hardware(value)):
        yield "hardware", node


# Style


def style(tree, node):
    parent = node.parent
    if node.kind == "GotoStmt":
        yield "goto", node
    if node.data.get("storageClass") == "register":
        yield "register", node
    if node.kind in (*DECLARATIONS, "CStyleCastExpr"):
        yield from qualifiers(tree, node)
    if node.kind == "RecordDecl" and node.data.get("completeDefinition"):
        if node.data["tagUsed"] == "union":
            yield "union", node
        elif mostly_unknown(node):
            yield "unknown", node
    if node.kind == "BinaryOperator" and node.operator == "," and not node.macro:
        if parent.kind != "ForStmt" and parent.operator != ",":
            yield "comma", node
    if node.kind == "BinaryOperator" and is_calculated_truth(node):
        yield "truth", node
    if node.kind == "CompoundStmt" and parent.kind == "CompoundStmt" and not node.macro:
        yield "block", node
    if is_assignment(node) and not is_statement(node) and not is_usual(node):
        yield "assignment", node
    if node.kind == "SwitchStmt" and len(cases_of(node)) < 2:
        yield "switch", node
    if (is_expression(node) and is_statement(node) or node.kind in ("DeclStmt", "ReturnStmt")) and has_many_casts(node):
        yield "casts", node


def qualifiers(tree, node):
    """Read as text, for functions."""
    end = node.children[0].start if node.kind == "CStyleCastExpr" else node.named
    written, kind = re.sub(r"\{.*\}", "", tree.text[node.start : end], flags=re.S), tree.full_type(node)
    if "volatile" in kind or re.search(r"\bvolatile\b", written):
        yield "volatile", node
    is_function = kind.endswith(")") and "(*" not in kind and node.kind in ("FunctionDecl", "TypedefDecl")
    if is_function and re.search(r"\bconst\b[^*]*$", written) or is_constant_place(node, kind):
        yield "const", node


def is_constant_place(node, kind):
    """External variables and fields."""
    is_extern = node.kind == "VarDecl" and node.data.get("storageClass") == "extern"
    return (is_extern or node.kind == "FieldDecl") and re.match(r"const [^*]*$|.*\*const\b", kind) is not None


def sizes(tree, node):
    if node.kind == "VarDecl" and node.data.get("storageClass") == "extern" and "[]" in tree.full_type(node):
        others = [other for other in tree.root.children if other.kind == "VarDecl" and other.name == node.name]
        if all("[]" in tree.full_type(other) for other in others):
            yield "size", node


def is_truth(node):
    node = bare(node)
    return is_logical(node) or node.operator in COMPARISONS or node.kind == "UnaryOperator" and node.operator == "!"


def is_calculated_truth(node):
    truths = [is_truth(side) for side in node.children]
    others = [bare(side).is_constant for side in node.children]
    if node.operator in ("&", "|", "^"):
        return all(truths)
    return node.operator in ("*", *COMPARISONS) and any(truths) and (node.operator == "*" or any(others))


def cases_of(switch):
    return [
        node
        for node in switch.walk()
        if node.kind == "CaseStmt"
        and next(parent for parent in node.parents() if parent.kind == "SwitchStmt") is switch
    ]


def has_many_casts(node):
    casts = [part for part in node.walk() if part.kind == "CStyleCastExpr" and not is_void_cast(part)]
    return len([cast for cast in casts if not (cast.macro and cast.macro.is_library)]) > 2


def is_usual(assignment):
    """a = b = c and if ((a = b))."""
    parent = assignment.parent
    while parent.kind in ("ParenExpr", "ImplicitCastExpr"):
        parent = parent.parent
    if is_assignment(parent) or parent.kind == "VarDecl":
        return True
    while parent.kind in ("ParenExpr", "ImplicitCastExpr", "BinaryOperator") or parent.operator == "!":
        parent = parent.parent
    return parent.kind in ("IfStmt", *LOOPS)


def mostly_unknown(record):
    names = [node.name for node in record.children if node.kind == "FieldDecl"]
    if len(names) == 1 and re.search(r"\[(?!1\])\d+\]$", record.children[-1].type):
        return True
    unknown = [name for name in names if UNKNOWN_NAMES.fullmatch(name)]
    known = len(names) - len(unknown)
    return len(unknown) >= max(3 * known, 1)


def prototypes(tree, node):
    if node.kind in ("FunctionDecl", "VarDecl", "ParmVarDecl", "FieldDecl", "TypedefDecl"):
        written = node.data.get("type", {}).get("qualType", "")
        body = code_of(node)
        if "()" in written or body and ";" in tree.text[node.children[0].start : body.start]:
            yield "prototype", node
    if node.kind == "CallExpr" and len(node.children) > 1 and "()" in tree.pointee(node.children[0]):
        yield "prototype", node


def names(tree, node):
    if node.kind in DECLARATIONS and node.name:
        if DECOMPILER_NAMES.fullmatch(node.name) or (
            node.kind == "TypedefDecl" and DECOMPILER_TYPES.fullmatch(node.name)
        ):
            yield "name", node
        elif node.kind in ("VarDecl", "ParmVarDecl", "LabelStmt") and NUMBERED_NAMES.fullmatch(node.name):
            yield "number", node


@dataclass
class Way:
    """Statements that lead to an end."""

    statements: list
    end: tuple  # what it leaves and how
    is_written: bool = False


def ways_out(tree, function):
    for block in function.walk():
        if block.kind == "CompoundStmt":
            statements = []
            for statement in real_statements(tree, block.children):
                if statement.kind in ENDS:
                    yield Way(statements, end_at(tree, statement), is_written=True)
                    statements = []
                else:
                    statements.append(statement)
            yield Way(statements, end_behind(tree, block))


def real_statements(tree, nodes):
    for node in nodes:
        while node.kind in LABELS:
            node = node.children[-1]
        if node.kind != "NullStmt" and not is_nothing(tree, node):
            yield node


def end_at(tree, end):
    """Without brackets around the result."""
    left = next(parent for parent in end.parents() if parent.kind in ENDS[end.kind])
    if end.kind == "ReturnStmt" and end.children:
        return left, "return" + squeezed(tree.read(bare(end.children[0])))
    return left, squeezed(tree.read(end))


def end_behind(tree, block):
    """The next thing after this block."""
    around = block.parent
    while around.kind in ("IfStmt", *LABELS):
        block, around = around, around.parent
    if around.kind in LEFT_AWAY:
        return around, LEFT_AWAY[around.kind]
    if around.kind != "CompoundStmt":
        return None
    behind = next(real_statements(tree, around.children[around.children.index(block) + 1 :]), None)
    if behind:
        return end_at(tree, behind) if behind.kind in ENDS else None
    return end_behind(tree, around)


def size_of(statement):
    """A block counts as what it contains."""
    blocks = [part for part in statement.walk() if part.kind == "CompoundStmt"]
    inside = [part for block in blocks for part in block.children]
    return max(1, len([part for part in inside if not any(block in part.walk() for block in blocks)]))


def doubles(tree, node):
    if node.kind != "FunctionDecl":
        return
    ways = sorted((way for way in ways_out(tree, node) if way.statements and way.end), key=place_of)
    found = []
    for number, way in enumerate(ways):
        others = [other for other in ways[:number] if other.end == way.end and not are_branches(way, other)]
        longest = max((same_end(tree, way.statements, other.statements) for other in others), key=len, default=[])
        if sum(map(size_of, longest)) >= DOUBLED:
            found.append(all_of(longest))
    for part in found:
        if not any(other is not part and other.start <= part.start and part.end <= other.end for other in found):
            yield "double", part


def place_of(way):
    return way.statements[-1].start


def are_branches(way, other):
    """Both go on behind the same if."""
    around = list(other.statements[0].parents())
    shared = next(parent for parent in way.statements[0].parents() if parent in around)
    return shared.kind == "IfStmt" and not (way.is_written or other.is_written)


def same_end(tree, statements, other):
    pairs = zip(reversed(statements), reversed(other))
    same_ones = takewhile(lambda pair: squeezed(tree.read(pair[0])) == squeezed(tree.read(pair[1])), pairs)
    return [statement for statement, _ in same_ones][::-1]


def all_of(statements):
    """One place for all of them."""
    first, last = statements[0], statements[-1]
    file, start, _ = first.written
    written = file, start, last.written[2]
    return replace(first, end=last.end, written=written, spelled=written, macro=None)


# Variables


def variables(tree, node):
    if node.kind != "FunctionDecl":
        return
    for variable in variables_at(tree, node).values():
        if not variable.is_needed and (variable.values or not variable.is_parameter):
            yield rule_of_unneeded(tree, variable), variable.node
        elif not variable.is_static and variable.parts:
            used, size = used_numbers(tree, tree.full_type(variable.node), variable.parts)
            if used < size:
                yield "rest", variable.node


def rule_of_unneeded(tree, variable):
    known = variables_at(tree, variable.node)
    if variable.is_static or any(part.kind == "CallExpr" for write in variable.writes for part in write.walk()):
        return "unread"
    if is_number(tree.full_type(variable.node)):
        places = [loaded_place(tree, write.children[-1], known) for write in variable.writes]
        is_volatile = [place is not None and re.match(r"(const )?volatile [^*]*$", place.type) for place in places]
        return "unread" if is_volatile and all(is_volatile) else "unused"
    return "dead" if is_whole_copy(tree, variable, known) else "unused"


def without_casts(value):
    """Up to the load from memory."""
    while value.kind in ("ParenExpr", "ImplicitCastExpr") and value.data.get("castKind") != "LValueToRValue":
        value = value.children[0]
    return value


def loaded_place(tree, value, known):
    """Memory that is only copied or shifted."""
    value = without_casts(value)
    if value.kind == "BinaryOperator" and value.operator in ("<<", ">>") and tree.value(value.children[1]) in range(32):
        value = without_casts(value.children[0])
    if value.data.get("castKind") != "LValueToRValue" or target_of(value.children[0], known):
        return None
    is_from_memory = all(is_read(part) for part in value.children[0].walk() if part.refers_to.get("id") in known)
    return value.children[0] if is_from_memory else None


def is_read(use):
    """Its value, not its address."""
    while use.parent.kind in ("MemberExpr", "ParenExpr") and not use.parent.data.get("isArrow"):
        use = use.parent
    return use.parent.data.get("castKind") == "LValueToRValue"


def is_whole_copy(tree, variable, known):
    """Every number once from memory."""
    kind, copied = tree.full_type(variable.node), []
    if variable.is_parameter or variable.reads or "volatile" in kind:
        return False
    ways = {part_of(use)[0].parent: part_of(use)[1] for use in variable.uses}
    for write in variable.writes:
        if write.operator not in ("", "=") or loaded_place(tree, write.children[-1], known) is None:
            return False
        copied.append(ways.get(write, ()))
    return copied != [] and is_covered_once(tree, kind, copied)


def is_covered_once(tree, kind, ways):
    """No part twice and none missing."""
    if () in ways:
        return len(ways) == 1
    if array := re.match(r"([^\[(]*)\[(\d+)\](.*)", kind):
        parts = {str(number): array[1].rstrip() + array[3] for number in range(int(array[2]))}
    else:
        parts = dict(tree.fields.get(kind, ()))
    if not parts or any(way[0] not in parts for way in ways):
        return False
    return all(is_covered_once(tree, parts[part], [way[1:] for way in ways if way[0] == part]) for part in parts)


def used_numbers(tree, kind, ways):
    """Count of used and all."""
    if array := re.match(r"([^\[(]*)\[(\d+)\](.*)", kind):
        count, element = int(array[2]), array[1].rstrip() + array[3]
        parts = {number: element for number in {way[0] for way in ways if way} if number is not None}
        size = count * used_numbers(tree, element, ())[1]
        if anywhere := [way[1:] for way in ways if way and way[0] is None]:
            return count * used_numbers(tree, element, anywhere)[0], size
    else:
        parts = dict(tree.fields.get(kind, ()))
        size = sum(used_numbers(tree, part, ())[1] for part in parts.values()) or 1
        if not parts or kind.startswith("union"):
            return size * bool(ways), size
    if () in ways:
        return size, size
    return sum(used_numbers(tree, parts[p], [w[1:] for w in ways if w[0] == p])[0] for p in parts), size


RULES = (
    assembly,
    extensions,
    conditions,
    one_round,
    effects,
    addresses,
    numbers,
    style,
    sizes,
    prototypes,
    names,
    doubles,
    variables,
)


def findings(tree):
    for node in tree.root.walk():
        if node.place:
            for rule in RULES:
                yield from rule(tree, node)
