"""Build Test23 HID, run the hardware-free DTX tests, link against Test21 dependencies.
Default: py -B rebuild23.py. --check-only relinks current output without building.
--baseline verifies the saved original under baseline/ against Test21 and Test19.
"""
import argparse, csv, hashlib, os, subprocess, sys, uuid
from pathlib import Path as P

D = P(__file__).resolve().parent
W = D.parent
EFI = W/'test21/EFI'
HIDNAME = 'BigSurfaceHIDDriver'
PLUGIN = EFI/'OC/Kexts/BigSurface.kext/Contents/PlugIns/BigSurfaceHIDDriver.kext'
sys.dont_write_bytecode = True
sys.path.insert(0,str(D/'tests/hidbig'))
import prelink15 as oc

def check(ok, reason):
    if not ok:
        raise RuntimeError(reason)

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def run(stage, script):
    env = dict(os.environ, TEMP=str(D), TMP=str(D), PYTHONDONTWRITEBYTECODE='1',
        ZIG=str(W/'occheck/zig/ziglang/zig.exe'),
        CLANG_INCLUDE=str(W/'occheck/zig/ziglang/lib/include'),
        MACKERNELSDK=str(W/'build14/MacKernelSDK'),
        LD64=str(W/'occheck/ld/Darwin_All_Clang_16/bin/ld.exe'))
    result = subprocess.run([sys.executable,'-B',D/script],cwd=D,env=env,
                            stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    (D/(stage+'.log')).write_bytes(result.stdout)
    if result.returncode:
        print(result.stdout.decode(errors='replace'))
        raise RuntimeError(stage + ' failed')
    print('PASS',stage, flush=True)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    opts=parser.add_mutually_exclusive_group()
    opts.add_argument('--baseline',action='store_true')
    opts.add_argument('--check-only',action='store_true')
    args=parser.parse_args()
    label='baseline' if args.baseline else 'verified23'
    if not (args.check_only or args.baseline):
        run('build23','build19.py')
        run('transport23','transport_test.py')
    bundle=D/('baseline' if args.baseline else 'HID')/'BigSurfaceHIDDriver.kext'
    binary=P('Contents/MacOS/BigSurfaceHIDDriver')
    plist=P('Contents/Info.plist')
    check(sha(PLUGIN/binary)=='34f99baee8db5812af4d786c95407b243ec80fb0bd55865abd9b7a97f6203792','Test21 HID binary changed')
    check(sha(PLUGIN/plist)==sha(bundle/plist),'Info.plist differs from Test21')
    if args.baseline:
        check(sha(PLUGIN/binary)==sha(bundle/binary),'Failed to reproduce Test19 binary')
    print('HID SHA256',sha(bundle/binary))
    blob=(bundle/binary).read_bytes()
    print('HID UUID',next(str(uuid.UUID(bytes=blob[i+8:i+24])).upper() for cmd,i in oc.abi.commands(blob) if cmd==0x1b))
    oc.HERE=D
    oc.KERNEL=W/'occheck/BootKernelExtensions.kc'
    linker=W/'occheck/unpatched.exe'
    check(sha(oc.KERNEL)=='ed49736f0af2c1b994e09e655c3f51bc5af0f6ea33400eef5fa0c5ae9fffa867','Wrong 25B78 kernel cache')
    check(sha(linker)=='c6a41d32e567ba38b18a7ec367aba022856941e5ad83d388413d4740f2861a07','Unexpected OpenCore linker')
    deps=list(oc.packages(EFI))
    check(deps.count((PLUGIN/binary,PLUGIN/plist))==1,'Missing HID entry')
    deps=[(bundle/binary,bundle/plist) if a==PLUGIN/binary else (a,b) for a,b in deps]
    oc.packages=lambda _: deps
    check(not oc.compare(EFI,linker,label),'Inherited vtable mismatches')
    slots=D/label/'slots.tsv'
    known=W/'dtxhid/verified19/slots.tsv'
    check(sha(known)=='8f2e8b8129d192e8593de050d8d6e219dcd060648f07236b3e1562236f5256f7','Test19 slot table changed')
    if args.baseline:
        check(sha(slots)==sha(known),'Unexpected baseline slots')
    if sha(slots)==sha(known):
        print('PASS tracked slots identical to Test19')
    else:
        print('NOTICE tracked slots differ from Test19, review slots.tsv')
    print('PASS offline only',label)
if __name__=='__main__':
    main()
