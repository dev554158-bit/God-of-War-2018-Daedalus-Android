import subprocess
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class Memory200(unittest.TestCase):
    def run_case(self,case,data=''):
        with tempfile.TemporaryDirectory() as d:
            target=Path(d)/case
            subprocess.run(['g++','-O2','-std=c++20','-Wall','-Wextra','-Werror',
                            '-I',ROOT/'gpu/shadps4/video_core',ROOT/'tests'/f'gow200_{case}.cpp',
                            '-o',target],check=True)
            return subprocess.check_output([target],input=data,text=True)
    def test_pages(self):
        out=self.run_case('pages','1000000000 1048576\n10000ffff0 65536\nffffff0000 65536\n')
        self.assertIn('ranges=3',out)
        self.assertIn('dirty pages 64',out)
    def test_boundary(self):
        self.assertIn('ranges=1',self.run_case('pages','fffffff000 4096\n'))
