# macOS 工具恢复清单

[当前工具包](https://github.com/Kh3co/Surface-Book-1-Tahoe/releases/download/v1.0.0/SB1-macOS-Tools.tar.gz) 来自运行中的初代 Surface Book，目标系统为 macOS 26.1 Intel。Git 中存放源码、启动定义和设置，编译好的应用与服务在 Release 附件中。下载后先核对 SHA256SUMS。归档使用 tar 保留执行权限。

## 目录对照

| 解压后的相对路径 | 在实机上的位置和用途 |
| --- | --- |
| `macOS/Home/Applications` | 当前用户的 `~/Applications`，包括 Book Monitor 和 BookScroll |
| `macOS/Home/Library/Application Support/BookScroll/gain.txt` | 对应用户 Library 下同名文件，保留触屏 0.0336、底座 0.09 与双轴模式 |
| `macOS/Home/Library/LaunchAgents` | 两个登录启动模板，先用下面的脚本生成实际路径 |
| `macOS/Library/BookMonitor` | `/Library/BookMonitor`，独立运行的 BookPerformance 调度服务 |
| `macOS/Library/SB1IPTS` | `/Library/SB1IPTS`，触摸服务、核心库与机型预设，含旋转支持 |
| `macOS/Library/PrivilegedHelperTools` | `/Library/PrivilegedHelperTools` 下的 DisplayKey 和 LoginAudioGuard，分别负责息屏与登录时的音频问题 |
| `macOS/Library/LaunchDaemons` | `/Library/LaunchDaemons`，对应以上四项系统服务 |
| `macOS/usr/local/bin/sb1fan` | 可选的风扇诊断工具，运行调度服务时避免同时手动写入 |
| `macOS/Tests` | 本地打开触摸和双轴滚动测试页，无需启动网页服务 |

## 按需恢复

1. 先确认启动 EFI、机型及系统版本一致，备份同名文件。单独安装应用不会提供驱动层的触控、时钟、风扇和分离功能。硬件相关服务需要匹配的驱动。
2. 在解压目录以实际桌面用户运行下方命令。输出目录必须尚不存在。脚本只替换模板的用户路径，不安装或注册服务。

~~~sh
python3 tools/user_agents.py "$HOME/Desktop/SB1-Agents"
plutil -lint "$HOME/Desktop/SB1-Agents/"*.plist
~~~

3. 先放好对应程序与设置，再将生成的 plist 放入 `~/Library/LaunchAgents`。用户文件归当前用户所有。系统级项目按表逐项恢复，切勿整体替换 Library。系统服务、依赖库、父目录和启动定义应由 root:wheel 管理，不能让普通用户修改。可执行文件权限 755，plist 和普通配置 644。重启后检查加载情况。
4. BookScroll 需要在“隐私与安全性 → 辅助功能”手动授权。程序使用本地签名，替换后可能需要重新添加。工具包不含系统授权数据库。机身按键方案依赖测试机另行禁用整机睡眠的设置，工具包不会替你修改电源偏好。
5. 如需撤回，先接回底座、回到横屏，停止相应启动项并恢复备份。退出顶栏应用时调度服务仍然运行。工厂模式由 OpenCore 单独管理。

## 状态检查

~~~sh
"$HOME/Applications/Book Monitor.app/Contents/MacOS/BookMonitor" --rotation
/Library/BookMonitor/BookPerformance status
launchctl print system/local.sb1.IPTSDaemon
launchctl print "gui/$(id -u)/local.sb1.BookScroll"
~~~

Book Monitor 的旋转锁定偏好保存在本机，接回底座会恢复横屏。BookPerformance 在 85°C 开始逐档降低频率，在 82°C 及以下稳定后逐档恢复。只有确认工厂模式和 EC 条件时才请求调速，40°C 为 3500 RPM，75°C 请求满转。实际转速和频率受硬件限制。原机已改散热，其他机器请先评估。

[历史工具包](https://github.com/Kh3co/Surface-Book-1-Tahoe/releases/download/v1.0.0/SB1-Extras.tar.gz) 中的 BookPower 与 BookGPU 用于回看早期独立版本，不必与 Book Monitor 一同启动。
