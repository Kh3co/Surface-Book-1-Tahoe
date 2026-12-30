# Book Monitor 1.1.1 旋转组件

供这台初代 Surface Book 的 macOS 26.1、Test41 和已经配置的 SB1IPTS 服务使用。此包只含本次更新的菜单程序和触摸适配库，以及对应源码。没有改动 EFI、风扇策略或调度服务。

## 使用

点顶栏 Book Monitor，在底部用右侧按钮切换「自动旋转」和「旋转锁定」。蓝色表示已开启。偏好按当前用户保存为 local.sb1.BookMonitor 的 AutoRotateTablet。底座连接时总是回到横屏并停止读取传感器。分离并确认屏幕电池在线后，按已保存的偏好启用传感器。平放或角度不稳定时保持原方向。旋转时会短暂暂停触摸，等画面稳定并抬手后重新跟踪。

可在本机终端检查状态。

```sh
"$HOME/Applications/Book Monitor.app/Contents/MacOS/BookMonitor" --rotation
```

deg 是屏幕方向，auto 是开关，dock 是底座，sampling 是加速度计是否打开。切换时 switching 暂时为 1。新用户没有偏好时默认开启。使用系统的 MonitorPanel 私有接口，后续 macOS 版本需要复测。

## 竖屏放大

本机单屏分离后转到 90° 或 270° 时，新建临时虚拟显示器作为主显示器，把 1000 × 1500 桌面镜像到旋转后的内屏。系统会选择 1 倍输出，文字较横屏偏软。切换时可能会有短暂黑屏和窗口重排。横屏或者接回底座时解除本程序建立的镜像，销毁虚拟显示器。接有外接显示器时不启动放大。使用 CoreGraphics 的虚拟显示器私有接口和会话级镜像，不用屏幕录制。此组件不包含测试用的显示覆盖文件和录屏助手。

## 本机备份与恢复

安装前的两份文件仍保存在 Surface 上。

- ~/Library/Application Support/BookMonitor/Backup/Book Monitor 1.0.0.app
- /Library/SB1IPTS/Backup-Rotation/libSB1Stable.dylib

回退前先接回底座并确认横屏，再退出 Book Monitor，将上述两份文件分别恢复为 ~/Applications/Book Monitor.app 和 /Library/SB1IPTS/libSB1Stable.dylib。库应归 root:wheel 所有，权限 755。随后重启 macOS。不要把预览工具或未签名的中间文件放入服务目录。

## 内容

- installed.tgz 从实机取回，含签名后的 Book Monitor.app 和 libSB1Stable.dylib。
- BookMonitor/build.py 和 Touch/build.py 分别在安装有命令行开发工具的 Mac 上用 python3 构建，目标为 Intel，构建后需要重新签名。
- test.c 可用 clang test.c -lm -o rotation-test 构建。Touch/test.c 单独编译，用于手势回放。
- SHA256.txt 可用 shasum -a 256 -c SHA256.txt 校验。

