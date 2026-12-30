import hashlib, sys, tempfile, unittest, zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'scripts'))
import gow_r73 as g

class Recipes(unittest.TestCase):
    def test_pack(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)/('a'*64)
            root.mkdir()
            z=Path(d)/'recipes.zip'
            with zipfile.ZipFile(z,'w') as pack:
                for name in ('driver-v1/0.bin','../outside','g_0x0000000000000001.key',
                             '0x0000000000000001.meta','0x0000000000000001_0.spv','profile.bin'):
                    pack.writestr(g.TITLE+'/'+name,root.name)
            def seed(title=g.TITLE,version='01.35'):
                return g.seed173(z,root,title,version)
            self.assertFalse(seed())
            with patch.object(g,'RECIPE173',hashlib.sha256(z.read_bytes()).hexdigest()):
                self.assertFalse(seed('CUSA07410'))
                self.assertFalse(seed(version='01.36'))
                self.assertTrue(seed())
                self.assertFalse(seed())
                target=g.recipes(root)
                self.assertEqual(len(list(target.iterdir())),4)
                self.assertFalse((target/'driver-v1').exists())
                self.assertFalse((target.parent/'outside').exists())
