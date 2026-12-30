"""GoW offline recipe exchange and deterministic WAD prioritization. Never transfer device binaries."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import tempfile
import zipfile

from gow_r73 import RECIPE173, SUPPORTED, TITLE, atomic, digest, current, recipes

NAME = re.compile(r'profile\.bin|[gc]_0x[0-9a-f]{16}\.key|0x[0-9a-f]{16}(?:\.meta|_[0-9]{1,6}\.spv)')
BUCKET = re.compile('[0-9a-f]{64}')
MAX = 512 << 20


def need(ok, reason):
    if not ok:
        raise ValueError(reason)


def profile(folder):
    data = (folder/'profile.bin').read_bytes()
    need(len(data) == 144, 'profile ABI')
    key = data[38:102].decode('ascii')
    need(BUCKET.fullmatch(key), 'profile identity')
    return key


def stage_id(seed, perm):
    return (seed ^ (perm + 0x9e3779b9 + (seed << 12) + (seed >> 4))) & ((1 << 64)-1)


def index(folder, strict=True):
    # PipelineKeyVersion 13: stage_hashes starts immediately after version and kind.
    stages = {}
    for p in folder.glob('*.spv'):
        check_cancel()
        if not NAME.fullmatch(p.name):
            continue
        name, perm = p.stem.split('_')
        seed, perm = int(name, 16), int(perm)
        key = stage_id(seed, perm)
        meta = folder/f'0x{key:016x}.meta'
        if not meta.is_file() and not strict:
            continue
        with meta.open('rb') as f:
            version, binary, stored, n = struct.unpack('<IIQQ', f.read(24))
        need(version == 12 and 140 <= binary <= 191 and stored == key and n == perm,
             'stage metadata')
        with p.open('rb') as f:
            need(f.read(4) == b'\x03\x02#\x07' and p.stat().st_size >= 20 and
                 p.stat().st_size % 4 == 0, 'SPIR-V')
        need(key not in stages, 'ambiguous stage')
        stages[key] = seed
    rows = {}
    for p in sorted(folder.glob('*.key')):
        check_cancel()
        if not NAME.fullmatch(p.name):
            continue
        with p.open('rb') as f:
            header = f.read(56)
        version, compute = struct.unpack_from('<II', header)
        need(version == 13 and compute == int(p.name.startswith('c_')), 'pipeline ABI')
        need(p.stat().st_size == 16 if compute else p.stat().st_size >= 1612, 'key size')
        ids = tuple(i for i in struct.unpack_from('<Q' if compute else '<6Q', header, 8) if i)
        if not ids or any(i not in stages for i in ids):
            need(not strict, 'incomplete recipe')
            continue
        rows[p.name] = tuple(stages[i] for i in ids)
    need(rows, 'no complete pipeline')
    return rows


def check_cancel():
    flag = os.getenv('GOW111_CANCEL')
    if flag and Path(flag).exists():
        raise SystemExit(80)


def files(folder):
    return sorted(p for p in folder.iterdir() if NAME.fullmatch(p.name)
                  and p.is_file() and not p.is_symlink())


def install(source, storage, title, version):
    need(title in SUPPORTED and source.stat().st_size <= MAX, 'unsupported title or size')
    known = digest(source) == RECIPE173
    storage.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=storage) as tmp, zipfile.ZipFile(source) as z:
        stage = Path(tmp)/title
        stage.mkdir()
        if known:
            need(title == TITLE and version in ('1.35','01.35'), 'CUSA07408 01.35 required')
            hashes = None
        else:
            need(z.getinfo('recipes174.json').file_size <= 8<<20, 'manifest size')
            manifest = json.loads(z.read('recipes174.json'))
            need(manifest['title'] == title and manifest['version'] == version, 'game version')
            hashes = manifest['files']
        total = 0
        actual = {}
        need(len(z.infolist()) <= 65536, 'archive entry count')
        for item in z.infolist():
            name = item.filename.removeprefix(title+'/')
            if item.is_dir() or item.filename == 'recipes174.json':
                continue
            if known and name.startswith('driver-v1/'):
                continue
            need(item.filename == title+'/'+name and NAME.fullmatch(name), 'unexpected file')
            total += item.file_size
            need(total <= MAX and 0 < item.file_size <= 16<<20, 'recipe size')
            dest = stage/name
            with z.open(item) as src, dest.open('xb') as out:
                shutil.copyfileobj(src, out)
            actual[name] = digest(dest)
        need(known or hashes == actual, 'checksum')
        key = profile(stage)
        rows = index(stage)
        root = storage/key
        root.mkdir(exist_ok=True)
        # Keep imports isolated from active and rollback generations until offline preparation.
        slot = root/'incoming174'/title
        slot.mkdir(parents=True, exist_ok=True)
        saved = slot/digest(source)
        if not saved.exists():
            stage.rename(saved)
        atomic(slot/'selected', saved.name+' '+version)
        return len(rows), key


def pending(root, title, version):
    slot = root/'incoming174'/title
    if not (slot/'selected').is_file():
        return None
    name, ver = (slot/'selected').read_text().split()
    if ver != version:
        return None
    need(BUCKET.fullmatch(name) and profile(slot/name) == root.name,
         'pending version or profile')
    return slot/name


def merge(source, target):
    # No mutation on conflict. Install dependencies first and publish each key last.
    if not source:
        return
    paths = sorted(files(source), key=lambda p: p.suffix == '.key')
    for p in paths:
        check_cancel()
        dst = target/p.name
        if dst.exists():
            need(digest(p) == digest(dst), 'conflicting '+p.name)
    target.mkdir(parents=True, exist_ok=True)
    for p in paths:
        check_cancel()
        dst = target/p.name
        if not dst.exists():
            with tempfile.NamedTemporaryFile(dir=target, delete=False) as temp:
                name = Path(temp.name)
                try:
                    with p.open('rb') as src:
                        shutil.copyfileobj(src, temp)
                    temp.flush()
                    os.link(name, dst)
                finally:
                    name.unlink(missing_ok=True)


def export_zip(folder, dest, title, version):
    need(title in SUPPORTED and folder.name == title, 'title')
    key = profile(folder)
    rows = index(folder, False)
    hashes = {}
    total = 0
    with zipfile.ZipFile(dest, 'w', zipfile.ZIP_DEFLATED, compresslevel=1) as z:
        for p in files(folder):
            if p.suffix == '.key' and p.name not in rows:
                continue
            if p.suffix == '.spv':
                a,b=p.stem.split('_')
                if not (folder/f'0x{stage_id(int(a,16),int(b)):016x}.meta').is_file():
                    continue
            total += p.stat().st_size
            need(total <= MAX and p.stat().st_size <= 16<<20, 'export size')
            data = p.read_bytes()
            hashes[p.name] = hashlib.sha256(data).hexdigest()
            z.writestr(title+'/'+p.name, data)
        z.writestr('recipes174.json', json.dumps(dict(title=title,version=version,files=hashes)))
    return len(rows), key


def latest(storage, title, version):
    candidates = []
    for root in storage.iterdir():
        if not BUCKET.fullmatch(root.name) or not root.is_dir():
            continue
        marker = root/'last174'
        if marker.is_file() and marker.read_text() != title+' '+version:
            continue
        folders = [recipes(root,title)]
        for home in (root/'r73').glob('*'):
            if BUCKET.fullmatch(home.name) and (active:=current(home,title,repair=False)):
                folders.append(recipes(active,title))
        for folder in folders:
            if (folder/'profile.bin').is_file() and any(folder.glob('*.key')):
                candidates.append((marker.stat().st_mtime_ns if marker.exists() else 0,
                                   folder.stat().st_mtime_ns,folder))
    need(candidates, 'no local recipes')
    return max(candidates)[-1]


def catalog(path):
    with path.open('rb') as f:
        magic, stride, count, words, size = struct.unpack('<5I',f.read(20))
        need(magic == 0x137c0001 and count <= 32768 and
             20+stride*words+size*4 == path.stat().st_size <= 192<<20, 'WAD catalog')
        f.seek(stride*words,1)
        ids = []
        for _ in range(count):
            seed, code, stream = struct.unpack('<QII',f.read(16))
            ids.append(seed)
            f.seek(4*(code+stream),1)
        need(f.tell()==path.stat().st_size,'WAD bounds')
        return ids


def rank(rows, ids):
    # Exact 64-bit IDs only. Preserve every recipe and permutation.
    pos = {h:i for i,h in enumerate(dict.fromkeys(ids))}
    def score(name):
        hits = [pos[h] for h in rows[name] if h in pos]
        return (0 if len(hits)==len(rows[name]) else 1 if hits else 2,
                max(hits,default=len(pos)),name)
    ordered = sorted(rows,key=score)
    return ordered, [sum(score(n)[0]==i for n in ordered) for i in range(3)]


def migrate(owner, target):
    """Only seed an empty region from one unambiguous local source."""
    if target not in SUPPORTED or not owner.is_dir() or owner.is_symlink():
        return False
    suffixes = ('', '.memory')
    if any((owner/(target+s)).exists() for s in suffixes):
        return False
    candidates = [t for t in SUPPORTED if (owner/t).is_dir()
                  and any(f.is_file() for f in (owner/t).rglob('*'))]
    if len(candidates) != 1:
        return False
    source, = candidates
    with tempfile.TemporaryDirectory(dir=owner.parent.parent) as tmp:
        moves = []
        for suffix in suffixes:
            old = owner/(source+suffix)
            if not old.exists():
                continue
            need(not old.is_symlink() and not any(f.is_symlink() for f in old.rglob('*')),
                 'linked save')
            copy = Path(tmp)/(target+suffix)
            shutil.copytree(old,copy)
            moves.append((copy,owner/copy.name))
        committed = []
        try:
            for src,dst in moves:
                need(not dst.exists(),'save changed')
                src.rename(dst)
                committed.append((src,dst))
        except Exception:
            for src,dst in reversed(committed):
                dst.rename(src)
            raise
    print('GOW174 copied save',source,target,file=sys.stderr)
    return True


def learned176():
    import base64, zlib
    from gow175_model import TABLE, SHA256
    raw=zlib.decompress(base64.b64decode(TABLE,validate=True))
    need(hashlib.sha256(raw).hexdigest()==SHA256,'learned state integrity')
    magic,n,count=struct.unpack_from('<III',raw)
    need(magic==176 and 0<n<=4096 and 0<count<=4096,'model')
    offset=156
    stages={}
    for _ in range(n):
        key,seed,_,_,perm,words=struct.unpack_from('<QQQQII',raw,offset)
        need(key==stage_id(seed,perm) and 16<=words<=65536 and key not in stages,'stage')
        end=offset+332+4*words
        stages[key]=(seed,raw[offset:end])
        offset=end
    keys={}
    for _ in range(count):
        name,size=struct.unpack_from('<QI',raw,offset)
        need(size in (16,1604,1612),'key')
        ids=set(struct.unpack_from('<Q' if size==16 else '<6Q',raw,offset+20))-{0}
        filename=('c' if size==16 else 'g')+f'_0x{name:016x}.key'
        need(ids and all(k in stages for k in ids) and filename not in keys,'dependency')
        end=offset+12+size
        keys[filename]=(ids,raw[offset:end])
        offset=end
    need(offset==len(raw),'model extent')
    return raw[12:156],stages,keys


def prepare175(root,title,version,wad):
    if title!=TITLE or version not in ('01.35','1.35') or not wad.is_file():
        return
    if (root/'incoming174'/title/'selected').exists():
        return
    profile,stages,keys=learned176()
    known=set(catalog(wad))
    hit={k for k,(seed,_) in stages.items() if seed in known}
    selected=[]
    used=set()
    for ids,record in keys.values():
        if ids<=hit:
            used.update(ids)
            selected.append(record)
    if not selected:
        return
    raw=struct.pack('<III',176,len(used),len(selected))+profile
    raw+=b''.join(stages[k][1] for k in sorted(used))+b''.join(selected)
    # The selected subset changes when WADs are added or removed.
    sha=hashlib.sha256(raw).hexdigest()
    path=wad.parent/('state176-'+sha)
    if not path.is_file() or digest(path)!=sha:
        with tempfile.NamedTemporaryFile(dir=wad.parent,delete=False) as f:
            f.write(raw)
        Path(f.name).replace(path)
    print('GOW176 candidate keys',len(selected),'stages',len(used),file=sys.stderr)
    return path


def main(args):
    action = args[0]
    if action in ('import','export'):
        _, storage, archive, title, version = args
        storage, archive = Path(storage),Path(archive)
        need(title in SUPPORTED and re.fullmatch(r'[0-9.]{1,12}',version), 'game')
        result = (install(archive,storage,title,version) if action=='import' else
                  export_zip(latest(storage,title,version),archive,title,version))
        print(result[0],result[1][:12])
        return
    from prepare import read_sfo
    _,game,root,cache,wad,plan=args
    sfo=read_sfo(Path(game)/'sce_sys/param.sfo') or {}
    title,version=sfo.get('TITLE_ID'),sfo.get('APP_VER')
    if action=='game':
        migrate(Path(cache)/'savedata'/'1',sfo.get('INSTALL_DIR_SAVEDATA') or title)
    need(title in SUPPORTED and version, 'game')
    root=Path(root)
    if action=='train':
        model=prepare175(root,title,version,Path(wad))
        if model:
            print(model)
        return
    atomic(root/'last174', title+' '+version)
    if action=='game':
        return
    if action=='complete':
        selected = root/'incoming174'/title/'selected'
        if selected.is_file() and pending(root,title,version):
            selected.replace(selected.parent/'applied')
        return
    target=Path(cache)/'cache'/title
    source=pending(root,title,version)
    if source:
        try:
            merge(source,target)
        except ValueError:
            # Preserve the live cache and allow a subsequent normal precompile.
            marker = source.parent/'selected'
            if marker.read_text().split()[0] == source.name:
                marker.replace(source.parent/'conflict')
            raise
        print('GOW174 offline import',title,root.name[:12],file=sys.stderr)
    if wad and target.is_dir():
        try:
            rows=index(target,False)
            names, counts=rank(rows,catalog(Path(wad)))
        except (ValueError, OSError, struct.error) as err:
            print('GOW174 no priority plan',type(err).__name__,file=sys.stderr)
            return
        atomic(Path(plan),'\n'.join(names)+'\n')
        print('GOW174 WAD complete=%d partial=%d other=%d'%tuple(counts),file=sys.stderr)


if __name__=='__main__':
    main(sys.argv[1:])
