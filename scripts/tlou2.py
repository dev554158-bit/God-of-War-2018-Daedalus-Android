"""Daedalus Mobile 720p profile. Dimensions and sites from Bachata S4 0.2.8,
TheLastOfUsPartII_Resolution720.xml v1.0 (CUSA07820, 01.09).
Only write a sidecar for the loader. Game files stay read-only.
"""
import os
import struct
import sys
from pathlib import Path

from prepare import read_sfo

def identify(game):
    meta = read_sfo(game / 'sce_sys/param.sfo') or {}
    title = meta.get('TITLE_ID')
    if title not in ('CUSA07820', 'CUSA10249', 'CUSA13986', 'CUSA14006'):
        return 'other'
    if meta.get('APP_VER') in ('01.09', '1.09'):
        return 'mobile' if title == 'CUSA07820' else 'workers'
    return 'native'

def sites():
    for location in (0xA01C82, 0x223A582):
        yield location - 0x400000, 1920, 1280
    for location in (0xA01C7D, 0x222E487, 0x223A589, 0x238FE2C, 0x2392106,
                     0x2396AC8, 0x2398F77, 0x239A1DD, 0x239CC93, 0x239CF3A,
                     0x239DA43, 0x239DF95, 0x239FA3A, 0x23EE807, 0x2402357, 0x24891E9):
        yield location - 0x400000, 1080, 720
    for location in (0x21476EA, 0x2DCE780):
        yield location - 0x400000, (1080 << 32) | 1920, (720 << 32) | 1280

def worker_sites():
    """Bachata 0.2.8 idle-worker policy, 01.09 only. Keep the original branch targets."""
    def branch(at, delta):
        return at - 0x400000, b'\x0f\x85' + struct.pack('<I', delta), b'\x90\xe9' + struct.pack('<I', delta)
    yield branch(0x1F51EA4, 0x1fee)
    spin = 0x1F53E98 - 0x400000
    yield spin, bytes.fromhex('483de8030000'), bytes.fromhex('483d40000000')
    for offset in (0x33, 0x148):
        yield spin+offset, b'\x74\x33', b'\x90\x90'
    yield spin+0x99, b'\x75\x79', b'\xeb\x79'
    yield spin+0x114, bytes.fromhex('4881fbe7030000'), bytes.fromhex('4881fb3f000000')
    wait = 0x1F5086E
    for offset, delta in ((0,0x118),(0x28,0x153),(0x4c,0x192),(0x70,0x1d1),
                          (0x94,0x210),(0x31c,0xd1),(0x344,0x10c)):
        yield branch(wait + offset, delta)
    yield wait+0x38e-0x400000, b'\x75\x1d', b'\xeb\x1d'
    yield wait+0xa07-0x400000, bytes.fromhex('0f8474000000'), b'\x90'*6

def display_sites():
    for at, old, new in sites():
        length = 8 if old > 0xffffffff else 4
        yield at, old.to_bytes(length, 'little'), new.to_bytes(length, 'little')

def validate(boot, elf, group):
    magic, size, entry = struct.unpack('<8sQQ', boot.read(24))
    start = boot.seek(0, 2) - size
    if magic != b'G3PROBE5' or start < 104 or not entry < size <= 512 << 20:
        raise ValueError('invalid linked image')
    header = elf.read(64)
    if header[:6] != b'\x7fELF\x02\x01' or len(header) != 64:
        raise ValueError('expected ELF64 LE')
    phoff = struct.unpack_from('<Q', header, 32)[0]
    step, count = struct.unpack_from('<HH', header, 54)
    if step != 56 or not 0 < count <= 256:
        raise ValueError('invalid ELF program headers')
    loads = []
    elf.seek(phoff)
    for _ in range(count):
        typ, _, offset, va, _, length, _, _ = struct.unpack('<II6Q', elf.read(56))
        if typ in (1, 0x61000010):
            loads.append((va, length, offset))
    writes = []
    for at, expected, replacement in group:
        length = len(expected)
        candidates = [off + at - va for va, n, off in loads if va <= at and at+length <= va+n]
        if len(candidates) != 1 or at+length > size:
            raise ValueError(f'unmapped patch site {at:#x}')
        elf.seek(candidates[0])
        boot.seek(start+at)
        if elf.read(length) != expected or boot.read(length) != expected:
            raise ValueError(f'byte mismatch at RVA {at:#x}')
        writes.append((at, replacement))
    return writes

def memory_sites():
    # CUSA07820 has a different table address from the ARM Linux CUSA10249 profile.
    # Transfer 820 MiB out of GPU large pages and keep their 90 MiB overhead.
    for index, ident, bucket, old, new in ((0,1,2,10,830),(1,2,2,2274,2274),
                                          (3,4,2,1678,858),(141,168,8,1588,768)):
        def row(mib):
            return struct.pack('<IIQ',ident,bucket,mib<<20)
        yield 0x2ece8e0+index*32,row(old),row(new)

def prepare(game, out, mode):
    target = out / 'patches.bin'
    target.unlink(missing_ok=True)
    profile = identify(game)
    if profile == 'other' or mode not in ('native', '720p'):
        raise ValueError('invalid TLOU2 profile')
    writes = []
    selected = 'native'
    groups = []
    if profile == 'mobile' and mode == '720p':
        groups.append(('720p', display_sites()))
    if profile in ('mobile', 'workers') and os.getenv('TLOU2_JOB_SPIN') != '1':
        groups.append(('worker-sleep', worker_sites()))
    if profile == 'mobile' and os.getenv('TLOU2_TEXTURE_POOL') == '768':
        groups.append(('memory-pools', memory_sites()))
    for name, group in groups:
        try:
            with (out/'boot-linked.bin').open('rb') as boot, (out/'eboot.elf').open('rb') as elf:
                confirmed = validate(boot, elf, group)
        except (ValueError, struct.error) as exc:
            print(f'TLOU2: skip {name}, {exc}', file=sys.stderr)
            continue
        writes.extend(confirmed)
        print(f'TLOU2: {name} verified {len(confirmed)} sites', file=sys.stderr)
        if name == '720p':
            selected = name
    data = bytearray(struct.pack('<8sQQ', b'G3PATCH2', 0, len(writes)))
    for at, value in writes:
        data.extend(struct.pack('<QQ', at, len(value)) + value)
    tmp = target.with_suffix('.tmp')
    tmp.write_bytes(data)
    tmp.replace(target)
    print(selected)

if __name__ == '__main__':
    if len(sys.argv) == 2:
        print(identify(Path(sys.argv[1])))
    else:
        prepare(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3])
