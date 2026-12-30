# 初代 Surface Book 屏幕方向调查

测试机为纯核显初代 Surface Book，macOS 26.1。范围只包括传感器读数和 Windows 的方向计算，没有切换显示模式、修改触摸映射、安装服务或更换 EFI。

> 后续已在原 Test41 上成功连续读取。详见三轴加速度实测和读取方式。以下为早期调查记录。

## 传感器链路

本机的 ACPI 表把 SAM（MSHW0030）放在 I²C0 的 0x28 地址上。macOS 的 VoodooI2CHIDDevice 已枚举 045E:0914，传感器集合使用 HID Usage Page 0x20。本次读到的 1611 字节报告描述符与先前采集的 SAM.desc 一致。以下长度包括报告 ID，不含 I²C 长度前缀。

| ID | 输入长度 | 数据 |
| --- | ---: | --- |
| 1 | 15 字节 | 三轴加速度，字节 8、10、12 起为小端有符号 16 位数，按 0.001 g 换算，末字节为摇动标志 |
| 2 | 14 字节 | 陀螺仪三轴角速度 |
| 4 | 26 字节 | 方向四元数，字节 8 起四个 32 位分量，比例 10⁻⁶，尾部有精度字段 |

描述符说明设备声明了哪些能力。当前没有实际样本可验证轴向、单位或静止时向量模长。字段定义可参照 [Linux HID 传感器用法表](https://github.com/torvalds/linux/blob/master/include/linux/hid-sensor-ids.h)。

## macOS 首轮实机结果

- 设备可打开。直接读取 1、2、4 的 Feature 或 Input 都报 0xe00002ca（I/O 错误）。普通用户与管理员、报告自身长度和最大长度 61 字节都测试过。
- 首轮 75 秒没有加速度帧，无法确认转动时间。第二轮先请求 D0 再开启上报，同时注册原始输入报告与 HID 数值回调。使用者在监听期间顺时针旋转 90°、停留并放回。此时两个队列都为空，未看到入队错误。传感器的写请求返回成功，不能据此确认固件已接受设置。
- 开始时无法读回原配置，退出时显式请求关闭加速度事件并进入传感器 D4，无法确认精确恢复原配置。操作只针对加速度报告 1，未发送锁扣控制命令。
- 既有驱动的 getReport 在 I²C 返回长度无效、报告 ID 不符或复制失败时也会给出同一错误。本轮没有总线原始返回，不能据此判断传感器损坏，或直接归因于中断。

## Windows 如何判断方向

本机硬件清单有 HID Sensor Collection V2（MSHW0030&COL01）和单独的软件枚举设备 Simple Device Orientation Sensor（SWD 下的 SDO）。MSHW0005 则是笔记本和平板模式指示器。SAM 描述符未见独立的简单方向报告。结合下列静态分析，本机很可能走软件方向算法，尚未在 Windows 运行时跟踪分支。参考[微软 HID 传感器类驱动说明](https://learn.microsoft.com/en-us/windows-hardware/drivers/hid/sensor-hid-class-driver)和[微软传感器概览](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/sensors)。

从这台 Surface 的 Windows 分区只读提取文件并匹配微软公开符号。SensorsHid.dll 10.0.28000.1516 分开处理加速度和方向数据。SensorService.dll 10.0.28000.1643 包含硬件卸载和软件两条路径。以下地址均为后者的模块相对地址。

| RVA | 符号 | 作用 |
| --- | --- | --- |
| 0x1ED20 | SdoSoftwareAlgorithm::OnNewAccSampleCallback | 接收加速度样本 |
| 0x1F96C | SdoGenerationThread | 调用方向变化检测并调整采样条件 |
| 0x20198 | SetAccIntervalAndThresholds | 改变加速度采样间隔与阈值 |
| 0x21E80 | OrientationDetection::DetectOrientationChange | 判断方位变化、静稳与时间条件 |
| 0x22B08 | TranslateAccelerationVectorToOrientation | 以 X、Y、Z 分量判定候选方位 |

软件路径依据近似静止时重力在三轴上的投影，不需要对陀螺仪角速度积分。下表中 a、b、c 分别为 Windows 坐标下 X、Y、Z 的绝对值，角度指设备相对默认方向逆时针旋转的角度，和显示补偿角度需要分开验证。

| 正常跟踪时的条件 | 方向 |
| --- | --- |
| b > 1.74a 且 b > 0.84c | Y 为负时 0°，为正时 180° |
| b < 0.57a 且 a > 0.84c | X 为负时 90°，为正时 270° |
| a < 0.57c 且 b < 0.57c | Z 为负时朝上，为正时朝下 |
| 其他 | 无明确候选，保留原方向 |

首次确定方向时，平面轴比使用 1，竖立和平放阈值使用 0.70。后续绕屏幕法线转动且屏幕接近竖直时，30° 到 60° 附近留有缓冲区。代码另有静稳判断和约 200 ms 的时间判断，实际切换延迟还取决于采样和运动。附带的离线参考代码只复现候选方位判断，增加了无效样本防护，未复刻完整状态机。15 项合成样本检查通过。

## 下一步

优先在现有 I²C HID 驱动对本机 SAM 增加短时诊断，只统计读取返回值、线上的长度、报告号、轮询次数与向 IOHID 提交结果，区分固件未上报、传输格式错误和系统未分发。读通后先校准四个方向，再同步旋转内屏与触摸坐标。建议平放或息屏时保留上次方向，避免意外唤亮。

