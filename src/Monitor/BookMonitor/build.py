import subprocess as sp,sys,os,plistlib,tarfile,hashlib
from pathlib import Path as P
d=P(__file__).resolve().parent
os.chdir(d)
w=d.parents[1]
out=d/'build';out.mkdir(exist_ok=True)
tools=P(os.getenv("CLANG_BIN",w/'occheck/ld/Darwin_All_Clang_16/bin'))
sdk=P(os.getenv("SDKROOT",w/'battbuild/MacOSX11.3.sdk'))
inc=P(os.getenv("CLANG_INCLUDE",w/'occheck/zig/ziglang/lib/include'))
def compile(name,dest,fw):
 flags=['-target','x86_64-apple-macos11.0','-fobjc-arc','-fblocks','-O2','-Wall','-Werror=implicit-function-declaration','-Wno-deprecated-declarations']
 libs=[i for f in fw.split() for i in ('-framework',f)]
 if sys.platform=='darwin':
  sp.run(['xcrun','clang',*flags,name+'.m','-o',dest,*libs],check=True)
 else:
  obj=out/(name+'.o')
  sp.run([tools/'clang.exe',*flags,'-isysroot',sdk,'-isystem',inc,'-c',name+'.m','-o',obj],check=True)
  sp.run([tools/'ld.exe','-arch','x86_64','-platform_version','macos','11.0','11.3','-syslibroot',sdk,'-o',dest,obj,'-lSystem','-lobjc',*libs],check=True)
 print(dest.name,hashlib.sha256(dest.read_bytes()).hexdigest())
core='Foundation IOKit CoreFoundation'
app=out/'Book Monitor.app'
binary=app/'Contents/MacOS/BookMonitor'
binary.parent.mkdir(exist_ok=True,parents=True)
compile('main',binary,core+' AppKit QuartzCore CoreGraphics')
info=dict(CFBundleIdentifier='local.sb1.BookMonitor',CFBundleName='Book Monitor',CFBundleDisplayName='Book Monitor',CFBundleExecutable='BookMonitor',CFBundleVersion='3',CFBundleShortVersionString='1.1.1',CFBundlePackageType='APPL',CFBundleDevelopmentRegion='zh_CN',LSMinimumSystemVersion='11.0',LSUIElement=True,NSHighResolutionCapable=True,NSPrincipalClass='NSApplication')
(app/'Contents/Info.plist').write_bytes(plistlib.dumps(info))
def mode(i):
 i.mode=0o755 if i.isdir() or i.name.endswith('/BookMonitor') else 0o644
 return i
with tarfile.open(out/'Monitor.tgz','w:gz',format=tarfile.USTAR_FORMAT) as t:t.add(app,app.name,filter=mode)

