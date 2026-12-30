# 初代 Surface Book · Test15 输入设备注销修复

针对 macOS 26.1（25B78，Darwin 25.1.0）与 OpenCore 1.0.8。保留 Test14 的无线、蓝牙、USB 端口映射、轻触点击和启动参数。仅替换外置启动盘上的三个可执行文件，原有配置与驱动匹配表不变。未修改系统卷、苹果内核或内置 EFI。

## 修改依据

四份历史报告在 `IOHIDDevice::didTerminate + 0x1e` 发生同一类页错误，其中三份有明确的关机标志。使用 SSH 核对了本机的 BootKernelExtensions.kc，SHA-256 与离线验证文件相同。通过 OpenCore 按配置顺序联合预链接 7 个组件，检查 39 个服务类的方法指向。

原始编译头文件缺少部分系统类已实现的继承方法声明。预链接时，同一个外部方法符号可能被多个不同父类的实现共享。Test14 中有 22 个普通服务类的 didTerminate 错误指向 IOHIDDevice，其中包括底座驱动和触控处理层。它们在注销时可能误用其他类型的内部数据。仅凭 panic 堆栈无法确定哪一个类首先触发。

Test15 在构建时单独补齐这些继承声明，未增加对象成员或虚函数位置。没有采用直接跳过全系统 HID 注销回调的做法。可对照 [OpenCore 1.0.8 的虚函数表处理](https://github.com/acidanthera/OpenCorePkg/blob/1.0.8/Library/OcAppleKernelLib/Vtables.c#L353-L372) 与 [Apple 的 HID 接口声明](https://github.com/apple-oss-distributions/IOHIDFamily/blob/IOHIDFamily-2222.40.11/IOHIDFamily/IOHIDDevice.h#L385-L388)。

| 重编译组件 | Test14 错配的 didTerminate 数 | Test15 已加载文件 UUID |
|---|---:|---|
| VoodooInput 1.1.6 | 2 | 49F79C4E-7B39-322C-BB70-36E20ADE765C |
| BigSurface 1.1.0 | 10 | D1F146A2-75BF-3925-8998-3E9993F16F2B |
| BigSurfaceHIDDriver 1.0.0 | 10 | D3C63B1A-2D19-3E1E-833A-727BF54B3CAA |

## 验证范围

- 测试涉及注销、报告和消息处理等方法，跨类错配从 95 处降至 0 处，其中 22 处是 didTerminate。其余未重编译的 GPIO 和串口驱动保留 11 个旧 SDK 占位项，另列为 legacy-reserved。95 是方法映射的计数，不能当作崩溃次数。
- ocvalidate 通过。用源码压缩包在空目录重新构建，三个可执行文件与部署版逐字节一致。将输出写入 USB 后回读 72 个 EFI 文件，校验全部通过。
- 从 Test14 切换到 Test15 时，旧驱动在退出过程中再次触发同一崩溃。首次进入 Test15 后写出的 000550.panic 记录了约 1631 秒的旧系统运行时间。新系统已通过 SSH 核实上表三个 UUID，并确认底座和屏幕的两套触控驱动仍在。

## 实机验证 · 2026-12-29

| 操作 | 观察结果 |
|---|---|
| Test15 主动重启 | 使用与 Test14 相同的 SSH 重启命令。设备自行重启，使用者选择 macOS，SSH 恢复。再次核对三个新驱动 UUID 均正确，panic 文件数保持 7 份。此次仍有一份 shutdownStall 延迟采样，未造成此次重启失败。 |
| 热分离底座 | 先安全推出外接存储。00:10:31 键盘和底座触控服务下线，触摸屏仍在线。SSH 在分离状态下成功查询系统时间、供电和设备树。系统由外接供电切到电池，容量读数变为 1958 mAh。 |
| 接回底座 | 00:11:01 键盘和触控服务恢复。两组 USB 集线器、外接鼠标接收器和重新插入的 U 盘全部可见。外接电源恢复，合并满充容量读数为 8818 mAh。使用者确认打字、触摸板及 U 盘工作正常。 |
| 连续性 | 分离前、中、后均对应 00:08:04 开机的同一次会话，没有重启，panic 数保持不变。并行的 55 次 ping 有 4 次超时，SSH 未断开，不能把这次测试视为无线无丢包的证明。 |
| 完全关机、冷启动 | 00:12 使用者确认正常关机断电并手动开机。00:12:55 新会话开始。SSH 已恢复，三个驱动 UUID 与部署版一致。最近的内核崩溃报告仍是旧系统的 000550.panic，共 7 份。未发现新增的应用崩溃或睡眠故障报告。本轮没有专门测试睡眠唤醒。 |

重启和完全关机各留下一份 `.shutdownStall`，文件时间为 00:07:04 和 00:12:13。两份报告都在等待 2 秒后采样 1 秒，采样时长仅覆盖关机过程的一部分。均未发现旧的 `IOHIDDevice::didTerminate` 调用栈或相应的内核崩溃。采样中有未解析的内核符号，无法据此确定延迟原因。

设备树按照约一秒间隔轮询，定期和状态变化时记录。两套虚拟触控中有一套属于屏幕，故底座分离时触控驱动计数从 2 降至 1 是预期行为。

## 回退

已经逐字节核验的原版在 `SB1DIAG/Recovery/SB1-Tahoe26.1-Test14-Marvell.zip`。如需回退，只需还原同一外置启动盘 EFI 分区中的三个同名可执行文件。

~~~text
EFI/OC/Kexts/VoodooInput.kext/Contents/MacOS/VoodooInput
EFI/OC/Kexts/BigSurface.kext/Contents/MacOS/BigSurface
EFI/OC/Kexts/BigSurface.kext/Contents/PlugIns/BigSurfaceHIDDriver.kext/Contents/MacOS/BigSurfaceHIDDriver
~~~

分离前请先推出底座上的所有外接存储。本次没有新增 DTX 锁扣管理驱动。以上结论来自一轮实机测试。更新 macOS 前需重新核验对应版本的驱动兼容性。
