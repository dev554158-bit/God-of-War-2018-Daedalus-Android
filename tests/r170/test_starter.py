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

class Regional176(unittest.TestCase):
    def test_unseen_nested_shader_and_full_dictionary(self):
        import os
        with tempfile.TemporaryDirectory() as tmp:
            base=Path(tmp)
            wad=base/'game/EXEC/Wad/ORBIS_LE'
            region=wad/'region'/'new'
            region.mkdir(parents=True)
            tool=base/'reader'
            # Lower only the dictionary threshold to exercise the actual overflow path.
            src=base/'tools/android/bionic'
            src.mkdir(parents=True)
            (base/'gpu').symlink_to(root/'gpu',target_is_directory=True)
            text=(root/'tools/android/bionic/wad137.cpp').read_text()
            (src/'wad137.cpp').write_text(text.replace('dictionary.size()>=300000','dictionary.size()>=1'))
            subprocess.run(['python3',root/'tools/android/bionic/build_wad137.py',
                            shutil.which('g++'),tool],cwd=base,check=True)
            def shader(kind,seed):
                return struct.pack('<IIII8sIIQI',0xbeeb03ff,1,0xbf810000,0,
                                   b'OrbShdr\x07',12*256+kind,0,seed,0)
            (wad/'R_Perm.wad').write_bytes(shader(65,222))
            (region/'Unseen.WAD').write_bytes(shader(65,123)+shader(69,123))
            target=base/'wanted'
            target.write_text('123 69\n')
            env=dict(os.environ,GOW176_TARGETS=str(target))
            out=base/'catalog'
            cmd=[tool,base/'game',out]
            # R188 preserves the full-dictionary mixed stream by default.
            # Check both paths and keep the original raw fallback assertions.
            hybrid=dict(env)
            hybrid.pop('GOW188_DISABLE',None)
            subprocess.run(cmd,env=hybrid,check=True)
            data=out.read_bytes()
            _,width,n,items,_=struct.unpack_from('<5I',data)
            self.assertEqual(n,2)
            offset=20+items*width
            found=set()
            for i in range(n):
                seed,words,tokens=struct.unpack_from('<QII',data,offset)
                found.add(seed)
                self.assertEqual(words,3)
                self.assertEqual(tokens,2)
                self.assertEqual(struct.unpack_from('<II',data,offset+16+words*4),(0,0xfffffffe))
                offset+=16+4*(words+tokens)
            self.assertEqual(found,{123,222})
            self.assertEqual(offset,len(data))
            subprocess.run(cmd,env=dict(env,GOW188_DISABLE='1'),check=True)
            data=out.read_bytes()
            _,width,n,items,_=struct.unpack_from('<5I',data)
            self.assertEqual(n,1)
            self.assertEqual(struct.unpack_from('<QII',data,20+items*width),(123,3,1))
            self.assertEqual(data[-4:],b'\xff'*4)
            cancelled=subprocess.run(cmd,env=dict(env,GOW111_CANCEL=str(target)))
            self.assertEqual(cancelled.returncode,80)
            self.assertEqual(data,out.read_bytes())

    def test_embedded_filter178(self):
        import os
        with tempfile.TemporaryDirectory() as tmp:
            base=Path(tmp)
            wad=base/'game/exec/wad/orbis_le'
            wad.mkdir(parents=True)
            tool=base/'reader'
            subprocess.run(['python3','tools/android/bionic/build_wad137.py',
                            shutil.which('g++'),tool],cwd=root,check=True)
            def stage(ident,kind=65):
                return struct.pack('<IIII8sIIQI',0xbeeb03ff,1,0xbf810000,0,
                                   b'OrbShdr\x07',12*256+kind,0,ident,0)
            (wad/'main.wad').write_bytes(stage(11))
            (base/'game/eboot.bin').write_bytes(stage(11)+stage(12)+stage(13)+stage(14,69))
            target=base/'targets'
            target.write_text('11 65\n12 65\n14 65\n')
            env=dict(os.environ,GOW176_TARGETS=str(target))
            cmd=[tool,base/'game',base/'out']
            self.assertEqual(int(subprocess.check_output(cmd,env=env)),1)
            env['GOW178_EMBEDDED']='1'
            self.assertEqual(int(subprocess.check_output(cmd,env=env)),2)
            data=(base/'out').read_bytes()
            _,width,_,items,_=struct.unpack_from('<5I',data)
            offset=20+width*items
            for expected in (11,12):
                h,n,t=struct.unpack_from('<QII',data,offset)
                self.assertEqual(h,expected)
                offset+=16+4*(n+t)
            self.assertEqual(offset,len(data))
