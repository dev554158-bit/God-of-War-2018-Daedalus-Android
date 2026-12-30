import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'scripts'))
import gow_r73 as cache


class Persistence(unittest.TestCase):
    def test_restart_and_failures(self):
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp)/'profile'
            generation = home/'gen-test'
            folder = cache.recipes(generation)
            folder.mkdir(parents=True)
            binary = Path(tmp)/'check'
            subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror',
                            '-I',ROOT/'gpu/shadps4/video_core/renderer_vulkan',
                            ROOT/'tests/r181/persistence.cpp','-o',binary],check=True)
            path = folder/'driver-v1/test/0.bin'
            def run(mode):
                return subprocess.run([binary,mode,path],check=True,stderr=subprocess.PIPE,
                                      text=True).stderr
            for mode in ('empty','prior'):
                self.assertIn('phase=write bytes=256 errno=27',run(mode))
            self.assertIn('phase=allocate bytes=537919488 errno=12',run('memory'))
            self.assertEqual(run('save').count('GOW_CACHE_RETRY'),5)
            run('load')
            (folder/'profile.bin').write_bytes(b'profile')
            (folder/'pipeline.key').touch()
            (generation/'title').write_text(cache.TITLE)
            (generation/'building').touch()
            (generation/'saved').touch()
            result = home/'result'
            result.write_text('status=complete\ntotal=1\nloaded=1\n')
            cache.promote(generation,result)
            self.assertEqual(cache.current(home),generation)
            with path.open('r+b') as file:
                file.seek(-1,2)
                file.write(b'x')
            self.assertIsNone(cache.current(home,repair=False))

    def test_partial_resume(self):
        import struct
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp)/'profile'
            generation = home/'gen-test'
            folder = cache.recipes(generation)
            slot = folder/'driver-v1/test'
            slot.mkdir(parents=True)
            binary = Path(tmp)/'check'
            subprocess.run(['g++','-std=c++20','-Wall','-Wextra','-Werror',
                            '-I',ROOT/'gpu/shadps4/video_core/renderer_vulkan',
                            ROOT/'tests/r181/resume.cpp','-o',binary],check=True)
            subprocess.run([binary,slot,'first'],check=True)
            payload = struct.pack('<4I16s',32,1,1,2,b'uuid')+b'data'
            (slot/'0.bin').write_bytes(struct.pack('<4I16sQQ',0x31434447,1,2,3,b'uuid',len(payload),123)+payload)
            (folder/'profile.bin').write_bytes(b'profile')
            for i in range(10000):
                (folder/f'{i}.key').write_bytes(b'recipe')
            (generation/'title').write_text(cache.TITLE)
            (generation/'building').touch()
            result = home/'result'
            result.write_text('status=partial\ntotal=10000\nloaded=9999\n')
            cache.promote(generation,result)
            self.assertIsNone(cache.current(home))
            dest = cache.begin(home,Path(tmp),'precompile')
            restored = cache.recipes(dest)/'driver-v1/test'
            self.assertEqual((restored/'0.bin').read_bytes(),(slot/'0.bin').read_bytes())
            subprocess.run([binary,restored,'resume'],check=True)
            result.write_text('status=complete\ntotal=10000\nloaded=10000\n')
            cache.promote(dest,result)
            self.assertEqual(cache.current(home),dest)
            self.assertFalse((home/'resume196').exists())
