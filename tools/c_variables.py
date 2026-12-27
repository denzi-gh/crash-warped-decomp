"""Local variables and their values."""
from dataclasses import dataclass, field

from c_tree import bare, outermost

VALUE_IS_USED = ("IfStmt", "SwitchStmt", "WhileStmt", "DoStmt", "ForStmt", "ReturnStmt", "CallExpr")
PASSED_ON = (
    "ParenExpr",
    "ImplicitCastExpr",
    "CStyleCastExpr",
    "UnaryOperator",
    "BinaryOperator",
    "ConditionalOperator",
    "ArraySubscriptExpr",
    "MemberExpr",
    "InitListExpr",
    "StmtExpr",
    "BinaryConditionalOperator",
)
STEPS = ("++", "--")


@dataclass(eq=False)
class Variable:
    node: object
    is_parameter: bool
    values: list = field(default_factory=list)  # None after ++ or +=
    writes: list = field(default_factory=list)
    reads: list = field(default_factory=list)
    uses: list = field(default_factory=list)  # the written ones
    goes_to: set = field(default_factory=set)
    is_needed: bool = False
    parts: set = field(default_factory=set)  # ways to its numbers

    @property
    def is_static(self):
        return self.node.data.get("storageClass") == "static"


def is_assignment(node):
    return node.kind == "CompoundAssignOperator" or node.kind == "BinaryOperator" and node.operator == "="


def is_statement(node):
    """Nobody uses the result."""
    parent = node.parent
    while parent.kind == "ParenExpr" or parent.kind == "BinaryOperator" and parent.operator == ",":
        if parent.kind == "BinaryOperator" and parent.children[0] is node:
            return True
        node, parent = parent, parent.parent
    if parent.kind in ("IfStmt", "WhileStmt", "SwitchStmt"):
        return node is not parent.children[0]
    if parent.kind == "DoStmt":
        return node is parent.children[0]
    if parent.kind == "ForStmt":
        return node is not parent.children[2]
    if parent.kind == "CaseStmt":
        return node is parent.children[-1]
    return parent.kind in ("CompoundStmt", "LabelStmt", "DefaultStmt")


def is_void_cast(node):
    return node.kind == "CStyleCastExpr" and node.type == "void"


def part_of(use):
    """The used field or element."""
    node, way = use, ()
    while True:
        parent = node.parent
        if parent.kind == "MemberExpr" and not parent.data.get("isArrow"):
            way += (parent.name,)
        elif parent.kind == "ImplicitCastExpr" and parent.data["castKind"] == "ArrayToPointerDecay":
            subscript = parent.parent
            if subscript.kind != "ArraySubscriptExpr":
                return node, way
            index = next(child for child in subscript.children if child is not parent)
            parent = subscript
            way += (bare(index).data.get("value"),)  # nothing for a variable
        elif parent.kind != "ParenExpr":
            return node, way
        node = parent


def target_of(place, variables):
    """The written local variable."""
    place = bare(place)
    while place.kind in ("MemberExpr", "ArraySubscriptExpr") and not place.data.get("isArrow"):
        inner = bare(place.children[0])
        if place.kind == "ArraySubscriptExpr" and not inner.type.endswith("]"):
            return None
        place = inner
    return variables.get(place.refers_to.get("id"))


def follow(node, variable, variables):
    """Note who gets the value."""
    while True:
        parent = node.parent
        if parent.kind in VALUE_IS_USED and not is_statement(node):
            variable.is_needed = True
            return
        if parent.kind == "VarDecl":
            variable.goes_to.add(variables[parent.data["id"]])
            return
        if is_assignment(parent):
            target = target_of(parent.children[0], variables)
            if target is None:
                variable.is_needed = True
                return
            variable.goes_to.add(target)
        elif is_void_cast(parent) or is_statement(node):
            return
        elif parent.kind not in PASSED_ON or parent.kind == "ConditionalOperator" and parent.children[0] is node:
            variable.is_needed = True
            return
        node = parent


def note(use, variable, variables):
    node, way = part_of(use)
    parent = node.parent
    variable.parts.add(way)
    if is_assignment(parent) and parent.children[0] is node:
        is_plain = parent.kind == "BinaryOperator" and node is use
        variable.values.append(parent.children[1] if is_plain else None)
        variable.writes.append(parent)
        variable.uses.append(use)
        if not is_statement(parent):
            follow(parent, variable, variables)
        return
    if parent.kind == "UnaryOperator" and parent.operator in STEPS:
        variable.values.append(None)
        variable.writes.append(parent)
        variable.uses.append(use)
        if not is_statement(parent):
            follow(parent, variable, variables)
        return
    variable.reads.append(use)
    follow(node, variable, variables)


def variables_of(function):
    variables = {}
    for node in function.walk():
        if node.kind in ("VarDecl", "ParmVarDecl") and node.data.get("storageClass") != "extern":
            variable = variables[node.data["id"]] = Variable(node, node.kind == "ParmVarDecl")
            if node.data.get("init"):
                variable.values.append(node.children[0])
                variable.writes.append(node)
    for node in function.walk():
        variable = variables.get(node.refers_to.get("id"))
        if variable and not any(parent.kind == "UnaryExprOrTypeTraitExpr" for parent in node.parents()):
            note(node, variable, variables)
    waiting = [variable for variable in variables.values() if variable.is_needed]
    while waiting:
        needed = waiting.pop()
        for variable in variables.values():
            if needed in variable.goes_to and not variable.is_needed:
                variable.is_needed = True
                waiting.append(variable)
    return list(variables.values())


def variables_at(tree, node):
    """Variables of the function."""
    function = outermost(node)
    if function not in tree.variables:
        found = variables_of(function) if function.kind == "FunctionDecl" else []
        tree.variables[function] = {variable.node.data["id"]: variable for variable in found}
    return tree.variables[function]
