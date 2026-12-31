"""Stream a joined 7z via libarchive. Output only stage IDs, sizes and counts.
Matches the header, stage and terminator checks of wad137, without GCN decoding.
"""
import sys,struct,re,ctypes as c,hashlib
from pathlib import Path
lib=c.CDLL('libarchive.so.13')
P=c.c_void_p
def fn(name,r,*args):
    f=getattr(lib,'archive_'+name)
    f.restype=r
    f.argtypes=args
    return f
a=fn('read_new',P)()
for t in ['filter','format']:
    fn('read_support_'+t+'_all',c.c_int,P)(a)
def check(rc):
    if rc<0: raise RuntimeError(fn('error_string',c.c_char_p,P)(a))
    return rc
check(fn('read_open_filename',c.c_int,P,c.c_char_p,c.c_size_t)(a,sys.argv[1].encode(),1<<20))
e=P()
read=fn('read_data',c.c_ssize_t,P,P,c.c_size_t)
next_header=fn('read_next_header',c.c_int,P,c.POINTER(P))
chunk=4<<20
buf=c.create_string_buffer(chunk)
overlap=262144+28
while check(next_header(a,c.byref(e)))==0:
    name=fn('entry_pathname',c.c_char_p,P)(e).decode()
    size=fn('entry_size',c.c_longlong,P)(e)
    if not name.lower().endswith('.wad'): continue
    seen=0
    tail=b''
    print('W',size,name,flush=True)
    while True:
        n=check(read(a,buf,chunk))
        seen+=n
        d=tail+buf[:n]
        end=max(0,len(d)-overlap) if n else len(d)
        for m in re.finditer(b'\xff\x03\xeb\xbe',d):
            start=m.start()
            if start>=end or start+8>len(d): break
            off=(struct.unpack_from('<I',d,start+4)[0]+1)*8
            pos=start+off
            if off>262144 or pos+28>len(d) or d[pos:pos+8]!=b'OrbShdr\7':continue
            flags,_,h=struct.unpack_from('<IIQ',d,pos+8)
            length=flags>>8
            if not h or flags&255 not in (65,69,81) or length<12 or length%4 or length>off: continue
            code=d[start:start+length]
            if code[-4:]!=bytes.fromhex('000081bf'):continue
            print('S',h,flags&255,length,hashlib.sha256(code).hexdigest())
        if not n: break
        tail=d[end:]
    if seen!=size: raise ValueError(name)
check(fn('read_free',c.c_int,P)(a))
