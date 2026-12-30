"""Validate all 6 incoming EC notifications and the mapping to HID usages."""
from pathlib import Path as P
import re,sys
s=(P(__file__).resolve().parent/'SB1TabletButtons.cpp').read_text()
desc=bytes(int(x,16) for x in re.findall('0x[0-9A-Fa-f]+',s.split('descriptor[] = {')[1].split('};')[0]))
assert desc == bytes.fromhex("05 0c 09 01 a1 01 15 00 25 01 75 01 95 03 09 e9 09 ea 09 30 81 02 75 05 95 01 81 03 c0")
ops={int(a,16):(b,int(c),int(d)) for a,b,c,d in re.findall(r'case (0x[0-9a-f]+): next ([|&])= ~?(\d); index=(\d);',s)}
assert len(ops)==6
for bit,adb in enumerate([0x48,0x49,0x7f]):
 for k in range(8):
  press,mask,i=ops[0x1100|adb]
  release,rmask,j=ops[0x1200|adb]
  assert (press,mask,i)==('|',1<<bit,2*bit) and (release,rmask,j)==('&',mask,2*bit+1)
  assert ((k|mask)&~rmask)==(k&~mask)
 if len(sys.argv)>1:
  aml=P(sys.argv[1]).read_bytes()
  for edge in (0x11,0x12):
   assert aml.count(b'RMKB'+bytes([0x0b,adb,edge]))==1
 print('EC key %02X -> usage 0C:%02X, bit %d down/up OK'%(adb,desc[15+bit*2],bit))
