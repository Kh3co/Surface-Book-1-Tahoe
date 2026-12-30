# Surface Book 1 · macOS Tahoe

初代 Surface Book 的双系统适配存档。测试机为 **Core i5-6300U / Intel HD 520 / 8 GB / 无独显底座**，使用 macOS 26.1（25B78）与 OpenCore 1.0.8。

[版本与校验值](https://github.com/Kh3co/Surface-Book-1-Tahoe/releases/tag/v1.0.0) · [制作 EFI](docs/EFI.md) · [恢复系统内工具](macOS/README.md) · [实验笔记](docs/history) · [上游项目](THIRD_PARTY.md)

<p align="center">
<img src="docs/images/menu.png" alt="连接底座时的 Book Monitor 菜单预览" width="310">
<img src="docs/images/tablet.png" alt="分离后的平板模式预览" width="310">
</p>

## 下载

| 文件 | 内容 |
| --- | --- |
| [SB1-EFI-Template.zip](https://github.com/Kh3co/Surface-Book-1-Tahoe/releases/download/v1.0.0/SB1-EFI-Template.zip) | Test47 启动 U 盘与 Test48 内盘共用模板、主题和生成脚本 |
| [SB1-macOS-Tools.tar.gz](https://github.com/Kh3co/Surface-Book-1-Tahoe/releases/download/v1.0.0/SB1-macOS-Tools.tar.gz) | 当前应用、后台服务、触屏库、风扇工具、启动项与测试页 |
| [SB1-Extras.tar.gz](https://github.com/Kh3co/Surface-Book-1-Tahoe/releases/download/v1.0.0/SB1-Extras.tar.gz) | 早期独立的 BookPower 和 BookGPU，已由 Book Monitor 接替 |

**先读 [EFI 说明](docs/EFI.md)。** 公开版清空了机器身份，并用占位符代替分区 GUID。直接复制仓库里的 EFI 会缺少必要信息。建议保留一个可启动的恢复 U 盘，先在外置盘验证。没有打包操作系统、个人配置、登录凭据或原始采集日志。

## 实机进度与代码入口

| 模块 | 实机情况 | 入口 |
| --- | --- | --- |
| 双启动 | U 盘测试了 Windows 和 macOS，内盘验证了 OpenCore 进入 macOS。Factory Mode 菜单支持键盘与触屏 | [UEFI 程序](src/FactoryMode) · [主题](EFI/OC/Resources/Image/Book/Minimal) |
| 网络 | Marvell 88W8897 可联网。Test44 修正信标统计，拆装底座时保持连接。蓝牙音响可用 | [驱动](src/AirportMarvell) · [掉线分析](docs/history/SB1-WiFi-Beacon-Diagnosis.md) |
| 键盘与底座 | 两个 USB 口、键盘、触摸板、轻触、拆装及重启可用。测试机触摸板物理开关未上报信号 | [HID 修复](src/HID15) · [分离](docs/history/SB1-Test19-Detach.md) |
| 触屏 | 单击、双击、拖动、长按右键、双指滚动和缩放。息屏过滤触摸，分离后仍可用。接电时偶发断触 | [IPTS 与 BookScroll](src/Touch25) · [带旋转的触摸库](src/Monitor/Touch) |
| 音频 | 内建左右扬声器、内置麦克风已实测。耳机孔未测 | [布局记录](docs/history/SB1-Audio-notes.md) · [登录修复](src/LoginAudioGuard) |
| 电源与音量 | 机身音量键可用，电源键只切换屏幕。整机睡眠曾无法唤醒，测试机已单独禁用 | [机身按键](src/TabletButtons) · [息屏服务](src/SB1-DisplayKey-22) |
| 桌面与旋转 | Book Monitor 合并双电池、分离、性能与旋转。仅在分离且开启时自动转向，接回恢复横屏。竖屏放大为 1000 × 1500，文字略糊 | [应用和调度](src/Monitor) · [传感器](src/Accel) |
| 频率与散热 | CPU、核显与风扇读数及调度。工厂模式关闭或未知时保留原厂风扇策略 | [时钟](src/clock40) · [EC](src/fan41) · [策略记录](docs/history/SB1-Test41-BookMonitor.md) |

相机、Surface Pen、AirDrop 没有完成适配。其他硬件版本、独显底座及后续 macOS 更新均未验证。实机散热经过改装，电源管理和工厂模式属于实验功能。

## 启动菜单预览

![OpenCore 主题设计](docs/images/OC-Windows-Dark.png)
![Factory Mode 图形菜单设计](docs/images/Factory-Mode-Preview.png)

## 如何查阅

- [src](src) 按功能保存源代码。Test15 是较早的 HID 修复，后续改动见 Test25 与 Monitor。Factory Mode 目录含图形资源和模拟测试。
- [tests](tests) 有触摸与双轴滚动测试页、风扇实验数据和模型。[research](research) 保存 USB、音频、电池及主题等制作脚本。
- [docs/history](docs/history) 记录各轮实验。当时的路径、回退包和参数属于对应版本，部分依赖原工作目录。恢复时以本页链接的两份说明为准。
- 实机使用的是带本机信息的原配置。公开版完成了生成对比、OpenCore 配置校验和部分离线测试，未另行上机启动。
