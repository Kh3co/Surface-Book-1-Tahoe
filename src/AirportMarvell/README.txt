SB1 Test44 - Wi-Fi beacon reporting for macOS 26.1 (25B78)
This version extends Test14. See original licensing and build steps below.
One gated workloop timer reports fresh per-association GET_LOG beacon deltas
to the WCL LQM handler. No synthetic 802.11 frames or timestamps are used.
For the standalone test use c++ -std=c++14 -I AirportMarvell/WCL tests/beacon44.cpp.
The patch below in the archive is relative to the Test14 source.
 
SB1 Test14 | 2026-12-28 | experimental x86_64 build for Darwin 25.1.0 (25B78)
AirportMarvell 1.1.0 source, with local changes for the Surface Book 1
https://github.com/Xiufeng-dev/AirportMarvell/tree/a92ad7d259a8a123db9833163929f775a948bcb2
https://github.com/laobamac/itlwm/tree/83c423ec5e9791d4f0a5a42cc97e98133642230a
https://github.com/acidanthera/MacKernelSDK/tree/3f750085caa17ec3a7880f11c11bf4f48cd6a164

Test14 aims to reduce the time needed to reconnect after a Wi-Fi toggle.
The driver answers scan requests from cached results within a limited time
window and reduces the wait after the initial scan at startup. While connected,
it can refresh the scan results on demand when the radio is idle.

Test14 retains the Test13 WCL event handling and private address support.
Bluetooth, firmware and OpenCore settings are unchanged from Test13.
See changes-from-Test13.diff for this revision. 
Build tests/fixture14.cpp, tests/events14.cpp and tests/idle14.cpp individually
with -DVER=14 -std=gnu++14 -I AirportMarvell/WCL.
The firmware license applies separately.
See THIRD_PARTY_NOTICES.md for third-party notices.

The 25B78 offline prelink checks passed. Test14 has not been tested on hardware.
Keep the kernel range at 25.1.0 until other ABIs have been checked.
Corresponding source archive: SB1-AirportMarvell-Test14-Source.zip
Executable SHA-256 f74f1512e5dfff2fe5c28cea2b05e05adfa362da5d6caf0c12cb08191f76a5fd

Rebuilding this standalone kext

This is the prepared tree including the patched headers. Use the root Build.py
and Info.plist for the SB1 test target. The upstream project file is included
for the compilation unit list. It is not the standalone build entry point.

1. Place the pinned MacKernelSDK checkout listed above in MacKernelSDK/
   beside Build.py, including Headers and Library/x86_64/libkmod.a.
2. Supply Python 3.10+, Zig 0.14.1 with its bundled Clang and the cctools
   ld64-609 linker with kext support. Set ZIG to the zig executable,
   CLANG_INCLUDE to its absolute lib/include directory and LD64 to the
   absolute path of ld64. The local test used a Windows x64 build host.
3. Run python Build.py. The output is AirportMarvell.kext. The firmware
   generator checks size and SHA-256 before embedding the unmodified bytes.
4. Restrict the OpenCore Kernel/Add entry to MinKernel = MaxKernel = 25.1.0.
   Test injection and keep a known bootable fallback before hardware tests.
No Apple kernel collection, SDK, personal hardware identities or logs are included.
