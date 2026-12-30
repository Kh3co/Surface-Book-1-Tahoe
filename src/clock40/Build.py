"""Surface Book 1 Skylake clock monitor for Darwin 25.1, 25B78."""
import os, subprocess, hashlib, shutil, concurrent.futures
from pathlib import Path as P
os.chdir(P(__file__).resolve().parent)
os.environ.setdefault("ZIG_GLOBAL_CACHE_DIR",str(P('cache/global').resolve()))
os.environ.setdefault("ZIG_LOCAL_CACHE_DIR",str(P('cache/local').resolve()))
work=P(__file__).resolve().parents[1]
zig=P(os.environ.get('ZIG',work/'occheck/zig/ziglang/zig.exe'))
builtins=P(os.environ.get('CLANG_INCLUDE',zig.parent/'lib/include'))
ld=P(os.environ.get('LD64',work/'occheck/ld/Darwin_All_Clang_16/bin/ld.exe'))
sdk=P(os.environ.get('MACKERNELSDK','MacKernelSDK' if P('MacKernelSDK').exists() else work/'build14/MacKernelSDK'))
P('obj/overlay').mkdir(exist_ok=True,parents=True)
flags=['-target','x86_64-apple-macos11.0','-mkernel','-ffreestanding','-fno-builtin',
 '-fno-exceptions','-fno-rtti','-fno-common','-fno-pic','-fno-pie','-fstack-protector',
 '-fno-use-cxa-atexit','-fno-register-global-dtors-with-atexit','-mllvm',
 '-disable-atexit-based-global-dtor-lowering','-fno-threadsafe-statics',
 '-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-mmx','-mno-sse','-mno-sse2',
 '-msoft-float','-nostdinc','-Os','-Werror=return-type','-Werror=dangling',
 '-Wno-deprecated-register','-Wno-unused-command-line-argument',
 '-Wno-inconsistent-missing-override','-Wno-invalid-offsetof','-Wno-nonportable-include-path',
 '-DKERNEL','-DKERNEL_EXTENSION',
 '-isystem','obj/overlay','-isystem',sdk/'Headers','-isystem',builtins]
files=[P('SB1GTClock.cpp'),P('kmod.c')]
def compile_unit(source):
    o=P('obj')/(source.name+'.o')
    lang=['-x','c++','-std=gnu++14','-fapple-kext'] if source.suffix=='.cpp' else ['-x','c','-std=gnu11']
    subprocess.run([zig,'clang',*lang,*flags,'-c',source,'-o',o],check=True)
    return o
with concurrent.futures.ThreadPoolExecutor(4) as t:
    objects=list(t.map(compile_unit,files))
dest=P("SB1GTClock.kext/Contents")
(dest/'MacOS').mkdir(parents=True,exist_ok=True)
binary=dest/'MacOS/SB1GTClock'
subprocess.run([ld,'-arch','x86_64','-kext','-platform_version','macos','11.0','26.1',
 '-no_deduplicate','-o',binary,*objects,sdk/'Library/x86_64/libkmod.a'],check=True)
shutil.copyfile('Info.plist',dest/'Info.plist')
print('SB1GTClock Test40 SHA256',hashlib.sha256(binary.read_bytes()).hexdigest())
