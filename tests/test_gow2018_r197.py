from pathlib import Path
import os
import subprocess
import unittest
import tempfile

ROOT = Path(__file__).resolve().parents[1]
VK = ROOT/'gpu/shadps4/video_core/renderer_vulkan'


class AndroidMemory(unittest.TestCase):
    def test_pressure(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp)/'pressure'
            subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror',
                            '-I',VK,ROOT/'tests/gow197_memory.cpp','-o',exe],check=True)
            for profile in ("8", "12", "16"):
                subprocess.run([exe],check=True,env=dict(os.environ,GOW138_RAM_PROFILE=profile))

    def test_staging_on_gen8(self):
        text=(ROOT/'tools/android/bionic/run-bionic.sh').read_text()
        code=text[text.index('# Idle upload reclamation'):text.index('export GOW3_AFFINITY_PROFILE=')]
        for profile,expected in [('8','1'),('12','1'),('16','off')]:
            result=subprocess.check_output(['sh','-eu','-c',code+'echo "${GOW155_STAGING:-off} $affinity_profile"'],
                env={'chip':'0x44050001','GOW138_RAM_PROFILE':profile},text=True)
            self.assertEqual(result.strip(),expected+' 5')
