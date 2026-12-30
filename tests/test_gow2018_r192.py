"""Synthetic fixtures for offline pass selection. No game assets."""
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from gow187 import Catalog,secondary
from gow190 import Profiles,compose,fields
from pipelines174 import stage_id


class SharedPrograms192(unittest.TestCase):
    def test_nonlocal_family(self):
        idx=Catalog()
        idx.info={1:(65,2),2:(69,8),3:(65,2),4:(69,8)}
        idx.classes={j:(j%2,j) for j in idx.info}
        idx.params={j:(0,0,0,0) for j in idx.info}
        idx.loc={1:1,2:2,3:1,4:4}
        p,v=stage_id(1,0),stage_id(2,0)
        stages={p:(1,bytes(332)),v:(2,bytes(56)+b'\1'+bytes(275))}
        row=bytes(12)+struct.pack('<II6Q',13,0,p,0,0,v,0,0)+bytes(1556)
        keys={'a':({p,v},row)}
        results=list(secondary(idx,stages,keys))
        self.assertIn((3,4,stage_id(3,0),stage_id(4,0),bytes(1556)),results)
        self.assertFalse(any(x[2:4]==(p,v) for x in results))
        self.assertEqual(len(results),len(set(results)))
        self.assertFalse(list(secondary(idx,stages,keys,1)))
        self.assertFalse(list(secondary(idx,stages,{})))

    def test_format_reuse(self):
        idx=Catalog()
        idx.info={1:(69,2)}
        idx.params={1:(0,0,0,0)}
        m=Profiles(idx,{},[])
        counts=(3,0,0)
        m.formats[bytes([1])*16]=2
        m.formats[bytes([64])*16]=3
        tail=compose(counts,b'1'*128,bytes(48),b'',b'')
        opts=list(m.extrapolate(1,counts,[tail]))
        self.assertTrue(opts)
        for alt in opts:
            mask,buf,_,_=fields(counts,alt)
            self.assertEqual(buf[16:],bytes(32))
            self.assertEqual(mask,b'1'*128)
            self.assertNotEqual(buf[:16],bytes([64])*16)

    def test_extended_prefix(self):
        idx=Catalog()
        idx.info={1:(69,2)}
        idx.params={1:(0,0,0,3,0,0)}
        m=Profiles(idx,{},[])
        tails=tuple(compose((3,0,0),b'1'*128,bytes([x])+bytes(47),b'',b'')
                    for x in range(40))
        m.options=lambda _: ((bytes(280),),tails)
        m.formats[bytes([45])*16]=1
        small=list(m.variants(1,bytes(12),None,32))
        large=list(m.variants(1,bytes(12),None,192))
        self.assertEqual(small,large[:32])
        self.assertGreater(len(large),40)
        self.assertEqual(len(large),len(set(large)))
