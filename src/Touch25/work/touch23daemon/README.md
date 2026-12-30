# 初代 Surface Book · IPTSDaemon 用户态组件

## 文件与来源

- [上游发行版 v1.4](https://github.com/Xiashangning/IPTSDaemon/releases/tag/v1.4) 的 [IPTSDaemon.zip](https://github.com/Xiashangning/IPTSDaemon/releases/download/v1.4/IPTSDaemon.zip) 位于 IPTSDaemon-release.zip，下载后 SHA256 为 8e439b56604f8b6c616511960f7afdcd9e2f20679f3804faaae102bef70868d6。GitHub 该资产未提供独立 digest。
- [同标签源码](https://github.com/Xiashangning/IPTSDaemon/tree/v1.4) 位于 IPTSDaemon-source.zip，SHA256 为 12fd6008bc6712fbc87142ae1b59eba688d7d665cb706afcce4d4c9f986a86b6，许可证位于 origin/IPTSDaemon-1.4/LICENSE。用户态程序原件位于 origin/IPTSDaemon/IPTSDaemon。
- 建议使用 private.tgz，SHA256 为 9aad2df9619a75244a8f24c30f428668f6dd7e988157d508b9464b9f3418851a。对应 private/ 下 7 个文件，所有路径均相对 /Library/SB1IPTS。程序签名前 SHA256 为 e2079fc331fdf08ff78640c894243f91c50bf414505c1742bf71ff93c35fdc23。
- 备用 loader.tgz 使用 /usr/local/iptsd 目录。两份只能择一使用。
- 原始可执行文件 SHA256 为 f79bb9e8cf8284a9f0d4dd87525380399c62784a1741bf10769903cacd152491。libfmt.9.dylib、libinih.0.dylib 和 surface-book-1.conf 均保留上游原件。各包的 SHA256SUMS 是本地处理后、重新签名前的数据。

## 兼容性检查

X86_64 主程序最低 macOS 10.15，两个库分别要求 13 和 12，满足 26.1。核对项目发现官方安装脚本写 /usr/local/lib，但二进制指定的依赖路径为 /usr/local/opt/fmt/lib/libfmt.9.dylib 和 /usr/local/opt/inih/lib/libinih.0.dylib。为独立部署，prepare.py 将二者的 LC_LOAD_DYLIB 路径改为 @loader_path/库名。private.tgz 还将内嵌配置目录从 /usr/local/iptsd 等长改为 /Library/SB1IPTS。verify.py 对原版逐字节比较检查通过，private 可执行文件只在四项路径内共改变 106 字节。两份依赖仅引用系统路径。

源码 [IPTSKenerlUserShared.h](https://github.com/Xiashangning/IPTSDaemon/blob/v1.4/IPTSDaemon/ipts/IPTSKenerlUserShared.h) 和本地 work/dtxhid/Big/Dependencies/BigSurfaceHIDDriver/BigSurfaceHIDDriver/IPTS 下同名头文件经统一换行后完全一致。Device 连接 IntelPreciseTouchStylusDriver，类型 0。4 个方法依次为设备信息（110 字节）、等待输入（标量一项）、发触摸报告（52 字节）和处理状态（标量一项）。只读映射索引 0。触摸报告 ID 0x40、最多十点。

[配置读取](https://github.com/Xiashangning/IPTSDaemon/blob/v1.4/IPTSDaemon/config/config.cpp) 会先按 VID 和 PID 匹配 presets，继而读 iptsd.conf。初代 Book 的上游预设为 1B96:005E，InvertX=false，InvertY=true，28.53 × 19.02 厘米。只开启基本触摸识别，关闭触笔并关闭笔接触抑制区域。没有改手势映射或触点算法。触点映射为手势发生在驱动一侧。

## 部署说明

仅供已装 Test21 或兼容版本的这台 Surface Book。确认没有其他 IPTSDaemon 进程及冲突服务。无需运行上游的 install_daemon.sh，该脚本会清理旧目录并在共享库目录写文件。

将 private.tgz 验证后置于 root 控制的临时目录，解包到新的 /Library/SB1IPTS 目录，目录属 root:wheel，权限 755，配置文件和库 644，程序 755。进入该目录后运行以下命令。若直接通过 root 操作，省略 sudo。

```sh
shasum -a 256 -c SHA256SUMS
for f in libfmt.9.dylib libinih.0.dylib IPTSDaemon; do
    sudo codesign --force --sign - "$f" || exit 1
    codesign --verify --strict "$f" || exit 1
done
plutil -lint local.sb1.IPTSDaemon.plist
sudo install -o root -g wheel -m 644 local.sb1.IPTSDaemon.plist /Library/LaunchDaemons/
sudo launchctl bootstrap system /Library/LaunchDaemons/local.sb1.IPTSDaemon.plist
sudo launchctl print system/local.sb1.IPTSDaemon
tail -n 12 /var/log/local.sb1.IPTSDaemon.log
```

诊断时确认进程不反复重启，内核驱动日志出现 Multitouch processing daemon attached。启动日志 Stylus is disabled! 符合本次设置。调试卸载可使用 sudo launchctl bootout system/local.sb1.IPTSDaemon。首个接收输入调用切到多指，连接关闭后驱动回到单指，因此仅终止用户程序不能完成息屏过滤。程序在内核阻塞等输入时可能延迟响应 SIGTERM，需等它退出才可重开。

上述检查为 Windows 本地静态核对，未运行这些 Mach-O 文件。实际触点、息屏过滤和底座拆装需要在设备上验证。
