# 初代 Surface Book · Test09 无线调试记录

## 实机采集

已安装 macOS 26.1，25B78，Darwin 25.1.0。i5-6300U 报告 2 个物理核心和 4 个逻辑处理器，均等于硬件上限。系统报告 HD 520、Metal 3、3000 × 2000，AppleIntelKBLGraphics 和 Framebuffer 已加载。视频硬件解码尚未单独验证。

Test08 的 PCI 设备 RP12/PXSX 包含 11AB:2B38。OpenCore 报告 AirportMarvell 注入返回 Invalid Parameter，系统未加载该 kext，也没有 Wi-Fi 端口。BlueToolFixup 2.7.2 已加载，HS06 活跃，未见 1286:204C。当前信息无法判断蓝牙是否还需要独立处理。另有一条 ACPIKeyboard 注入失败记录，本轮不改动已能使用的输入设备配置。

## 修改及离线检查

使用 [AirportMarvell 源码](https://github.com/Xiufeng-dev/AirportMarvell/tree/a92ad7d259a8a123db9833163929f775a948bcb2) 与 [itlwm 头文件](https://github.com/laobamac/itlwm/tree/83c423ec5e9791d4f0a5a42cc97e98133642230a) 重编译。根据此版系统的 IO80211Controller 和 Skywalk 虚表重新排列方法声明，补充 AppleACPIPlatform 6.1 依赖。在 OpenCore 中仅对 Darwin 25.1.0 启用。驱动包版本仍显示 1.1.0，Info.plist 的 AirportMarvellBuild 为 SB1-26.1-Test09。

- 采集到的 BootKernelExtensions.kc SHA-256 与离线测试输入一致，为 ed49736f0af2c1b994e09e655c3f51bc5af0f6ea33400eef5fa0c5ae9fffa867。
- 用同一个内核集合复现了 Test08 的虚表修补失败。Test09 预链接注入成功，979 个符号均解析到非零地址，18 张虚表检查通过。两处 Marvell8897 结构大小均为 248280 字节。原厂固件逐字节一致。
- 源码包解压后重新编译的驱动与本次写入文件完全一致。驱动 SHA-256 为 ebea5f811e0ada0ae9931b68742dde647976a0ad51ba68dc3ee1974c768a98fc。
- OpenCore 1.0.8 的 ocvalidate 通过。外接 EFI 中仅替换驱动二进制、Info.plist、两份驱动说明和 config.plist。全部 72 个文件回读校验通过。内置 EFI、安装器、USB 映射、蓝牙配置和其他 kext 未改动。
- SB1DIAG 上的 6 个原始采集文件已在本机核对副本。处理该卷的未正常卸载标记后再次核对文件，卷状态 Healthy / OK。已更新 SB1.command，Recovery 目录有 Test07 压缩包。

## 实机复测

保存工作，保持底座连接。从 USB 的 OpenCore 选择内置 macOS。先测试 Wi-Fi 开关和扫描，有条件时用 WPA2-Personal/AES 网络验证连接。再单独测试蓝牙开关、能否发现附近已进入配对模式的设备。离线预链接通过不能证明系统可启动、可联网或可配对。

无论无线是否正常，在终端运行以下命令。完成后弹出外接盘的全部宗卷，带回 Windows。启动中崩溃则拍下首屏错误，保留 U 盘日志，使用 Test07 回退包恢复外接 EFI。

    /bin/bash /Volumes/SB1DIAG/SB1.command

## 后续排查

两份已有的 panic 都是 page fault，RAX=0、CR2=0x48。按 25B78 内核地址和调用点推算，两次故障均落在 IOHIDDevice::didTerminate + 0x1e。需要新脚本提取的回溯才能进一步锁定触发设备，暂不能判断关机崩溃和分离冻结是否同源。请勿为采集而强行分离底座。
