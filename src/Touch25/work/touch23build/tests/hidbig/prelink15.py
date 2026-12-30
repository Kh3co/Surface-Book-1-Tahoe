"""Read-only EFI comparison for the Surface Book 1 HID drivers on 25B78.

Run python work/hidbig/prelink15.py [path/to/candidate/EFI] [--oc ...exe]
Recreates the Test14 failure and checks Test15 if staged. No driver is loaded.
The supplied OC test executable must generate out.bin. Local reports stay
under work/hidbig in before/ and after/. No actual EFI volume is used.
"""
import argparse
import collections
import csv
import hashlib
import pathlib
import plistlib
import re
import subprocess
import sys
import tempfile

P = pathlib.Path
HERE = P(__file__).resolve().parent
WORK = HERE.parent
sys.path.insert(0, str(WORK / "tahoecheck"))
import verify as abi

KERNEL = WORK / "occheck/BootKernelExtensions.kc"
OC = WORK / "occheck/unpatched.exe"

# Nearest OS-level ancestor. Intermediate classes from the same kext
# implement local overrides which must survive linking unchanged.
PARENTS = {
    "IOHIDDevice": {
        "SurfaceButtonDevice", "SurfaceHIDDevice", "VoodooI2CHIDDevice",
        "SurfaceTouchScreenDevice", "VoodooInputActuatorDevice", "VoodooInputSimulatorDevice",
    },
    "IOHIDEventService": {
        "SurfaceTypeCoverHIDEventDriver", "SurfaceTouchscreenHIDEventDriver",
        "VoodooI2CMultitouchHIDEventDriver", "VoodooI2CPrecisionTouchpadHIDEventDriver",
    },
    "IOHIPointing": {"TrackpointDevice"},
    "IOUserClient": {"IntelPreciseTouchStylusUserClient"},
    "IOSMBusController": {"SurfaceSMBusController"},
    "IOService": {
        "VoodooGPIO", "VoodooGPIOCannonLakeLP", "VoodooGPIOIceLakeLP", "VoodooGPIOSunrisePointLP",
        "VoodooI2CDeviceNub", "VoodooI2CController", "VoodooUARTController",
        "VoodooI2CControllerNub", "VoodooI2CPCIController", "VoodooI2CControllerDriver",
        "VoodooI2CPCILakeController", "VoodooInput", "SurfaceHIDNub", "SurfaceBatteryNub",
        "SurfaceButtonDriver", "SurfaceBatteryDriver", "SurfaceSerialHubClient",
        "SurfaceSerialHubDriver", "SurfaceManagementEngineClient", "SurfaceManagementEngineDriver",
        "SurfaceAmbientLightSensorDriver", "SurfaceHIDDriver", "VoodooI2CNativeEngine",
        "VoodooI2CMultitouchEngine", "VoodooI2CMultitouchInterface", "IntelPreciseTouchStylusDriver",
    },
}
ANCESTOR = {cls: parent for parent, members in PARENTS.items() for cls in members}
SLOTS = {
    95: "serializeProperties", 128: "willTerminate", 129: "didTerminate",
    133: "configureReport", 134: "updateReport", 230: "message",
}
BASELINE = {
    "VoodooInput": {129: 2, 133: 2, 134: 2},
    "BigSurface": {95: 10, 128: 10, 129: 10, 133: 10, 134: 10},
    "BigSurfaceHIDDriver": {128: 3, 129: 10, 133: 10, 134: 10, 230: 6},
}


def check(test, hint):
    if not test:
        raise RuntimeError(hint)


def packages(root):
    oc = root / "OC"
    config = oc / "config.plist"
    names = {"Lilu", "VirtualSMC", "VoodooGPIO", "VoodooSerial",
             "VoodooInput", "BigSurface", "BigSurfaceHIDDriver"}
    plugins = "BigSurface.kext/Contents/PlugIns/"
    if config.exists():
        entries = plistlib.loads(config.read_bytes())["Kernel"]["Add"]
        paths = [row["BundlePath"] for row in entries if row["Enabled"] and
                 P(row["BundlePath"]).stem in names]
    else:
        paths = ["Lilu.kext", "VirtualSMC.kext", plugins + "VoodooGPIO.kext",
                 plugins + "VoodooSerial.kext", "VoodooInput.kext",
                 "BigSurface.kext", plugins + "BigSurfaceHIDDriver.kext"]
    check(len(paths) == len(names) and {P(s).stem for s in paths} == names,
          f"Expected exactly seven active packages, got {paths}")
    for path in paths:
        bundle = oc / "Kexts" / path / "Contents"
        plist = bundle / "Info.plist"
        info = plistlib.loads(plist.read_bytes())
        yield bundle / "MacOS" / info["CFBundleExecutable"], plist


