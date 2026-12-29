"""Use the actual overlay script and the runtime's guest mount translation."""
from paths import ROOT
from test_game_update import make_sfo
import game_update
import subprocess, tempfile, unittest, sys
from pathlib import Path

@unittest.skipUnless(sys.platform.startswith('linux'), 'Linux runtime file API')
class Assets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.probe=Path(cls.tmp.name)/'probe'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pthread',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
                        '-Isrc','src/runtime_file.c','-x','c','-','-o',str(cls.probe)],
                       cwd=ROOT,check=True,text=True,input=r'''
#define _GNU_SOURCE
#include "runtime.h"
#include <assert.h>
#include <errno.h>
#include <string.h>
int main(int argc,char **argv) {
    const char *path="/app0/exec/wad/ORBIS_LE/R_System.wad";
    int rc=runtime_check_wad(argv[1],argc==3);
    if (rc) return rc;
    runtime_file_configure(argv[1],argv[2]);
    char out[1024];
    assert(!runtime_file_stat(path,out));
    int fd=runtime_file_open(path,0,0);
    assert(fd>=0 && runtime_file_read(fd,out,4)==4);
    assert(!memcmp(out,"base",4));
    assert(!runtime_file_close(fd));
    fd=runtime_file_open("/hostapp/exec/wad/ORBIS_LE/root.texpack.toc",0,0);
    assert(fd>=0 && runtime_file_read(fd,out,4)==4);
    assert(!memcmp(out,"pack",4));
    assert(!runtime_file_close(fd));
    assert(runtime_file_open(path,1,0)==-EROFS);
    assert(runtime_file_open("exec/wad/ORBIS_LE/../secret",0,0)==-EACCES);
    assert(runtime_file_open("exec/wad/ORBIS_LE/absent",0,0)==-ENOENT);
}
''')
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.base,self.patch=self.root/'base',self.root/'patch'
        for path in [self.base,self.patch]:
            (path/'sce_sys').mkdir(parents=True)
            (path/'sce_sys/param.sfo').write_bytes(make_sfo([('TITLE_ID','CUSA07408')]))
            (path/'eboot.bin').write_bytes(b'test')

    def check(self,folder,expected=0,split=True):
        cmd=[self.probe,folder,self.root/'user']
        if not split: cmd.append('single')
        self.assertEqual(subprocess.run(cmd).returncode,expected)

    def test_merged_view(self):
        base=self.base/'EXEC/Wad/orbis_le'
        patch=self.patch/'exec/wad/ORBIS_LE'
        base.mkdir(parents=True)
        patch.mkdir(parents=True)
        (base/'r_system.WAD').write_bytes(b'base')
        (base/'ROOT.TEXPACK.TOC').write_bytes(b'old!')
        (patch/'root.texpack.toc').write_bytes(b'pack')
        view=game_update.create_view(self.base,self.patch,self.root/'out')
        self.assertFalse((view/'exec/wad/ORBIS_LE/R_System.wad').is_file())
        self.check(view)
        game_update.remove_view(view)
        self.assertEqual((base/'ROOT.TEXPACK.TOC').read_bytes(),b'old!')
        self.assertEqual((patch/'root.texpack.toc').read_bytes(),b'pack')

    def test_direct(self):
        d=self.base/'exec/wad/ORBIS_LE'
        d.mkdir(parents=True)
        (d/'R_System.wad').write_bytes(b'base')
        (d/'root.texpack.toc').write_bytes(b'pack')
        self.check(self.base,split=False)
        (d/'R_System.wad').rename(d/'r_system.wad')
        self.check(self.base,split=False)

    def test_missing_empty_ambiguous(self):
        import errno
        d=self.base/'exec/wad/ORBIS_LE'
        d.mkdir(parents=True)
        self.check(self.base,errno.ENOENT)
        (d/'r_system.wad').touch()
        self.check(self.base,errno.EINVAL)
        (d/'R_SYSTEM.WAD').write_bytes(b'base')
        self.check(self.base,errno.ENOENT)
