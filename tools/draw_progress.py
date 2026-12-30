#!/usr/bin/env python3
"""Draw the progress for the README."""
import argparse
from html import escape
from pathlib import Path

from progress import LIBRARIES, matching_percent, measure

PARTS = {"game": "Game code", "warpscus": "WARPSCUS.BIN", "assembly": "Assembly without proof"}
WIDTH = 560
COLUMNS = {"matching": 300, "partial": 380, "open": 450, "percent": WIDTH}  # right edges
WITH_CHANGES = {"matching": 240, "partial": 322, "open": 398, "percent": 500}
STATES = ("matching", "partial", "open")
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


def bar(functions, old, y):
    sizes = {state: sum(function.size for function in functions if function.state == state) for state in STATES}
    sizes["new"] = sum(f.size for f in functions if f.state == "matching" and f.address in old)
    sizes["matching"] -= sizes["new"]
    x, scale = 0, WIDTH / sum(sizes.values())
    for state in ("matching", "new", "partial", "open"):
        width = scale * sizes[state]
        if state != "new" or width:
            yield f'<rect x="{x:.2f}" y="{y}" width="{width:.2f}" height="8" class="{state}"/>'
        x += width


def numbers(functions):
    counts = {state: sum(function.state == state for function in functions) for state in STATES}
    return counts | {"percent": matching_percent(functions)}


def row(y, title, functions, before, style=""):
    yield text(0, y, title, style)
    now, columns = numbers(functions), COLUMNS if before is None else WITH_CHANGES
    for column, x in columns.items():
        unit = "%" if column == "percent" else ""
        digits = ".2f" if unit else ""
        yield text(x, y, f"{now[column]:{digits}}{unit}", style, "end")
        if before is not None and (change := round(now[column] - numbers(before)[column], 2)):
            yield text(x + 5, y, f"{change:+{digits}}{unit}".replace("-", "\u2212"), "new small")


def without_others(functions):
    return [function for function in functions if function.category != LIBRARIES and function.state != "assembly"]


def draw(functions, version, before=None):
    """What a pull request changes is blue."""
    code, code_before = without_others(functions), None if before is None else without_others(before)
    assembly = sum(function.state == "assembly" for function in functions)
    libraries = sum(function.category == LIBRARIES for function in functions)
    old = {function.address for function in code_before or () if function.state != "matching"}
    lines, columns = list(bar(code, old, 0)), COLUMNS if before is None else WITH_CHANGES
    for state in STATES:
        square = f'<tspan class="{state}">■</tspan>'
        lines.append(f'<text x="{columns[state]}" y="36" class="quiet" text-anchor="end">{square} {state}</text>')
    title = "functions" if before is None else '<tspan class="new">■</tspan> this pull request'
    lines.append(f'<text x="0" y="36" class="quiet" text-anchor="start">{title}</text>')
    lines += [text(columns["percent"], 36, "matching bytes", "quiet", "end"), line(46)]
    y = 68
    for category, title in PARTS.items():
        if part := [function for function in code if function.category == category]:
            part_before = before and [function for function in code_before if function.category == category]
            lines += row(y, title, part, part_before)
            y += 24
    lines += [line(y - 12), *row(y + 10, "Total", code, code_before, "bold")]
    others = f"{assembly} functions of original assembly, {libraries} of Sony's libraries"
    lines.append(text(0, y + 46, f"Not included: {others}", "quiet"))
    lines.append(text(0, y + 66, version, "quiet"))
    height = y + 76
    size = f'width="{WIDTH}" height="{height}" viewBox="0 0 {WIDTH} {height}"'
    page = f'<rect width="{WIDTH}" height="{height}" class="page"/>'
    start = f'<svg xmlns="http://www.w3.org/2000/svg" {size}>', f"<style>{STYLE}</style>", page
    return "\n".join([*start, *lines, "</svg>\n"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("version", help="which state of the project it shows")
    args = parser.parse_args()
    functions, _ = measure()
    args.image.write_text(draw(functions, args.version), encoding="utf-8")


if __name__ == "__main__":
    main()
