from pathlib import Path as P
import subprocess,os,sys
w=P.cwd().parent
tools=w/'occheck/ld/Darwin_All_Clang_16/bin'
sdk=w/'battbuild/MacOSX11.3.sdk'
inc=w/'occheck/zig/ziglang/lib/include'
src=sys.argv[1]
flags=['-target','x86_64-apple-macos11.0','-fobjc-arc','-fblocks','-O2','-Wall','-Werror=return-type','-Werror=implicit-function-declaration','-Wno-deprecated-declarations']
subprocess.run([tools/'clang.exe',*flags,'-isysroot',sdk,'-isystem',inc,'-c',src+'.m','-o',src+'.o'],check=True)
subprocess.run([tools/'ld.exe','-arch','x86_64','-platform_version','macos','11.0','11.3','-syslibroot',sdk,'-o',src,src+'.o','-lSystem','-lobjc','-framework','IOKit','-framework','Foundation','-framework','CoreGraphics','-framework','AppKit','-framework','ApplicationServices','-framework','CoreFoundation'],check=True)


