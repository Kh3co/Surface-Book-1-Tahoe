# 初代 Surface Book 内置音频实测

**当前采用 Test17**。使用者确认左右扬声器有声音，内置麦克风对正常说话有明显响应。耳机孔保留输出路由，未插线验证。暂无需安装其他组件。

实机为 i5-6300U 核显版，系统是 macOS 26.1（25B78），通过外置 U 盘 OpenCore 1.0.8 启动。所有时间按设备本地时间记录。

## 修复前

Test15 中，Windows 记录的编解码器是 Realtek ALC298。macOS 能看到 Intel 8086:9D70 控制器 HDEF，位置为 00:1f.3。Lilu 1.7.2 和 AppleALC 1.9.8 已加载，`alc-layout-id` 为 3，没有 AppleHDA，`system_profiler SPAudioDataType` 列表为空。[AppleALC 的 Tahoe 说明](https://github.com/acidanthera/AppleALC#readme)提到需要恢复 AppleHDA。

## Test16

- 在 AppleALC 后新增 [SimpleHDA 1.0.3 正式版](https://github.com/laobamac/SimpleHDA/releases/tag/v1.0.3)。按[该版本协作模式](https://github.com/laobamac/SimpleHDA/blob/v1.0.3/README.md)使用外置 AppleALC。保留原有启动参数、HID 修复、无线、蓝牙及 USB 端口映射。没有安装可选 HAL 包，没有修改系统卷、内置 EFI 或安全设置。
- 下载的 RELEASE 压缩包 SHA-256 为 `b7876d9dc18da056d9dd9467fc4a2efc6bc8b64daeccf6a023770096c0a8dc3e`，与发布记录一致。OpenCore 校验通过，写入时原配置核对 72 个文件，新版核对 74 个文件。
- 2026-12-29 00:25:46 启动。实机读取到 0x10EC0298，SimpleHDA 的 UUID 为 `FA31D4A5-A753-3B18-95A2-98D5C5243799`。模式为 native，提供方为 as.vit9696.AppleALC，状态为 audio-engine-published，输入和输出各有一个引擎。
- 系统报告默认输出为内置扬声器，输入为线路输入，两者都是双声道 44.1 kHz。两轮左右测试音均正常返回，播放期间输出引擎进入运行状态，使用者实听左右都有声音。打开输入面板时输入引擎也在工作，但只有线路输入选项，使用者确认对着屏幕说话电平不动。

## Test17

只修改 `PciRoot(0x0)/Pci(0x1F,0x3)` 的 `layout-id`，从 3 改为十进制 69（小端字节 `45 00 00 00`）。校验了 AppleALC 的[原始布局](https://github.com/acidanthera/AppleALC/blob/1.9.8/Resources/ALC298/PlatformsM.xml)和[布局 69](https://github.com/acidanthera/AppleALC/blob/1.9.8/Resources/ALC298/Platforms69.xml)，扬声器、耳机输出路由相同，后者把 0x12 内置麦克风排在第一条输入路径。原始引脚配置指令集合相同。OpenCore 校验通过，外置启动盘回读 74/74 文件一致。

2026-12-29 00:30:07 启动后，SSH 读回 `SimpleHDALayoutID=69`，系统默认输入为内置麦克风，默认及系统输出为内置扬声器。两者均为双声道 44.1 kHz。打开输入面板后，输入引擎显示运行中且有一个活动客户端。两次重启各产生一份关机延迟采样，未出现新内核崩溃，历史 panic 计数保持 7 份。

使用者确认切换到 Test17 后，扬声器仍能播放。随后用音乐实听，确认音量正常，保留现有输出增益。未验证耳机孔插拔、耳麦和睡眠唤醒后的声音。

麦克风初始输入音量为 50%，输入电平变化很小。在系统中单独调至 80% 后，驱动两路输入音量值从 64/127 升至 102/127。使用者确认在正常距离说话时电平有明显起落，安静时可回落。此次只用系统电平验证拾音，未采集或保存人声录音。80% 是当前 macOS 系统设置，EFI 不会强制每次开机覆盖它。

Test17 整包 SHA-256 为 `571cc15dfa0587d5781fe961bbd0b6d10f79eba0384d79325d60735641f77ef0`。用压缩包重新读取并比对 Test15，只有新增的 SimpleHDA 两个文件与配置文件发生变化，原有 Kext 均未改写。

## 恢复

诊断分区的 `SB1DIAG/Recovery/SB1-Tahoe26.1-Test15-HID.zip` 已核对 SHA-256。该版本可恢复到修改音频前的状态。Test16 和后续各版的 ZIP 只供这台机器自用，包含本机 OpenCore 标识。恢复时只操作外置启动盘中的 EFI 目录。
