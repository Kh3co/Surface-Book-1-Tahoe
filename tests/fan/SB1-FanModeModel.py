"""Offline instruction-level regression for SB1 EC 90.2226.256.
No device access. Model only the paths under test, never a whole-system emulator.
Run with Python 3.9+ from outputs/. Firmware stays under work/fan35/.
"""
from pathlib import Path
import hashlib

fw = (Path(__file__).resolve().parents[1]/"work/fan35/SurfaceEC_90.2226.256.bin").read_bytes()
def require(ok, label):
    if not ok: raise ValueError(label)
require(hashlib.sha256(fw).hexdigest()=="0579cf4a9704e0aeafa56d80765601f0dc2f92bcc5cd5bbaa99cb9288fb5b9e8","wrong firmware")
def word(data,i): return int.from_bytes(data[i:i+2],"big")
def offset(addr,bank): return addr-0x7fc+(bank*0x8000 if addr>=0x8000 else 0)
def entry(i):
    base=offset(word(fw,0x3f44),0)+3*i
    return word(fw,base), fw[base+2]
require(fw[0x1350:0x1354]==bytes.fromhex("41 0a 45 17"),"table size")
require([entry(i) for i in (2,3,4,22)]==[(0xa58,1),(0xa5f,2),(0xa59,2),(0x10e,2)],"fan table")
class Model:
    def __init__(self):
        self.x=bytearray(65536)
        self.x[0xa45]=23
        self.x[0xa46]=fw[0xefeb]
        self.x[0x10e:0x110]=(3500).to_bytes(2,"big")
        self.d=bytearray(256)
        self.seen=set()
        self.writes=[]
        self.queue=[]
        self.out=[]
    def step_path(self,start,bank=0,stop=None):
        d,x=self.d,self.x
        A,B=0xe0,0xf0
        pc=start
        stack=[]
        carry=0
        def dp(): return d[0x83]*256+d[0x82]
        def setw(w): d[0x83],d[0x82]=divmod(w&65535,256)
        def take():
            nonlocal pc
            val=fw[pc]
            pc+=1
            return val
        def branch(cond):
            nonlocal pc
            r=take()
            if cond: pc+=r if r<128 else r-256
        for _ in range(4000):
            if pc==stop: return
            self.seen.add(pc)
            at=pc
            op=take()
            if op in (2,0x12,0x22,0x73):
                if op==0x22:
                    if not stack: return
                    pc,bank=stack.pop()
                    continue
                addr=(dp()+d[A])&65535 if op==0x73 else take()*256+take()
                if op==0x12: stack.append((pc,bank))
                # Abstract the bank switch stubs and diagnostic formatting/event sinks.
                if addr in (0x3500,0x3512,0x3524,0x3536):
                    bank=(addr-0x3500)//18
                    addr=dp()
                if addr in (0x3e1e,0x3e42,0x3dfa,0x3e30):
                    pc,bank=stack.pop()
                else: pc=offset(addr,bank)
            elif op==0x90: setw(take()*256+take())
            elif op==0xa3: setw(dp()+1)
            elif op==0x93: d[A]=fw[offset((dp()+d[A])&65535,bank)]
            elif op==0xe0:
                p=dp()
                if p==0x1514: d[A]=self.queue.pop(0)
                elif p==0x1510: d[A]=x[p] | (2 if self.queue else 0)
                else: d[A]=x[p]
            elif op==0xf0:
                p=dp()
                x[p]=d[A]
                self.writes.append(p)
                if p==0x1511: self.out.append(d[A])
            elif op==0x74: d[A]=take()
            elif op==0x75:
                p=take()
                d[p]=take()
            elif 0x78<=op<=0x7f: d[op&7]=take()
            elif 0xe8<=op<=0xef: d[A]=d[op&7]
            elif 0xf8<=op<=0xff: d[op&7]=d[A]
            elif op==0xe4: d[A]=0
            elif op==0xe5: d[A]=d[take()]
            elif op==0xf5: d[take()]=d[A]
            elif 0x88<=op<=0x8f: d[take()]=d[op&7]
            elif 0xa8<=op<=0xaf: d[op&7]=d[take()]
            elif op==0x85:
                src=take()
                d[take()]=d[src]
            elif op==0xc4: d[A]=(d[A]>>4)|((d[A]&15)<<4)
            elif op==0x44: d[A]|=take()
            elif op==0x54: d[A]&=take()
            elif op==0x64: d[A]^=take()
            elif 0x48<=op<=0x4f: d[A]|=d[op&7]
            elif 8<=op<=15: d[op&7]=(d[op&7]+1)&255
            elif op in (4,0x14,5):
                p=take() if op==5 else A
                d[p]=(d[p]+(-1 if op==0x14 else 1))&255
            elif op in (0xc3,0xd3): carry=int(op==0xd3)
            elif op==0xa4:
                d[B],d[A]=divmod(d[B]*d[A],256)
                carry=0
            elif op in (0x24,0x25,0x34,0x35,0x94,0x95) or op>>4 in (2,3,9) and op&8:
                val=take() if op&15==4 else d[take()] if op&15==5 else d[op&7]
                res=d[A]+(val if op>>4==2 else val+carry if op>>4==3 else -val-carry)
                carry=int(res<0 or res>255)
                d[A]=res&255
            elif op in (0x40,0x50,0x60,0x70,0x80):
                branch({0x40:carry,0x50:not carry,0x60:d[A]==0,0x70:d[A]!=0,0x80:True}[op])
            elif op in (0xb4,0xb5) or 0xb8<=op<=0xbf:
                a=d[A] if op<0xb8 else d[op&7]
                b=d[take()] if op==0xb5 else take()
                carry=int(a<b)
                branch(a!=b)
            elif op in (0xc2,0xd2,0x20,0x30,0xa2):
                bit=take()
                require(bit>=128,'unexpected bit address')
                p,mask=bit&248,1<<(bit&7)
                if op==0xc2: d[p]&=255-mask
                elif op==0xd2: d[p]|=mask
                elif op==0xa2: carry=int(bool(d[p]&mask))
                else: branch(bool(d[p]&mask)==(op==0x20))
            else: raise RuntimeError(f"unimplemented {op:02x} at {at:x}")
        raise RuntimeError("step limit")
    def transaction(self,cmd,index=None,values=()):
        # Abstract PMC FIFO and timer. Only simulate the selected fan entries.
        require(cmd in (4,5,0x12,0x13,0x22,0x24),"outside test scope")
        self.out=[]
        self.writes=[]
        for i,v in enumerate([cmd] if index is None else [cmd,2,index]):
            self.x[0x1510]=8 if not i else 0
            self.queue=[v]+(list(values) if i==2 else [])
            self.step_path(0x8014)
            require(not self.queue and 0x7ff6 not in self.seen,"FIFO not drained / timeout")
        return bytes(self.out)
    def read(self,i):
        data=self.transaction(0x12,i)
        require(len(data)==entry(i)[1]+1 and data[0]==len(data)-1,"bad size")
        return int.from_bytes(data[1:],"big")
    def set_field(self,i,value):
        require(i in (2,4),"outside fan scope")
        size=entry(i)[1]
        self.transaction(0x13,i,bytes([size])+value.to_bytes(size,"big"))
    def tick(self):
        # Only run mode selection and target copy. Stop before PID computation.
        self.step_path(0x211db,3,0x211f4)
    def init_mode(self):
        self.step_path(0xa46,0,0xa4b)
        require(self.x[0x4e]==1,"startup mode")
    def snapshot(self):
        return self.x[0x4e],self.read(2),self.read(4),self.read(3),self.read(22)
