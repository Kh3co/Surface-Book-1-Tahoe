# Surface Book 初代 · 仅息屏 22

这台 Surface Book 使用 macOS 26.1（25B78）和 Test21 机身按键驱动。后台服务已经安装在 macOS 内，沿用原来的 U 盘 EFI。正常使用无需再运行脚本。

短按机身电源键可以熄屏，再短按或使用键盘、鼠标、触摸板即可唤亮。插拔充电器也可唤亮。息屏期间，系统暂停显示普通通知。锁屏、密码和亮屏时的通知偏好保持原样。

**息屏后主机继续运行，会耗电和发热。装包或长时间不用请关机。** 电池供电自动息屏时间为 2 分钟，接电为 10 分钟。本机整机睡眠及磁盘休眠均曾发生黑屏无法正常恢复，因此不再使用。机身按键的硬件强制断电功能没有改动。

## 实机验证

- 机身音量加减、短按电源息屏、电源唤亮、插拔充电器唤亮都已测试。底座触摸板、键盘和鼠标都能点亮屏幕。当前状态下点触屏幕不会唤醒。今后启用完整触摸屏驱动时，应在触点转换为指针或手势之前过滤息屏期间的触摸事件，并复测。
- 测试时主机保持可通过 SSH 访问，启动会话不变，系统睡眠计数为 0。系统通知中心报告 mutedByDisplayState=true，本机测试通知送达后屏幕保持关闭。
- 接电时系统的 PowerChime 也可能发起短暂的亮屏请求。服务只在物理按键要求关屏时释放系统对亮屏的临时要求，不关闭通知中心。

## 组件与检查

服务通过系统 launchd 自动启动。释放系统的临时亮屏请求需要管理员权限，因此服务和配置归 root 所有。它读取 Test21 电源键计数、屏幕电源状态、合盖状态和电源适配器连接状态，不记录键盘输入。服务没有网络接口。诊断记录在 /var/log/local.sb1.DisplayKey.log。

```sh
/Library/PrivilegedHelperTools/local.sb1.DisplayKey --check
launchctl print system/local.sb1.DisplayKey
pmset -g
pmset -g stats
```

## 重装与卸载

此包只适用于原机。用访达解压，在终端进入解压目录，按需要选择一个命令。安装脚本会校验文件并请求本机管理员权限。

- `sh manage.sh install` 安装已签名的服务，禁用主机睡眠，关闭息屏期间的通知显示。
- `sh manage.sh remove` 仅卸载后台服务，保留禁止整机睡眠和通知选项。
- `sh manage.sh original` 卸载并恢复本机测试前的自动睡眠与通知选项。**这可能导致黑屏后无法恢复，请先保存文件。**

源代码在 DisplayKey.m。用带有 Xcode 命令行工具的 Mac 执行 `python3 build.py` 可编译单独的 DisplayKey。安装包内 DisplayKey.signed 是本机签名并完成测试的副本。macOS 升级后需要复核依赖的 IOKit 接口。

关屏逻辑使用 [Apple 显示器空闲请求](https://github.com/apple-oss-distributions/IOGraphics/blob/main/IOGraphicsFamily/IODisplayWrangler.cpp#L760-L809) 和 [XNU 的显示电源控制](https://github.com/apple-oss-distributions/xnu/blob/xnu-12377.41.6/iokit/Kernel/IOPMrootDomain.cpp#L7666-L7695)。通知选项可在 [系统设置的通知页面](https://support.apple.com/zh-cn/guide/mac-help/mh40583/26/mac/26) 调整。
