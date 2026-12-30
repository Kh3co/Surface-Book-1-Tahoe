"""Read-only import check for the Surface Book HID kext on Tahoe 25B78.

    py -B work/touch23build/importcheck.py
    py -B work/touch23build/importcheck.py work/test23

Checks symbol availability, not actual linker output. Also run rebuild23.py
--check-only to verify OpenCore's replacement of inherited virtual slots.
"""
import argparse
import hashlib
import plistlib
import struct
import sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
WORK = HERE.parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE / "tests/hidbig"))
import prelink15 as oc  # Existing local Mach-O readers and supported class list.

abi = oc.abi
NAME = "BigSurfaceHIDDriver"
PLUGIN = Path("OC/Kexts/BigSurface.kext/Contents/PlugIns") / (NAME + ".kext")
KC_HASH = "ed49736f0af2c1b994e09e655c3f51bc5af0f6ea33400eef5fa0c5ae9fffa867"


def paths(target, efi):
    target = target.resolve(strict=True)
    if (target / "EFI/OC/config.plist").is_file():
        target /= "EFI"
    if (target / "OC/config.plist").is_file():
        target /= PLUGIN
    if target.is_dir():
        target = target / "Contents/MacOS" / NAME
    if efi is None:
        efi = next((p for p in target.parents if (p / "OC/config.plist").is_file()),
                   WORK / "test21/EFI")
    return target, efi.resolve(strict=True)


def thin(path):
    """Some boot dependencies have a universal binary."""
    data = path.read_bytes()
    if data[:4] != bytes.fromhex("cafebabe"):
        return data
    for i in range(struct.unpack_from(">I", data, 4)[0]):
        cpu, _, start, size, _ = struct.unpack_from(">IIIII", data, 8 + 20 * i)
        if cpu == 0x01000007:  # CPU_TYPE_X86_64
            return data[start:start + size]
    raise ValueError(f"No x86_64 slice in {path}")


def references(data, names):
    """Collect every external relocation, including data pointers in the GOT."""
    refs = defaultdict(list)
    for cmd, pos in abi.commands(data):
        if cmd != 0xB:  # LC_DYSYMTAB
            continue
        start, count = struct.unpack_from("<II", data, pos + 64)
        for i in range(count):
            addr, desc = struct.unpack_from("<II", data, start + 8 * i)
            refs[names[desc & 0xffffff]].append(addr)
    if not refs:
        raise ValueError("No external relocations found in HID binary")
    return refs


def reserved_slots(symbols, kernel):
    """Allow legacy placeholders only at their exact inherited vtable addresses.

    A reference from code or the GOT must still fail, even for a placeholder.
    """
    tables = {name: addr for _, name, _, addr in symbols if name.startswith("__ZTV")}
    allowed = defaultdict(set)
    for parent, first, numbers in (("IOHIDDevice", 303, range(16, 18)),
                                   ("IOHIDEventService", 310, range(22, 29))):
        base = kernel(parent)
        for slot, number in enumerate(numbers, first):
            method = f"_RESERVED{parent}{number}"
            symbol = "__ZN" + abi.ident(parent) + abi.ident(method) + "Ev"
            if not base[slot][0].startswith("__ZN" + abi.ident(parent)):
                raise ValueError(f"Unknown kernel entry {parent}[{slot}]")
            for child in oc.PARENTS[parent]:
                address = tables.get("__ZTV" + abi.ident(child))
                if address:
                    allowed[symbol].add(address + 16 + 8 * slot)
    return allowed


def check(target, efi, kc):
    data = target.read_bytes()
    info = plistlib.loads((target.parent.parent / "Info.plist").read_bytes())
    if info["CFBundleExecutable"] != NAME or data[:8] != bytes.fromhex("cffaedfe07000001"):
        raise ValueError("Expected a thin x86_64 BigSurfaceHIDDriver bundle")
    if hashlib.sha256(kc.read_bytes()).hexdigest() != KC_HASH:
        raise ValueError("Expected the 25B78 BootKernelExtensions.kc")
    print("HID", target)
    print("SHA256", hashlib.sha256(data).hexdigest())
    print("Dependencies", efi)
    kernel, owners = abi.read_kc(kc)
    for binary, plist in oc.packages(efi):
        if binary.name == NAME:
            break  # Only dependencies loaded before this plugin are available.
        owner = plistlib.loads(plist.read_bytes())["CFBundleIdentifier"]
        for _, name, kind, value in abi.symbols(thin(binary)):
            if value and kind & 1:
                owners[name].add(owner)
    else:
        raise ValueError("HID plugin missing from enabled packages")

    symbols = list(abi.symbols(data))
    imports = {n for _, n, kind, _ in symbols if kind == 1}
    if not imports:
        raise ValueError("No external imports found in HID binary")
    refs = references(data, {i: n for i, n, _, _ in symbols})
    allowed = reserved_slots(symbols, kernel)
    direct = set(info["OSBundleLibraries"]) | {"com.apple.kernel"}
    failures = skipped = 0
    for name in sorted(imports):
        if owners[name] & direct:
            continue
        if not owners[name] and refs[name] and set(refs[name]) <= allowed[name]:
            skipped += 1
            continue
        reason = "missing" if not owners[name] else "undeclared " + ",".join(sorted(owners[name]))
        print(f"FAIL {reason}: {name} at", ", ".join(map(hex, refs[name])) or "unknown")
        failures += 1
    print("FAIL" if failures else "PASS", f"{len(imports)} imports, "
          f"{skipped} inherited vtable placeholders, {failures} unresolved or undeclared")
    return int(bool(failures))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", nargs="?", type=Path, default=HERE / "HID" / (NAME + ".kext"),
                        help="Test directory, EFI, .kext bundle or its Mach-O binary")
    parser.add_argument("--efi", type=Path, help="Override dependency EFI (default nearby EFI or Test21)")
    parser.add_argument("--kc", type=Path, default=WORK / "occheck/BootKernelExtensions.kc")
    args = parser.parse_args()
    try:
        return check(*paths(args.target, args.efi), args.kc)
    except (OSError, ValueError, KeyError, IndexError, struct.error, RuntimeError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    sys.exit(main())
