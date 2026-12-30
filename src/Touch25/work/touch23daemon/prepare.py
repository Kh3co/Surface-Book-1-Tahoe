from pathlib import Path as P
import hashlib,struct,tarfile,shutil,plistlib,io,gzip
h=lambda b:hashlib.sha256(b).hexdigest()
digest=lambda p:h(p.read_bytes())
base=P('origin/IPTSDaemon/IPTSDaemon')
hdr='IPTSKenerlUserShared.h'
assert (P('origin/IPTSDaemon-1.4/IPTSDaemon/ipts')/hdr).read_text()==(P('../dtxhid/Big/Dependencies/BigSurfaceHIDDriver/BigSurfaceHIDDriver/IPTS')/hdr).read_text()
p=base/'IPTSDaemon'
assert digest(p)=='f79bb9e8cf8284a9f0d4dd87525380399c62784a1741bf10769903cacd152491'
b=bytearray(p.read_bytes())
assert struct.unpack_from('<II',b)==(0xfeedfacf,0x1000007)
offset=32
count=0
for _ in range(struct.unpack_from('<I',b,16)[0]):
 cmd,n=struct.unpack_from('<II',b,offset)
 if cmd==12:
  i=offset+struct.unpack_from('<I',b,offset+8)[0]
  name=bytes(b[i:offset+n]).split(b'\0')[0]
  if name.startswith(b'/usr/local/opt/'):
   lib=name.rsplit(b'/',1)[-1].decode()
   assert lib in ('libinih.0.dylib','libfmt.9.dylib')
   dest=b'@loader_path/'+lib.encode()
   assert len(dest)<len(name)
   b[i:i+len(name)]=dest.ljust(len(name),b'\0')
   count+=1
 offset+=n
assert count==2 and len(b)==p.stat().st_size
assert b.count(b'/usr/local/iptsd')==2
for variant in ('private','loader'):
 stage=P(variant)
 (stage/'presets').mkdir(exist_ok=True,parents=True)
 if variant=='private':
  # Same length as original path so any precomputed lengths remain valid.
  assert len(b'/Library/SB1IPTS')==len(b'/usr/local/iptsd')
  v=b.replace(b'/usr/local/iptsd',b'/Library/SB1IPTS')
 else:v=b
 (stage/'IPTSDaemon').write_bytes(v)
 for f in ['libfmt.9.dylib','libinih.0.dylib','presets/surface-book-1.conf']:
  shutil.copyfile(base/f,stage/f)
 (stage/'iptsd.conf').write_bytes(b'[Touch]\nDisable = false\nCheckCone = false\n\n[Contacts]\nDetection = basic\n\n[Stylus]\nDisable = true\n')
 cfg='/Library/SB1IPTS' if variant=='private' else '/usr/local/iptsd'
 label='local.sb1.IPTSDaemon'
 name=label+'.plist'
 conf=dict(Label=label,ProgramArguments=[cfg+'/IPTSDaemon'],KeepAlive={'SuccessfulExit':False},RunAtLoad=True,ThrottleInterval=15,ExitTimeOut=10,StandardOutPath='/var/log/'+label+'.log',StandardErrorPath='/var/log/'+label+'.log')
 (stage/name).write_bytes(plistlib.dumps(conf))
 names=['IPTSDaemon','libfmt.9.dylib','libinih.0.dylib','presets/surface-book-1.conf','iptsd.conf',name]
 (stage/'SHA256SUMS').write_bytes(''.join(digest(stage/n)+'  '+n+'\n' for n in names).encode())
 tgz=P(variant+'.tgz')
 with gzip.GzipFile(filename=str(tgz),mode='wb',mtime=0) as g:
  with tarfile.open(mode='w',fileobj=g,format=tarfile.USTAR_FORMAT) as t:
   for n in names+['SHA256SUMS']:
    content=(stage/n).read_bytes();item=tarfile.TarInfo(n);item.mode=0o755 if n=='IPTSDaemon' else 0o644;item.size=len(content)
    t.addfile(item,io.BytesIO(content))
 with tarfile.open(tgz,'r:gz') as t:
  for n in t.getnames():assert t.extractfile(n).read()==(stage/n).read_bytes()
 print(variant,digest(tgz),digest(stage/'IPTSDaemon'))
