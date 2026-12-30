from pathlib import Path as P
import hashlib,plistlib,shutil,json,zipfile,subprocess,copy,sys,tarfile,io
a=P(__file__).resolve().parent
w=a.parent
o=w.parent/'outputs'
o.mkdir(exist_ok=True)
v=25
old=21
sha=lambda s:hashlib.sha256(s).hexdigest()
def hashes(root):
    return {p.relative_to(root).as_posix():sha(p.read_bytes()) for p in sorted(root.rglob('*')) if p.is_file()}
base=w/f'test{old}/EFI'
before=json.loads((w/f'hash{old}.json').read_text())
assert hashes(base)==before and len(before)==74
d=w/f'test{v}/EFI'
shutil.copytree(base,d,dirs_exist_ok=True)
name='OC/Kexts/BigSurface.kext/Contents/PlugIns/BigSurfaceHIDDriver.kext/Contents/MacOS/BigSurfaceHIDDriver'
expected={name}
source=a/'HID/BigSurfaceHIDDriver.kext/Contents/MacOS/BigSurfaceHIDDriver'
assert before[name]=='34f99baee8db5812af4d786c95407b243ec80fb0bd55865abd9b7a97f6203792'
shutil.copyfile(source,d/name)
c=d/'OC/config.plist'

after=hashes(d)
delta=sorted(p for p in after if after[p]!=before[p])
assert before.keys()==after.keys() and set(delta)==expected
subprocess.run([w/'up/OpenCorePkg/Utilities/ocvalidate/ocvalidate.exe',c],check=True)
(w/f'hash{v}.json').write_text(json.dumps(after))
new=o/f'SB1-Tahoe26.1-Test{v}-Touch.zip'
with zipfile.ZipFile(new,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for p in after:z.write(d/p,'EFI/'+p)
with zipfile.ZipFile(new) as z:
    assert len(z.namelist())==74 and not z.testzip()
    assert {p[4:]:sha(z.read(p)) for p in z.namelist()}==after
print(new.name,sha(new.read_bytes()),delta)
# Local package only. Deployment intentionally omitted.
