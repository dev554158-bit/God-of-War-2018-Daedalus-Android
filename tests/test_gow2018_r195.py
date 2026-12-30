from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'scripts'))
import gow_r73


def compile_transfer(tmp):
    inc = ROOT/'gpu/shadps4/video_core/renderer_vulkan/gow175_offline.inc'
    text = inc.read_text()
    source = tmp/'transfer.cpp'
    source.write_text("""
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <vector>
""" + text[text.index("template<class Stop>"):text.index("inline bool Rebuild")] + """
int main(int argc, char** argv) {
    assert(argc==6);
    int remaining=std::stoi(argv[4]);
    return Merge195(argv[1],argv[2],true,std::stoul(argv[3]),
                    [&]{ return remaining--==0; },std::stoi(argv[5])) ? 0 : 1;
}
""")
    exe = tmp/'transfer'
    subprocess.run(['g++','-std=c++20','-Wall','-Wextra','-Werror',source,'-o',exe],check=True)
    return exe


class Transfer195(unittest.TestCase):
    def test_merge(self):
        for locked in (0,1):
            with self.subTest(locked=locked):
                self.merge(locked)

    def merge(self,locked):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            exe=compile_transfer(root)
            src,dst=root/'stage',root/'cache'
            src.mkdir()
            dst.mkdir()
            (dst/'profile.bin').write_bytes(b'original')
            (dst/'driver-v1').mkdir()
            (dst/'driver-v1/slot').write_bytes(b'keep')
            for name in ('new.spv','new.meta','new.key','profile.bin'):
                (src/name).write_text(name)
            def run(n,stop=-1):
                return subprocess.run([exe,src,dst,str(n),str(stop),str(locked)]).returncode
            self.assertEqual(run(2),1)
            (dst/'new.key').write_bytes(b'donor')
            self.assertEqual(run(1),1)
            self.assertEqual((dst/'new.key').read_bytes(),b'donor')
            (dst/'new.key').unlink()
            (dst/'new.meta').symlink_to('absent')
            self.assertEqual(run(1),1)
            (dst/'new.meta').unlink()
            for i in range(3):
                self.assertEqual(run(1,i),1)
                self.assertEqual(len(list(src.iterdir())),4)
                self.assertEqual(len(list(dst.iterdir())),2)
            self.assertEqual(run(1),0)
            self.assertEqual((dst/'profile.bin').read_bytes(),b'original')
            self.assertEqual((dst/'driver-v1/slot').read_bytes(),b'keep')
            for ext in ('meta','spv','key'):
                self.assertEqual((dst/('new.'+ext)).read_text(),'new.'+ext)

    def test_missing_new_keys_cannot_promote(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            dest=root/'gen-new'
            dest.mkdir()
            (dest/'building').touch()
            (dest/'title').write_text(gow_r73.TITLE)
            (dest/'expected195').write_text('2')
            (root/'active').write_text('gen-old')
            result=root/'result'
            result.write_text('status=complete\nloaded=1\ntotal=1\n')
            with self.assertRaisesRegex(ValueError,'reconstructed recipes missing'):
                gow_r73.promote(dest,result)
            self.assertEqual((root/'active').read_text(),'gen-old')
