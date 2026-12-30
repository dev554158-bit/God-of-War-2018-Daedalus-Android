import struct
import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from gow187 import Catalog,image_access
from gow190 import Profiles,fields,compose,fragment_state,reference_rows


class Specializations190(unittest.TestCase):
    def test_attachment_copy(self):
        src=bytes(range(256))+bytes(24)
        key=bytes(136)+b'a'*64+bytes(1356)
        self.assertEqual(fragment_state(src,key),src[:204]+b'a'*64+src[268:])
        with self.assertRaises(ValueError):
            fragment_state(src,key[:-1])

    def test_shape(self):
        counts=(2,1,1)
        data=(b'0'*128,bytes(32),bytes(24),bytes(1))
        raw=compose(counts,*data)
        self.assertEqual(fields(counts,raw),data)
        for bad in (raw[:-1],raw+b'x',bytes(len(raw))):
            with self.assertRaises(ValueError):
                fields(counts,bad)

    def test_scalar_redefinition(self):
        op=60<<26|32<<18
        load=0x302<<22|4<<15
        code=[0,0,load,op,1<<16,op,1<<16]
        self.assertEqual(len(image_access(code)),1)
        self.assertEqual(len(image_access(code+[load+1,op,1<<16])),2)

    def test_image_slot_order(self):
        idx=Catalog()
        idx.signals={1:((1,0,1,0),),2:((2,0,1,0),),3:((2,0,1,0),(1,0,1,0))}
        for h in idx.signals:
            idx.info[h]=(65,7)
            idx.classes[h]=(0,0)
            idx.params[h]=(1,1,1,bytes(4),bytes(12),b'',0,1,len(idx.signals[h]),0)
        counts=(1,1,0)
        tails=[(n,counts,compose(counts,b'0'*128,bytes(16),bytes([n])*24,b'')) for n in (1,2)]
        stages={n:(n,bytes(332)) for n in (1,2)}
        model=Profiles(idx,stages,tails)
        guesses=list(model.variants(3,bytes(12),bytes(1556),16))
        self.assertTrue(guesses)
        self.assertEqual(fields((1,2,0),guesses[0][292:])[2],bytes([2])*24+bytes([1])*24)
        self.assertEqual(list(model.variants(3,bytes(11))),[])
        self.assertEqual(list(model.variants(3,bytes(12),limit=0)),[])

    def test_only_frozen_stage_identity(self):
        with tempfile.TemporaryDirectory() as d:
            folder=Path(d)
            path=folder/'0x0000000000000007.meta'
            path.write_bytes(bytes(12000))
            stages={7:(1,bytes(332))}
            self.assertEqual(list(reference_rows(folder,stages)),[])
            self.assertEqual(list(reference_rows(None,stages)),[])
            path.unlink()
            path.symlink_to(__file__)
            self.assertEqual(list(reference_rows(folder,stages)),[])
