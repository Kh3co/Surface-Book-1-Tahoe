from pathlib import Path as P
import os,sys,re,plistlib as pl,subprocess,concurrent.futures as cf
os.chdir(P(__file__).resolve().parent)
subprocess.run([sys.executable,'tools/generate_fw_image.py','firmware/pcie8897_uapsta.bin','include/HAL/FwImage.cpp'],check=True)
pbx=P('AirportMarvell.xcodeproj/project.pbxproj').read_text(encoding='utf8')
m=re.search('2066348F3AF74951476AA36D.*?= \\{isa = PBXSourcesBuildPhase;.*?files = \\((.*?)\\)',pbx,re.S)
refs=dict(re.findall(r'([A-F0-9]{24}) = \{isa = PBXFileReference; path = "([^"]+)";',pbx))
ids=dict(re.findall(r'([A-F0-9]{24}) = \{isa = PBXBuildFile; fileRef = ([A-F0-9]{24});',pbx))
files=[refs[ids[i]] for i in re.findall('[A-F0-9]{24}',m.group(1))]
assert all(P(i).exists() for i in files)
print(len(files),files[:5])
P('obj').mkdir(exist_ok=True)
P('files.txt').write_text('\n'.join(files))
args=[os.environ.get('ZIG','zig'),'clang','-target','x86_64-apple-macos10.15','-x','c++','-std=gnu++14','-mkernel','-fapple-kext','-ffreestanding','-fno-builtin','-fno-exceptions','-fno-rtti','-fno-common','-fno-pic','-fno-pie','-fstack-protector','-fno-use-cxa-atexit','-fno-register-global-dtors-with-atexit','-mllvm','-disable-atexit-based-global-dtor-lowering','-fno-threadsafe-statics','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-mmx','-mno-sse','-mno-sse2','-msoft-float','-nostdinc','-Os','-Werror=return-type','-Werror=dangling','-Wno-deprecated-register','-Wno-unused-command-line-argument','-Wno-inconsistent-missing-override','-Wno-invalid-offsetof','-Wno-nonportable-include-path','-include','AirportMarvell/PrivateSPI.pch']
args+=['-D'+v for v in ['KERNEL','KERNEL_EXTENSION','__IO80211_TARGET=__MAC_26_0','IO80211FAMILY_V2','AIRPORT_WCL','AIRPORT_VTD','USE_APPLE_SUPPLICANT','AIRPORT','__PRIVATE_SPI__','IEEE80211_STA_ONLY','ITLWM_VERSION="1.1.0"','GIT_COMMIT="a92ad7d25"','AIRPORTMARVELL_BUILD="SB1-26.1-Test44"']]
args+=['-iquote'+v for v in 'include/Airport include/HAL itl80211/linux itl80211/openbsd/sys itl80211/openbsd/crypto itl80211/openbsd/net80211 AirportMarvell'.split()]
args+=['-I'+v for v in ['itl80211/openbsd','itl80211','include']]
args+=['-isystem'+v for v in ['MacKernelSDK/Headers',os.environ['CLANG_INCLUDE']]]
def run(f):
 o=P('obj')/(f.replace('/','-')+'.o')
 r=subprocess.run([*args,'-c',f,'-o',str(o)],capture_output=True)
 o.with_suffix('.log').write_bytes(r.stderr+r.stdout)
 if r.returncode:print(f,r.returncode,[s[:160] for s in r.stderr.decode(errors='replace').splitlines() if 'error:' in s][:2])
 r.check_returncode()
with cf.ThreadPoolExecutor(5) as pool:list(pool.map(run,files))

a=args[:]
a[a.index('c++')]='c'
a[a.index('-std=gnu++14')]='-std=gnu11'
a.remove('-fapple-kext');a.remove('-include');a.remove('AirportMarvell/PrivateSPI.pch')
subprocess.run([*a,'-c','kmod.c','-o','obj/kmod.o'],check=True)




ld=P(os.environ['LD64'])
files=['obj/'+n.replace('/','-')+'.o' for n in P('files.txt').read_text().splitlines()]+['obj/kmod.o']
args=[str(ld),'-arch','x86_64','-kext','-platform_version','macos','10.15','26.1','-exported_symbols_list','AirportMarvell/Kext.exports','-no_deduplicate','-o','AirportMarvell.bin',*files,'MacKernelSDK/Library/x86_64/libkmod.a']
subprocess.run(args,check=True)

import shutil
dst=P("AirportMarvell.kext/Contents")
(dst/"MacOS").mkdir(parents=True,exist_ok=True)
shutil.copyfile("AirportMarvell.bin",dst/"MacOS/AirportMarvell")
shutil.copyfile("Info.plist",dst/"Info.plist")
