from pathlib import Path
import hashlib, json, struct, subprocess, sys, tempfile, unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]
VK=ROOT/'gpu/shadps4/video_core/renderer_vulkan'
sys.path.insert(0,str(ROOT/'scripts'))
import gow187, pipelines174

class Offline201(unittest.TestCase):
    def test_limit(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe=Path(tmp)/'limit'
            subprocess.run(['g++','-std=c++20','-Wall','-Wextra','-Werror','-O2','-I',VK,
                            ROOT/'tests/r201/limit.cpp','-o',exe],check=True)
            subprocess.run([exe],check=True)

    def test_stream(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            wad=root/'stages'
            plan=gow187.Predictions201()
            state=bytes(1556)
            for i in range(183500):plan.add(123,i+1,state)
            with self.assertRaises(ValueError):plan.add(123,183501,state)
            data=plan.encode()
            output=root/'predictions201'
            output.write_bytes(data)
            (root/'selected187').write_text(json.dumps(['tag',[],[],hashlib.sha256(data).hexdigest()]))
            self.assertEqual(pipelines174.predicted201(wad),data)
            self.assertEqual(struct.unpack_from('<QQI',data,len(data)-20),(123,183500,0))
            output.write_bytes(data[:-1])
            self.assertFalse(pipelines174.predicted201(wad))

    def test_reserve(self):
        catalog=gow187.Catalog()
        catalog.loc={i:1 for i in range(1,17001)}
        catalog.sizes={i:(65,4096) for i in catalog.loc}
        with patch.object(gow187,'offline_stream',return_value=iter([])):
            self.assertEqual(len(gow187.reserve(catalog,{},{})),17000)
