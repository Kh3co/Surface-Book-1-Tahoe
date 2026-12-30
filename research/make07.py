from pathlib import Path as P
import shutil,plistlib as pl,json,zipfile,hashlib,subprocess
e=P('work/test07/EFI')
shutil.copytree('work/test06/EFI',e,dirs_exist_ok=True)
key='OC/Kexts/BigSurface.kext/Contents/PlugIns/BigSurfaceHIDDriver.kext/Contents/Info.plist'
f=e/key
h=pl.loads(f.read_bytes())
mt=h['IOKitPersonalities']['Custom MT2 Personality']
assert mt['VendorID']==0x5ac and mt['ProductIDArray']==[628] and mt['ApplePreferencesDefaultPreferences']['Clicking']==1
mt['ProductIDArray'].append(0x281)
mt['ApplePreferencesDefaultPreferences']['Clicking']=True
f.write_bytes(pl.dumps(h,sort_keys=False))
f=e/'OC/config.plist'
c=pl.loads(f.read_bytes())
assert c['Misc']['BlessOverride']==['\\BaseSystem\\']
c['Misc']['BlessOverride']=[]
f.write_bytes(pl.dumps(c,sort_keys=False))
subprocess.run(['work/up/OpenCorePkg/Utilities/ocvalidate/ocvalidate.exe',f],check=True)
z=P('outputs/SB1-Tahoe26.1-Test07-Tap.zip')
with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED) as out:
 for b in e.rglob('*'):
  if b.is_file():out.write(b,b.relative_to(e.parent))
with zipfile.ZipFile(z) as out:
 assert out.testzip() is None
 h={n[4:]:hashlib.sha256(out.read(n)).hexdigest() for n in out.namelist()}
 old=json.loads(P('work/hash06.json').read_text())
 assert set(h)==set(old) and {n for n in old if old[n]!=h[n]}=={'OC/config.plist',key}
 P('work/hash07.json').write_text(json.dumps(h))
s=P('work/put06.py').read_text().split('  for name in sorted')[0].replace('usb06-result','usb07-result').replace('hash06','hash07').replace('hash05','hash06')
s+="""
  for name in [KEY,'OC/config.plist']:
   a=dst/name
   b=a.with_suffix('.tmp07')
   data=(P('test07/EFI')/name).read_bytes()
   assert hashlib.sha256(data).hexdigest()==new[name]
   with b.open('xb') as w:
    w.write(data);w.flush();os.fsync(w.fileno())
   assert b.read_bytes()==data
   os.replace(b,a)
  check(new)
  print('Test07 verified',len(new),file=log)
 except Exception:traceback.print_exc(file=log)
""".replace('KEY',repr(key))
P('work/put07.py').write_text(s)