def main():
    m=Model()
    m.init_mode()
    print("synthetic inputs | EC mode, fan mode, manual, target, feedback")
    m.set_field(4,4200)
    m.set_field(2,1)
    m.transaction(0x22)
    require(m.snapshot()==(1,0,0,0,3500),"customer guard")
    print("customer request",m.snapshot())
    m.transaction(4)
    require(m.x[0x4e]==0,"runtime switch")
    m.set_field(4,4200)
    m.set_field(2,1)
    m.tick()
    require(m.snapshot()==(0,1,4200,4200,3500),"manual mode")
    print("manufacturing",m.snapshot())
    m.transaction(5)
    m.x[0xa5f:0xa61]=bytes(2)
    m.tick()
    require(m.snapshot()==(1,1,4200,4200,3500),"manual target retained")
    print("customer again",m.snapshot())
    m.transaction(0x24)
    require(m.read(2)==1,"guarded restore")
    m.transaction(4)
    m.transaction(0x24)
    m.transaction(5)
    require(m.snapshot()[:2]==(1,0),"restore PID")
    print("PID restored",m.snapshot(),"before automatic controller update")
    require({0x78db,0x78f5,0x7a0b,0x7a23,0x7fd9,0x7fa3,0x21283,0x21239}.issubset(m.seen),"coverage")
    n=0
    for initial in (3800, 4400, 5100):
        for goal in (3500,3900,4200,4800,5300,6000,7400):
            t=Model()
            t.init_mode()
            for i in range(23):
                a,size=entry(i)
                require(t.read(i)==int.from_bytes(t.x[a:a+size],"big"),"readback table")
            t.x[0xa59:0xa5b]=initial.to_bytes(2,"big")
            t.set_field(4,goal)
            require(t.read(4)==initial,"customer changed manual value")
            t.transaction(4)
            t.set_field(4,goal)
            t.set_field(2,1)
            t.transaction(5)
            for _ in range(3):
                t.tick()
                require(t.read(3)==goal,"target copy")
            t.step_path(0x18ef7,2)
            require(t.read(2)==1,"specific state transition")
            t.transaction(4)
            t.transaction(0x24)
            t.transaction(5)
            require(t.read(2)==0,"automatic policy not restored")
            n+=1
    print(n, "synthetic cases passed. 23 table entries per case. No speed calibration.")
    print("PASS. Firmware instruction paths only. No physical feedback or OS simulated.")
if __name__=="__main__": main()



