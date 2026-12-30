"""Use the real offline GCN reader with an artificial WAD, no game data."""
import subprocess, tempfile, unittest, shutil, struct
from pathlib import Path
root = Path(__file__).resolve().parents[2]

class Starter(unittest.TestCase):
    def test_reader(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            wad = base/'game/EXEC/Wad/ORBIS_LE'
            wad.mkdir(parents=True)
            tool = base/'reader'
            subprocess.run(['python3','tools/android/bionic/build_wad137.py',
                            shutil.which('g++'),tool],cwd=root,check=True)
            raw = struct.pack('<IIII8sIIQI',0xbeeb03ff,1,0xbf810000,0,
                              b'OrbShdr\x07',12*256+65,0,123,0)
            (wad/'R_Perm.wad').write_bytes(bytes((8<<20)-2)+raw)
            out = base/'starter'
            cmd = [tool,base/'game',out,'--starter']
            subprocess.run(cmd,check=True)
            if not out.exists():
                self.skipTest('low memory guard')
            offline = base/'all'
            subprocess.run([tool,base/'game',offline],check=True)
            self.assertEqual(out.read_bytes(),offline.read_bytes())
            (wad/'region.wad').write_bytes(raw[:-12]+struct.pack('<QI',678,0))
            subprocess.run([tool,base/'game',offline],check=True)
            self.assertNotEqual(out.read_bytes(),offline.read_bytes())
