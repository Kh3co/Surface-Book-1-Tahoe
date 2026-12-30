# Surface Book 双电池 · Test18

初代 Surface Book，macOS 26.1（25B78），OpenCore 1.0.8。菜单栏应用 BookPower 1.0.1 安装在 `~/Applications/BookPower.app`。只更新了外置 U 盘 EFI 的一张 ACPI 表，保留原有音频、输入设备、无线和电源管理驱动。

## 使用

左侧电池内的填充表示总电量。闪电表示正在充电，插头表示已接外部电源但没有电池正在充电。右侧上排是屏幕电池，下排是底座电池。拆下后只显示屏幕电量，接回后自动恢复。需要热拆时请先推出底座上的外接存储。

点开菜单可查看每块电池的充放电状态、剩余和满充容量，有功率读数时还会显示瓦数。1.0.1 将双行数字下移 1 个逻辑点，在这台机器的 2 倍渲染下移动了 2 个像素。实机确认只有一个图标，两行居中。

!应用实际渲染，第一项和展开菜单取自实机，后两项是示例

预览上排从左至右分别为实机满充状态、模拟充电状态和模拟单电池状态。下方展示菜单中的电池详情。

## 两块电池怎样上报

原来的 SSDT 在 Darwin 下隐藏 `BAT1` 和 `BAT2` 的硬件标识，只有 `BATC` 以 `PNP0C0A` 注册，RehabMan ACPIBatteryManager 由此发布一块 AppleSmartBattery。系统设置和 pmset 继续使用合并电量。

Test18 在合并前保留原始读数，保留 `_BST` 原有四项并在后面附加版本标记及两块电池的数据。现用驱动将[完整数组发布到 IORegistry](https://github.com/RehabMan/OS-X-ACPI-Battery-Driver/blob/ef6159e915373555bc65b08ab495d068321b750a/AppleSmartBatteryManager/AppleSmartBatteryManager.cpp#L526-L534)，[原有电池计算读取前四项](https://github.com/RehabMan/OS-X-ACPI-Battery-Driver/blob/ef6159e915373555bc65b08ab495d068321b750a/AppleSmartBatteryManager/AppleSmartBattery.cpp#L1610-L1617)。扩展数组属于本机的非标准约定，替换电池驱动或升级 macOS 后需要复核。旧 EFI 没有分项数据时，应用只显示系统汇总读数。

每块电池按自身剩余 mWh 除以满充 mWh 计算。总电量按剩余能量总和除以满充能量总和计算，避免把不同容量的两个百分比直接平均。应用约每秒读取一次 IOKit 缓存，无需管理员权限。电池驱动通常在电池供电时每秒轮询，接电时约 30 秒轮询，另有硬件事件触发更新。没有增加嵌入式控制器的硬件轮询。

## 2026-12-29 实测

| 本机时间 | 观察结果 |
|---|---|
| 00:48 | 屏幕满充 14.790 Wh，底座满充 51.405 Wh，合计 66.195 Wh，与系统合并值相符。 |
| 00:52:51 | 底座电池离线，菜单变为一行，切到屏幕电池供电。 |
| 00:53:00 | 屏幕电池放电 8.655 W，SSH 正常。 |
| 00:53:10 | 外部供电和底座电池回归，恢复两行。 |
| 00:53:12 | 屏幕电池短时充电 1.972 W，底座待机。 |

拆装采样共 81 条，应用进程全程为 887，历史内核崩溃数保持 7。两块电池实测时接近满电，不同电量组合使用模拟数据检查。未做长周期放电或睡眠唤醒测试。

## 登录和恢复

- 已开启「登录时打开」，由 `~/Library/LaunchAgents/local.sb1.BookPower.plist` 在用户登录时启动。已实测 launchd 启动和重新加载，未额外注销验证。可在菜单中取消勾选，再选择「退出双电池」。
- 要恢复原生图标，前往「系统设置 → 菜单栏 → 电池」，打开菜单栏显示。控制中心及系统电源管理保留正常功能。
- 原版 EFI 备份位于 U 盘 `SB1DIAG/Recovery/SB1-Tahoe26.1-Test17-Audio.zip`。从 Test18 回退只需恢复其中的 `EFI/OC/ACPI/SSDT-Surface-Book_Patches.aml`，重启生效。EFI 压缩包包含本机专用标识，请勿公开分享。
- 应用已在本机临时签名，没有 Apple 开发者公证。源码包含应用、ACPI 修改及自测。应用可在装好 Xcode 命令行工具和 Python 3 的 Mac 上运行 `python3 build.py` 编译。输出目录为 `build/BookPower.app`。程序支持 `--test`、`--probe` 和 `--preview 文件路径`。
