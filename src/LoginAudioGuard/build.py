from pathlib import Path
import os,subprocess as sp,plistlib
os.chdir(Path(__file__).resolve().parent)
label='local.sb1.LoginAudioGuard'
sdk='../battbuild/MacOSX11.3.sdk'
zig='../occheck/zig/ziglang/zig.exe'
ld='../occheck/ld/Darwin_All_Clang_16/bin/ld.exe'
sp.run([zig,'clang','-target','x86_64-apple-macos11.0','-isysroot',sdk,'-isystem','../occheck/zig/ziglang/lib/include','-Os','-Wall','-Werror','-include','stdlib.h','-c','guard.c','-o','guard.o'],check=True)
sp.run([ld,'-arch','x86_64','-platform_version','macos','11.0','11.3','-syslibroot',sdk,'-lSystem','guard.o','-o',label],check=True)
Path(label+'.plist').write_bytes(plistlib.dumps(dict(Label=label,ProgramArguments=['/Library/PrivilegedHelperTools/'+label],RunAtLoad=True,KeepAlive={'SuccessfulExit':False},ProcessType='Background',ThrottleInterval=30,ExitTimeOut=5)))

