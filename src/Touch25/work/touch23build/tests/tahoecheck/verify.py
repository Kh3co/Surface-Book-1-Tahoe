"""Read-only 26.1 kext ABI consistency checks. Requires unstripped x86_64 Mach-O.
All displayed indices are function slots, without the two Itanium ABI header words.
"""
import argparse,collections,difflib,pathlib,plistlib,re,struct,sys
P=pathlib.Path
BASE=P(__file__).resolve().parent.parent
def commands(b,pos=0):
    if b[pos:pos+4]!=b"\xcf\xfa\xed\xfe":
        raise ValueError("Expected thin x86_64 Mach-O at 0x%x"%pos)
    count=struct.unpack_from("<I",b,pos+16)[0]
    pos+=32
    for _ in range(count):
        cmd,size=struct.unpack_from("<II",b,pos)
        yield cmd,pos
        pos+=size
def symbols(b,o=0):
    for cmd,pos in commands(b,o):
        if cmd!=2: continue
        off,n,st,sz=struct.unpack_from("<IIII",b,pos+8)
        for i in range(n):
            no,t,sc,d,v=struct.unpack_from("<IBBHQ",b,off+16*i)
            if t&0xe0: continue
            name=b[st+no:b.index(b'\0',st+no,st+sz)].decode('utf-8','replace')
            yield i,name,t,v
def segments(b):
    for cmd,pos in commands(b):
        if cmd==0x19:
            name,va,vs,off,sz=struct.unpack_from("<16sQQQQ",b,pos+8)
            yield name.rstrip(b'\0'),va,off,sz
def offset(segs,va):
    for n,v,o,s in segs:
        if v<=va<v+s: return va-v+o
    raise ValueError("Address outside file: 0x%x"%va)
def ident(name):
    return str(len(name))+name
def normalized(name):
    """Ignore the receiver class only, retain cv qualifiers, method and parameter types."""
    m=re.match(r'^__ZN([KVR]*)(\d+)',name)
    if m:
        end=m.end()+int(m[2])
        owner=name[m.start(2):end]
        rest=name[end:]
        # S_ is the owner substitution in e.g. IOService::probe(EPS_Pi).
        # Don't touch embedded identifiers, notably getMCS_VHT and getCHANNELS_INFO.
        method=re.match(r'\d+',rest)
        if method:
            cut=method.end()+int(method[0])
            if rest[cut:cut+1]=='E':
                rest=rest[:cut+1]+re.sub(r'^([a-z]*[PR]K?)S_',r'\g<1>'+owner,rest[cut+1:])
        return '__ZN'+m[1]+'@'+rest
    return name
def meta_norm(name):
    name=normalized(name)
    if '9MetaClass' in name:
        name=name.replace('@9MetaClass','@')
    return name
def read_kc(path):
    b=path.read_bytes()
    segs=list(segments(b))
    base=next(va for name,va,off,sz in segs if name==b'__HIB')
    assert base==0xffffff8000100000, 'Expected Intel 26.1 KC pointer layout'
    own=collections.defaultdict(set); sym={};rev=collections.defaultdict(list)
    for cmd,pos in commands(b):
        if cmd!=0x80000035:continue
        o=struct.unpack_from('<Q',b,pos+16)[0]
        key=b[pos+32:b.index(b'\0',pos+32)].decode()
        for i,n,t,v in symbols(b,o):
            if v:
                own[n].add(key)
                sym[n]=v;rev[v].append(n)
    def table(cls,meta=False):
        v=sym['__ZTV'+('N'+ident(cls)+'9MetaClassE' if meta else ident(cls))]
        file=offset(segs,v)
        result=[]
        for j in range(1600):
            word=struct.unpack_from('<Q',b,file+16+8*j)[0]
            if not word:break
            a=word if (word>>48)==0xffff else base+(word&0xffffffff)
            result.append(rev.get(a,['?0x%x'%a]))
        return result
    return table,own
