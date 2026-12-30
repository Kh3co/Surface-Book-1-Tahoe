from pathlib import Path as P
import os,subprocess,sys,plistlib
base=P(__file__).resolve().parent
os.chdir(base)
out=base/'DisplayKey'
links=[s for f in ['IOKit','Foundation','CoreFoundation'] for s in ['-framework',f]]
flags=['-target','x86_64-apple-macos11.0','-fobjc-arc','-fblocks','-O2','-Wall','-Werror=return-type','-Werror=implicit-function-declaration','-Wno-deprecated-declarations']
def run(*cmd):subprocess.run(cmd,check=True)
if sys.platform=='darwin':
 run('xcrun','clang',*flags,'DisplayKey.m','-o',out,*links)
 run('/usr/bin/codesign','--force','--sign','-',out)
else:
 w=base.parent
 tools=P(os.environ.get('CLANG_BIN',w/'occheck/ld/Darwin_All_Clang_16/bin'))
 sdk=P(os.environ.get('SDKROOT',w/'battbuild/MacOSX11.3.sdk'))
 inc=P(os.environ.get('CLANG_INCLUDE',w/'occheck/zig/ziglang/lib/include'))
 run(tools/'clang.exe',*flags,'-isysroot',sdk,'-isystem',inc,'-c','DisplayKey.m','-o','DisplayKey.o')
 run(tools/'ld.exe','-arch','x86_64','-platform_version','macos','11.0','11.3','-syslibroot',sdk,'-o',out,'DisplayKey.o','-lSystem','-lobjc',*links)
print(out.stat().st_size)

