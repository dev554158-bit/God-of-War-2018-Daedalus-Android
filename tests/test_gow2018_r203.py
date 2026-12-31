import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

class OfflineReplay(unittest.TestCase):
    def test_grouping_and_rejection(self):
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder)/'memo'
            subprocess.run(['g++', '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
                            '-I', ROOT/'gpu/shadps4/video_core/renderer_vulkan',
                            ROOT/'tests/r203/memo.cpp', '-o', exe], check=True)
            subprocess.run([exe], check=True)

    def test_atlas_and_exclusions(self):
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder)/'atlas'
            subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror',
                            '-I',ROOT/'gpu/shadps4',ROOT/'tests/r203/atlas.cpp','-o',exe],check=True)
            subprocess.run([exe],input=b'',check=True)
