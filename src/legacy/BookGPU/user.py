from pathlib import Path as P
import os,subprocess as sp,sys
os.chdir(P(__file__).resolve().parent)
w=P.cwd().parent
bin=w/'occheck/ld/Darwin_All_Clang_16/bin'
sdk=w/'battbuild/MacOSX11.3.sdk'
inc=w/'occheck/zig/ziglang/lib/include'
for n in sys.argv[1:]:
 sp.run([bin/'clang.exe','-target','x86_64-apple-macos11.0','-fobjc-arc','-fblocks','-O2','-Wall','-Wno-deprecated-declarations','-isysroot',sdk,'-isystem',inc,'-c',n+'.m','-o',n+'.o'],check=True)
 sp.run([bin/'ld.exe','-arch','x86_64','-platform_version','macos','11.0','11.3','-syslibroot',sdk,'-o',n,n+'.o','-lSystem','-lobjc','-framework','IOKit','-framework','Foundation','-framework','CoreGraphics','-framework','AppKit','-framework','Metal','-framework','CoreFoundation'],check=True)
