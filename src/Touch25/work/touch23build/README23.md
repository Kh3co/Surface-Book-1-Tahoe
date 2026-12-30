# SB1 Tahoe 26.1 25B78 HID build

Run from the workspace root. All outputs are written below work/touch23build. No device, SSH session, or mounted USB volume is accessed.

- `py -B work/touch23build/rebuild23.py --baseline` checks the saved Test19 binary against Test21 and the verified Test19 table.
- `py -B work/touch23build/rebuild23.py` recompiles the editable Big sources, tests DTX report framing, and checks the result with the other six HID dependencies from work/test21/EFI in their configured order.
- `py -B work/touch23build/rebuild23.py --check-only` skips compilation and transport tests. It checks the existing build output.

The editable source root is Big/Dependencies/BigSurfaceHIDDriver/BigSurfaceHIDDriver. Keep the four inherited IOHIDDevice declarations in the generated SDK overlay. If you add a new .cpp compilation unit, review the compilation-unit count in HID/Build.py. Update the checked list in tests/hidbig/prelink15.py before introducing new IOService classes.

The output to stage is HID/BigSurfaceHIDDriver.kext/Contents/MacOS/BigSurfaceHIDDriver. The script checks that Info.plist matches Test21. Build output goes to build23.log and transport23.log. The offline linker report and class comparison are in verified23/oc.log and verified23/slots.tsv. Baseline logs are under baseline/, baseline-build.log and transport-baseline.log. Only consume artifacts from a run that exits successfully. Old output can remain after a failed build.

The wrappers use the sibling work/occheck Zig, Darwin ld64, OpenCore linker and 25B78 BootKernelExtensions.kc, work/build14/MacKernelSDK, work/test21/EFI and work/dtxhid/verified19/slots.tsv. Test19-HID.md and README.md describe the original source lineage. The expected baseline UUID is CDD64DE7-FF3D-30D6-8476-82F048B06F19. This validates linkage and DTX packet layout only. Gestures, screen-off filtering and actual detach must be tested on hardware.
