import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from gow187 import Catalog, offline_stream, vertex_only, material_sources
from gow190 import Profiles, compose, fields
from pipelines174 import stage_id


class Cold191(unittest.TestCase):
    def setUp(self):
        self.idx=Catalog()
        self.idx.info={1:(69,7),2:(69,8),3:(65,7)}
        self.idx.params={j:(0,0,0,0) for j in self.idx.info}
        self.idx.loc={1:1,2:2,3:1}
        self.idx.classes={j:(1,0) for j in self.idx.info}
        self.v=stage_id(1,0)
        self.row=bytes(56)+b'\1'+bytes(275)
        self.stages={self.v:(1,self.row)}
        self.rec=bytes(12)+struct.pack('<II6Q',13,0,0,0,0,self.v,0,0)+bytes(1556)
        self.keys={'x':({self.v},self.rec)}

    def test_no_fragment(self):
        rows=list(vertex_only(self.idx,self.stages,self.keys))
        self.assertEqual([r[:4] for r in rows],[(0,1,0,stage_id(1,k)) for k in range(1,5)])
        self.assertFalse(list(vertex_only(self.idx,self.stages,self.keys,2)))
        self.assertFalse(list(vertex_only(self.idx,{},self.keys)))
        bad=self.row[:40]+b'x'+self.row[41:]
        self.assertFalse(list(vertex_only(self.idx,{self.v:(1,bad)},self.keys)))

    def test_standalone_pass_budget(self):
        rows=list(offline_stream(self.idx,self.stages,self.keys,2))
        self.assertEqual(len(rows),2)
        self.assertEqual(material_sources(self.idx,self.stages,self.keys,set(),None,2),([1],2))

    def test_pair_changes(self):
        counts=(4,0,0)
        model=Profiles(self.idx,{},[])
        for i in range(2):
            model.vertex_slots[7,4,i][bytes([i+1])*16]=1
        tail=compose(counts,b'1'*128,bytes(64),b'',b'')
        opts=list(model.joint_layouts(1,counts,[tail]))
        self.assertEqual(len(opts),1)
        self.assertEqual(fields(counts,opts[0])[1],b'\1'*16+b'\2'*16+bytes(32))
        tail=compose(counts,b'0'*128,bytes(64),b'',b'')
        self.assertFalse(list(model.joint_layouts(1,counts,[tail])))
