"""The publishing ritual (scripts/release.ps1), run with stand-ins for gh and cmake.

The script works in the folder above its own, so a copy in a temporary folder
builds and publishes nothing: PATH holds the stand-ins and Windows alone, and
they only write down how they were called. Skipped (77) without PowerShell.
"""

import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "scripts" / "release.ps1"
POWERSHELL = shutil.which("powershell")
ZIP = Path("build/build/Release/dist/Mechapunk-1.2.3.zip")

GH = """@echo off
echo gh %*>>"%CALLS%"
if "%2"=="view" exit /b %RELEASE_STANDS%
exit /b 0
"""
CMAKE = """@echo off
echo cmake %*>>"%CALLS%"
if "%1"=="--build" (
  mkdir build\\build\\Release\\dist
  echo bundle>build\\build\\Release\\dist\\Mechapunk-1.2.3.zip
)
exit /b 0
"""


class ReleaseScript(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.repo = Path(folder.name)
        (self.repo / "scripts").mkdir()
        (self.repo / "bin").mkdir()
        shutil.copy(SCRIPT, self.repo / "scripts")
        (self.repo / "bin" / "gh.cmd").write_text(GH)
        (self.repo / "bin" / "cmake.cmd").write_text(CMAKE)

    def run_script(self, version, *more, stands=False):
        system = Path(os.environ["SystemRoot"]) / "System32"
        env = dict(os.environ, PATH=f"{self.repo / 'bin'};{system}", CALLS=str(self.repo / "calls.txt"),
                   RELEASE_STANDS="0" if stands else "1")
        # PowerShell 7 leaves its own modules here, which Windows PowerShell cannot load.
        env = {name: value for name, value in env.items() if name.upper() != "PSMODULEPATH"}
        return subprocess.run(
            [POWERSHELL, "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File",
             str(self.repo / "scripts" / "release.ps1"), version, "What is new", *more],
            env=env, cwd=self.repo, capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=120)

    def calls(self):
        path = self.repo / "calls.txt"
        return path.read_text().splitlines() if path.exists() else []

    # REQ-241
    def test_a_confirmed_release_is_built_hashed_and_published(self):
        done = self.run_script("1.2.3", "-Confirm")
        self.assertEqual(done.returncode, 0, done.stderr)
        calls = self.calls()
        self.assertEqual(len(calls), 4, calls)
        self.assertTrue(calls[0].startswith("gh release view v1.2.3"), calls)
        self.assertIn("-DMECHAPUNK_VERSION=1.2.3", calls[1])
        self.assertIn("--target bundle", calls[2])
        self.assertTrue(calls[3].startswith("gh release create v1.2.3 "), calls)
        self.assertIn("Mechapunk-1.2.3.zip ", calls[3])
        self.assertIn("Mechapunk-1.2.3.zip.sha256", calls[3])
        self.assertIn("What is new", calls[3])
        written = (self.repo / f"{ZIP}.sha256").read_text().split()
        self.assertEqual(written, [hashlib.sha256((self.repo / ZIP).read_bytes()).hexdigest(), ZIP.name])

    # REQ-241
    def test_nothing_is_published_without_a_yes(self):
        self.run_script("1.2.3")
        self.assertTrue(any("--target bundle" in call for call in self.calls()), self.calls())
        self.assertFalse(any("release create" in call for call in self.calls()), self.calls())

    # REQ-241
    def test_a_malformed_or_standing_version_is_refused_before_any_build(self):
        for version in ("1.2", "v1.2.3", "1.2.3-beta"):
            self.assertNotEqual(self.run_script(version, "-Confirm").returncode, 0, version)
        self.assertEqual(self.calls(), [])
        self.assertNotEqual(self.run_script("1.2.3", "-Confirm", stands=True).returncode, 0)
        self.assertEqual(len(self.calls()), 1, self.calls())


if __name__ == "__main__":
    if sys.platform != "win32" or POWERSHELL is None:
        sys.exit(77)
    unittest.main()
