"""Host sampler policy and continuity tests. No title data required."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class MaterialFilter(unittest.TestCase):
    def test_native_and_temporal(self):
        with tempfile.TemporaryDirectory() as d:
            exe = Path(d)/'material'
            subprocess.run(['g++','-std=c++20','-Wall','-Wextra','-Werror',
                            '-I', ROOT/'gpu/shadps4/video_core/texture_cache',
                            ROOT/'tests/material204.cpp','-o',exe],check=True)
            subprocess.run([exe],check=True)
