from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class DrawRecVertex(unittest.TestCase):
    def test_layout_and_stream_transitions(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp)/'vertex'
            subprocess.run(['g++', '-std=c++20', '-O3', '-Wall', '-Wextra', '-Werror',
                            '-I', ROOT/'gpu/shadps4/video_core/renderer_vulkan',
                            ROOT/'tests/r217/vertex.cpp', '-o', exe], check=True)
            subprocess.run([exe], check=True)
