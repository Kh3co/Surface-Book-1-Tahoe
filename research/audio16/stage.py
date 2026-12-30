from pathlib import Path as P
import hashlib,plistlib,json,shutil,subprocess,zipfile,tarfile,struct,uuid,copy
a=P(__file__).resolve().parent
w=a.parent
o=w.parent/'outputs'
b=w/'test15/EFI'
d=w/'test16/EFI'
sha=lambda x:hashlib.sha256(x).hexdigest()
def hashes(root):
    return {p.relative_to(root).as_posix():sha(p.read_bytes()) for p in sorted(root.rglob('*')) if p.is_file()}
before=json.loads((w/'hash15.json').read_text())
assert before==hashes(b) and len(before)==72
old=o/'SB1-Tahoe26.1-Test15-HID.zip'
def checkzip(path,manifest):
    with zipfile.ZipFile(path) as z:
        assert len(z.namelist())==len(manifest) and not z.testzip()
        assert {p[4:]:sha(z.read(p)) for p in z.namelist() if p.startswith("EFI/")}==manifest
checkzip(old,before)
shutil.copytree(b,d,dirs_exist_ok=True)
release=a/'SimpleHDA.zip'
assert sha(release.read_bytes())=='b7876d9dc18da056d9dd9467fc4a2efc6bc8b64daeccf6a023770096c0a8dc3e'
k='SimpleHDA.kext'
with zipfile.ZipFile(release) as z:
    get=lambda p:z.read('SimpleHDA-Tahoe-v1.0.3-RELEASE/'+p)
    upstream=json.loads(get('SHA256.json'))
    for name,h in upstream.items():assert sha(get(name))==h,name
    entry=plistlib.loads(get('OpenCore-Kernel-Add.plist'))['Kernel']['Add'][0]
    assert entry['BundlePath']==k and entry['MinKernel']=='25.0.0' and entry['Enabled']
    for p in ('Contents/Info.plist','Contents/MacOS/SimpleHDA'):
        data=get(k+'/'+p)
        assert sha(data)==upstream[k+'/'+p]
        path=d/'OC/Kexts'/k/p
        path.parent.mkdir(parents=True,exist_ok=True)
        path.write_bytes(data)
    exe=get(k+'/Contents/MacOS/SimpleHDA')
    assert struct.unpack_from('<II',exe)==(0xfeedfacf,0x01000007)
    pos=32
    for _ in range(struct.unpack_from('<I',exe,16)[0]):
        typ,length=struct.unpack_from('<II',exe,pos)
        if typ==27:print('UUID',uuid.UUID(bytes=exe[pos+8:pos+24]))
        pos+=length
cfg=d/'OC/config.plist'
oldcfg=plistlib.loads(cfg.read_bytes())
config=copy.deepcopy(oldcfg)
entries=config['Kernel']['Add']
names=[e['BundlePath'] for e in entries]
idx=names.index('AppleALC.kext')+1
assert entries[idx-1]['Enabled'] and config['Kernel']['Quirks']['DisableLinkeditJettison']
assert config['DeviceProperties']['Add']['PciRoot(0x0)/Pci(0x1F,0x3)']['layout-id']==bytes([3,0,0,0])
entries.insert(idx,entry)
cfg.write_bytes(plistlib.dumps(config,sort_keys=False))
test=plistlib.loads(cfg.read_bytes())
assert test['Kernel']['Add'].pop(idx)==entry and test==oldcfg
for x in entries:
    if not x['Enabled']:continue
    for key in ['ExecutablePath','PlistPath']:
        if x[key]:assert (d/'OC/Kexts'/x['BundlePath']/x[key]).is_file()
subprocess.run([w/'up/OpenCorePkg/Utilities/ocvalidate/ocvalidate.exe',cfg],check=True)
after=hashes(d)
assert set(before)<=set(after) and [k for k in before if after[k]!=before[k]]==['OC/config.plist']
assert set(after)-set(before)=={'OC/Kexts/SimpleHDA.kext/Contents/'+f for f in ('Info.plist','MacOS/SimpleHDA')}
(w/'hash16.json').write_text(json.dumps(after))
new=o/'SB1-Tahoe26.1-Test16-Audio.zip'
with zipfile.ZipFile(new,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for p in after:z.write(d/p,'EFI/'+p)
checkzip(new,after)
print(new.name,sha(new.read_bytes()))
for ver,manifest in [(15,before),(16,after)]:
    (a/f'{ver}.sha').write_text(''.join(f'{v}  {p}\n' for p,v in manifest.items()),newline='\n')
if (a/'apply.sh').exists():
    (a/'old.sha').write_text(sha(old.read_bytes())+'  '+old.name+'\n',newline='\n')
    with tarfile.open(a/'audio16.tgz','w:gz',format=tarfile.USTAR_FORMAT) as t:
        for p in ['15.sha','16.sha','old.sha','apply.sh']:t.add(a/p,p)
        t.add(old,old.name)
        t.add(d/'OC/Kexts'/k,k)
        t.add(cfg,'config16.plist')
        t.add(b/'OC/config.plist','config15.plist')
    print('audio16.tgz',sha((a/'audio16.tgz').read_bytes()))
