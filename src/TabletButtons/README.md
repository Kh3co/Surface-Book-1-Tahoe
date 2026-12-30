# Surface Book 初代 · Test21 机身按键

适用于这台纯核显初代 Surface Book，macOS Tahoe 26.1，系统构建号 25B78。Test21 在 Test19 的基础上只替换 `EFI/OC/Kexts/ACPIKeyboard.kext/Contents` 下的 Info.plist 和 MacOS/ACPIKeyboard。沿用原路径方便回退，实际驱动为独立的 `local.sb1.TabletButtons`。Test20 只含音量键，启动测试前已被 Test21 替代。

## 按键通路

这台设备原始 ACPI DSDT 中，EC 收到音量加、音量减、电源对应的按下和松开事件。EFI 已把它们转发到 RMKB0000，旧版 ACPIKeyboard 依赖在当前内核集合中找不到的 IOHIDSystem，OpenCore 预链接报错。新驱动只接收下表 6 个通知，注册为内建的 Surface Book Buttons。没有写入 EC、改变 USB 映射或修改 Windows 和内置 EFI。

|按键|EC 按下 / 松开|RMKB 通知|HID 用途页 0x0C|
|---|---|---|---|
|音量加|_Q52 / _Q53|1148 / 1248|E9|
|音量减|_Q54 / _Q55|1149 / 1249|EA|
|电源|_Q60 / _Q61|117F / 127F|30|

电源键通过正常的 HID Power 事件交由系统处理。程序没有自行执行关机、睡眠或锁屏命令。机身按键独立于底座 USB 键盘和 BookPower。参考 [Apple 对电源键及音量键的 HID 映射](https://github.com/apple-oss-distributions/IOHIDFamily/blob/IOHIDFamily-2222.40.11/IOHIDSystem/IOHIDKeyboardEventDevice.cpp)、[Apple IOHIDConsumer](https://github.com/apple-oss-distributions/IOHIDFamily/blob/IOHIDFamily-2222.40.11/IOHIDFamily/IOHIDConsumer.cpp) 和 [RehabMan ACPIKeyboard 的通知处理](https://github.com/RehabMan/OS-X-ACPI-Keyboard/blob/master/ACPIKeyboard/ACPIKeyboard.cpp)。

## 验证和回退

- OpenCore 1.0.8 配置校验和 25B78 的离线预链接通过。IOHIDDevice 的 328 个槽位中，除本驱动覆盖的方法外均与系统父类一致。校验 U 盘上的 74 个文件全部一致。
- 在 macOS 26.1 上确认 RMKB 下成功挂接 SB1TabletButtons 和 AppleUserHIDEventService。按键音量调节已实测，IORegistry 记录加 9 次、减 16 次，按下和松开配对，最终无卡键。电源键收到过成对按下、松开，用户确认按下后出现黑屏。**睡眠唤醒未通过。** 在验证恢复之前避免用电源键让机器睡眠。出现问题时请参考[微软早期 Surface 恢复步骤](https://support.microsoft.com/zh-cn/surface/drivers-firmware/force-a-shutdown-and-restart-your-surface)。
- 检查命令为 `ioreg -r -c SB1TabletButtons -l | grep SB1`。SB1Held 的第 0、1、2 位分别代表音量加、减和电源。SB1ReportResult 为 0 表示 HID 接受了输入报告。诊断只保存这三个键的计数与当前状态。
- U 盘 SB1DIAG 的 `Recovery/SB1-Tahoe26.1-Test19-Detach.zip` 含上一版，回退时从中还原上述 ACPIKeyboard.kext 文件夹再重启。EFI 包含机器专用标识，请勿公开分发。

## 仅息屏

本机最后采用 Test21 加 DisplayKey 22 的组合。已经禁用整机睡眠。电源键短按关屏，再按或用键鼠、触摸板唤醒。单独复制 EFI 不能恢复这个 macOS 后台服务和电源设置。具体安装、测试及撤销见 SB1-DisplayKey-22.zip。诊断时，模式 3 与模式 25 都曾发生黑屏需要强制重启，不能据此声称 S3 或磁盘休眠已可用。

## 编译

在 Windows 上使用 Python 3。将 ZIG、CLANG_INCLUDE、LD64 和 MACKERNELSDK 环境变量分别指向 zig.exe、Zig 的 lib/include、Darwin ld.exe 和 [MacKernelSDK](https://github.com/acidanthera/MacKernelSDK/tree/3f750085caa17ec3a7880f11c11bf4f48cd6a164) 的绝对路径。执行 `python Build.py` 后产物位于 ACPIKeyboard.kext。构建过程只在本地生成临时头文件，沿用已验证的 macOS 26.1 IOHIDDevice 声明。用 `python mapping.py` 校验按键映射，可传入此机 SSDT-Surface-Book_Patches.aml 路径一并检查。
