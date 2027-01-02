# REQ-301
"""The scripts that check quality, fed with reports instead of real runs."""

import json
import re
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
sys.dont_write_bytecode = True

import coverage  # noqa: E402
import speed_check  # noqa: E402

SPEED = """speed: 10000 robots, 218 buildings, 9 stations; 4320 minutes in 2.912 s = 1483 minutes/s
  ordinary      3888 minutes, mean 0.465 ms, worst 1.844 ms, 62.1% of the time
  half hours     141 minutes, mean 4.475 ms, worst 55.899 ms, 21.7% of the time
  made or loaded in 1.684 s; peak memory 51 MB
"""


def views(kind="levels", ms=12.5):
    return "".join(f"  {kind} {place} {time}:   {ms} ms (processor 1.0, graphics card 1.0)\n"
                   for place in ("city", "district", "low", "street") for time in ("noon", "night"))


class Coverage(unittest.TestCase):
    def entry(self, name, covered, count):
        return {"filename": name, "summary": {"lines": {"covered": covered, "count": count}}}

    def test_only_the_games_own_files_count(self):
        root = Path("D:/Game")
        export = {"data": [{"files": [
            self.entry("d:\\Game\\sim\\src\\A.cpp", 9, 10), self.entry("D:/Game/app/B.cpp", 1, 4),
            self.entry("D:/Game/tests/T.cpp", 5, 5), self.entry("C:/other/sim/C.cpp", 0, 100)]}]}
        self.assertEqual(coverage.by_part(export, root), {"sim": {"sim/src/A.cpp": (9, 10)}, "app": {"app/B.cpp": (1, 4)}})

    def test_a_part_under_its_floor_is_named(self):
        parts = {"sim": {"a": (9, 10), "b": (0, 10)}, "app": {"c": (6, 10)}}
        self.assertEqual(coverage.percent(parts["sim"]), 45.0)
        self.assertEqual(coverage.below(parts, {"sim": 45, "app": 60}), [])
        problems = coverage.below(parts, {"sim": 46, "app": 60})
        self.assertEqual(len(problems), 1)
        self.assertIn("sim", problems[0])

    def test_nothing_measured_is_under_every_floor(self):
        self.assertEqual(len(coverage.below({"sim": {}, "app": {}}, {"sim": 1, "app": 1})), 2)


class Speed(unittest.TestCase):
    def test_reads_the_simulations_report(self):
        self.assertEqual(speed_check.read_speed(SPEED), {"minutesPerSecond": 1483, "worstMinuteMs": 55.899,
                                                         "madeSeconds": 1.684, "peakMemoryMb": 51})
        with self.assertRaises(ValueError):
            speed_check.read_speed("Simulated 1440 minutes")

    def test_reads_the_views_after_the_first_round(self):
        read = speed_check.read_views(views("waking", 30.0) + views())
        self.assertEqual(len(read), 8)
        self.assertEqual(set(read.values()), {12.5})
        with self.assertRaises(ValueError):
            speed_check.read_views(views("waking"))

    def test_reads_the_rush_hour(self):  # REQ-363
        text = "".join(f"{case:>16} {view:>8}: {ms:6.1f} ms (placing 1.0)\n" for case, ms in (("rush", 40.0), ("no-walkers", 20.0))
                       for view in ("city", "district", "low", "street"))
        read = speed_check.read_rush(text)
        self.assertEqual(len(read), 4)
        self.assertEqual(set(read.values()), {40.0})
        with self.assertRaises(ValueError):
            speed_check.read_rush("")

    def test_takes_the_best_of_the_runs(self):
        self.assertEqual(speed_check.best([{"minutesPerSecond": 5, "madeSeconds": 2}, {"minutesPerSecond": 7, "madeSeconds": 3}]),
                         {"minutesPerSecond": 7, "madeSeconds": 2})

    def test_names_every_broken_limit(self):
        figures = speed_check.read_speed(SPEED)
        self.assertEqual(speed_check.slow_simulation(figures, figures), [])
        strict = {"minutesPerSecond": 1484, "worstMinuteMs": 55, "madeSeconds": 1.6, "peakMemoryMb": 50}
        self.assertEqual(len(speed_check.slow_simulation(figures, strict)), 4)
        self.assertEqual(speed_check.slow_views({"city noon": 16.7}, 16.7), [])
        self.assertEqual(len(speed_check.slow_views({"city noon": 16.8, "low noon": 9.0}, 16.7)), 1)


class Limits(unittest.TestCase):
    """The numbers of the registry are those the scripts use."""

    def setUp(self):
        self.limits = json.loads((ROOT / "scripts/quality_limits.json").read_text(encoding="utf-8"))
        text = (ROOT / "docs/requirements/quality.md").read_text(encoding="utf-8")
        self.rules = dict(re.findall(r"^- (REQ-\d+) \| ([^|]+) \|", text, re.M))

    def test_coverage(self):
        floors = self.limits["coveragePercent"]
        self.assertIn(f"{floors['sim']}% of the lines of `sim/`", self.rules["REQ-298"])
        self.assertIn(f"{floors['app']}% of the lines of `app/`", self.rules["REQ-298"])

    def test_pictures(self):
        for ms in self.limits["pictureMs"].values():
            self.assertIn(f"{ms} ms", self.rules["REQ-299"])
        *seeds, last = self.limits["pictureSeeds"]
        self.assertIn(f"seeds {', '.join(map(str, seeds))} and {last}", self.rules["REQ-299"])

    def test_simulation(self):
        for case in self.limits["simulation"]:
            days = "1 day" if case["days"] == 1 else f"{case['days']} days"
            words = (rf"{case['robots']} robots for {days} at {case['minutesPerSecond']} [^,;]*or more, no minute over "
                     rf"{case['worstMinuteMs']} ms, made in at most {case['madeSeconds']} s, in at most {case['peakMemoryMb']} MB")
            self.assertRegex(self.rules["REQ-300"], words)


if __name__ == "__main__":
    unittest.main()
