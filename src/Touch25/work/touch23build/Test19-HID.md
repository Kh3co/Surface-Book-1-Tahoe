# Surface Book 初代 · Test19 HID 传输层

仅替换 BigSurface.kext 内 BigSurfaceHIDDriver.kext 的可执行文件。保留 Test15 处理注销崩溃的四个继承声明和原 Info.plist。编译器参数、SDK 和其他六个预链接组件沿用 Test18。这里没有自动解锁逻辑，也不处理键盘按键。

## 依据

在本机的 VoodooI2CHIDDevice 上观测到 I²C 设备 045E:0914，命令寄存器为 5，数据寄存器为 6。报告描述符显示厂商页 FF04 用途 0050 中的 22–29 号 Feature 报告各含四个 32 位字段，带 ID 共 17 字节。此处的报告号按十六进制计。

IOKit 的 IOHIDDevice.h 在多报告设备上要求把报告 ID 放在首字节。IOHIDDeviceClass.m 传递独立的标量 ID 和原始字节，IOHIDLibUserClient.cpp 将原字节放入 IOMemoryDescriptor，直接调用底层 setReport。发送编号 24 的 17 字节报告时，缓冲区为 ID 24 和 16 字节数据。接收端同样应校验报告类型、长度和 ID。

本机 DSDT 的 SAM.SCMD 模板给出扩展编号 24 的 Feature 写入帧格式。移除 ACPI 传输前缀后，前 10 字节为 **05 00 3F 03 24 06 00 13 00 24**，后跟 16 字节的报告数据。原版在第一次写入 24 后将编号改成 0F，导致第十字节也成为 0F。补丁将 0F 限于命令位，保留两处完整的编号，传输长度改用 16 位。GET 请求仍是 **05 00 3F 02 24 06 00**。现在会验证回复线长和编号，忽略尾部填充，拒绝总线报错、零长度和编号错误。不读取未初始化内存。

仅在 045E:0914 的 VoodooI2CHIDDevice 发布整数 SB1DTXVersion=1。只有该设备的 Feature 24 GET 会覆盖 SB1DTXLastRead 的 14 字节数据。偏移 0 是请求报告长度 LE16，偏移 2 是 I²C 调用返回值 LE32，偏移 6 是总线前 8 字节，含线长 LE16 和报告 ID。全零应视为无有效回复。上述属性不能证明锁扣已经松开。写入成功也仅说明总线事务已完成。

## 验证与重建

- Test15 源码重建的原始 HID 二进制匹配 Test18，SHA-256 为 837ffcbdb567c41d059de72f47531ea085b5815f624d770a3bff41ab69ee88ad。
- Test19 的 SHA-256 为 34f99baee8db5812af4d786c95407b243ec80fb0bd55865abd9b7a97f6203792，UUID 为 CDD64DE7-FF3D-30D6-8476-82F048B06F19。
- 联合预链接使用 macOS 26.1 25B78 和 OpenCore 1.0.8。7 个依赖、39 类，跨类错配为 0，原有 11 个 SDK 保留槽。记录在 verified19/slots.tsv。
- 在 Windows 设好 ZIG、CLANG_INCLUDE、LD64、MACKERNELSDK 绝对路径后执行 python build19.py。工具链与源码来源见 Test15-README.md。只需重新编译 HID 项目。
- python transport_test.py 会从源文件提取两个实际 C++ 方法，在本机用 Zig 和模拟总线执行。用例与结果见脚本及 transport.log。该测试不访问设备，不能验证真实的固件分离流程。

参考 [Apple IOHIDDeviceClass](https://github.com/apple-oss-distributions/IOHIDFamily/blob/IOHIDFamily-2222.40.11/IOHIDLib/IOHIDDeviceClass.m) 和 [IOHIDLibUserClient](https://github.com/apple-oss-distributions/IOHIDFamily/blob/IOHIDFamily-2222.40.11/IOHIDFamily/IOHIDLibUserClient.cpp)，以及本机采集的 ACPI 和 HID 报告描述符。补丁只改变 HID 传输层。
