from pathlib import Path as P
import shutil,plistlib as pl,json,zipfile,hashlib,subprocess
e=P('work/test06/EFI')
shutil.copytree('work/test05/EFI',e,dirs_exist_ok=True)
k=e/'OC/Kexts'
shutil.copytree('work/utb/USBToolBox.kext',k/'USBToolBox.kext',dirs_exist_ok=True)
mp=k/'UTBMap.kext/Contents/Info.plist'
mp.parent.mkdir(exist_ok=True,parents=True)
m=pl.loads(P('work/utb/UTBDefault.kext/Contents/Info.plist').read_bytes())
p=m['IOKitPersonalities'].pop('XHC1')
p['IOPCIPrimaryMatch']='0x9d2f8086'
ports={}
for i in [1,4,6,13,14,15,16,17,18]:
 name=f'HS{i:02}' if i<13 else f'SS{i-12:02}'
 ports[name]=dict(UsbConnector=255 if i in (1,6,13) else 3,port=i.to_bytes(4,'little'),name=name)
p['IOProviderMergeProperties']={'ports':ports,'port-count':(18).to_bytes(4,'little')}
m['IOKitPersonalities']['SB1-XHC']=p
mp.write_bytes(pl.dumps(m,sort_keys=False))
f=e/'OC/config.plist'
c=pl.loads(f.read_bytes())
a=c['Kernel']['Add']
for x in a:
 if x['BundlePath'] in ['USBPorts-SBook1.kext','TypeCover3.kext']:x['Enabled']=False
for j,name in enumerate(['USBToolBox','UTBMap']):
 a.insert(2+j,dict(Arch='Any',BundlePath=name+'.kext',Comment='SB1 '+name,Enabled=True,ExecutablePath='Contents/MacOS/USBToolBox' if j==0 else '',MinKernel='',MaxKernel='',PlistPath='Contents/Info.plist'))
f.write_bytes(pl.dumps(c,sort_keys=False))
for x in a:
 b=k/x['BundlePath']
 assert (b/x['PlistPath']).is_file()
 if x['ExecutablePath']:assert (b/x['ExecutablePath']).is_file()
assert c['Misc']['BlessOverride']==['\\BaseSystem\\']
subprocess.run(['work/up/OpenCorePkg/Utilities/ocvalidate/ocvalidate.exe',f],check=True)
z=P('outputs/SB1-Tahoe26.1-Test06-USBToolBox.zip')
with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED) as out:
 for b in e.rglob('*'):
  if b.is_file():out.write(b,b.relative_to(e.parent))
with zipfile.ZipFile(z) as out:
 assert out.testzip() is None
 h={n[4:]:hashlib.sha256(out.read(n)).hexdigest() for n in out.namelist()}
 old=json.loads(P('work/hash05.json').read_text())
 assert [n for n in old if old[n]!=h[n]]==['OC/config.plist']
 print(len(h),set(h)-set(old))
 P('work/hash06.json').write_text(json.dumps(h))
s=P('work/put05.py').read_text().replace('usb05-result','usb06-result').replace('hash05','hash06').replace('hash04','hash05').replace('test05','test06').replace('Test05','Test06').replace('tmp05','tmp06')
s=s.replace('  a=dst/key',"""  for name in sorted(set(new)-set(old)):
   assert name.startswith(('OC/Kexts/USBToolBox.kext/','OC/Kexts/UTBMap.kext/'))
   target=dst/name
   target.parent.mkdir(exist_ok=True,parents=True)
   data=(P('test06/EFI')/name).read_bytes()
   assert hashlib.sha256(data).hexdigest()==new[name]
   if not target.exists():
    with target.open('xb') as w:
     w.write(data);w.flush();os.fsync(w.fileno())
   assert target.read_bytes()==data
  a=dst/key""")
P('work/put06.py').write_text(s)
