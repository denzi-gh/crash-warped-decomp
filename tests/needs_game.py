"""Leave out what needs the original files and their split."""
import unittest
from pathlib import Path

needs_game = unittest.skipUnless(Path("objdiff.json").exists(), "needs the game and configure.py")
