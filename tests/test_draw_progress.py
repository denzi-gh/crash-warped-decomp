import re
import sys
import unittest
import xml.etree.ElementTree as ElementTree
from collections import defaultdict

sys.path[:0] = [".", "tools"]
import configure
import draw_progress
from progress import LIBRARIES, Function, table

TAG = "{http://www.w3.org/2000/svg}"


def functions(*items):
    return [Function(f"{i}", category, size, 0, state) for i, (category, size, state) in enumerate(items)]


def drawing(*items):
    return ElementTree.fromstring(draw_progress.draw(functions(*items), "main <1>"))


def lines(image):
    found = defaultdict(list)
    for text in image.iter(f"{TAG}text"):
        found[int(text.get("y"))].append("".join(text.itertext()))
    return list(found.values())


def bar(image):
    return {rect.get("class"): float(rect.get("width")) for rect in image.iter(f"{TAG}rect")}


class Draw(unittest.TestCase):
    def test_states_and_parts_are_separate(self):
        image = drawing(
            ("game", 30, "matching"),
            ("game", 10, "partial"),
            ("game", 20, "open"),
            ("game", 20, "open"),
            ("warpscus", 10, "open"),
            ("assembly", 6, "partial"),
            ("assembly", 4, "open"),
        )
        expected = [
            ["Game code", "1", "1", "2", "37.50%"],
            ["WARPSCUS.BIN", "0", "0", "1", "0.00%"],
            ["Assembly without proof", "0", "1", "1", "0.00%"],
            ["Total", "1", "2", "4", "30.00%"],
        ]
        self.assertEqual(lines(image)[1:5], expected)
        self.assertEqual(bar(image), {"page": 560, "matching": 168, "partial": 89.6, "open": 302.4})

    def test_assembly_and_libraries_are_no_progress(self):
        code = [("game", 1, "matching"), ("game", 3, "open")]
        others = [
            ("game", 50, "assembly"),
            ("assembly", 60, "assembly"),
            (LIBRARIES, 70, "open"),
            (LIBRARIES, 80, "open"),
            (LIBRARIES, 90, "open"),
        ]
        alone, together = drawing(*code), drawing(*code, *others)
        self.assertEqual(bar(alone), bar(together))
        self.assertEqual(lines(alone)[:3], lines(together)[:3])
        self.assertEqual(lines(together)[3], ["Not included: 2 functions of original assembly, 3 of Sony's libraries"])

    def test_part_without_functions(self):
        titles = [line[0] for line in lines(drawing(("game", 1, "open"), ("assembly", 1, "assembly")))]
        self.assertEqual(titles[1:3], ["Game code", "Total"])

    def test_percentages_are_rounded_down(self):
        self.assertEqual(lines(drawing(("game", 99999, "matching"), ("game", 1, "partial")))[2][-1], "99.99%")

    def test_order_of_the_bar(self):
        image = drawing(("game", 1, "open"), ("game", 1, "partial"), ("game", 2, "matching"))
        places = {rect.get("class"): float(rect.get("x", 0)) for rect in image.iter(f"{TAG}rect")}
        self.assertEqual(places, {"page": 0, "matching": 0, "partial": 280, "open": 420})

    def test_columns_have_the_right_names(self):
        places = {}
        items = [("game", 1, "matching"), *[("game", 1, "partial")] * 2, *[("game", 1, "open")] * 3]
        for text in drawing(*items).iter(f"{TAG}text"):
            places.setdefault(text.get("y"), {})[text.get("x")] = "".join(text.itertext())
        header, first = list(places.values())[:2]
        columns = {header[x]: content for x, content in first.items()}
        expected = {"functions": "Game code", "■ matching": "1", "■ partial": "2", "■ open": "3"}
        self.assertEqual(columns, expected | {"matching bytes": "16.66%"})

    def test_squares_have_the_colors_of_the_bar(self):
        header = [text for text in drawing(("game", 1, "open")).iter(f"{TAG}text") if len(text)]
        self.assertEqual([f"■ {text[0].get('class')}" for text in header], ["".join(t.itertext()) for t in header])
        self.assertEqual(len(header), 3)

    def test_every_state_has_its_own_color(self):
        colors = re.findall(r"^ *\.(?:matching|new|partial|open) { fill: (#\w{6}) }", draw_progress.STYLE, re.M)
        self.assertEqual((len(colors), len(set(colors[:4])), len(set(colors[4:]))), (8, 4, 4))

    def test_same_percentages_as_the_table(self):
        items = [(part, size, state) for part in draw_progress.PARTS for size, state in ((1, "matching"), (2, "open"))]
        items += [(part, 7, "assembly") for part in draw_progress.PARTS]
        in_table = [row[-1] for row in table(functions(*items), draw_progress.PARTS)][1:]
        self.assertEqual([line[-1] for line in lines(drawing(*items))[1:4]], in_table)

    def test_everything_lies_in_the_image(self):
        image = drawing(*[(part, 1, "open") for part in draw_progress.PARTS])
        self.assertLess(max(int(text.get("y")) for text in image.iter(f"{TAG}text")), int(image.get("height")))
        self.assertEqual(image.get("viewBox"), f"0 0 {image.get('width')} {image.get('height')}")

    def test_every_part_is_shown(self):
        self.assertEqual({*draw_progress.PARTS, LIBRARIES}, set(configure.CATEGORIES))

    def test_version(self):
        self.assertEqual(lines(drawing(("game", 1, "open")))[-1], ["main <1>"])


class Changes(unittest.TestCase):
    def drawing(self, before, after):
        old, new = ([Function("f", *item[:2], 0, item[2], i) for i, item in enumerate(items)] for items in (before, after))
        return ElementTree.fromstring(draw_progress.draw(new, "", old))

    def test_new_functions_are_blue(self):
        before = [("game", 10, "matching"), ("game", 20, "partial"), ("game", 30, "open"), ("game", 40, "open")]
        after = [("game", 10, "matching"), ("game", 20, "matching"), ("game", 30, "matching"), ("game", 40, "partial")]
        image = self.drawing(before, after)
        self.assertEqual(bar(image), {"page": 560, "matching": 56, "new": 280, "partial": 224, "open": 0})
        expected = ["Total", "3", "+2", "1", "0", "\u22122", "60.00%", "+50.00%"]
        self.assertEqual(lines(image)[2], expected)

    def test_functions_that_are_lost(self):
        image = self.drawing([("game", 10, "matching"), ("game", 30, "open")], [("game", 10, "open"), ("game", 30, "open")])
        self.assertEqual(bar(image), {"page": 560, "matching": 0, "partial": 0, "open": 560})
        self.assertEqual(lines(image)[2], ["Total", "0", "\u22121", "0", "2", "+1", "0.00%", "\u221225.00%"])

    def test_nothing_changes(self):
        code = [("game", 10, "matching"), ("warpscus", 30, "open"), ("game", 50, "assembly")]
        same, alone = self.drawing(code, code), drawing(*code)
        self.assertEqual(bar(same), bar(alone))
        self.assertEqual(lines(same)[1:4], lines(alone)[1:4])

    def test_changes_have_a_name(self):
        header = lines(self.drawing([("game", 1, "open")], [("game", 1, "open")]))[0]
        self.assertEqual(sorted(header), sorted(["■ this pull request", "■ matching", "■ partial", "■ open", "matching bytes"]))


if __name__ == "__main__":
    unittest.main()
