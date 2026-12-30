from pathlib import Path as P
import hashlib,plistlib,shutil,json,zipfile,subprocess,copy,sys,tarfile,io
a=P(__file__).resolve().parent
w=a.parent
o=w.parent/'outputs'
v=21
old=v-1
sha=lambda s:hashlib.sha256(s).hexdigest()
def hashes(root):
    return {p.relative_to(root).as_posix():sha(p.read_bytes()) for p in sorted(root.rglob('*')) if p.is_file()}
base=w/f'test{old}/EFI'
before=json.loads((w/f'hash{old}.json').read_text())
assert hashes(base)==before and len(before)==74
d=w/f'test{v}/EFI'
shutil.copytree(base,d,dirs_exist_ok=True)
expected=set()
for part in ('Info.plist','MacOS/ACPIKeyboard'):
    name='OC/Kexts/ACPIKeyboard.kext/Contents/'+part
    source=a/'ACPIKeyboard.kext/Contents'/part
    expected.add(name)
    shutil.copyfile(source,d/name)
assert sha(source.read_bytes())=='7bc26d372043be9d507b5dedaae97dbe2232b2b0db1313e08098bc448f900e1b'
c=d/'OC/config.plist'

after=hashes(d)
delta=sorted(p for p in after if after[p]!=before[p])
assert before.keys()==after.keys() and set(delta)==expected
subprocess.run([w/'up/OpenCorePkg/Utilities/ocvalidate/ocvalidate.exe',c],check=True)
(w/f'hash{v}.json').write_text(json.dumps(after))
new=o/f'SB1-Tahoe26.1-Test{v}-TabletButtons.zip'
with zipfile.ZipFile(new,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for p in after:z.write(d/p,'EFI/'+p)
with zipfile.ZipFile(new) as z:
    assert len(z.namelist())==74 and not z.testzip()
    assert {p[4:]:sha(z.read(p)) for p in z.namelist()}==after
print(new.name,sha(new.read_bytes()),delta)
script=(w/'hiddeploy/deploy.sh.in').read_text()
for pat in ('before=14','after=14','/14.sha','TEST14','@HASH14@','version in 14'):
    script=script.replace(pat,pat.replace('14',str(old)))
script=script.replace('72/72','74/74').replace('72 files','74 files').replace('-eq 72','-eq 74').replace('@VER@',str(v)).replace('sb1hid.','sb1pack.')
items={}
for n,manifest,root in ((old,before,base),(v,after,d)):
    script=script.replace(f'@HASH{n}@','\n'.join(f'{manifest[k]}  {k}' for k in sorted(manifest)))
    for k in delta:items[f'{n}/EFI/{k}']=(root/k).read_bytes()
script=script.replace('guard\necho "PASS external', '''guard
expected "$diag" MountPoint /Volumes/SB1DIAG
[ "$(shasum -a 256 /Volumes/SB1DIAG/Recovery/SB1-Tahoe26.1-Test19-Detach.zip | awk '{print $1}')" = 08e6dd6e58ee601c6f7e26f81f7c13c64674692e76a04c4d9b327e3f3c7c4920 ] || die 'backup check'
echo "PASS external''')
script=script.replace('@CHANGES@','\n'.join(delta))
assert '@HASH' not in script and 'disk2' in script and '12345678-1234-4ABC-90AB-CDEF12345678' in script
items['deploy.sh']=script.encode('ascii')
dest=a/f'buttons{v}.tgz'
with tarfile.open(dest,'w:gz',format=tarfile.USTAR_FORMAT) as t:
    for path,b in items.items():
        i=tarfile.TarInfo(path)
        i.mode=0o600
        i.size=len(b)
        t.addfile(i,io.BytesIO(b))
print(dest.name,dest.stat().st_size,sha(dest.read_bytes()))
