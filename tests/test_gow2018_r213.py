from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class OfflineProfiles(unittest.TestCase):
    def test_recompile_for_active_profile(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            header = Path('gpu/shadps4/shader_recompiler/profile.h')
            (work/header).parent.mkdir(parents=True)
            shutil.copyfile(ROOT/header, work/header)
            subprocess.run(['git', 'apply', f'--include={header}',
                            ROOT/'tools/android/bionic/gow2018-r130.patch'],
                           cwd=work, check=True)
            subprocess.run(['g++', '-std=c++20', '-I', work/'gpu/shadps4',
                            '-I', ROOT/'gpu/shadps4', ROOT/'tests/r179/replay.cpp',
                            '-l:libxxhash.so.0', '-o', work/'replay'], check=True)
            subprocess.run([work/'replay', work], check=True)
