#!/usr/bin/env python3
"""Draw the progress for the README."""
import argparse
from html import escape
from pathlib import Path

from measure_data import HIDDEN_CODE
from progress import LIBRARIES, matching_percent, measure

PARTS = {"game": "Game code", "warpscus": "WARPSCUS.BIN", "assembly": "Assembly without proof"}
DATA_PARTS = PARTS | {"assembly": "Only used by assembly"}
WIDTH = 560
COLUMNS = {"matching": 300, "partial": 380, "open": 450, "percent": WIDTH}  # right edges
WITH_CHANGES = {"matching": 240, "partial": 322, "open": 398, "percent": 500}
STATES = ("matching", "partial", "open")
DATA_STATES = ("matching", "open")
STYLE = """
text { font: 14px -apple-system, BlinkMacSystemFont, "Segoe UI", "Noto Sans", Helvetica, Arial, sans-serif }
text { fill: #1f2328; font-variant-numeric: tabular-nums }
.bold { font-weight: 600 }
.quiet { fill: #59636e; font-size: 12px }
.small { font-size: 12px }
.page { fill: #ffffff }
.line { stroke: #d1d9e0 }
.matching { fill: #1a7f37 }
.new { fill: #0969da }
.partial { fill: #74c088 }
.open { fill: #d1d9e0 }
@media (prefers-color-scheme: dark) {
  text { fill: #f0f6fc }
  .quiet { fill: #9198a1 }
  .page { fill: #0d1117 }
  .line { stroke: #3d444d }
  .matching { fill: #3fb950 }
  .new { fill: #4493f8 }
  .partial { fill: #27703a }
  .open { fill: #3d444d }
}
"""


def text(x, y, content, style="", anchor="start"):
    return f'<text x="{x}" y="{y}" class="{style}" text-anchor="{anchor}">{escape(content, quote=False)}</text>'


def line(y):
    return f'<path d="M0 {y}.5H{WIDTH}" class="line"/>'


def size_of(items):
    return sum(item.size for item in items)


def with_state(items, state):
    return [item for item in items if item.state == state]


def bar(y, items, new):
    sizes = {state: size_of(with_state(items, state)) for state in STATES} | {"new": new}
    sizes["matching"] -= new
    x, scale = 0, WIDTH / sum(sizes.values())
    for state in ("matching", "new", "partial", "open"):
        width = scale * sizes[state]
        if state != "new" or width:
            yield f'<rect x="{x:.2f}" y="{y}" width="{width:.2f}" height="8" class="{state}"/>'
        x += width


def header(y, title, states, columns):
    yield text(0, y, title, "quiet")
    for state in states:
        square = f'<tspan class="{state}">■</tspan>'
        yield f'<text x="{columns[state]}" y="{y}" class="quiet" text-anchor="end">{square} {state}</text>'
    yield text(columns["percent"], y, "matching bytes", "quiet", "end")


def row(y, title, now, before, columns, style=""):
    yield text(0, y, title, style)
    for column, number in now.items():
        x, unit = columns[column], "%" if column == "percent" else ""
        digits = ".2f" if unit else ","
        yield text(x, y, f"{number:{digits}}{unit}", style, "end")
        if before and (change := round(number - before[column], 2)):
            yield text(x + 5, y, f"{change:+{digits}}{unit}".replace("-", "\u2212"), "new small")


def without_others(items):
    return [item for item in items if item.category not in (LIBRARIES, HIDDEN_CODE) and item.state != "assembly"]


def new_functions(functions, before):
    old = {function.address for function in before if function.state != "matching"}
    return size_of(function for function in with_state(functions, "matching") if function.address in old)


def new_data(data, before):
    """Pieces change their size."""
    now, old = (
        {address for item in with_state(items, "matching") for address in range(item.address, item.address + item.size)}
        for items in (data, before)
    )
    return len(now - old)


def function_numbers(functions):
    return {state: len(with_state(functions, state)) for state in STATES} | {"percent": matching_percent(functions)}


def data_numbers(data):
    return {state: size_of(with_state(data, state)) for state in DATA_STATES} | {"percent": matching_percent(data)}


BLOCKS = {
    "functions": (PARTS, function_numbers, new_functions),
    "data in bytes": (DATA_PARTS, data_numbers, new_data),
}


def block(y, title, items, before, columns):
    """Bar and table, and where they end."""
    parts, numbers, new = BLOCKS[title]
    states = [column for column in numbers(items) if column in STATES]
    lines = [*bar(y, items, new(items, before) if before else 0), *header(y + 36, title, states, columns), line(y + 46)]
    y += 68
    for category, name in parts.items():
        if part := [item for item in items if item.category == category]:
            part_before = before and numbers([item for item in before if item.category == category])
            lines += row(y, name, numbers(part), part_before, columns)
            y += 24
    lines += [line(y - 12), *row(y + 10, "Total", numbers(items), before and numbers(before), columns, "bold")]
    return lines, y + 10


def draw(functions, data, version, before=None, data_before=None):
    """What a pull request changes is blue."""
    columns = COLUMNS if before is None else WITH_CHANGES
    code = without_others(functions)
    lines, y = block(0, "functions", code, before and without_others(before), columns)
    others = [
        f"{len(with_state(functions, 'assembly'))} functions of original assembly",
        f"{sum(function.category == LIBRARIES for function in functions)} of Sony's libraries",
    ]
    lines.append(text(0, y + 36, f"Not included: {', '.join(others)}", "quiet"))
    if data:
        old = data_before and without_others(data_before)
        more, y = block(y + 66, "data in bytes", without_others(data), old, columns)
        libraries, code = (
            size_of(item for item in data if item.category == category) for category in (LIBRARIES, HIDDEN_CODE)
        )
        others = f"{libraries:,} bytes of Sony's libraries, {code:,} bytes of code between the data"
        lines += [*more, text(0, y + 36, f"Not included: {others}", "quiet")]
    square, version = "" if before is None else '<tspan class="new">■</tspan> ', escape(version, quote=False)
    lines.append(f'<text x="0" y="{y + 56}" class="quiet" text-anchor="start">{square}{version}</text>')
    height = y + 66
    size = f'width="{WIDTH}" height="{height}" viewBox="0 0 {WIDTH} {height}"'
    page = f'<rect width="{WIDTH}" height="{height}" class="page"/>'
    start = f'<svg xmlns="http://www.w3.org/2000/svg" {size}>', f"<style>{STYLE}</style>", page
    return "\n".join([*start, *lines, "</svg>\n"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("version", help="which state of the project it shows")
    args = parser.parse_args()
    functions, data, _ = measure()
    args.image.write_text(draw(functions, data, args.version), encoding="utf-8")


if __name__ == "__main__":
    main()
