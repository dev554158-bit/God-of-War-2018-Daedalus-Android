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
        self.assertIsNone(self.prepare('CUSA07410'))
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
        known={seed for seed,row in stages.values() if struct.unpack_from('<Q',row,16)[0]}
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
