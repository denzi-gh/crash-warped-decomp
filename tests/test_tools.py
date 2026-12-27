import importlib
import sys
import unittest
from pathlib import Path

sys.path.insert(0, "tools")


class Tools(unittest.TestCase):
    def test_every_tool_can_be_loaded(self):
        for path in Path("tools").glob("*.py"):
            with self.subTest(path.name):
                importlib.import_module(path.stem)


if __name__ == "__main__":
    unittest.main()
