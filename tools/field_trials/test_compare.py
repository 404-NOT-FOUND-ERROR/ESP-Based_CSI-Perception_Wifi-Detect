#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Offline regressions using simulated inputs only."""
import json
from pathlib import Path
import tempfile
import unittest

from compare import compare


SAMPLE = Path(__file__).with_name("simulated.json")


class FieldTest(unittest.TestCase):
    def setUp(self):
        self.source = json.loads(SAMPLE.read_bytes())
        self.rows = self.source["trials"]
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name) / "trial.json"

    def run_trial(self, *rows):
        self.source["trials"] = rows or self.rows
        self.path.write_text(json.dumps(self.source), encoding="utf-8")
        return compare(self.path)

    def test_paired_effect(self):
        r = compare(SAMPLE)
        self.assertTrue(r["simulated"])
        self.assertEqual(r["pairs"], 5)
        self.assertEqual([x["id"] for x in r["excluded"]], ["lost-link"])
        self.assertEqual(r["quiet_ms"], 1800000)
        self.assertEqual(r["radar"]["quiet_per_hour"], 2)
        self.assertEqual(r["radar_csi"]["quiet_per_hour"], 0)
        self.assertEqual(r["radar"]["median_delay_ms"], 1900)
        self.assertEqual(r["radar_csi"]["median_delay_ms"], 1950)
        self.assertEqual(r["radar_csi"]["arrival_extras"], 1)
        self.assertEqual(r["delta"], {"gained": ["return"], "lost": ["enter-side"],
                                      "quiet_events": {"empty-chair": -1, "reading": 0},
                                      "both_hit": 1, "paired_median_delay_ms": -600})

    def test_boundaries_and_extras(self):
        row = self.rows[0]
        row.update(radar_ms=[100, 5000, 5001, 10000], radar_csi_ms=[4999, 10000])
        r = self.run_trial(row)
        self.assertEqual(r["radar"]["hits"], 1)
        self.assertEqual(r["radar"]["median_delay_ms"], 0)
        self.assertEqual(r["radar"]["arrival_extras"], 3)
        self.assertEqual(r["radar_csi"]["misses"], 1)
        self.assertEqual(r["radar_csi"]["arrival_extras"], 2)
        self.assertIsNone(r["radar_csi"]["median_delay_ms"])
        self.assertIsNone(r["delta"]["paired_median_delay_ms"])
        self.assertIsNone(r["radar"]["quiet_per_hour"])
        self.assertIsNone(r["radar"]["quiet_false_events"])

    def test_missing_lanes_are_excluded_in_pairs(self):
        r = self.run_trial(self.rows[3], dict(self.rows[4], radar_ms=None,
                                            radar_csi_ms=[2000], reason="lost UART"))
        self.assertEqual(r["pairs"], 1)
        self.assertEqual(r["quiet_ms"], 900000)
        self.assertEqual(r["radar"]["quiet_per_hour"], 4)
        self.assertEqual(r["radar_csi"]["quiet_per_hour"], 0)
        self.assertIsNone(r["radar"]["median_delay_ms"])
        with self.assertRaises(ValueError):
            self.run_trial(self.rows[5])

    def test_invalid_trials(self):
        for patch in ({"radar_ms": None}, {"radar_ms": [True]}, {"radar_ms": [3, 3]},
                      {"radar_ms": [10, 2]}, {"radar_ms": [20000]}, {"arrival_ms": [1, 2]},
                      {"arrival_ms": 15001}, {"duration_ms": 0}, {"truth": "quiet"},
                      {"truth": "missing"}, {"simulated": False}, {"simulated": 1},
                      {"reason": "bad"}, {"error": True}, {"id": ""}):
            with self.subTest(patch=patch), self.assertRaises(ValueError):
                self.run_trial(dict(self.rows[0], **patch))
        del self.rows[3]["radar_ms"]
        with self.assertRaises(ValueError):
            self.run_trial(self.rows[3])

    def test_duplicates(self):
        with self.assertRaises(ValueError):
            self.run_trial(self.rows[3], self.rows[3])
        self.path.write_text(SAMPLE.read_text(encoding="utf-8").replace(
            '"radar_ms": [7300]', '"radar_ms": [7300], "radar_ms": []'), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "duplicate JSON key"):
            compare(self.path)

    def test_field_provenance(self):
        self.source["simulated"] = False
        a, b = (dict(row, simulated=False) for row in self.rows[:2])
        with self.assertRaises(ValueError):
            self.run_trial(a)
        a["source_sha256"] = b["source_sha256"] = "a" * 64
        with self.assertRaises(ValueError):
            self.run_trial(a, b)
        b["source_sha256"] = "b" * 64
        self.assertFalse(self.run_trial(a, b)["simulated"])


if __name__ == "__main__":
    unittest.main()
