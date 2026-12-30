# Surface Book 1 前置彩色摄像头

这台初代 Surface Book 使用 macOS 26.1（25B78）和 Test45。只读检测时，AVFoundation 枚举到 0 台视频设备，默认设备为空。系统信息的摄像头列表也为空。检测工具没有打开视频流、拍照或调用麦克风。

## 设备核对

| 部件 | 本机信息 | 验证结果 |
|---|---|---|
| 彩色前摄 | OmniVision OV5693，ACPI INT33BE，MSHW0070 | Windows 设备状态 OK。macOS 下 CAMF 仅挂到 VoodooI2CDeviceNub，尚未实读芯片 ID |
| 控制总线 | PCI0.I2C2.CAMF，7 位地址 0x36，400 kHz | 固件描述与 macOS 注册表一致 |
| 控制逻辑 | PCI0.I2C2.SKC1，INT3472，UID 1 | 看到 ACPI 节点，未发现执行前摄上电流程的驱动 |
| 图像接收 | CIO2，8086:9D32，PCI 00:14.3 | macOS 已枚举 PCI 设备，未发现采集驱动 |
| 图像处理 | ISP0，8086:1919，PCI 00:05.0 | macOS 已枚举 PCI 设备，未发现图像处理驱动 |

Windows 记录来自 硬件清单。该记录仅支持设备枚举结论，未实测前摄画面。红外 OV7251 和损坏的后摄 OV8865 未纳入本次试验。

## 后续驱动验证顺序

1. 本机 DSDT 中 CAMF 的 SSDB 声明 CSI-2 链路 1、两条数据通道，主时钟 19.2 MHz。SKC1 的三个 GPIO 资源按固件顺序为 84、77、22。依照 Linux 的字段定义，分别对应时钟使能、复位和隐私灯。尚未实测电平、管脚映射和供电时序，不能直接按上述编号操作寄存器。[IPU bridge 结构](https://github.com/torvalds/linux/blob/master/include/media/ipu-bridge.h) · [INT3472 定义](https://github.com/torvalds/linux/blob/master/include/linux/platform_data/x86/int3472.h)
2. 先验证供电、隐私灯、时钟和复位，在不开流的条件下只读芯片 ID 并恢复初始状态。Linux OV5693 驱动从 0x300A 读取 16 位标识，预期值为 0x5690。本次没有执行此步骤。[传感器驱动](https://github.com/torvalds/linux/blob/master/drivers/media/i2c/ov5693.c)
3. 再实现 CIO2 接收和帧缓冲管理，先拿到一帧完整的原始 Bayer 数据，再验证图像转换、连续预览和停止释放。早期样张可用软件转换，暂时不依赖完整 ImgU 加速。[Linux IPU3 文档](https://docs.kernel.org/admin-guide/media/ipu3.html)
4. 应用接入还需要将视频流发布给 macOS。可研究 [Core Media I/O 摄像头扩展](https://developer.apple.com/documentation/coremediaio/creating-a-camera-extension-with-core-media-i-o)。社区 [BigSurface](https://github.com/Xiashangning/BigSurface) 未提供这套相机采集功能。

## 怎么测

将同目录的 CameraList 复制到 Mac，在终端运行 `chmod +x CameraList && ./CameraList`。程序只列出 AVFoundation 可见的视频设备。若连接了外置摄像头或启用了连续互通相机，请核对设备名。出现前摄后，在 Photo Booth 的“摄像头”菜单中选择它观察预览，或在 FaceTime 的“视频”菜单中选择。仅列出名称仍不能证明能出图。[Apple 操作说明](https://support.apple.com/zh-cn/guide/mac-help/mchl034033f4/mac)