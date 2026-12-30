"""Build a separate local copy of the Surface Book EFI. Does not mount or install disks."""
import argparse, plistlib, shutil, sys, uuid
from pathlib import Path

MARKER = uuid.UUID("12345678-1234-4abc-90ab-cdef12345678")
FILES = ("Tools/SB1Factory.efi", "Drivers/SB1FactoryAuto.efi")

def prepare(src, dest, identity, esp, internal, restore):
    if dest.exists():
        raise ValueError("Output already exists. Choose a new empty location.")
    if dest.resolve().is_relative_to(src.resolve()):
        raise ValueError("Output cannot be inside EFI.")
    ref = plistlib.loads(identity.read_bytes())["PlatformInfo"]["Generic"]
    if ref.get("SystemProductName") != "MacBookAir8,1":
        raise ValueError("Expected a MacBookAir8,1 identity.")
    for k in ("MLB", "SystemSerialNumber"):
        if not isinstance(ref.get(k), str) or not ref[k].strip():
            raise ValueError("Missing " + k)
    if not uuid.UUID(ref["SystemUUID"]).int:
        raise ValueError("Empty system UUID")
    if not isinstance(ref.get("ROM"),bytes) or len(ref["ROM"])!=6 or not any(ref["ROM"]):
        raise ValueError("Expected six nonzero-as-a-group ROM bytes")
    if restore and not esp:
        raise ValueError("Restore requires a target ESP partition GUID")
    if esp and (not esp.int or esp == MARKER or esp == uuid.UUID(ref["SystemUUID"])):
        raise ValueError("Use the GPT partition GUID, not the system UUID or placeholder.")
    root = src/"OC"
    cfg = plistlib.loads((root/"config.plist").read_bytes())
    for k in ("MLB","ROM","SystemSerialNumber","SystemUUID"):
        cfg["PlatformInfo"]["Generic"][k] = ref[k]
    patched = {}
    for item in FILES:
        data = (root/item).read_bytes()
        if data.count(MARKER.bytes_le)!=1:
            raise ValueError("Expected unbound template in "+item)
        if esp:
            patched[item] = data.replace(MARKER.bytes_le, esp.bytes_le)
    if not esp:
        for entry in cfg["UEFI"]["Drivers"] + cfg["Misc"]["Tools"]:
            if entry["Path"] in ("SB1FactoryAuto.efi","SB1Factory.efi"):
                entry["Enabled"] = False
    target = dest/"EFI"/"OC"
    if internal:
        shutil.copytree(root,target)
    else:
        shutil.copytree(src,dest/"EFI")
    for item, data in patched.items():
        (target/item).write_bytes(data)
    (target/"config.plist").write_bytes(plistlib.dumps(cfg,sort_keys=False))
    (target/"FactoryMode.txt").write_bytes(b"SB1_FACTORY_V1=ON \r\n" if restore else b"SB1_FACTORY_V1=OFF\r\n")
    print("Built", target, "| Factory Mode", "available" if esp else "disabled",
          "| auto restore", "on" if restore else "off")

if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--identity",required=True,type=Path,help="Local OpenCore config.plist with your own identity")
    p.add_argument("--esp",type=uuid.UUID,help="Target EFI partition GUID (optional, required for Factory Mode)")
    p.add_argument("--restore-on-boot", action="store_true",help="Opt in to factory mode auto restore on this specific machine")
    p.add_argument("--internal",action="store_true",help="Only emit EFI/OC. Keep existing fallback bootloader.")
    p.add_argument("--output",required=True,type=Path,help="New local staging folder")
    args=p.parse_args()
    try:
        prepare(Path(__file__).resolve().parents[1]/"EFI",args.output,args.identity,args.esp,args.internal,args.restore_on_boot)
    except (ValueError,KeyError,OSError,plistlib.InvalidFileException) as error:
        sys.exit("Cannot prepare EFI: "+str(error))

