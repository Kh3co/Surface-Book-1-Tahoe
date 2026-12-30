# Surface Book 1 · Test10 启动崩溃排查

## 照片与驱动的对应关系

Test09 的驱动 UUID 为 2BCF65F2-9A19-3E92-B713-F7BFC72A4F65，与照片一致。固件共 843828 字节，下载完成后返回 READY，func_init 返回 0。HS06 已枚举出 Marvell USB 1286:204C。这证实硬件已在总线上出现，尚未确认蓝牙开关和配对。

照片中的 RIP 减去 AirportMarvell 的加载地址为 0x5061d。对应函数 configureInterface 从 0x50596 开始，偏移 0x87 的机器码为 0F 0B，即 UD2。它与屏幕上的 type 6 invalid opcode 完全吻合。此前关机时的 HID page fault 是另一处故障。

## 修改

- itl80211/openbsd/sys/_if_ether.h 里的 ether_ifattach 只赋值，原先声明返回 int，缺少返回语句。两个调用处均未使用返回值，现改为 void。
- 项目头文件改用 -I，并启用 -Werror=return-type 和 -Werror=dangling。用新检查重新编译旧版时在 _if_ether.h 第 291 行复现了编译错误。
- 在 ieee80211_output.c 中，构造 RSN 信息时立即复制三个 OUI 字节，避免后续使用已失效的临时数组。无线协议与固件未改动。这处修正与照片中的崩溃无直接关系。
- 保留 Darwin 25.1.0 限制和原有 USB、蓝牙、键盘、触摸板配置，OpenCore 配置只更新了注释。

## 验证

使用本地驱动原始机器码，在 Unicorn 中模拟 IOKit 和 HAL 外部调用。Test09 准确复现 configureInterface + 0x87 无效指令。Test10 对相同输入写入网络接口并成功返回。父类拒绝、无统计数据、无统计缓冲区、配置发送队列失败四种模拟情况均返回失败，没有触发异常。这里只模拟了单个方法，不能替代实机。

OpenCore 预链接注入成功，979 个导入解析到非零地址，虚表检查通过。完整通用测试工具还会测试一组额外内核修改，存在与 Test09 相同的失败项，包括 AppleCpuPmCfgLock 未匹配，未据此调整 CPU 配置。ocvalidate 1.0.8 通过。源码压缩包解压重编译后的两个驱动文件完全一致。外接 EFI 72 个文件回读验证通过。原始采集结果保留，SB1DIAG 卷检查后状态正常。内置 EFI 未改动。

Test10 UUID 为 1D98185D-AEE0-3798-A1E6-93DCEC51F8A9。驱动 SHA-256 为 f1b67eb318e0b98137649df336f4d682c229a6021896f9a0838788e6dc4e0a32。

## 复测

使用外接盘的 OpenCore 进入内置 macOS，测试 Wi-Fi 搜网和连接以及蓝牙发现和配对。能到桌面就在终端运行以下命令。启动中再次崩溃时拍下 panic 行和下方 Backtrace，不用反复启动。SB1DIAG/Recovery 下保留了 Test07 回退压缩包。

    /bin/bash /Volumes/SB1DIAG/SB1.command
