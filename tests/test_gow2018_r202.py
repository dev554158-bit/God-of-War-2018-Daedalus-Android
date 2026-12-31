from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class OfflineFragment(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.dir = Path(tmp.name)
        base = ROOT / 'gpu/shadps4'
        for src, output in [('r202/layout.cpp', 'layout'), ('r201/replay.cpp', 'planner')]:
            subprocess.run(['g++', '-std=c++20', '-Wall', '-Wextra', '-Werror',
                            '-I', base, '-I', base/'video_core/renderer_vulkan',
                            ROOT/'tests'/src, '-l:libxxhash.so.0', '-o', cls.dir/output], check=True)

    def test_scatter_and_bounds(self):
        def fixture(slot):
            a = bytearray(10336)
            struct.pack_into('<Q', a, 2240, 1)
            a[40] = 1
            a[16] = 2
            b = a.copy()
            b[16] = slot
            src = struct.pack('<16I', 0, 0, 4096, *([0]*13))
            dst = struct.pack('<30I', *([0]*10), 4096, *([0]*19))
            return struct.pack('<5I', 1, 0, 0, 16, 30) + a + b + src + dst
        data = fixture(10) + fixture(9) + fixture(30)
        self.assertEqual(subprocess.check_output([self.dir/'layout'], input=data), b'3 2 1\n')

    def test_cold_without_target_metadata(self):
        seed = 100
        target = seed ^ (0x9e3779b9 + (seed << 12) + (seed >> 4))
        row = bytearray(1612)
        struct.pack_into('<II6Q', row, 0, 13, 0, 2, 0, 0, 3, 0, 0)
        for stage in [2, 3]:
            meta = bytearray(316)
            struct.pack_into('<IIQ', meta, 0, 12, 142, stage)
            meta[40] = stage-2
            (self.dir/f'0x{stage:016x}.meta').write_bytes(meta)
        header = struct.pack('<8sII', b'GOW202V1', 1, 1) + bytes(304)
        record = struct.pack('<IQQQ6I', 1, target, seed, 2, 12, 0, 0, 0, 0, 16)
        plan = header + record + bytes(280+64) + struct.pack('<QQI', target, 3, 0)

        def run(data):
            path = self.dir/'plan'
            path.write_bytes(data)
            return subprocess.check_output([self.dir/'planner', path, self.dir], input=row)
        expected = row.copy()
        struct.pack_into('<Q', expected, 8, target)
        self.assertEqual(run(plan), expected)
        self.assertFalse(run(plan[:-1]))
        wrong = bytearray(plan)
        wrong[len(header)+4] ^= 1
        self.assertFalse(run(wrong))
        wrong = bytearray(plan)
        wrong[len(header)+32] = 1
        self.assertFalse(run(wrong))
        meta[4] = 143
        (self.dir/'0x0000000000000003.meta').write_bytes(meta)
        self.assertFalse(run(plan))
