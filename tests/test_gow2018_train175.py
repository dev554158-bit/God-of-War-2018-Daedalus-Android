import base64
import hashlib
import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch
import zlib

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
import gow175_model as model
import pipelines174 as p
import gow_r73 as r


class Offline175(unittest.TestCase):
    def setUp(self):
        d=tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        self.root=Path(d.name)
        self.wad=self.root/'stages'
        self.data=zlib.decompress(base64.b64decode(model.TABLE,validate=True))
        n=struct.unpack_from('<I',self.data,4)[0]
        offset=156
        seeds=set()
        for i in range(n):
            key,seed,_,_,perm,words=struct.unpack_from('<QQQQII',self.data,offset)
            self.assertEqual(p.stage_id(seed,perm),key)
            seeds.add(seed)
            offset+=332+4*words
        self.seeds=seeds
        self.catalog(seeds)

    def catalog(self,seeds):
        # ID-only catalog fixture for the Python candidate filter.
        self.wad.write_bytes(struct.pack('<5I',0x137c0001,328,len(seeds),0,6*len(seeds))+
                             b''.join(struct.pack('<Q4I',s,1,1,0,0) for s in seeds))

    def prepare(self,title=r.TITLE,version='01.35'):
        return p.prepare175(self.root,title,version,self.wad)

    def test_cold(self):
        self.assertEqual(struct.unpack_from('<III',self.data),(176,2456,2287))
        self.assertEqual(self.data[50:114],bytes(64))
        self.assertNotIn(b'\x03\x02#\x07',self.data)
        path=self.prepare()
        self.assertEqual(path.read_bytes(),self.data)
        path.write_bytes(b'bad')
        self.assertEqual(self.prepare(version='1.35').read_bytes(),self.data)
        home=self.root/'r73'
        home.mkdir()
        with patch.dict(os.environ,GOW175_MODEL=str(path)):
            self.assertIsNone(r.begin(home,self.root,'game'))
            dest=r.begin(home,self.root,'precompile')
            self.assertTrue((dest/'building').is_file())
            self.assertFalse(any(r.recipes(dest).iterdir()))
            self.assertFalse((home/'active').exists())

    def test_gates(self):
        self.assertIsNone(self.prepare('CUSA07410','01.00'))
        self.assertIsNone(self.prepare('CUSA07408','01.36'))
        self.assertIsNone(self.prepare('CUSA07411','01.36'))
        self.assertIsNone(self.prepare('CUSA99999','01.35'))
        for title in r.SUPPORTED:
            self.assertIsNotNone(self.prepare(title,'01.35'))
        self.assertIsNotNone(self.prepare('CUSA07410','01.36'))
        self.assertIsNone(self.prepare(version='01.00'))
        self.catalog([0])
        self.assertIsNone(self.prepare())
        self.catalog(self.seeds)
        with patch.object(model,'SHA256','wrong'),self.assertRaises(ValueError):
            self.prepare()
        pending=self.root/'incoming174'/r.TITLE/'selected'
        pending.parent.mkdir(parents=True)
        pending.touch()
        self.assertIsNone(self.prepare())
        pending.unlink()
        folder=r.recipes(self.root)
        folder.mkdir(parents=True)
        (folder/'x.key').write_bytes(b'keep')
        subset=self.prepare()
        self.assertIsNotNone(subset)
        home=self.root/'r73'
        home.mkdir()
        with patch.dict(os.environ,GOW175_MODEL=str(subset)):
            generation=r.begin(home,self.root,'precompile')
        self.assertFalse((generation/'cold175').exists())
        self.assertEqual((r.recipes(generation)/'x.key').read_bytes(),b'keep')
        self.assertEqual((folder/'x.key').read_bytes(),b'keep')

    def test_generalization(self):
        _,stages,keys=p.learned176()
        # Fixed historical nine-WAD fixture, indexed by sorted unique program ID.
        # R178 also knows the fingerprints of the remaining programs.
        mask=int(
            'd114580000301c11706684040028a00541010c800b85caa20135580604668022888ca22081e00c00821499a010'
            '16eb6108806a320994a0a001244000051060694c540d0ad071929280244424240cf0d038090a0210a8038152c0'
            '405840b01240c84c580b0804408901011087208706580c119980040c05214a608220c24432970083c23d980000'
            '0014d043025547142105189f801300120418800d1901a02130b202825030e4f085c860900980005538a4b161f2'
            '0210842200034d1c900a424890882060255bc34f011224303234825019260400e8220c42880876129706d003'
            ,16)
        known={h for i,h in enumerate(sorted({h for h,_ in stages.values()})) if mask>>i&1}
        self.assertEqual(len(known),510)
        self.catalog(known)
        base=self.prepare()
        self.assertEqual(struct.unpack_from('<III',base.read_bytes()),(176,712,718))
        # A catalog entry outside the original training WAD set unlocks only
        # the templates whose last missing dependency has just been supplied.
        extra=next(next(iter(seeds-known)) for ids,_ in keys.values()
                   if len((seeds:={stages[k][0] for k in ids})-known)==1)
        self.catalog(known|{extra})
        added=self.prepare()
        expected=sum(all(stages[k][0] in known or stages[k][0]==extra for k in ids)
                     for ids,_ in keys.values())
        self.assertGreater(expected,718)
        self.assertEqual(struct.unpack_from('<I',added.read_bytes(),8)[0],expected)
        self.catalog(known)
        self.assertEqual(self.prepare(),base)

    def test_stage_join177(self):
        profile,stages,keys=p.learned176()
        folder=r.recipes(self.root)
        folder.mkdir(parents=True)
        (folder/'profile.bin').write_bytes(profile)
        name,(ids,record)=next((n,v) for n,v in keys.items() if len(v[0])==2)
        a,b=sorted(ids)
        self.catalog([stages[a][0]])
        seed,row=stages[b]
        perm=struct.unpack_from('<I',row,32)[0]
        binary=folder/f'0x{seed:016x}_{perm}.spv'
        meta=folder/f'0x{b:016x}.meta'
        def eligible():
            path=p.prepare175(self.root,r.TITLE,'01.35',self.wad,folder)
            return bool(path and record in path.read_bytes())
        self.assertFalse(eligible())
        binary.touch()
        self.assertFalse(eligible())
        meta.touch()
        self.assertTrue(eligible())
        (folder/name).touch()
        self.assertFalse(eligible())
        (folder/name).unlink()
        active=bytearray(profile)
        struct.pack_into('<I',active,16,128)
        active[24:38]=bytes(14)
        active[102]=int(not active[102])
        (folder/'profile.bin').write_bytes(active)
        self.assertTrue(eligible())
        (folder/'profile.bin').write_bytes(bytes(144))
        self.assertFalse(eligible())

    def test_unfinished_cache177(self):
        profile,stages,_=p.learned176()
        key,(seed,row)=next(iter(stages.items()))
        perm=struct.unpack_from('<I',row,32)[0]
        donor=r.recipes(self.root)
        donor.mkdir(parents=True)
        bucket='a'*64
        (donor/'profile.bin').write_bytes(profile[:38]+bucket.encode()+profile[102:])
        binary=donor/f'0x{seed:016x}_{perm}.spv'
        meta=donor/f'0x{key:016x}.meta'
        binary.write_bytes(b'fixture')
        meta.write_bytes(struct.pack('<IIQQ',12,142,key,perm)+row[40:332])
        self.catalog([1])
        home=self.root/'r73'
        home.mkdir()
        with patch.dict(os.environ,GOW175_MODEL='fixture',GOW137_WAD=str(self.wad),
                        GOW131_CACHE_ID=bucket):
            dest=r.recipes(r.begin(home,self.root,'precompile'))
            self.assertEqual((dest/binary.name).read_bytes(),binary.read_bytes())
            self.assertEqual((dest/meta.name).read_bytes(),meta.read_bytes())
            os.environ['GOW131_CACHE_ID']='b'*64
            dest=r.recipes(r.begin(home,self.root,'precompile'))
            self.assertFalse(any(dest.iterdir()))
        self.assertTrue(meta.exists() and binary.exists())

    def test_embedded178(self):
        profile,stages,keys=p.learned176()
        self.assertTrue(all(struct.unpack_from('<Q',row,16)[0] for _,row in stages.values()))
        embedded={0x7beef78d,0xf98b9d0a,0x3961879c,0x4cce254e}
        self.catalog(self.seeds-embedded)
        self.assertEqual(struct.unpack_from('<III',self.prepare().read_bytes()),(176,2447,2277))
        self.catalog(self.seeds)
        self.assertEqual(struct.unpack_from('<III',self.prepare().read_bytes()),(176,2456,2287))
        import gow2018
        exe=self.root/'eboot.bin'
        exe.write_bytes(b'local test image')
        env,stamps={},[]
        r.embedded178(self.root,env,stamps)
        self.assertFalse(env or stamps)
        with patch.object(gow2018,'SHA',r.digest(exe)):
            r.embedded178(self.root,env,stamps)
            self.assertEqual(env,{'GOW178_EMBEDDED':'1'})
            self.assertEqual(stamps,[('eboot.bin',gow2018.SHA)])

    def test_eu179_clean(self):
        import gow2018
        exe=self.root/'eboot.bin'
        exe.write_bytes(b'eu fixture')
        with patch.object(gow2018,'EU138',r.digest(exe)):
            env,stamps={},[]
            r.embedded178(self.root,env,stamps,'CUSA07408','01.35')
            self.assertEqual(env,{})
            r.embedded178(self.root,env,stamps,'CUSA07410','01.36')
            self.assertEqual(env,{'GOW178_EMBEDDED':'1'})
        home=self.root/'r73'
        home.mkdir()
        model_path=self.prepare('CUSA07410','01.36')
        with patch.dict(os.environ,GOW175_MODEL=str(model_path)):
            dest=r.begin(home,self.root,'precompile','CUSA07410')
        self.assertTrue((dest/'cold175').exists())
        self.assertTrue(r.recipes(dest,'CUSA07410').is_dir())
        self.assertFalse(r.recipes(dest,'CUSA07408').exists())
