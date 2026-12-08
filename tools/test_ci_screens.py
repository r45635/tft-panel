#!/usr/bin/env python3
"""Host test of tools/ci_screens.py (needs Pillow, as the CI's simulator job):
`uv run --with pillow==11.0.0 python -I tools/test_ci_screens.py`"""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ci_screens  # noqa: E402
from PIL import Image  # noqa: E402


def png(path: Path, size=(40, 20), colour=(10, 20, 30), dot=None):
    img = Image.new("RGB", size, colour)
    if dot:
        img.putpixel(dot, (255, 255, 255))
    img.save(path)


class Compare(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        root = Path(self.tmp.name)
        self.new, self.base, self.out = root / "new", root / "base", root / "out"
        self.new.mkdir(), self.base.mkdir()

    def tearDown(self):
        self.tmp.cleanup()

    def test_identical(self):
        png(self.base / "a.png"), png(self.new / "a.png")
        r = ci_screens.compare(self.new, self.base, self.out)
        self.assertEqual(r["same"], 1)
        self.assertIn("All 1 pictures identical", ci_screens.summary(r))
        self.assertFalse(self.out.exists())

    def test_one_pixel_changed(self):
        png(self.base / "a.png"), png(self.new / "a.png", dot=(3, 4))
        r = ci_screens.compare(self.new, self.base, self.out)
        self.assertEqual(r["changed"], [("a.png", 1)])
        with Image.open(self.out / "a.png") as t:
            self.assertEqual(t.size, (3 * 40 + 2 * ci_screens.GAP, 20))
            self.assertEqual(t.getpixel((2 * (40 + ci_screens.GAP) + 3, 4)), ci_screens.MAGENTA)
        self.assertIn("- changed: `a.png` (1 pixels)", ci_screens.summary(r))

    def test_same_pixels_other_bytes(self):
        Image.new("RGB", (8, 8), (1, 2, 3)).save(self.base / "a.png", compress_level=0)
        Image.new("RGB", (8, 8), (1, 2, 3)).save(self.new / "a.png", compress_level=9)
        r = ci_screens.compare(self.new, self.base, self.out)
        self.assertEqual((r["same"], r["changed"]), (1, []))

    def test_added_removed_resized(self):
        png(self.new / "new.png"), png(self.base / "old.png")
        png(self.base / "s.png"), png(self.new / "s.png", size=(41, 20))
        r = ci_screens.compare(self.new, self.base, self.out)
        self.assertEqual((r["added"], r["removed"], r["resized"]), (["new.png"], ["old.png"], ["s.png"]))
        text = ci_screens.summary(r)
        self.assertIn("- new: `new.png`", text)
        self.assertIn("- gone: `old.png`", text)

    def test_no_base_is_not_an_error(self):
        png(self.new / "a.png")
        self.assertEqual(ci_screens.main([str(self.new), str(self.base / "missing"), str(self.out)]), 0)


if __name__ == "__main__":
    unittest.main()
