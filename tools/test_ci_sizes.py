#!/usr/bin/env python3
"""Host test of tools/ci_sizes.py: no build, no toolchain. `python3 -I tools/test_ci_sizes.py`"""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ci_sizes  # noqa: E402

SLOT = 0x1F0000


class Report(unittest.TestCase):
    def test_delta_against_main(self):
        table, notes, overflow = ci_sizes.report(
            {"crowpanel7": {"image": 1_811_888, "slot": SLOT}},
            {"crowpanel7": {"image": 1_808_000, "slot": SLOT}})
        self.assertIn("| `crowpanel7` | 1,811,888 | 2,031,616 | 219,728 | 89.2 % | +3,888 |", table)
        self.assertEqual(notes, [])
        self.assertFalse(overflow)

    def test_no_base(self):
        table, _, _ = ci_sizes.report({"crowpanel7": {"image": 1, "slot": SLOT}}, None)
        self.assertIn("| — |", table)
        self.assertIn("No size from main", table)

    def test_tight_crowpanel_warns(self):
        _, notes, overflow = ci_sizes.report(
            {"crowpanel7": {"image": SLOT - 1000, "slot": SLOT},
             "p4-s070-wba": {"image": 0x600000 - 1000, "slot": 0x600000}}, None)
        self.assertEqual(len(notes), 1)          # only the board that decides the growth
        self.assertTrue(notes[0].startswith("::warning::crowpanel7: 1,000 B left"))
        self.assertFalse(overflow)

    def test_overflow_fails(self):
        _, notes, overflow = ci_sizes.report(
            {"waveshare-p4-7b": {"image": 0x600001, "slot": 0x600000}}, None)
        self.assertTrue(overflow)
        self.assertTrue(notes[0].startswith("::error::waveshare-p4-7b: the image is 1 B larger"))


class Partitions(unittest.TestCase):
    def test_first_app_slot(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "p.csv"
            p.write_text("# comment, app, x, y, 0x1\nnvs, data, nvs, 0x9000, 0x5000,\n"
                         "app0, app, ota_0, 0x10000, 0x1F0000,\napp1, app, ota_1, 0x200000, 0x10,\n")
            self.assertEqual(ci_sizes.app_slot(p), SLOT)

    def test_each_board_names_a_table(self):
        self.assertEqual(ci_sizes.app_slot(ci_sizes.partitions_of("crowpanel7")), SLOT)
        for env in ("waveshare-p4-7b", "p4-s070-wba"):
            self.assertEqual(ci_sizes.app_slot(ci_sizes.partitions_of(env)), 0x600000)


if __name__ == "__main__":
    unittest.main()
