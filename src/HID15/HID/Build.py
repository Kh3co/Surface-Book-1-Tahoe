"""SB1 Test15 standalone build of BigSurfaceHIDDriver (a65bbc6).
Point BIGSURFACE_ROOT at the full BigSurface 1.1.0 source tree with its submodules.
The original sources are unchanged. Only the temporary SDK overlay used to compile
this kext recognizes the four inherited virtual method overrides on macOS 26.1.
See https://github.com/apple-oss-distributions/IOHIDFamily/blob/IOHIDFamily-2222.40.11/IOHIDFamily/IOHIDDevice.h
"""
import os, subprocess, hashlib, shutil, concurrent.futures
from pathlib import Path as P
os.chdir(P(__file__).resolve().parent)
work=P(__file__).resolve().parents[2]
zig=P(os.environ.get('ZIG',work/'occheck/zig/ziglang/zig.exe'))
builtins=P(os.environ.get('CLANG_INCLUDE',zig.parent/'lib/include'))
ld=P(os.environ.get('LD64',work/'occheck/ld/Darwin_All_Clang_16/bin/ld.exe'))
sdk=P(os.environ.get('MACKERNELSDK','MacKernelSDK' if P('MacKernelSDK').exists() else work/'build14/MacKernelSDK'))
header=P('IOKit/hid/IOHIDDevice.h')
target=P('obj/overlay')/header
target.parent.mkdir(parents=True,exist_ok=True)
h=(sdk/'Headers'/header).read_text(encoding='utf8')
anchor='    virtual void stop( IOService * provider ) APPLE_KEXT_OVERRIDE;'
assert h.count(anchor)==1
for s in ['didTerminate(', 'willTerminate(', 'configureReport(', 'updateReport(']:
    if s in h: raise ValueError("Unexpected SDK, review existing IOHIDDevice overrides first")
# These already occupy virtual slots inherited from IOService. No new fields or slots.
extra="""
    // SB1: macOS 26.1 IOHIDDevice implementations. Other classes in
    // this bundle do not derive from IOHIDDevice and must keep IOService methods.
    bool willTerminate(IOService *, IOOptionBits) override;
    bool didTerminate(IOService *, IOOptionBits, bool *) override;
    IOReturn configureReport(IOReportChannelList *, IOReportConfigureAction, void *, void *) override;
    IOReturn updateReport(IOReportChannelList *, IOReportUpdateAction, void *, void *) override;
"""
target.write_bytes(h.replace(anchor,anchor+'\n'+extra).encode('utf8'))
tree=P(os.environ.get('BIGSURFACE_ROOT',work/'hidbig/tag')).resolve()
project=tree/'Dependencies/BigSurfaceHIDDriver'
source=project/'BigSurfaceHIDDriver'
flags=['-target','x86_64-apple-macos11.0','-mkernel','-ffreestanding','-fno-builtin',
 '-fno-exceptions','-fno-rtti','-fno-common','-fno-pic','-fno-pie','-fstack-protector',
 '-fno-use-cxa-atexit','-fno-register-global-dtors-with-atexit','-mllvm',
 '-disable-atexit-based-global-dtor-lowering','-fno-threadsafe-statics',
 '-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-mmx','-mno-sse','-mno-sse2',
 '-msoft-float','-nostdinc','-Os','-Werror=return-type','-Werror=dangling',
 '-Wno-deprecated-register','-Wno-unused-command-line-argument',
 '-Wno-inconsistent-missing-override','-Wno-invalid-offsetof','-Wno-nonportable-include-path',
 '-DKERNEL','-DKERNEL_EXTENSION','-I',project,'-I',source,
 '-isystem','obj/overlay','-isystem',sdk/'Headers','-isystem',builtins]
files=[*sorted(source.rglob('*.cpp')),P('kmod.c')]
assert len(files)==17
def compile_unit(source):
    o=P('obj')/(source.name+'.o')
    lang=['-x','c++','-std=gnu++14','-fapple-kext'] if source.suffix=='.cpp' else ['-x','c','-std=gnu11']
    subprocess.run([zig,'clang',*lang,*flags,'-c',source,'-o',o],check=True)
    return o
with concurrent.futures.ThreadPoolExecutor(4) as t:
    objects=list(t.map(compile_unit,files))
dest=P("BigSurfaceHIDDriver.kext/Contents")
(dest/'MacOS').mkdir(parents=True,exist_ok=True)
binary=dest/'MacOS/BigSurfaceHIDDriver'
subprocess.run([ld,'-arch','x86_64','-kext','-platform_version','macos','11.0','26.1',
 '-no_deduplicate','-o',binary,*objects,sdk/'Library/x86_64/libkmod.a'],check=True)
shutil.copyfile('Info.plist',dest/'Info.plist')
print('BigSurfaceHIDDriver Test15 SHA256',hashlib.sha256(binary.read_bytes()).hexdigest())
