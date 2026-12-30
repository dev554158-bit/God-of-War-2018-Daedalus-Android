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

    def test_compute_mask(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            wad = base/'game/exec/wad/orbis_le'
            wad.mkdir(parents=True)
            tool = base/'reader'
            subprocess.run(['python3','tools/android/bionic/build_wad137.py',
                            shutil.which('g++'),tool],cwd=root,check=True)
            def stage(kind, ident):
                # s_mov_b32 exec_lo, 0 and s_mov_b32 exec_hi, -1
                return struct.pack('<IIIIII8sIIQI',0xbeeb03ff,2,0xbefe0380,
                                   0xbeff03c1,0xbf810000,0,b'OrbShdr\x07',
                                   20*256+kind,0,ident,0)
            raw = stage(81,44)
            (wad/'R_System.wad').write_bytes(raw+raw+stage(85,55)+stage(81,66)[:22])
            for suffix in ([],['--starter']):
                out = base/('starter' if suffix else 'full')
                subprocess.run([tool,base/'game',out,*suffix],check=True)
                if suffix and not out.exists():
                    self.skipTest('low memory guard')
                blob = out.read_bytes()
                magic,width,count,items,words = struct.unpack_from('<5I',blob)
                self.assertEqual((magic,count),(0x137c0001,1))
                pos = 20+width*items
                self.assertEqual(len(blob),pos+4*words)
                self.assertEqual(struct.unpack_from('<QII',blob,pos),(44,5,4))
                self.assertEqual(blob[pos+16:pos+36],raw[:20])
