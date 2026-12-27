#!/usr/bin/env python3
"""Draw the progress for the README."""
import argparse
from html import escape
from pathlib import Path

from progress import LIBRARIES, measure, share

PARTS = {"game": "Game code", "warpscus": "WARPSCUS.BIN", "assembly": "Assembly without proof"}
COLUMNS = {"matching": 300, "partial": 380, "open": 450}  # right edges
WIDTH = 560
STYLE = """
text { font: 14px -apple-system, BlinkMacSystemFont, "Segoe UI", "Noto Sans", Helvetica, Arial, sans-serif }
text { fill: #1f2328; font-variant-numeric: tabular-nums }
.bold { font-weight: 600 }
.quiet { fill: #59636e; font-size: 12px }
.page { fill: #ffffff }
.line { stroke: #d1d9e0 }
.matching { fill: #1a7f37 }
.partial { fill: #74c088 }
.open { fill: #d1d9e0 }
@media (prefers-color-scheme: dark) {
  text { fill: #f0f6fc }
  .quiet { fill: #9198a1 }
  .page { fill: #0d1117 }
  .line { stroke: #3d444d }
  .matching { fill: #3fb950 }
  .partial { fill: #27703a }
  .open { fill: #3d444d }
}
"""


def text(x, y, content, style="", anchor="start"):
    return f'<text x="{x}" y="{y}" class="{style}" text-anchor="{anchor}">{escape(content, quote=False)}</text>'


def line(y):
    return f'<path d="M0 {y}.5H{WIDTH}" class="line"/>'


def bar(functions, y):
    x, scale = 0, WIDTH / sum(function.size for function in functions)
    for state in COLUMNS:
        width = scale * sum(function.size for function in functions if function.state == state)
        yield f'<rect x="{x:.2f}" y="{y}" width="{width:.2f}" height="8" class="{state}"/>'
        x += width


def row(y, title, functions, style=""):
    yield text(0, y, title, style)
    for state, x in COLUMNS.items():
        yield text(x, y, str(sum(function.state == state for function in functions)), style, "end")
    yield text(WIDTH, y, share(functions), style, "end")


def draw(functions, version):
    code = [function for function in functions if function.category != LIBRARIES and function.state != "assembly"]
    assembly = sum(function.state == "assembly" for function in functions)
    libraries = sum(function.category == LIBRARIES for function in functions)
    lines = list(bar(code, 0))
    for state, x in COLUMNS.items():
        square = f'<tspan class="{state}">■</tspan>'
        lines.append(f'<text x="{x}" y="36" class="quiet" text-anchor="end">{square} {state}</text>')
    lines += [text(0, 36, "functions", "quiet"), text(WIDTH, 36, "matching bytes", "quiet", "end"), line(46)]
    y = 68
    for category, title in PARTS.items():
        if part := [function for function in code if function.category == category]:
            lines += row(y, title, part)
            y += 24
    lines += [line(y - 12), *row(y + 10, "Total", code, "bold")]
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
