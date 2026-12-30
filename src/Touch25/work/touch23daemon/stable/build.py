"""Build a private filtered copy of the pinned SB1 IPTS daemon."""
from pathlib import Path as P
from hashlib import sha256
from struct import unpack_from
import os, subprocess, re, tarfile
os.chdir(P(__file__).resolve().parent)
w=P.cwd().parent.parent
tools=w/'occheck/ld/Darwin_All_Clang_16/bin'
sdk=w/'battbuild/MacOSX11.3.sdk'
inc=w/'occheck/zig/ziglang/lib/include'
os.environ.update(TMP=str(P.cwd()),TEMP=str(P.cwd()),TMPDIR=str(P.cwd()))
obs=P('IPTSStable')
lib=P('libSB1Stable.dylib')
path=b'@loader_path/'+lib.name.encode()
bin0=P('../private/IPTSDaemon').read_bytes()
assert sha256(bin0).hexdigest()=='e2079fc331fdf08ff78640c894243f91c50bf414505c1742bf71ff93c35fdc23'
subprocess.run([tools/'clang.exe','-target','x86_64-apple-macos11.0','-O2','-Wall','-Wextra',
    '-Werror','-Wno-deprecated-declarations','-isysroot',sdk,'-isystem',inc,
    '-c','Stable.c','-o','Stable.o'],check=True)
subprocess.run([tools/'ld.exe','-arch','x86_64','-platform_version','macos','11.0','11.3',
    '-syslibroot',sdk,'-dylib','-install_name',path.decode(),'-current_version','275.0.0',
    '-compatibility_version','1.0.0','-o',lib,'Stable.o','-lSystem','-framework','IOKit'],check=True)

def headers(b):
    assert unpack_from('<II',b)==(0xfeedfacf,0x01000007)
    o=32
    for i in range(unpack_from('<I',b,16)[0]):
        command,n=unpack_from('<II',b,o)
        yield command,o,n
        o+=n
    assert o==32+unpack_from('<I',b,20)[0]

def syms(b):
    off=next(o for t,o,n in headers(b) if t==2)
    records,m,strings,_=unpack_from('<IIII',b,off+8)
    for j in range(m):
        l,ty,sect,desc,val=unpack_from('<IBBHQ',b,records+j*16)
        name=b[strings+l:b.index(0,strings+l)]
        yield name,ty,desc>>8,strings+l

def dylibs(b):
    return [(b[o+24:b.index(0,o+24)],o+24,o+n) for t,o,n in headers(b) if t==12]

# Change only this copy's IOKit import table, matching both the dyld lazy
# bind stream and symbol table. No code changes or runtime injection.
b=bytearray(bin0)
io,start,end=dylibs(bin0)[1]
assert io==b'/System/Library/Frameworks/IOKit.framework/Versions/A/IOKit'
assert len(path)<end-start
b[start:end]=path.ljust(end-start,b'\0')
dyld=next(o for t,o,n in headers(bin0) if t==0x80000022)
lazy,size=unpack_from('<II',bin0,dyld+32)
targets=[(name,p) for name,t,ord_,p in syms(bin0) if t==1 and ord_==2 and name.startswith(b'_IO')]
assert len(targets)==10
for name,p in targets:
    assert name.startswith(b'_IO')
    hit=b'\x12\x40'+name+b'\0'
    assert bin0.count(hit,lazy,lazy+size)==1
    l=bin0.index(hit,lazy,lazy+size)+2
    for where in (p,l):
        assert b[where:where+len(name)]==name
        b[where+1:where+3]=b'SB'

dyl=lib.read_bytes()
defs={name for name,t,ord_,p in syms(dyl) if t==15}
needs={name for name,t,ord_,p in syms(bytes(b)) if t==1 and ord_==2}
assert len(needs)==11 and needs<=defs, (needs,defs)
assert not re.search(b'_IO[A-Za-z]+',b[lazy:lazy+size])
assert dylibs(bytes(b))[1][0]==path
assert any(d[0]==io for d in dylibs(dyl))
assert len(b)==len(bin0)
obs.write_bytes(b)
print('Verified',len(needs),'IOKit forwarders in x86_64 dylib. Changed bytes in loader tables:',sum(a!=b for a,b in zip(bin0,b)))
checks=P('SHA256SUMS.stable')
checks.write_bytes(''.join(sha256(f.read_bytes()).hexdigest()+'  '+f.name+'\n' for f in [lib,obs]).encode())
with tarfile.open('stable.tgz','w:gz') as a:
    for f in [lib,obs,checks]:
        info=a.gettarinfo(str(f))
        info.mode=0o755 if f==obs else 0o644
        info.uid=info.gid=0
        info.mtime=0
        with f.open('rb') as inp:a.addfile(info,inp)
print(checks.read_text(),sha256(P('stable.tgz').read_bytes()).hexdigest(),' stable.tgz')
