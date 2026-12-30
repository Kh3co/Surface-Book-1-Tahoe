# Surface Book 1 登录界面音频空转处理

仅适用于这台运行 macOS 26.1 (25B78) 的 x86_64 Surface Book。当前系统已安装。无需修改 EFI。

在没有图形用户、loginwindow 已出现、没有 audioaccessoryd 或 VoiceOver 的情况下，若系统的 /usr/libexec/audiomxd 在连续两个约三秒的窗口内各占用超过单核 45%，临时暂停该进程。登录时恢复同一进程。按路径、UID、PID、进程启动时间确认身份。辅助子进程监控主进程，避免其异常退出后持续暂停。不会改写蓝牙、音频或网络设置。桌面锁屏通常保留登录会话。

这是针对系统服务空转的临时处理。登录前使用蓝牙音频路由、语音等功能可能受影响。未在其他系统版本上测试。系统构建号改变时程序自动退出。

从解压目录执行以下命令卸载，建议在已登录桌面时操作。

    sudo /bin/sh ./uninstall.sh

仅在已卸载且需要恢复时安装。

    sudo /bin/sh ./install.sh

查看状态

    sudo launchctl print system/local.sb1.LoginAudioGuard
    sudo /Library/PrivilegedHelperTools/local.sb1.LoginAudioGuard --check "$(pgrep -x audiomxd)"

guard.c 是源码。build.py 使用本项目 Windows 工作区内的 SDK、Zig 和 ld64。也可在具备 macOS 开发工具的机器上编译替换可执行文件，再用 install.sh 安装。

    clang -arch x86_64 -Os -include stdlib.h guard.c -o local.sb1.LoginAudioGuard

参考资料

- https://github.com/je4yfc/macos-audiomxd-governor-bugfix
- https://developer.apple.com/documentation/systemconfiguration/scdynamicstorecopyconsoleuser(_:_:_:)
