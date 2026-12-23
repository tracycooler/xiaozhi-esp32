"""Host-compile the board-local emotion mapper used by esp32-s3-lcd-1.54."""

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


class FaceMapperTests(unittest.TestCase):
    def compile_and_run(self, driver):
        compiler = shlex.split(os.environ.get("CXX") or ("g++" if shutil.which("g++") else "c++"))
        if not compiler or shutil.which(compiler[0]) is None:
            self.skipTest("requires a host C++ compiler")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            source = path / "face_mapper_test.cc"
            source.write_text(driver, encoding="utf-8")
            executable = path / "face_mapper_test"
            compiled = subprocess.run(
                compiler
                + [
                    "-std=c++17",
                    "-I",
                    str(BOARD),
                    str(BOARD / "face_mapper.cc"),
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

    def test_server_emotions_map_to_twelve_faces(self):
        self.compile_and_run(
            textwrap.dedent(
                r"""
                #include "face_mapper.h"
                #include <cassert>
                #include <string_view>

                int main() {
                    assert(MapServerEmotion("neutral") == FaceId::kNeutral);
                    assert(MapServerEmotion("cool") == FaceId::kNeutral);
                    assert(MapServerEmotion("confident") == FaceId::kNeutral);
                    assert(MapServerEmotion("relaxed") == FaceId::kNeutral);
                    assert(MapServerEmotion("happy") == FaceId::kHappy);
                    assert(MapServerEmotion("laughing") == FaceId::kHappy);
                    assert(MapServerEmotion("funny") == FaceId::kHappy);
                    assert(MapServerEmotion("silly") == FaceId::kHappy);
                    assert(MapServerEmotion("sad") == FaceId::kSad);
                    assert(MapServerEmotion("crying") == FaceId::kCry);
                    assert(MapServerEmotion("angry") == FaceId::kAngry);
                    assert(MapServerEmotion("surprised") == FaceId::kSurprise);
                    assert(MapServerEmotion("shocked") == FaceId::kSurprise);
                    assert(MapServerEmotion("loving") == FaceId::kLove);
                    assert(MapServerEmotion("kissy") == FaceId::kLove);
                    assert(MapServerEmotion("embarrassed") == FaceId::kShy);
                    assert(MapServerEmotion("thinking") == FaceId::kThink);
                    assert(MapServerEmotion("confused") == FaceId::kThink);
                    assert(MapServerEmotion("winking") == FaceId::kWink);
                    assert(MapServerEmotion("sleepy") == FaceId::kSleep);
                    assert(MapServerEmotion("delicious") == FaceId::kYum);
                    assert(MapServerEmotion("unknown") == FaceId::kNeutral);
                    assert(MapServerEmotion("") == FaceId::kNeutral);
                    assert(IsServerEmotionName("happy"));
                    assert(!IsServerEmotionName("dizzy"));
                    return 0;
                }
                """
            )
        )
