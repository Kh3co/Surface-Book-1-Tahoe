# 上游与来源

本仓库按设备整理多个项目。各组件保留原作者的许可与声明，没有为全部内容指定统一许可证。对照源码和笔记请查看 [v1.0.0 对应目录](https://github.com/Kh3co/Surface-Book-1-Tahoe/tree/v1.0.0)。

- 引导与资源采用 [OpenCorePkg 1.0.8](https://github.com/acidanthera/OpenCorePkg/releases/tag/1.0.8)、[OcBinaryData](https://github.com/acidanthera/OcBinaryData) 和 [chris1111 的 My-Simple-OC-Themes](https://github.com/chris1111/My-Simple-OC-Themes)。本机主题组合了 Minimal 与 Flavours-OSX26，并调整了 Windows、工具和辅助启动项的图标。
- 相关内核扩展包括 [Acidanthera](https://github.com/acidanthera) 的 Lilu、VirtualSMC、AppleALC、WhateverGreen、RestrictEvents、CPU 同步、存储与蓝牙组件，以及 [SimpleHDA 1.0.3](https://github.com/laobamac/SimpleHDA/releases/tag/v1.0.3)、[USBToolBox](https://github.com/USBToolBox/kext) 等。具体启用状态以生成的 config.plist 为准。
- 无线基于 [Xiufeng-dev/AirportMarvell](https://github.com/Xiufeng-dev/AirportMarvell/releases/tag/V1.1.0) 与 [OpenIntelWireless/itlwm](https://github.com/OpenIntelWireless/itlwm)。参见 [Test44 源码](https://github.com/Kh3co/Surface-Book-1-Tahoe/tree/v1.0.0/src/AirportMarvell) 和随 EFI 分发的 `EFI/OC/Docs/AirportMarvell`。Marvell 固件须遵守其中的独立授权和声明，仅供 Marvell 芯片产品使用。
- HID 基于 [BigSurface](https://github.com/Xiashangning/BigSurface) 和 [VoodooInput](https://github.com/acidanthera/VoodooInput)。提交版本与依赖见 [HID15 记录](https://github.com/Kh3co/Surface-Book-1-Tahoe/tree/v1.0.0/src/HID15)。触控保留 IPTSDaemon 1.4 源码和许可，运行时还包括 [fmt](https://github.com/fmtlib/fmt) 与 [inih](https://github.com/benhoyt/inih)。
