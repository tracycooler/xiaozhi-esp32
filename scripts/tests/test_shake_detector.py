"""Host-compile the board-local shake detector used by esp32-s3-lcd-1.54."""

import os
import shlex
import shutil
import subprocess
import tempfile
import textwrap
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
BOARD = ROOT / "main/boards/waveshare/esp32-s3-lcd-1.54"


class ShakeDetectorTests(unittest.TestCase):
    def compile_and_run(self, driver):
        compiler = shlex.split(os.environ.get("CXX") or ("g++" if shutil.which("g++") else "c++"))
        if not compiler or shutil.which(compiler[0]) is None:
            self.skipTest("requires a host C++ compiler")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            source = path / "shake_detector_test.cc"
            source.write_text(driver, encoding="utf-8")
            executable = path / "shake_detector_test"
            compiled = subprocess.run(
                compiler
                + [
                    "-std=c++17",
                    "-I",
                    str(BOARD),
                    str(BOARD / "shake_detector.cc"),
                    str(source),
                    "-o",
                    str(executable),
                ],
                capture_output=True,
                text=True,
            )
            self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_shake_requires_consecutive_jerk_and_honors_cooldown(self):
        self.compile_and_run(
            textwrap.dedent(
                r"""
                #include "shake_detector.h"
                #include <cassert>

                int main() {
                    ShakeDetector detector(1.6f, 2, 2500);
                    assert(!detector.Update(0.0f, 0.0f, 1.0f, 0));
                    assert(!detector.Update(0.1f, 0.0f, 1.0f, 50));
                    assert(!detector.Update(1.2f, 0.8f, 0.2f, 100));
                    assert(detector.Update(-1.1f, -0.7f, 1.3f, 150));
                    assert(!detector.Update(1.3f, 0.9f, 0.1f, 200));
                    assert(!detector.Update(-1.2f, -0.8f, 1.2f, 250));
                    assert(!detector.Update(1.2f, 0.8f, 0.2f, 2800));
                    assert(detector.Update(-1.1f, -0.7f, 1.3f, 2850));
                    return 0;
                }
                """
            )
        )
