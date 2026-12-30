"""Run the actual game and offline shell policy with synthetic driver metadata."""
import os
from pathlib import Path
import subprocess
import unittest

r=Path(__file__).resolve().parents[2]
script=(r/'tools/android/bionic/run-bionic.sh').read_text()
policy=script[script.index('# R123:'):script.index('cd "$base"\necho "Bionic: driver=')]+'env'

class Policy(unittest.TestCase):
    def test_guards(self):
        for action,driver,level,disabled,expected in [
            ('game','custom',0,0,True), ('game','gen8',0,0,True),
            ('precompile','custom',0,0,True), ('game','custom',0,1,False),
            ('game','system',0,0,False), ('game','gen8',1,0,False),
            ('precompile','custom',2,0,False), ('probe','custom',0,0,False)]:
            env=dict(PATH=os.defpath,action=action,turnip=driver,level=str(level),
                     profile59='0',selection='540p',GOW165_DISABLE=str(disabled),
                     GOW165_TURNIP='1')
            lines=subprocess.check_output(['sh','-eu','-c',policy],text=True,env=env).splitlines()
            self.assertEqual('GOW165_TURNIP=1' in lines,expected)
            self.assertFalse(any(s.startswith('GOW123_ROOT=') for s in lines))

if __name__=='__main__':
    unittest.main()
