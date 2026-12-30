"""Prepare applied source layers for native host checks. No Android build."""
from pathlib import Path
import sys,shutil,subprocess as sp
root=Path(__file__).resolve().parents[2]
out=Path(sys.argv[1]).resolve()
out.mkdir(parents=True)
v=Path('gpu/shadps4/video_core')
source=out/'candidate'
shutil.copytree(root/'gpu/shadps4',source/'gpu/shadps4')
shutil.copytree(root/'gpu/shim',source/'gpu/shim')
for rev in 'parallel r54 r55 r56 r57 r59 r60 r61 r68 r82 r83 r84 r86 r92 r93 r122 r130 r137 r138 r140 r141 r142 r143 r144 r145 r146 r147 r150 r151 r152 r153 r154 r156 r157 r158 r159 r160 r165 r167 r168 r169 r170 r171 r173'.split():
    if rev=='r173' and sys.argv[2:] == ['--r172']: break
    if rev=='r171' and sys.argv[2:] == ['--r170']: break
    if rev=='r170' and sys.argv[2:] == ['--r169']: break
    if rev=='r169' and sys.argv[2:] == ['--r168']: break
    if rev=='r168' and sys.argv[2:] == ['--r167']: break
    if rev=='r167' and sys.argv[2:] == ['--r166']: break
    if rev=='r165' and sys.argv[2:] == ['--r163']: break
    if rev=='r160' and sys.argv[2:] == ['--r159']: break
    if rev=='r159' and sys.argv[2:] == ['--r158']: break
    if rev=='r158' and sys.argv[2:] == ['--r157']: break
    if rev=='r157' and sys.argv[2:] == ['--r156']: break
    if rev=='r156' and sys.argv[2:] == ['--r155']: break
    if rev=='r154' and sys.argv[2:] == ['--r153']: break
    if rev=='r153' and sys.argv[2:] == ['--r152']: break
    if rev=='r152' and sys.argv[2:] == ['--r151']: break
    if rev=='r151' and sys.argv[2:] == ['--r150']: break
    if rev=='r150' and sys.argv[2:] == ['--r147']: break
    if rev=='r146' and sys.argv[2:] == ['--r145']: break
    if rev=='r145' and sys.argv[2:] == ['--r144']: break
    if rev=='r140':
        if sys.argv[2:] == ["--r139"]:
            break
        for rel in ('amdgpu/liverpool.cpp','amdgpu/gow138_wait.h','renderer_vulkan/vk_draw_pipe.h'):
            f=out/'r139'/v/rel
            f.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(source/v/rel,f)
    if rev=='r138':
        for rel in ('amdgpu/liverpool.cpp','renderer_vulkan/vk_draw_pipe.h','renderer_vulkan/gow59_push.h'):
            f=out/'baseline'/v/rel
            f.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(source/v/rel,f)
    patch=root/'tools/android/bionic'/f'gow2018-{rev}.patch'
    sp.run(['git','apply',*(['--recount'] if rev=='parallel' else []),patch],check=True,cwd=source)
sp.run(['git','apply','-R','--check',patch],check=True,cwd=source)
