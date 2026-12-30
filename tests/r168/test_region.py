"""Runtime asset signal and launcher admission without prior files."""
import os, subprocess, tempfile, unittest
from pathlib import Path
root=Path(__file__).resolve().parents[2]

class Region(unittest.TestCase):
    def test_drivers(self):
        sh=(root/'tools/android/bionic/run-bionic.sh').read_text()
        piece=sh[sh.index('# R123:'):sh.index('cd "$base"\necho "Bionic: driver=')]+'env'
        for drv in ('custom','gen8','system'):
            for action,level,disable,active in [('game',0,0,True),('game',0,1,False),
                          ('game',1,0,False),('precompile',0,0,False),('probe',0,0,False)]:
                env=dict(PATH=os.defpath,action=action,turnip=drv,level=str(level),
                    profile59='0',selection='540p',GOW168_DISABLE=str(disable),GOW168_STREAM='1')
                out=subprocess.check_output(['sh','-eu','-c',piece],text=True,env=env)
                self.assertEqual('GOW168_STREAM=1' in out.splitlines(),active)
    def test_stream(self):
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)
            region=path/'exec/wad/ORBIS_LE'
            region.mkdir(parents=True)
            for name in ('one.WAD','two.wad','settings.txt','level.texpack'):
                (region/name).write_bytes(b'test')
            subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pthread',
               '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Isrc','src/runtime_file.c',
               '-x','c','-','-o',str(path/'stream')],cwd=root,text=True,check=True,input=r'''
#include "runtime.h"
#include <assert.h>
extern unsigned runtime_gow168_stream(void);
static void probe(const char* name,unsigned epoch) {
    int fd=runtime_file_open(name,0,0);
    assert(fd>=0);
    char buf[4];
    assert(runtime_file_read(fd,buf,4)==4);
    assert(runtime_file_close(fd)==0);
    assert(runtime_gow168_stream()==epoch);
}
int main(int argc,char** argv) {
    assert(argc==2);
    runtime_file_configure(argv[1],argv[1]);
    assert(runtime_file_open("/app0/exec/wad/ORBIS_LE/missing.wad",0,0)<0);
    probe("/app0/exec/wad/ORBIS_LE/settings.txt",0);
    probe("/app0/exec/wad/ORBIS_LE/one.WAD",1);
    probe("/hostapp/exec/wad/ORBIS_LE/two.wad",2);
    probe("/app0/exec/wad/ORBIS_LE/level.texpack",3);
}
''')
            subprocess.run([str(path/'stream'),tmp],check=True)
