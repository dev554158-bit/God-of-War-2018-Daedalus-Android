import subprocess, sys, tempfile, unittest
from pathlib import Path
root=Path(__file__).resolve().parents[1]

class Offline185(unittest.TestCase):
    def check_c(self,name):
        with tempfile.TemporaryDirectory() as d:
            exe=Path(d)/'probe'
            subprocess.run(['gcc','-std=gnu11','-O2','-I.','-ffunction-sections',
                '-fdata-sections','-Wl,--gc-sections','tests/gow185_'+name+'.c',
                '-o',exe],cwd=root,check=True)
            subprocess.run([exe],check=True)
    def test_copy(self): self.check_c('copy')
    def test_read(self): self.check_c('read')
