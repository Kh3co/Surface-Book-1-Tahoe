"""Run python3 build.py using Xcode command line tools or Windows cross-compiler."""
from pathlib import Path as P
import subprocess,os,sys,shutil,plistlib,tarfile,hashlib
base=P(__file__).resolve().parent
os.chdir(base)
out=base/'build'
app=out/'BookPower.app'
bin=app/'Contents/MacOS/BookPower'
bin.parent.mkdir(exist_ok=True,parents=True)
frameworks=['Foundation','AppKit','IOKit','CoreFoundation','CoreGraphics','QuartzCore']
links=[v for f in frameworks for v in ('-framework',f)]
flags=['-target','x86_64-apple-macos11.0','-fobjc-arc','-fblocks','-fobjc-weak','-O2','-Wall','-Werror=return-type','-Werror=implicit-function-declaration','-Wno-deprecated-declarations']
def run(*cmd):subprocess.run(cmd,check=True)
if sys.platform=='darwin':
    run('xcrun','clang',*flags,'main.m','-o',bin,*links)
else:
    w=base.parents[1]
    tools=P(os.environ.get('CLANG_BIN',w/'occheck/ld/Darwin_All_Clang_16/bin'))
    sdk=P(os.environ.get('SDKROOT',w/'battbuild/MacOSX11.3.sdk'))
    inc=P(os.environ.get('CLANG_INCLUDE',w/'occheck/zig/ziglang/lib/include'))
    run(tools/'clang.exe',*flags,'-isysroot',sdk,'-isystem',inc,'-c','main.m','-o',out/'app.o')
    run(tools/'ld.exe','-arch','x86_64','-platform_version','macos','11.0','11.3','-syslibroot',sdk,'-o',bin,out/'app.o','-lSystem','-lobjc',*links)
info=dict(CFBundleIdentifier='local.sb1.BookPower',CFBundleName='BookPower',CFBundleDisplayName='双电池',
          CFBundleExecutable='BookPower',CFBundleVersion='4',CFBundleShortVersionString='1.1.1',CFBundlePackageType='APPL',
          CFBundleDevelopmentRegion='zh_CN',LSMinimumSystemVersion='11.0',LSUIElement=True,NSHighResolutionCapable=True,
          NSPrincipalClass='NSApplication',NSHumanReadableCopyright='Surface Book · 双电池')
(app/'Contents/Info.plist').write_bytes(plistlib.dumps(info))
if sys.platform=='darwin':run('/usr/bin/codesign','--force','--sign','-',app)
dest=out/'BookPower.tgz'
def mode(i):
    i.mode=0o755 if (i.isdir() or i.name.endswith('/BookPower')) else 0o644
    return i
with tarfile.open(dest,'w:gz',format=tarfile.USTAR_FORMAT) as t:t.add(app,'BookPower.app',filter=mode)
print('BookPower',bin.stat().st_size,hashlib.sha256(bin.read_bytes()).hexdigest())
print('Bundle',dest.stat().st_size,hashlib.sha256(dest.read_bytes()).hexdigest())