def compare(efi, oc_test, label):
    d = HERE / label
    d.mkdir(exist_ok=True)
    args = [oc_test, KERNEL]
    drivers = {}
    for binary, plist in packages(efi):
        args.extend([binary, plist])
        if binary.name not in ["Lilu", "VirtualSMC"]:
            drivers[binary.name] = binary
    # Fresh directory prevents a failed link from reusing an old KC.
    with tempfile.TemporaryDirectory(dir=d) as tmp:
        result = subprocess.run(args, cwd=tmp, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        log = result.stdout.decode("utf-8", "replace").replace("\r", "")
        (d / "oc.log").write_bytes(log.encode())
        check(result.returncode == 0 and "[FAIL]" not in log and
              "Prelink inject complete success" in log and log.count("injected - Success") >= 7,
              f"Prelink failed. See {d / 'oc.log'}")
        linked, _ = abi.read_kc(P(tmp) / "out.bin")
    issues = collections.defaultdict(collections.Counter)
    inspected = set()
    records = []
    retained = 0
    for driver, file in drivers.items():
        raw_table, imported = abi.read_driver(file)
        for _, symbol, _, value in abi.symbols(file.read_bytes()):
            m = re.fullmatch(r"__ZTV[0-9]+(.+)", symbol)
            if not m or not value:
                continue
            name = m[1]
            raw = raw_table(name)
            if len(raw) <= 129:
                continue
            check(name in ANCESTOR and name not in inspected, f"Unknown or duplicate service {name}")
            inspected.add(name)
            parent = ANCESTOR[name]
            base = linked(parent)
            got = linked(name)
            check(len(got) == len(raw) and len(got) >= len(base),
                  f"Bad slot counts {name} raw={len(raw)} linked={len(got)} {parent}={len(base)}")
            for i, (expected, actual, original) in enumerate(zip(base, got, raw)):
                local = not imported.intersection(original)
                should = original if local else expected
                status = "match"
                if not set(should).intersection(actual):
                    # Old SDK's unused reserved dispatch entry is not a
                    # cross-class redirection. Track separately, never hide it.
                    if (i == 12 and set(original).intersection(actual) and
                            "_RESERVEDOSMetaClassBase3" in actual[0]):
                        status = "legacy-reserved"
                        retained += 1
                    else:
                        status = "mismatch"
                        issues[driver][i] += 1
                if i in SLOTS or status != "match":
                    records.append((driver, name, parent, i, SLOTS.get(i, "-"), status,
                                    original[0], should[0], actual[0]))
    check(inspected == ANCESTOR.keys(), f"Missing services {ANCESTOR.keys()-inspected}")
    with (d / "slots.tsv").open("w", encoding="utf-8", newline="") as stream:
        report = csv.writer(stream, delimiter="\t")
        report.writerow(["kext", "class", "OS_base", "slot", "function", "state",
                         "unlinked", "expected", "linked"])
        report.writerows(records)
    total = sum(sum(b.values()) for b in issues.values())
    print(f"{label}: 7 dependencies linked, {len(inspected)} service classes, "
          f"{total} mismatches, {retained} inherited SDK reserved entries at slot 12")
    for k, counters in issues.items():
        print(k, ", ".join(f"{n} {SLOTS.get(n, 'other')} x{count}" for n, count in sorted(counters.items())))
    print(f"  {d/'slots.tsv'}")
    return dict(issues)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("candidate", type=P, nargs="?")
    parser.add_argument("--oc", type=P, default=OC, help="OC test linker used for candidate only")
    args = parser.parse_args()
    check(hashlib.sha256(KERNEL.read_bytes()).hexdigest() ==
          "ed49736f0af2c1b994e09e655c3f51bc5af0f6ea33400eef5fa0c5ae9fffa867", "Not the expected 25B78 KC")
    before = compare(WORK / "test14/EFI", OC, "before")
    check(before == BASELINE, f"Test14 baseline changed {before}")
    path = args.candidate or WORK / "test15/EFI"
    if args.candidate is None and not path.is_dir():
        print("Test14 reproduced. Test15 not staged yet; no after verdict.")
        return
    after = compare(path.resolve(), args.oc.resolve(), "after")
    check(not after, "Candidate retains cross-class dispatch problems")
    print("PASS candidate cleared all known cross-class mismatches. Offline check only.")


if __name__ == "__main__":
    main()
