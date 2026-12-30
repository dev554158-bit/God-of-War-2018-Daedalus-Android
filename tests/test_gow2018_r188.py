"""Synthetic records only. No private WADs, profiles or driver data."""
import os,struct,subprocess as sp,sys,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
import gow187 as g
from pipelines174 import stage_id


def record(kind,ref,payload=b''):
    buf=bytearray(96)
    struct.pack_into('<II16s',buf,0,kind,len(payload),ref)
    buf[80:96]=b'YouLoveFromMaya\0'
    return bytes(buf)+payload+bytes(-len(payload)%16)


class Material188(unittest.TestCase):
    def test_order_and_resolution(self):
        vertex,fragment,texture=[bytes([n])*16 for n in (1,2,3)]
        refs=(texture,vertex,fragment)
        data=record(21,b'')+record(0x140001,b'')+b''.join(record(1,x) for x in refs)+record(3,b'')
        index=g.Catalog()
        stream=g.MaterialStream(index,8)
        stream.consume(data[:280],128,0)
        stream.consume(data[128:],len(data)-128,128)
        self.assertEqual(index.materials,{refs:8})
        self.assertFalse(list(index.groups()))
        index.info={12:(65,1),13:(69,7)}
        index.define(vertex,13)
        index.define(fragment,12)
        self.assertEqual(list(index.groups(8)),[((12,),(13,),8,refs)])
        self.assertFalse(list(index.groups(4)))
        index.define(vertex,127)
        index.define(vertex,13)
        self.assertFalse(list(index.groups()))

    def test_missing_and_conflicting(self):
        index=g.Catalog()
        data=record(21,b'')+record(0x140001,b'')+record(1,b'abc')+record(4,b'')+record(3,b'')
        g.MaterialStream(index,1).consume(data,len(data),0)
        self.assertFalse(index.materials)

    def test_predictions_exclude_known(self):
        idx=g.Catalog()
        idx.info={11:(65,1),12:(65,1),13:(69,7)}
        idx.classes={h:(1,0) for h in idx.info}
        idx.params={11:(0,0,0,0),12:(0,0,0,0)}
        refs=tuple(bytes([h])*16 for h in idx.info)
        idx.record(refs,4)
        for ref,h in zip(refs,idx.info):idx.define(ref,h)
        p=stage_id(11,0)
        v=stage_id(13,0)
        stages={p:(11,bytes(64)),v:(13,bytes(56)+b'\1'+bytes(7))}
        record=bytes(12)+struct.pack('<II6Q',13,0,p,0,0,v,0,0)+bytes(1556)
        keys={'test':({p,v},record)}
        self.assertFalse(g.material_predictions(idx,stages,keys,area=8))
        rows=g.material_predictions(idx,stages,keys)
        self.assertTrue(any(h==12 and j==13 for h,j,_ in rows))
        self.assertNotIn(record[12:],[b for _,_,b in rows])
        self.assertEqual(len(rows),len({b for _,_,b in rows}))
        with patch.dict(os.environ,GOW111_CANCEL=__file__):
            with self.assertRaises(SystemExit):
                g.material_predictions(idx,stages,keys)

    def test_bounded_stream(self):
        idx=g.Catalog()
        vs=1
        idx.info[vs]=(69,7)
        idx.classes[vs]=(1,0)
        idx.loc[vs]=1
        vertex=vs.to_bytes(16,'little')
        idx.define(vertex,vs)
        for h in range(2,100):
            fs=h.to_bytes(16,'little')
            idx.info[h]=(65,1)
            idx.classes[h]=(2,0)
            idx.params[h]=(0,0,0,0)
            idx.loc[h]=1
            idx.define(fs,h)
            idx.record((fs,vertex),1)
        p,v=stage_id(2,0),stage_id(vs,0)
        stages={p:(2,bytes(64)),v:(vs,bytes(56)+b'\1'+bytes(7))}
        rec=bytes(12)+struct.pack('<II6Q',13,0,p,0,0,v,0,0)+bytes(1556)
        keys={'prior':({p,v},rec)}
        first=list(g.offline_stream(idx,stages,keys,100))
        full=list(g.offline_stream(idx,stages,keys,5500))
        self.assertEqual(full[:100],first)
        self.assertEqual(len(full),5500)
        self.assertEqual(len({(x,y,t) for h,j,x,y,t in full}),len(full))
        self.assertFalse(any(x==p and y==v for h,j,x,y,t in full))
        self.assertFalse(list(g.offline_stream(idx,stages,keys,100,2)))
        self.assertFalse(list(g.offline_stream(idx,stages,keys,0)))
        with patch.dict(os.environ,GOW111_CANCEL=__file__):
            with self.assertRaises(SystemExit):
                list(g.offline_stream(idx,stages,keys))

    def test_decoder(self):
        with tempfile.TemporaryDirectory() as d:
            exe=Path(d)/'mixed'
            sp.run([sys.executable,'-B','tools/android/bionic/build_wad137.py',
                    'g++',exe,'--test-mixed'],cwd=ROOT,check=True)
            sp.run([exe],check=True)
