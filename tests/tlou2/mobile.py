from pathlib import Path
from tempfile import TemporaryDirectory
import struct
import tlou2
from bionic_prepare_fixture import sfo

with TemporaryDirectory() as d:
    root=Path(d)
    (root/'sce_sys').mkdir()
    def select(serial='CUSA07820',version='01.09'):
        (root/'sce_sys/param.sfo').write_bytes(sfo(dict(TITLE_ID=serial,APP_VER=version)))
    def count(mode='720p'):
        tlou2.prepare(root,root,mode)
        data=(root/'patches.bin').read_bytes()
        magic,base,n=struct.unpack_from('<8sQQ',data)
        assert magic==b'G3PATCH2' and not base
        pos=24
        for at,_,new in list(tlou2.sites())[:n]:
            rva,size=struct.unpack_from('<QQ',data,pos)
            pos+=16
            assert rva==at and int.from_bytes(data[pos:pos+size],'little')==new
            pos+=size
        assert pos==len(data)
        return n
    select()
    size=0x3000000
    with (root/'eboot.elf').open('wb') as elf,(root/'boot-linked.bin').open('wb') as boot:
        elf.write(b'\x7fELF\x02\x01')
        elf.seek(32)
        elf.write(struct.pack('<Q14xHH',64,56,1))
        elf.seek(64)
        elf.write(struct.pack('<II6Q',1,5,4096,0,0,size,size,4096))
        boot.write(struct.pack('<8sQQ',b'G3PROBE5',size,64))
        boot.truncate(256+size)
        for at,old,_ in tlou2.sites():
            for f,start in [(elf,4096),(boot,256)]:
                f.seek(start+at)
                f.write(old.to_bytes(8 if old>0xffffffff else 4,'little'))
    assert count()==20
    assert count('native')==0
    select(version='01.08')
    assert count()==0
    select('CUSA10249')
    assert count()==0
    select()
    for name,start in [('eboot.elf',4096),('boot-linked.bin',256)]:
        with (root/name).open('r+b') as f:
            at,old,_=list(tlou2.sites())[-1]
            f.seek(start+at)
            f.write(bytes(8))
            f.flush()
            assert count()==0
            f.seek(start+at)
            f.write(old.to_bytes(8,'little'))
    assert count()==20
    select('CUSA07408')
    assert tlou2.identify(root)=='other'
    select()
    workers=list(tlou2.worker_sites())
    assert len(workers)==15
    for name,start in [('eboot.elf',4096),('boot-linked.bin',256)]:
        with (root/name).open('r+b') as f:
            for at,old,new in workers:
                assert len(old)==len(new)
                f.seek(start+at)
                f.write(old)
    def verify(group,mode='720p'):
        tlou2.prepare(root,root,mode)
        expected=struct.pack('<8sQQ',b'G3PATCH2',0,len(group))
        for at,_,new in group:
            expected+=struct.pack('<QQ',at,len(new))+new
        assert (root/'patches.bin').read_bytes()==expected
    display=list(tlou2.display_sites())
    verify(display+workers)
    verify(workers,'native')
    for serial in ('CUSA10249','CUSA13986','CUSA14006'):
        select(serial)
        verify(workers)
    select()
    with (root/'boot-linked.bin').open('r+b') as f:
        f.seek(256+workers[-1][0])
        f.write(bytes(6))
    verify(display)
