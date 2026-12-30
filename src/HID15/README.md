# Surface Book 1 Test15 HID / 25B78
This archive covers the three rebuilt kext executables. All other files in the Test14 EFI, including Info.plist settings, are retained. Build.py adds declarations for existing virtual methods in a temporary MacKernelSDK overlay. It changes no Apple dispatch code, firmware, network drivers or boot arguments. Only tested offline against macOS 26.1 x86_64 Darwin 25.1.0. Revalidate before using with any other OS version.

Use python rebuild.py on Windows with absolute paths in ZIG (zig.exe), CLANG_INCLUDE (zig lib/include), LD64 (Darwin ld), and MACKERNELSDK (checkout of acidanthera/MacKernelSDK 3f750085caa17ec3a7880f11c11bf4f48cd6a164). Binaries are under Input, Big and HID. Reuse the EFI bundle layout and Info.plists. Big/Dependencies/VoodooInput contains headers for the original Surface sources, not the standalone VoodooInput compiled for the EFI.

The before/after TSVs show the OpenCore 1.0.8 prelink comparison. To repeat, place the Test14 and Test15 EFI trees in tests/test14/EFI and tests/test15/EFI, and an unmodified 25B78 BootKernelExtensions.kc and an OC TestKextInject build named unpatched.exe (test quirks disabled, out.bin enabled) under tests/occheck. Run tests/hidbig/prelink15.py. Neither OS image nor compiler included.

## Sources and original licenses
* https://github.com/acidanthera/VoodooInput/tree/8a8ac2bd7f0c3a153e2e5e20340ab31a00459660
* https://github.com/Xiashangning/BigSurface/tree/44cb070876d0b62eb7c9cccbfd49afdf0ec62a97 and its pinned submodules, including BigSurfaceHIDDriver a65bbc60a3b4277ce10f26b16c6e85fedb706120.
* https://github.com/acidanthera/Lilu/tree/1.7.2 and https://github.com/acidanthera/VirtualSMC/tree/1.3.8 headers.
* See the license files and individual source headers. For the unchanged AirportMarvell driver, use the separate SB1-AirportMarvell-Test14-Source.zip archive.
