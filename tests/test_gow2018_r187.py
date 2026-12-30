import os,struct,sys,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
import gow187 as g

def synthetic(seed):
    buf=bytearray(128+16+28+384)
    struct.pack_into('<IH',buf,88,256,368)
    struct.pack_into('<4I',buf,128,0xbeeb03ff,1,0,0xbf810000)
    struct.pack_into('<8sIIQ',buf,144,b'OrbShdr\x07',16*256+65,0,seed)
    start=172
    buf[start+4]=1
    buf[start+76]=72
    buf[start+56]=28
    buf[start+88]=20
    buf[start+124]=1
    buf[start+108]=1
    struct.pack_into('<H',buf,start+132,0x1403)
    return buf

class Cold187(unittest.TestCase):
    def test_boundary(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/'area.wad'
            path.write_bytes(bytes((4<<20)-134)+synthetic(42)+synthetic(42))
            index=g.Catalog()
            index.scan(path,0)
            self.assertEqual(index.sizes,{42:(65,16)})
            self.assertEqual(index.loc,{42:1})
            state=g.restore(index.params[42],bytes(280))
            self.assertEqual(struct.unpack_from('<III',state,24),(10,0,28))
            self.assertEqual(state[76:80],bytes((3,1,1,0)))
            self.assertEqual(len(state),280)

    def test_reused_descriptor(self):
        image=60<<26|32<<18
        load=0x302<<22|4<<15
        words=[0,0,load,image,1<<16,image,1<<16]
        self.assertEqual(g.scan(words)[:2],(1,1))
        self.assertEqual(g.scan(words+[load,image,1<<16])[:2],(2,1))

    def test_cache(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            path=root/'area.wad'
            path.write_bytes(synthetic(2))
            stamps=[(path.name,path.stat().st_size,1)]
            self.assertEqual(g.prepare(root,stamps,root,{},{}),{2:65})
            with patch.object(g.Catalog,'scan',side_effect=AssertionError):
                self.assertEqual(g.prepare(root,stamps,root,{},{}),{2:65})
            path.write_bytes(synthetic(3))
            self.assertEqual(g.prepare(root,[(path.name,path.stat().st_size,2)],root,{},{}),{3:65})
            with patch.dict(os.environ,GOW111_CANCEL=str(path)):
                with self.assertRaises(SystemExit):g.prepare(root,stamps,root,{},{})

    def test_malformed(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/'bad.wad'
            path.write_bytes(synthetic(4)[:148])
            index=g.Catalog()
            index.scan(path,0)
            self.assertFalse(index.loc)
