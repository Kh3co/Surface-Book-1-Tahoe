"""Offline Surface Book 1 fan evidence checks. No hardware access. Python 3.9+."""
import csv
import hashlib
from pathlib import Path

work = Path(__file__).resolve().parents[1] / "work"
def check(test, label):
    if not test:
        raise ValueError(label)
def verified(name, sha):
    data = (work / "fan35" / name).read_bytes()
    check(hashlib.sha256(data).hexdigest() == sha, name)
    return data
verified("SurfaceIntegrationDriver.sys", "5779841b7ab058af49f63b0e7360ed1ffa1a9184dcaf4f20c43e9ff370b3908d")
ec = verified("SurfaceEC_90.2226.256.bin", "0579cf4a9704e0aeafa56d80765601f0dc2f92bcc5cd5bbaa99cb9288fb5b9e8")
def at(pos, sig):
    data = bytes.fromhex(sig) if isinstance(sig,str) else sig
    check(ec[pos:pos+len(data)] == data, hex(pos))
def code(addr, bank=0):
    return addr - 0x7fc + (bank * 0x8000 if addr >= 0x8000 else 0)
def entry(table, index):
    p = code(table) + 2 * index
    return code(int.from_bytes(ec[p:p+2], "big"))
at(0x8029, "e5 3a c4 54 0f 25 e0 24 78 f5 82 e4 34 46")
at(entry(0x4678, 2), "90 80 36 02 35 00")
at(code(0x8036), "e5 3a 54 0f 25 e0 24 d8 f5 82 e4 34 46")
at(code(0x88d0), "90 00 4e e0 ff 22")
at(0x3f7d,b"Entering: MANUFACTURING_MODE")
at(0x3f9c,b"Entering: CUSTOMER_MODE")
at(0x8104,"7a 47 79 79 12 3e 1e e4 90 00 4e f0")
at(0x811d,"7a 47 79 98 12 3e 1e 90 00 4e 74 01 f0")
for cmd, action in [(0x22,"7f 02 12 3f 9e"),(0x23,"7f 03 12 3f 9e"),(0x24,"12 3f 98")]:
    t = entry(0x46d8, cmd & 15)
    at(t,"90")
    at(t+3,"02 35 00")
    p = code(int.from_bytes(ec[t+1:t+3],"big"))
    at(p,"12 88 d0 ef 70")
    check(ec[p+5] == len(bytes.fromhex(action)), "conditional skip")
    at(p+6,action+" 90 00 90 74 08 f0 22")
    print(f"EC {cmd:#04x} handler {p:#07x} skips action if runtime mode != 0")
at(code(0x3f98),"90 9a 35 02 35 36 90 9a 4f 02 35 36")
at(code(0x9a35,3),"90 0a 46 e0 ff 02 9a 4f")
at(code(0x9a4f,3),"90 0a 58 ef f0 22")
at(0xe3f8,b"PID\0MANUAL\0FULL ON\0OFF\0")
at(0x2103a,"90 09 0b e0 24 fe 60 25 14 60 41 24 fe 70 03 02 98 e3")
at(code(0x98e3,3),"90 09 0c e0 90 0b 41 f0 70 0b 90 09 0d e0 ff 33 95 e0 02 9a 4f 90 0b 41 e0 b4 01")
at(0x2111b,"12 9b 24 22")
at(code(0x9b24,3),"90 0a 59 ee f0 a3 ef f0 22")
at(0x211c6,"90 18 1f e0 ff 90 18 1e e0 fd 12 1c e4 90 01 0e ee f0 a3 ef f0")
at(0x213f0,"90 01 0e e0")
at(0x21412,"90 0a 5f e0")
at(0xe423,b"Current Fan RPM\0target Fan RPM\0")
for table in (0xefeb, 0xf024):
    at(table,"00 00 00 00 00 00 00 00 b7 23 28 1c e8 0d ac")
def rpm(ticks):
    # 0x14e8, reconstructed for the range covered by the capture
    if not 0 < ticks <= 0x3fff:
        return 0
    if ticks < 128:
        return 9999
    q, r = divmod(0x20e, ticks)
    for digit in (6, 14, 0):
        part, r = divmod((16*r + digit) & 65535, ticks)
        q = q*16 + part
    return q
with (work/"fan34"/"SB1-CFSP.csv").open(encoding="utf-8-sig") as f:
    pairs = [(int(row["CFSP_big_endian_est_rpm"]),int(row["inferred_ticks"])) for row in csv.DictReader(f) if int(row["CFSP_big_endian_est_rpm"])]
matches = sum(rpm(n)==v for v,n in pairs)
print(f"Test34: {matches}/{len(pairs)} nonzero RPM consistent with inferred counts, range {min(pairs)[0]}..{max(pairs)[0]}. Not independent calibration.")
check(matches==len(pairs) and matches>0,"Test34 comparison")
