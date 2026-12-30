# Book Monitor 1.0 · Surface Book 一代

适用本机 i5-6300U 纯核显版、macOS 26.1 (25B78)、OpenCore 1.0.8。已安装在当前系统。Test41 对 Test39 只替换外置 EFI 里的 SB1GTClock 1.8.0 和 SB1ECRead 1.1.1。启动菜单中的 SB1 Factory Mode 保持现有选择，不自动进入、退出工厂模式。

## 使用

- 登录后启动 ~/Applications/Book Monitor.app。点击整块读数打开菜单。右键可进入电池设置、切换登录时启动或退出顶栏程序。
- 电量上排为屏幕，下排为底座。连接充电器时有充电中的电池就显示闪电，否则显示插头。分离请求沿用已测试的 SAM 按键通道，点击一次，等绿灯亮再取下。建议先推出外接存储。分离后只显示屏幕电量，分离按钮停用。旋转锁定仅为预留。
- CPU 显示采样窗口内最高的核心有效频率，使用 APERF 和 MPERF 差值，新启动时可回退瞬时倍率。GPU 显示实际采到的活跃频率均值，未采到活跃帧时显示空闲。GPU 忙碌率与时钟采样的时间窗不完全同步。内存为物理内存中内部页、联动和压缩占用扣除可清除页的估算。
- RATL 表示当前是否触发该限频原因。Manufacturing Mode 显示 EC 实际状态。关闭时显示「关闭 · 原厂风扇」，读取失败显示「未知」。风扇百分比按 10200 RPM 参考满转计算。实测由 EC 提供，未用外置转速表。
- 原双电池应用保留，原登录项移到 ~/Library/Application Support/BookMonitor/Backup/，不会与新程序同时启动。

## 后台服务

系统通过 /Library/LaunchDaemons/local.sb1.BookPerformance.plist 启动 /Library/BookMonitor/BookPerformance。退出顶栏不停止调度。服务使用只读共享内存向菜单提供数据，超过 3 秒未更新时菜单不继续展示过期读数。命令行运行 /Library/BookMonitor/BookPerformance status 可以读取当前快照。managed 的低位表示时钟接管，第二位表示风扇接管。1 为仅时钟，3 为两者。

- 单套策略。CPU 与 GPU 各自每约 200 ms 判断一次。单个逻辑核心忙碌率达 24% 或总负载达 10% 时请求 CPU 最高可用档，GPU 忙碌率达 3% 时放开临时上限。连续空闲 1.5 秒才分别退到 CPU 请求 800 MHz、GPU 上限 300 MHz。阈值用于排除背景采样噪声。实际频率仍受 macOS、HWP、RATL、供电及固件约束。
- 取封装与核显较高温度，达到 85°C 后每半秒降低一级，CPU 100 MHz、GPU 50 MHz。回落至 82°C 或以下保持 2 秒后逐档恢复。严重热告警或读数异常时释放控制。没有修改电压、TCC 或系统保护。
- 只有工厂模式开启并确认 EC 允许时才接管风扇。40°C 及以下 3500 RPM，至 75°C 以 10200 RPM 为终点线性计算，受 EC 当前手动上限约束，实测上限 7400 RPM。75°C 时切到 FULL，降至 72°C 或以下持续 3 秒才退出 FULL。指令异常时先复核再做一次有限重试，无法确认则交还或等驱动超时。模式关闭或未知时不下发新的手动调速请求。
- 驱动在服务中断时约 2 秒释放时钟请求、约 4 秒尝试交还风扇。已实测临时服务强制退出、普通退出和重新启动。控制器本身失联时无法保证恢复指令立即送达。

## 暂停及恢复

以下命令在 Surface 的终端执行。临时停止后台服务后检查风扇。工厂模式下应看到 PID 等原厂状态，持续异常时先停用服务再排查。

```sh
sudo launchctl bootout system/local.sb1.BookPerformance
sleep 5
sudo /usr/local/bin/sb1fan status
```

恢复服务可执行

```sh
sudo launchctl bootstrap system /Library/LaunchDaemons/local.sb1.BookPerformance.plist
sleep 3
/Library/BookMonitor/BookPerformance status
```

需要永久停用时，先停止服务，再把该 plist 移出 /Library/LaunchDaemons。恢复旧菜单时先取消 Book Monitor 的「登录时打开」并退出，再将备份的 local.sb1.BookPower.plist 放回 ~/Library/LaunchAgents 并打开 BookPower.app。回退 EFI 可使用同目录的 SB1-Test39-Fan-EFI.zip，操作前确认是外置启动盘并停用新服务。

## 验证边界

实际启动和菜单已由用户确认。实机采样观察到 RATL 触发、解除和 GPU 提频。关闭工厂模式的分支通过软件模拟验证，未切换本机工厂模式。本轮没有实际解锁底座，也未强制加热至 85°C。温控阈值、曲线和回差以程序自测验证。原生预览由程序直接渲染，无历史曲线。
