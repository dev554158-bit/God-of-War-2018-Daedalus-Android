"""Offline scan and optional witness selection with generated data only."""
import json
import os
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
import gow187 as g
import pipelines174 as p


class Offline193(unittest.TestCase):
    def test_only_preparation(self):
        stamps=[('x',32<<20,0)]*8
        with patch.dict(os.environ,GOW3_PRECOMPILE_ONLY='0',GOW193_SCAN_WORKERS='4'):
            self.assertEqual(g.scan_workers(stamps),1)
        with patch.dict(os.environ,GOW3_PRECOMPILE_ONLY='1',GOW193_SCAN_WORKERS='99'), \
             patch.object(os,'sched_getaffinity',return_value=set(range(3)),create=True):
            self.assertEqual(g.scan_workers(stamps),3)
            with patch.dict(os.environ,GOW138_RAM_PROFILE='8'):
                self.assertEqual(g.scan_workers(stamps),2)
            self.assertEqual(g.scan_workers(stamps[:1]),1)

    @unittest.skipUnless(hasattr(os,'fork'),'requires POSIX')
    def test_fallback_and_cancel(self):
        with tempfile.TemporaryDirectory() as tmp,patch.object(g,'scan_workers',return_value=2):
            root=Path(tmp)
            (root/'x').write_bytes(bytes(256))
            stamps=[('x',256,0)]*4
            with patch.object(os,'fork',side_effect=OSError):
                self.assertEqual(g.scan_catalog(root,stamps).areas,{'x':15})
            with patch.dict(os.environ,GOW111_CANCEL=str(root/'x')):
                with self.assertRaises(SystemExit) as ctx:
                    g.scan_catalog(root,stamps)
                self.assertEqual(ctx.exception.code,80)

    def test_ordered_merge(self):
        idx=g.Catalog()
        idx.roles[b'old']=0
        guid=b'a'*16
        idx.define(guid,1)
        for n in (2,3):
            g.merge_scan(idx,({2:(69,6)},{2:n},{},{},{2:(69,16)},
                              {2:(0,n)},{b'new':0},{'z':n},{guid:2},{(guid,):n}))
        self.assertEqual(idx.classes[2],(1,2))
        self.assertIsNone(idx.definitions[guid])
        self.assertEqual(idx.materials[(guid,)],3)

    def test_filter_only_deletes(self):
        idx=g.Catalog()
        idx.info={i:(65 if i==1 else 69,0) for i in range(1,5)}
        idx.groups=lambda:iter([((1,),(2,),1,())])
        keys={}
        for i in range(2,5):
            row=struct.pack('<QIII6Q',i,1612,13,0,1,0,0,i,0,0)+bytes(1556)
            keys[i]=(set(),row)
        stages={i:(i,None) for i in range(1,5)}
        paths=b''.join(struct.pack('<3Q',2,mid,v) for mid,v in [(0,2),(0,3),(0,4),(2,4)])
        mask=p.material_mask193(idx,stages,keys,paths)
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            wad=root/'stages'
            (root/'selected187').write_text(json.dumps(['tag',[],mask]))
            self.assertEqual(p.compact193(paths,wad),paths[:24]+paths[48:])
            self.assertEqual(p.compact193(paths[::-1],wad),paths[::-1])
            with patch.dict(os.environ,GOW193_FULL='1'):
                self.assertEqual(p.compact193(paths,wad),paths)
            (root/'selected187').write_text('broken')
            self.assertEqual(p.compact193(paths,wad),paths)
