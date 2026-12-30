# 初代 Surface Book 的风扇控制接口

**结论**　这份 EC 固件包含手动目标转速和自动闭环控制。普通用户模式会跳过三条已定位的风扇控制命令。在原厂 Windows 驱动和本机 ACPI 表中，尚未找到能在此模式下从操作系统指定 RPM 的完整路径。适合先把当前转速用作调度反馈，继续由 EC 控制风扇。

## 样本和分析范围

从本机 Windows 分区只读提取。SurfaceIntegrationDriver.sys 签名有效，版本 1.1.342.0，设备 ACPI\MSHW0080。SurfaceEC_90.2226.256.bin 来自 Windows 固件目录，版本与这台机器的 Windows 固件资源记录相符。没有直接读回芯片上的全部固件，也没有切换运行模式、下发控制命令、改写固件或修改 EFI。

| 输入 | SHA-256 |
|---|---|
| SurfaceIntegrationDriver.sys | 5779841b7ab058af49f63b0e7360ed1ffa1a9184dcaf4f20c43e9ff370b3908d |
| SurfaceEC_90.2226.256.bin | 0579cf4a9704e0aeafa56d80765601f0dc2f92bcc5cd5bbaa99cb9288fb5b9e8 |

下文 Windows 驱动用 RVA，EC 代码用固件文件偏移，内部变量用 XRAM 地址。三个地址空间不能混用。

## 驱动查到了什么

驱动在 0xDCA0 和 0xDE1E 附近分派 0x222000、0x222004、0x222010、0x222014、0x222018、0x222020、0x222400。0x222018 分支在 0xDF68 调用 0xEE2C 发送通用命令字节。数据、状态、命令访问分别见 0xE9CC、0xEB08、0xEBFC 和 0xEE2C。没有确认专用风扇 IOCTL，也没有确认 SurfaceService.exe 会借此发风扇命令。解析 KMDF 调用时参考了[微软 WDF 函数表](https://github.com/microsoft/Windows-Driver-Frameworks/blob/master/src/publicinc/wdf/kmdf/1.15/wdffuncenum.h)。

本机 work/dtx19/DSDT.dsl 第 15285–15300 行把 CFSP 定义为 EC 偏移 0x0E 开始的 16 位字段。没有找到对应的标准 _FSL 调速方法。

## EC 命令分派

0x8014 处理命令，按高四位查表 0x3E7C。高四位为 2 时转到 0x783A，按低四位查表 0x3EDC。下表是固件内部命令号，不是可直接调用的 macOS 接口或 EC 寄存器地址。

| 命令 | 处理函数偏移 | 运行模式允许时 | CUSTOMER_MODE |
|---|---|---|---|
| 0x22 | 0x7A3B | 选 FULL ON | 跳过 |
| 0x23 | 0x7A4D | 选 OFF | 跳过 |
| 0x24 | 0x7A5F | 恢复配置默认模式，样本中为 PID | 跳过 |

三个分支首先调用 0x80D4 读取 XRAM 0x004E。0x8103 和 0x811D 附近的日志与赋值分别对应 MANUFACTURING_MODE 为 0、CUSTOMER_MODE 为 1。非零就跳过动作，仍执行相同的收尾。因此即使收到命令完成状态，也不能据此确认风扇已响应。未实测本机运行模式字节。

## 手动转速与实际读数

固件的串口自动化测试解析器 0x20F95 在 0x21032 分派命令。0x05 的子项 0x00 选择模式，子项 0x01 经 0x2111B 调用手动目标保存函数 0x21328。未发现操作系统通过 Surface Integration 访问该串口测试流程的证据。另有文本命令 f 的 Fan Commands 字符串，但此版本对应的 0x2054D 入口直接返回。

| XRAM | 含义 | 关键文件偏移 |
|---|---|---|
| 0x010E–010F | Current Fan RPM，对应 CFSP，高字节在前 | 0x211D3、0x213F0 |
| 0x0A58 | 模式 0 PID、1 MANUAL、2 FULL ON、3 OFF | 0x21253、0x213A0 |
| 0x0A59–0A5A | 手动模式保存的目标 RPM | 0x21328 |
| 0x0A5F–0A60 | 当前生效的目标 RPM | 0x21283、0x21412 |
| 0x0A5B、0x0A5D | 当前上限、下限 | 0x21434、0x21456 |
| 0x1808 | 实际 PWM | 0x21478 |

0x211C0 附近周期任务读取计数、换算 RPM 并更新 CFSP。MANUAL 会把保存的目标送入闭环，仍由固件调整 PWM。0xEFEB 和 0xF024 两份参数表都包含 3500、7400、9000 RPM 三个参考值。上限随策略变化，不能由参数表断言这台机器能稳定跑到 9000 RPM。

0x14E8 的分段整数除法在采样范围内相当于取 2156256 除以计数的整数部分。用 Test34 原先反推的计数复算，144 条非零样本全部吻合，范围 1884–4138 RPM。计数由读数反推，这只验证数值一致性。确认读数含义的主要依据是固件的计数换算、反馈路径和 Current Fan RPM 标签，绝对转速精度尚未用独立仪器校准。

## 离线复查

在工作区根目录运行 py outputs/SB1-VerifyFan.py。仅用 Python 标准库，读取 work/fan35 下的两个原始文件及 work/fan34/SB1-CFSP.csv。脚本核验样本哈希、分派表、条件跳转、部分变量引用和采样一致性。它不会连接设备或发送命令，也不证明其他固件版本行为相同。
