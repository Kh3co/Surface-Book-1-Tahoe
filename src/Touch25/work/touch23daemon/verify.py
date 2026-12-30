from pathlib import Path as P
import struct,plistlib,configparser,hashlib,tarfile,zipfile
from ctypes import *
base=P('origin/IPTSDaemon/IPTSDaemon')
def sha(q):return hashlib.sha256(q.read_bytes()).hexdigest()
assert sha(P('IPTSDaemon-release.zip'))=='8e439b56604f8b6c616511960f7afdcd9e2f20679f3804faaae102bef70868d6'
def load(p):
 s=p.read_bytes()
 assert struct.unpack_from('<III',s)==(0xfeedfacf,0x01000007,3)
 cur=32
 libs={}
 for _ in range(struct.unpack_from('<I',s,16)[0]):
  cmd,n=struct.unpack_from('<II',s,cur)
  if cmd==12:
   a=cur+struct.unpack_from('<I',s,cur+8)[0]
   libs[a]=s[a:cur+n].split(b'\0')[0].decode()
  if cmd==50:
   platform,version=struct.unpack_from('<II',s,cur+8)
   assert platform==1 and version<=0x1a0100
  cur+=n
 return libs
for mode in ('private','loader'):
 p=P(mode)
 src=base/'IPTSDaemon'
 exe=p/'IPTSDaemon'
 allowed=set()
 for off,lib in load(src).items():
  actual=load(exe)[off]
  if lib.startswith('/usr/local/opt/'):
   assert actual=='@loader_path/'+P(lib).name
   assert sha(p/P(lib).name)==sha(base/P(lib).name)
   assert all(x.startswith(('/usr/lib/', '/System/')) for x in load(p/P(lib).name).values())
   allowed.update(range(off,off+len(lib)))
  else:assert actual==lib and lib.startswith(('/usr/lib/', '/System/'))
 raw=src.read_bytes(); dst=exe.read_bytes()
 if mode=='private':
  for fname in ('presets','iptsd.conf'):
   ofs=raw.index(b'/usr/local/iptsd/'+fname.encode()+b'\0')
   assert dst[ofs:].startswith(b'/Library/SB1IPTS/'+fname.encode()+b'\0')
   allowed.update(range(ofs,ofs+16))
 assert len(dst)==len(raw)
 diffs={i for i,(x,y) in enumerate(zip(dst,raw)) if x!=y}
 assert diffs and diffs.issubset(allowed)
 c=configparser.ConfigParser()
 c.read([p/'presets/surface-book-1.conf',p/'iptsd.conf'])
 assert int(c['Device']['Vendor'],16)==0x1b96 and int(c['Device']['Product'],16)==0x005e
 assert c['Config'].getboolean('InvertY') and not c['Config'].getboolean('InvertX')
 assert not c['Touch'].getboolean('Disable') and c['Stylus'].getboolean('Disable')
 assert c['Contacts']['Detection']=='basic'
 assert plistlib.loads((p/'local.sb1.IPTSDaemon.plist').read_bytes())['ProgramArguments']==[('/Library/SB1IPTS/' if mode=='private' else '/usr/local/iptsd/')+'IPTSDaemon']
 for line in (p/'SHA256SUMS').read_text().splitlines():
  h,name=line.split('  ')
  assert sha(p/name)==h
 with tarfile.open(mode+'.tgz') as t:
  for m in t:
   assert m.isfile() and m.name in ('IPTSDaemon','iptsd.conf','local.sb1.IPTSDaemon.plist','SHA256SUMS','libfmt.9.dylib','libinih.0.dylib','presets/surface-book-1.conf')
   assert t.extractfile(m).read()==(p/m.name).read_bytes()
 print('PASS',mode,'x86_64 Mach-O. Number of changed bytes',len(diffs),'. Only load paths and expected config path. Input types, gesture configuration, plist and tar files valid.')
print('source and binary checks OK')
