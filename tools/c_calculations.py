"""Calculations that could be shorter."""
import operator
import re
from itertools import combinations, permutations
from random import Random

from c_tree import bare, squeezed

CALCULATIONS = {
    "+": operator.add,
    "-": operator.sub,
    "*": operator.mul,
    "/": lambda one, other: abs(one) // abs(other) * (1 if one * other >= 0 else -1),
    "%": lambda one, other: abs(one) % abs(other) * (1 if one >= 0 else -1),
    "&": operator.and_,
    "|": operator.or_,
    "^": operator.xor,
    "<<": operator.lshift,
    ">>": operator.rshift,
}
CONDITIONS = {
    "==": operator.eq,
    "!=": operator.ne,
    "<": operator.lt,
    ">": operator.gt,
    "<=": operator.le,
    ">=": operator.ge,
    "&&": lambda one, other: bool(one and other),
    "||": lambda one, other: bool(one or other),
}
OPERATORS = CALCULATIONS | CONDITIONS
LOGICAL = ("&&", "||")
SIGNS = {"-": operator.neg, "~": operator.invert, "!": operator.not_}
CASTS = ("ParenExpr", "ImplicitCastExpr", "CStyleCastExpr", "ConstantExpr")
SIZES = {"char": 8, "short": 16, "int": 32, "long": 32}
TRIES = 100
PARTS = 8


def fitted(number, kind):
    """A number in its type."""
    if kind.endswith(("*", "]")):
        kind = "unsigned int"
    size = SIZES[re.sub(r"const |volatile |unsigned |signed ", "", kind)]
    number = int(number) & (1 << size) - 1
    is_signed = "unsigned" not in kind and not re.search(r"(?<!signed )char", kind)
    return number - (1 << size) if is_signed and number >> (size - 1) else number


def is_calculation(node):
    known = {"BinaryOperator": OPERATORS, "UnaryOperator": SIGNS}.get(node.kind, ())
    return node.operator in known and not node.is_constant and not is_result_of_macro(node)


def is_result_of_macro(node):
    """Or its argument."""
    around = node.parent
    while around.kind in CASTS:
        around = around.parent
    return around.macro != node.macro and around.kind in ("BinaryOperator", "UnaryOperator")


def is_only_sum(node):
    """Trying numbers is enough."""
    if node.kind in CASTS or is_calculation(node):
        return node.operator in ("", *CALCULATIONS, "-", "~") and all(is_only_sum(child) for child in node.children)
    return node.is_constant or node.kind in ("DeclRefExpr", "MemberExpr") and "volatile" not in node.type


def inner(node):
    """Without brackets and casts."""
    while node.kind in CASTS and not node.is_constant:
        node = node.children[0]
    return node


def length(node):
    node = inner(node)
    return 1 + sum(length(child) for child in node.children) if is_calculation(node) else 0


def parts_of(tree, node):
    """Everything that is calculated with."""
    found = {}
    waiting = list(node.children)
    while waiting:
        part = waiting.pop(0)
        found.setdefault(squeezed(tree.read(bare(part))), bare(part))
        if is_calculation(inner(part)):
            waiting += inner(part).children
    return list(found.values())


def result(tree, node, given):
    if node.is_constant:
        return tree.value(node)
    if node.kind in CASTS:
        return fitted(result(tree, node.children[0], given), node.type)
    if is_calculation(node):
        numbers = [result(tree, child, given) for child in node.children]
        return combined(node.operator, numbers, node.type)
    return fitted(given[squeezed(tree.read(node))], node.type)


def combined(sign, numbers, kind):
    if sign in ("<<", ">>") and not 0 <= numbers[-1] < 32:
        raise ValueError
    return fitted((OPERATORS[sign] if len(numbers) == 2 else SIGNS[sign])(*numbers), kind)


def common_type(*nodes):
    return "unsigned int" if any(node.type in ("unsigned int", "unsigned long") for node in nodes) else "int"


def candidates(parts, limit, signs):
    """Possible shorter calculations."""
    for number, part in enumerate(parts):
        for sign in SIGNS:
            if 1 + length(part) < limit:
                yield sign, (number,), common_type(part)
    for (one, first), (two, second) in permutations(enumerate(parts), 2):
        if 1 + length(first) + length(second) < limit:
            for sign in signs:
                kind = common_type(first) if sign in ("<<", ">>") else common_type(first, second)
                yield sign, (one, two), kind


def tries(tree, node, leaves):
    """The same numbers every time."""
    random = Random(0)
    written = [tree.value(part) or 0 for part in node.walk() if part.is_constant and not part.children]
    near = [*range(-3, 4), *(number + distance for number in written for distance in (-1, 0, 1))]
    for _ in range(TRIES):
        yield {leaf: random.choice([random.choice(near), random.getrandbits(32)]) for leaf in leaves}


def terms(node, sign, signs):
    """Signs and parts of sums."""
    part = inner(node)
    if is_calculation(part) and part.operator in signs and len(part.children) == 2:
        yield from terms(part.children[0], sign, signs)
        yield from terms(part.children[1], sign * signs[part.operator], signs)
    else:
        yield sign, node


def without_guests(tree, node):
    """a + b + c - b"""
    for signs in {"+": 1, "-": -1}, {"^": 1}:
        if not is_calculation(node) or node.operator not in signs:
            continue
        found = [(sign, tree.read(part)) for sign, part in terms(node, 1, signs)]
        for one, other in combinations(found, 2):
            if squeezed(one[1]) == squeezed(other[1]) and (one[0] != other[0] or "^" in signs):
                rest = [term for term in found if term is not one and term is not other]
                names = {sign: name for name, sign in signs.items()}
                yield " ".join(f"{names[sign]} ({text})" for sign, text in rest).lstrip("+^ ") or "0"


def shorter(tree, node):
    """Shorter with the same result."""
    if not is_calculation(node) or length(node) < 2:
        return []
    parts = parts_of(tree, node)
    leaves = [squeezed(tree.read(leaf)) for leaf in map(inner, parts) if not (is_calculation(leaf) or leaf.is_constant)]
    if len(parts) > PARTS or not leaves:
        return []
    signs = [sign for sign in OPERATORS if sign not in ("*", "/", "%") or any(n.operator == sign for n in node.walk())]
    found = list(candidates(parts, length(node), signs))
    if any(part.operator in LOGICAL for part in node.walk()):
        found = [candidate for candidate in found if not is_of_conditions(parts, candidate)]
    for given in tries(tree, node, leaves):
        try:
            expected = result(tree, node, given) & 0xFFFFFFFF
            numbers = [result(tree, part, given) for part in parts]
        except (ValueError, ZeroDivisionError):
            continue
        except (KeyError, TypeError):  # not made of whole numbers
            return []
        found = [candidate for candidate in found if gives(candidate, numbers, expected)]
    texts = [f"({tree.read(part)})" if is_calculation(inner(part)) else tree.read(part) for part in parts]
    return [f"{texts[n[0]]} {sign} {texts[n[1]]}" if n[1:] else f"{sign}{texts[n[0]]}" for sign, n, _ in found]


def is_of_conditions(parts, candidate):
    """(a < b) == (c < d)"""
    sign, places, _ = candidate
    conditions = [inner(parts[place]).operator in (*CONDITIONS, "!") for place in places]
    return sign not in LOGICAL and len(places) == 2 and all(conditions)


def gives(candidate, numbers, expected):
    sign, places, kind = candidate
    try:
        return combined(sign, [fitted(numbers[place], kind) for place in places], kind) & 0xFFFFFFFF == expected
    except (ValueError, ZeroDivisionError):
        return False