def read_driver(path):
    b=path.read_bytes(); segs=list(segments(b))
    syms=list(symbols(b))
    own={n:v for i,n,t,v in syms if v}
    rev=collections.defaultdict(list)
    for i,n,t,v in syms:
        if v: rev[v].append(n)
    names={i:n for i,n,t,v in syms}
    external={}
    for cmd,pos in commands(b):
        if cmd!=0xb: continue
        off,count=struct.unpack_from('<II',b,pos+64)
        for j in range(count):
            addr,desc=struct.unpack_from('<II',b,off+8*j)
            external[addr]=names[desc&0xffffff]
    def table(cls,meta=False,skip=0):
        name='__ZTV'+('N'+ident(cls)+'9MetaClassE' if meta else ident(cls))
        va=own[name]+skip*8;file=offset(segs,va)
        if skip:
            delta,rtti=struct.unpack_from('<qQ',b,file)
            if delta>=0 or rtti:
                raise ValueError(f'Expected virtual base adjustment at {cls}+{skip*8}')
        result=[]
        for i in range(1600):
            rel=va+16+8*i
            word=struct.unpack_from('<Q',b,file+16+8*i)[0]
            if rel in external:result.append([external[rel]])
            elif word>=0xffffffffffff0000:break # secondary table adjustment, not a method
            elif word:result.append(rev.get(word,['?0x%x'%word]))
            else: break
        if skip:
            tag=f'__ZThn{-delta}_'
            return [['__Z'+method[len(tag):] if method.startswith(tag) else method for method in methods] for methods in result]
        return result
    return table,{n for i,n,t,v in syms if t==1}
def sample(s):
    return s[0] if s else '---'

# Source declarations in include/HAL/MarvellHalService.hpp, ItlDriverInfo.hpp
# and ItlDriverController.hpp. These slots are private to this driver; unlike
# the controller and Skywalk entries, they have no equivalent in Apple's KC.
HAL_PURE={
    35:'attachEP11IOPCIDevice',36:'detachEP11IOPCIDevice',
    37:'enableEP18IONetworkInterface',38:'disableEP18IONetworkInterface',
    39:'get80211ControllerEv',41:'getDriverInfoEv',42:'getDriverControllerEv'
}
HAL_BASES=[
    ('ItlDriverInfo',['getFirmwareVersionEv','getBSSNoiseEv','is5GBandSupportEv',
        'getTxNSSEv','getFirmwareNameEv','supportedFeaturesEv','getFirmwareCountryCodeEv','getTxQueueSizeEv']),
    ('ItlDriverController',['clearScanningFlagsEv','setMulticastListEP17IOEthernetAddressi'])
]
def pure_method(cls,method):
    return '__ZN'+ident(cls)+str(method.index('E'))+method
