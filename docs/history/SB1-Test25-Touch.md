# 初代 Surface Book 触摸屏与双指滚动

适用实机为初代 Surface Book 核显版，内屏横向，macOS 26.1（25B78），OpenCore Test25。当前设置不启用笔输入，机身电源键仅熄屏。

## 组件

- EFI 中的 BigSurfaceHIDDriver 负责 IPTS 传输、单指定位、点击、约 650 毫秒长按右键和拖动。双击由系统按两次短按的间隔判断。息屏时在提交 HID 事件前过滤触屏。不要把这份包含本机平台配置的 EFI 对外发布。
- /Library/SB1IPTS/IPTSStable 和 libSB1Stable.dylib 负责触点处理。并指后短时只剩一个可靠触点时，已开始的双指平移可继续跟踪约 130 毫秒。超过时限后重新识别双指，不把剩余一指当作单击。两指平移和改变指距用于区分滚动和捏合。
- 触摸服务在下一次读取前处理异常帧遗留的输入锁。对 Test25 合成帧，若共享缓冲区头与刚收到的长度不符，会重新读取一次，不扩大读取长度。
- ~/Applications/BookScroll.app 在登录后处理带手势阶段且缺少连续标记的滚动事件。用 SB1Multi 的变化区分触屏与底座。鼠标的普通档位滚轮、键盘输入、点击和捏合不在过滤范围内。其他模拟触控设备若报告同样的标志也可能受影响。
- ~/Library/LaunchAgents/local.sb1.BookScroll.plist 负责启动。系统需要用户在“隐私与安全性 → 辅助功能”中授权。签名为本地临时签名，换了程序后可能需要移除旧授权条目，再重新添加应用。

## 使用和回退

普通网页使用两指滚动，单指移动用于拖动。只有内容在两轴都有可移动空间时，才能同时横向和纵向移动。部分应用可能自行限制滚动方向。SB1-Touch.html 可测试单指和捏合，SB1-Grid.html 用于双轴测试，均可离线打开。

已安装的配置位于 ~/Library/Application Support/BookScroll/gain.txt。三个数分别为触屏倍率、底座倍率和双轴模式开关。当前为 0.0336 0.09 1。最后一项设为 0 可保留系统原有滚动阶段。修改数值后执行以下命令。

```sh
launchctl kickstart -k "gui/$(id -u)/local.sb1.BookScroll"
tail -2 "$HOME/Library/Logs/BookScroll.log"
```

如果只需暂时停用滚动调整，可执行第一条命令。第二条命令恢复。

```sh
launchctl bootout "gui/$(id -u)/local.sb1.BookScroll"
launchctl bootstrap "gui/$(id -u)" "$HOME/Library/LaunchAgents/local.sb1.BookScroll.plist"
```

若单击和双指都无反应，先用底座操作，确认屏幕已亮，手指完全离开屏幕。可在终端检查并重启触屏服务。

```sh
ioreg -r -c IntelPreciseTouchStylusDriver -l -w0 | grep '"SB1'
tail -8 /var/log/local.sb1.IPTSDaemon.log
sudo launchctl kickstart -k system/local.sb1.IPTSDaemon
```

关机时停用新触屏方案可先在桌面退出或移除 BookScroll 的登录项与辅助功能授权，再停用 local.sb1.IPTSDaemon，移走对应启动项，关机后换回启动盘 SB1DIAG/Recovery 中的 Test21。仅替换系统分区内的应用不会还原 EFI。重做 EFI 时只对已核实的外接启动盘操作。

## 留存文件

- SB1-Tahoe26.1-Test25-Touch.zip 为 74 个 EFI 文件。原 Windows 和 macOS 系统盘不需要改动。
- SB1-Test25-Touch-Apps.zip 包含 BookScroll.zip、gain.txt、离线测试页和触摸服务安装材料。IPTS/private.tgz 为基础依赖，IPTS/stable.tgz 为当前使用的处理程序和过滤库。IPTS/README-base.md 只描述基础文件。恢复过滤版时需解压两份到独立目录核对 SHA256，再将文件放到 /Library/SB1IPTS。先签名依赖和 libSB1Stable.dylib 再签名 IPTSStable，使用包内 IPTS/local.sb1.IPTSDaemon.plist 作为 /Library/LaunchDaemons/local.sb1.IPTSDaemon.plist，保留其两个参数和顺序。同时只能运行一个触屏服务。
- 恢复滚动工具时将 BookScroll.zip 解压到 ~/Applications，将 gain.txt 放到 ~/Library/Application Support/BookScroll/。把 local.sb1.BookScroll.plist.template 内的两处 @HOME@ 都替换为当前用户主目录的绝对路径，存为 ~/Library/LaunchAgents/local.sb1.BookScroll.plist。重新登录并确认辅助功能权限。
- SB1-Test25-Touch-Source.zip 包含本次驱动修改、处理库、BookScroll 源码和构建脚本。当前用户态服务以 IPTSDaemon 1.4 为基础。原版发行包和外部编译工具链需自行提供，详见内部说明。
- 这台机器已安装触屏和滚动组件。如需从临时统计版换回正式库，可在 Mac 上解压 Apps 包，进入解压目录运行 `sh RestoreTouch.sh`，按提示输入本机管理员密码。脚本校验特定版本的程序库并重新签名，只替换 libSB1Stable.dylib，重新启动本机触屏服务，不改动 EFI 或底座设置。此脚本只用于已安装 Test25 触屏服务的这台机器。

## 实测记录

- Safari 网格页上，启用无阶段的双轴像素滚动后，触屏和底座两次画圈分别有 196 帧与 140 帧同时移动两个方向。按实测反馈把触屏倍率从 0.042 再降低 20%，底座保持 0.09。
- 拆下底座后 SSH 在线，触屏单击、拖动、双指计数均增加。期间触摸服务实际遇到一次解析异常，自动恢复并继续上报。接回后分别测试电池供电和外接电源，息屏期间共过滤 7 次触屏接触，亮屏后两次都恢复触摸。
- 有一段约 5.6 秒收到 500 个控制器数据包但没有有效触控热图，之后自行恢复。出现这种现象时软件不能从空缺的位置信息中还原手指轨迹，仍可能短暂停顿。

- 这次正常重启后没有发现新增的内核崩溃报告。Test25 和 IPTSStable 已自动加载，BookScroll 1.1 在登录后自动启动，辅助功能权限有效，读回的两个倍率为 0.0336 和 0.09，双轴模式已开启。
- 重启后复现了接电断触。使用的磁吸充电器是否为微软原装尚未确认。电源接在底座时，第一次单指画圈接电只在两个约一秒的窗口获得 19 和 38 帧有效热图，之后多个窗口为空。拔电后连续五个窗口分别为 66、84、80、92、85 帧。再次接电时，双指滑动中间连续约两秒收到 134 个数据包，完整热图为 0。拔电后的双指操作连续 9 个窗口都有有效热图和手指输入。整个对照过程中触摸服务保持同一进程，没有切换滚动参数。
- 这台机器的断触与外接供电相关，影响在进入手势处理前就已出现。尚未换另一套电源或在不同系统下交叉验证，暂时无法区分电源干扰、屏幕本身和驱动对供电变化的处理。出现相同症状时先松手、拔掉充电器，待几秒再试。无需为这类断触反复重启。
