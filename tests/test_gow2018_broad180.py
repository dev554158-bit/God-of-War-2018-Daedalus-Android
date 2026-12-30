from pathlib import Path
import subprocess as sp
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools/android/bionic'))
import predict179 as ref
from pipelines174 import broad180, learned176


class Broad180(unittest.TestCase):
    def test_exact_and_partial(self):
        stages,rows=ref.records()
        keys=learned176()[2]
        with tempfile.TemporaryDirectory() as temp:
            exe=Path(temp)/'planner'
            sp.run(['g++','-std=c++20','-O2','-I',ROOT/'gpu/shadps4/video_core/renderer_vulkan',
                    ROOT/'tests/r180/broad.cpp','-l:libxxhash.so.0','-o',exe],check=True)
            path=Path(temp)/'witnesses'
            path.write_bytes(broad180(keys))
            def run(records):
                result=sp.check_output([exe,path],input=b''.join(records))
                data=set(result[i:i+1612] for i in range(0,len(result),1612))
                self.assertEqual(len(result),len(data)*1612)
                return data
            original=[keys[name][1][12:] for name in rows]
            expected={ref.serialize(k)[1] for k in ref.predict(rows.values(),stages,'unrestricted')}
            self.assertEqual(len(expected),4228)
            self.assertEqual(run(original),expected)
            self.assertFalse(run(original+list(expected)))
            self.assertFalse(run(original[:2]))
            subset=list(rows.values())[::2]
            reduced={ref.serialize(k)[1] for k in ref.predict(subset,stages,'unrestricted')}
            self.assertTrue(reduced)
            # Held-out known keys remain the responsibility of the normal replay.
            self.assertEqual(reduced-expected,reduced.intersection(original))
            self.assertEqual(run(original[::2]),reduced-set(original))
            # Simulate independent per-stage device masks, including VS transfer.
            def adapt(row):
                return row[:1600]+row[8:10]+bytes(4)+row[32:34]+bytes(4)
            self.assertEqual(run(map(adapt,original)),set(map(adapt,expected)))
            path.write_bytes(path.read_bytes()[:23])
            self.assertFalse(run(original))