def compare(args):
    src=args.driver
    plist=args.plist
    if src.is_dir():
        plist=plist or src/'Contents/Info.plist'
        src=src/'Contents/MacOS/AirportMarvell'
    if not plist and (src.parent.parent/'Info.plist').is_file():
        plist=src.parent.parent/'Info.plist'
    kc,own=read_kc(args.kc)
    driver,imports=read_driver(src)
    errors=0
    missing=imports-set(own)
    print(f"imports {len(imports)}, not present in KC {len(missing)}",sorted(missing)[:10])
    errors+=len(missing)
    if plist:
        dep=set(plistlib.loads(plist.read_bytes())['OSBundleLibraries'])|{'com.apple.kernel'}
        undeclared=[(k,sorted(own[k])) for k in imports if own[k] and not own[k]&dep]
        print("imports outside DIRECT dependencies (check OC log for zero-valued resolutions)",len(undeclared),sorted(undeclared)[:6])
    if args.linklog:
        log=args.linklog.read_text(encoding='utf-8',errors='replace').replace('\r','')
        # EDK's fixed-length debug buffer sometimes truncates a long name's
        # line mid-address and concatenates the next record without a newline.
        resolved=re.findall(r'OCAK: Symbol (\S+) was resolved for kext com\.xiufeng-dev\.AirportMarvell to ((?:0x)?[0-9A-Fa-f]+)[ \t]*(?=$|OCAK:)',log,re.M)
        unresolved=[n for n,a in resolved if not int(a,16)]
        print('OC resolutions',len(resolved),'zero resolution',unresolved)
        missing_log=imports-{n for n,a in resolved}
        if missing_log: print('imports absent from verbose OC log',len(missing_log),sorted(missing_log)[:8])
        failed=re.findall(r'^.*\[FAIL\].*AirportMarvell.*$',log,re.M)
        if failed: print('OC load failures',failed[:2])
        errors+=len(unresolved)+len(missing_log)+len(failed)
    pairs=[
      ('AirportMarvell','IO80211Controller',['AppleBCMWLANCore']),
      ('AirportMarvellSkywalkInterface','IO80211InfraProtocol',['AppleBCMWLANInfraProtocol','AppleBCMWLANSkywalkInterface']),
      ('AirportMarvellEthernetInterface','IOEthernetInterface',[]),
      ('IOPCIEDeviceWrapper','IOService',[]),
      ('AM8897PciInterrupt','OSObject',[]),
      ('AM8897Timeout','OSObject',[]),
      ('MarvellHalService','OSObject',[]),
      ('Marvell8897','MarvellHalService',[])]
    for child,parent,refs in pairs:
        for meta in (False,True):
            expected=kc('OSMetaClass') if meta else (driver(parent) if parent=='MarvellHalService' else kc(parent))
            actual=driver(child,meta)
            norm=meta_norm if meta else normalized
            alt=[kc('IOService',True)] if meta else [kc(r) for r in refs]
            mismatch=[];unknown=[];picked=[]
            for i,cands in enumerate(expected):
                if '___cxa_pure_virtual' in cands:
                    if not meta and child=='Marvell8897' and i in HAL_PURE:
                        cands=[pure_method(parent,HAL_PURE[i])]
                    for ref in alt:
                        if len(ref)>i and '___cxa_pure_virtual' not in ref[i] and not ref[i][0].startswith('?'):
                            cands=ref[i]
                            break
                picked.append(cands)
                got=actual[i] if i<len(actual) else []
                if '___cxa_pure_virtual' in cands or any(n.startswith('?') for n in cands):
                    unknown.append(i)
                elif not set(map(norm,cands))&set(map(norm,got)): mismatch.append(i)
            print(f"{child}{'::MetaClass' if meta else ''} expected={len(expected)} actual={len(actual)} mismatches={len(mismatch)} unverifiable={len(unknown)}")
            if unknown: print('  unchecked',unknown[:16])
            errors+=len(mismatch)+len(unknown)
            if mismatch:
                for i in mismatch[:args.limit]:print(' ',i,sample(picked[i]),'=>',sample(actual[i] if i<len(actual) else []))
                if child.startswith('AirportMarvell') and not meta:
                    ex=[norm(sample(g)) for g in picked]
                    got=[norm(sample(g)) for g in actual]
                    for op,a,b,c,d in difflib.SequenceMatcher(None,ex,got,autojunk=False).get_opcodes():
                        if op!='equal' and (a<len(ex) or child.endswith('SkywalkInterface')):
                            print(' ',op,'KC[%d:%d]'%(a,b),ex[a:b][:6], 'driver[%d:%d]'%(c,d),got[c:d][:6])
            if not meta and child.endswith('SkywalkInterface'):
                if any('setMITIGATE_INTERFERENCE' in n for ns in actual for n in ns):
                    print('  26.1 advisory: setMITIGATE_INTERFERENCE present in child, absent from 26.1 parent and BCM reference. Remove upstream declaration and override for this target.')
            if args.dump and not meta:
                with (args.dump/(child+'.tsv')).open('w',encoding='utf-8') as out:
                    print('slot\tKC_or_BCM_reference\tdriver',file=out)
                    for i,g in enumerate(actual):
                        print(i,sample(picked[i]) if i<len(picked) else '(child-only)',sample(g),sep='\t',file=out)
    # Marvell8897 implements two more interfaces via non-virtual thunks.
    skip=len(driver('Marvell8897'))+2
    for parent,methods in HAL_BASES:
        actual=driver('Marvell8897',skip=skip)
        expected=[pure_method('Marvell8897',m) for m in methods]
        mismatch=[i for i,n in enumerate(expected) if i>=len(actual) or n not in actual[i]]
        mismatch.extend(range(len(expected),len(actual)))
        print(f'Marvell8897::{parent} expected={len(expected)} actual={len(actual)} mismatches={len(mismatch)}')
        errors+=len(mismatch)
        skip+=len(actual)+2
    print('errors',errors,'(does not verify runtime behavior or object layout)')
    return 1 if errors else 0
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('driver',type=P,help='thin Mach-O or .kext directory')
    p.add_argument('--kc',type=P,default=BASE/'occheck/BootKernelExtensions.kc')
    p.add_argument('--plist',type=P)
    p.add_argument('--linklog',type=P,help='verbose TestKextInject log of this exact binary, including OCAK: Symbol lines')
    p.add_argument('--limit',type=int,default=2)
    p.add_argument('--dump',action='store_const',const=P(__file__).resolve().parent,help='write TSV files next to this checker')
    sys.exit(compare(p.parse_args()))

