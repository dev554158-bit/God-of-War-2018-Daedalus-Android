from pathlib import Path
import subprocess
import unittest
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT/'gpu/shadps4/video_core'

class R198(unittest.TestCase):
    def test_scratch_and_pressure(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp)/'ram'
            subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror',
                            '-I',CORE/'renderer_vulkan',ROOT/'tests/gow198_memory.cpp','-o',exe],check=True)
            subprocess.run([exe],check=True)

    def test_dma_late_activation(self):
        source=(CORE/'buffer_cache/buffer_cache.cpp').read_text()
        start=source.index('if (EmulatorSettings.gow_dma) EnsureDma198();')
        guard=source[start:source.index('if (EmulatorSettingsImpl::Flag',start)]
        body=source[source.index('void BufferCache::EnsureDma198()'):source.index('BufferCache::~BufferCache()')]
        with tempfile.TemporaryDirectory() as tmp:
            exe=Path(tmp)/'dma'
            code=(ROOT/'tests/gow198_dma.cpp.in').read_text().replace('@GUARD@',guard).replace('@BODY@',body)
            subprocess.run(['g++','-std=c++20','-Wall','-Wextra','-Werror','-x','c++','-','-o',exe],
                           input=code,text=True,check=True)
            subprocess.run([exe],check=True)
