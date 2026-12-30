"""Build the Surface Book mic layout test and verified forward / reverse deployment."""
from pathlib import Path as P
import hashlib,plistlib,shutil,json,zipfile,subprocess,copy,sys,tarfile,io
a=P(__file__).resolve().parent
w=a.parent
o=w.parent/'outputs'
v=int(sys.argv[1])
assert v in (17,18)
old=v-1
sha=lambda s:hashlib.sha256(s).hexdigest()
def hashes(root):
    return {p.relative_to(root).as_posix():sha(p.read_bytes()) for p in sorted(root.rglob('*')) if p.is_file()}
base=w/f'test{old}/EFI'
before=json.loads((w/f'hash{old}.json').read_text())
assert hashes(base)==before and len(before)==74
d=w/f'test{v}/EFI'
shutil.copytree(base,d,dirs_exist_ok=True)
def resource(name):
    return plistlib.loads(b'<?xml version="1.0"?><plist version="1.0">'+(a/'alc298'/(name+'.xml')).read_bytes()+b'</plist>')
def routes(name):
    return resource(name)['PathMaps'][0]['PathMap']
assert routes("PlatformsM")[1]==routes("Platforms69")[1]
pmap=routes('Platforms69')[0]
assert [x['NodeID'] for x in pmap[0][0]]==[9,34,18]
c=d/'OC/config.plist'
alc=d/'OC/Kexts/AppleALC.kext/Contents/Info.plist'
prop='PciRoot(0x0)/Pci(0x1F,0x3)'
def plist(p):return plistlib.loads(p.read_bytes())
def dump(p,val):p.write_bytes(plistlib.dumps(val,sort_keys=False))
def pins(obj,n):
    arr=obj['IOKitPersonalities']['as.vit9696.AppleALC']['HDAConfigDefault']
    profiles=[e for e in arr if e['CodecID']==0x10ec0298 and e['LayoutID']==n]
    assert len(profiles)==1
    return profiles[0]
def verbs(obj,n):
    b=pins(obj,n)['ConfigData']
    return sorted(b[i:i+4] for i in range(0,len(b),4))
if v==17:
    assert verbs(plist(alc),3)==verbs(plist(alc),69)
    cfg=plist(c)
    p=cfg['DeviceProperties']['Add'][prop]
    assert p['layout-id']==(3).to_bytes(4,'little')
    p['layout-id']=(69).to_bytes(4,'little')
    dump(c,cfg)
    assert plist(c)==cfg
    expected={'OC/config.plist'}
elif v==18:
    assert plist(c)['DeviceProperties']['Add'][prop]['layout-id']==(69).to_bytes(4,'little')
    profile=plist(alc)
    active=pins(profile,69)
    oldpin=bytes.fromhex('01871c3001871d1001871e8101871f02')
    newpin=bytes.fromhex('01871cf001871d1101871e1101871f41')
    assert active['ConfigData'].count(oldpin)==1
    active['ConfigData']=active['ConfigData'].replace(oldpin,newpin)
    dump(alc,profile)
    assert plist(alc)==profile
    expected={'OC/Kexts/AppleALC.kext/Contents/Info.plist'}
after=hashes(d)
delta=sorted(p for p in after if after[p]!=before[p])
assert before.keys()==after.keys() and set(delta)==expected
subprocess.run([w/'up/OpenCorePkg/Utilities/ocvalidate/ocvalidate.exe',c],check=True)
(w/f'hash{v}.json').write_text(json.dumps(after))
new=o/f'SB1-Tahoe26.1-Test{v}-Audio.zip'
with zipfile.ZipFile(new,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for p in after:z.write(d/p,'EFI/'+p)
with zipfile.ZipFile(new) as z:
    assert len(z.namelist())==74 and not z.testzip()
    assert {p[4:]:sha(z.read(p)) for p in z.namelist()}==after
print(new.name,sha(new.read_bytes()),delta)
script=(w/'hiddeploy/deploy.sh.in').read_text()
for pat in ('before=14','after=14','/14.sha','TEST14','@HASH14@','version in 14'):
    script=script.replace(pat,pat.replace('14',str(old)))
script=script.replace('72/72','74/74').replace('72 files','74 files').replace('-eq 72','-eq 74').replace('@VER@',str(v)).replace('sb1hid.','sb1audio.')
items={}
for n,manifest,root in ((old,before,base),(v,after,d)):
    script=script.replace(f'@HASH{n}@','\n'.join(f'{manifest[k]}  {k}' for k in sorted(manifest)))
    for k in delta:items[f'{n}/EFI/{k}']=(root/k).read_bytes()
script=script.replace('@CHANGES@','\n'.join(delta))
assert '@HASH' not in script and 'disk2' in script and '12345678-1234-4ABC-90AB-CDEF12345678' in script
items['deploy.sh']=script.encode('ascii')
dest=a/f'mic{v}.tgz'
with tarfile.open(dest,'w:gz',format=tarfile.USTAR_FORMAT) as t:
    for path,b in items.items():
        i=tarfile.TarInfo(path)
        i.mode=0o600
        i.size=len(b)
        t.addfile(i,io.BytesIO(b))
print(dest.name,dest.stat().st_size,sha(dest.read_bytes()))
