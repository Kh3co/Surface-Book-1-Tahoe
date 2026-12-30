import subprocess,os,sys
from pathlib import Path as P
os.chdir(P(__file__).resolve().parent)
w=P.cwd().parents[1]
tools=w/'occheck/ld/Darwin_All_Clang_16/bin'
sdk=w/'battbuild/MacOSX11.3.sdk'
inc=w/'occheck/zig/ziglang/lib/include'
lib='libSB1Stable.dylib'
if sys.platform=='darwin':
 subprocess.run(['xcrun','clang','-arch','x86_64','-dynamiclib','-O2','-install_name','@loader_path/'+lib,'-o',lib,'Stable.c','-framework','IOKit'],check=True)
else:
 subprocess.run([tools/'clang.exe','-target','x86_64-apple-macos11.0','-O2','-Wall','-Wextra','-Werror','-Wno-deprecated-declarations','-isysroot',sdk,'-isystem',inc,'-c','Stable.c','-o','Stable.o'],check=True)
 subprocess.run([tools/'ld.exe','-arch','x86_64','-platform_version','macos','11.0','11.3','-syslibroot',sdk,'-dylib','-install_name','@loader_path/'+lib,'-current_version','275.0.0','-compatibility_version','1.0.0','-o',lib,'Stable.o','-lSystem','-framework','IOKit'],check=True)

