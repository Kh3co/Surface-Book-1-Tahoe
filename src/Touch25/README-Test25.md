# Surface Book 1 · Test25 触屏源码

适用于本项目的 macOS Tahoe 26.1 25B78 x86_64 环境。解压后保留 work 目录结构。
以下命令在解压根目录执行，使用 Windows 和 Python 3，勿启用 Python 优化模式。
SHA256SUMS 记录了包中其余每个文件的摘要。

## HID 驱动

触控代码位于 work/touch23build/Big/Dependencies/BigSurfaceHIDDriver/BigSurfaceHIDDriver
下的 IPTS 和 HIDEventDriver 目录。Big 已含最终修改。work/dtxhid 下
原文件用于追溯修改。驱动以固定横向坐标工作，无需访问显示器类。
Test19-HID.md、README.md 说明历史来源，README23.md 记录工作区构建方式。

1. 离线手势测试运行 py -B work/touch23build/gesturetests/run.py。
   使用下述 Zig，或 PATH 中的 c++ 或 clang++。无需 macOS SDK。
2. 完整构建运行 py -B work/touch23build/rebuild23.py。它同时执行 DTX 报告测试、
   OpenCore 预链接及虚表检查。再单独执行 py -B work/touch23build/importcheck.py，核对导入。仅检查最新编译结果可增加 --check-only。
   未附历史二进制，--baseline 仅供保留该文件的完整工作区。
3. 输出为 work/touch23build/HID/BigSurfaceHIDDriver.kext/Contents/MacOS/BigSurfaceHIDDriver，
   本次参考 SHA256 为 21ba18e1f61202a92479d7a7b02384337fd6bccf43db710efdb81892b8339cb8。
4. 可选的 py -B work/touch23build/stage25.py 需要本地 Test21 基线和清单，
   在 work/test25 和 outputs 中生成内容，仅替换 HID 可执行文件。包内版本止于
   压缩包回读校验，已去掉原脚本的设备部署部分。请在全新工作目录运行。

完整验证需要自备下列工作区依赖，版本与摘要检查见 rebuild23.py。

- work/occheck/zig/ziglang/zig.exe 及 lib/include
- work/occheck/ld/Darwin_All_Clang_16/bin/ld.exe
- work/build14/MacKernelSDK，提交 3f750085caa17ec3a7880f11c11bf4f48cd6a164
- work/occheck/BootKernelExtensions.kc 和 work/occheck/unpatched.exe，
  后者为开启 out.bin 输出的 OpenCore TestKextInject 测试工具
- work/test21/EFI 用于依赖检查。仅打包 EFI 时还需 work/hash21.json
  及 work/up/OpenCorePkg/Utilities/ocvalidate/ocvalidate.exe

独立编译 HID 可设置 ZIG、CLANG_INCLUDE、MACKERNELSDK 和 LD64 的绝对路径，
在 work/touch23build 中运行 py -B build19.py。该方式跳过预链接检查。
许可证及版权信息随相应源码保留。离线测试不能代替实际触控、息屏或底座拆装测试。

## IPTSDaemon 1.4

包内提供处理脚本、接口头、配置样本、许可证和来源说明。第三方可执行文件、
动态库、发行压缩包和 private.tgz 不在源码包内。用户态 README 中提及的这些文件
为原工作区输入和生成物。取得上游发行包后，以下步骤仅处理本地文件。

1. 将 https://github.com/Xiashangning/IPTSDaemon/releases/download/v1.4/IPTSDaemon.zip
   另存为 work/touch23daemon/IPTSDaemon-release.zip。
2. 运行 py -B work/touch23daemon/restore.py，校验上游 SHA256 后提取四个文件，
   调用 prepare.py 和 verify.py，重建并核验签名前的 private.tgz。
3. 目标 SHA256 为 9aad2df9619a75244a8f24c30f428668f6dd7e988157d508b9464b9f3418851a。基础组件部署说明见 work/touch23daemon/README.md。
4. 当前使用的防误触版需要再执行 py -B work/touch23daemon/stable/build.py。
   需要 work/battbuild/MacOSX11.3.sdk、work/occheck/ld/Darwin_All_Clang_16/bin/ 下
   的 clang.exe 和 ld.exe 以及 work/occheck/zig/ziglang/lib/include。
   产物 stable.tgz 中的 IPTSStable 和 libSB1Stable.dylib 放在 /Library/SB1IPTS 目录，
   在 macOS 上先签名动态库再签名程序，使用 codesign -f -s - 并检查签名。
   让 local.sb1.IPTSDaemon 的 ProgramArguments 第 0 项指向 /Library/SB1IPTS/IPTSStable。
   同时只启动一个版本。test.c 可独立构建运行以测试触点跟踪。gate_test.c 用模拟的输入锁验证异常重试。
5. 控制器反馈帧布局和复位时序参考 Linux Surface 的 intel-precise-touch 源码，
   参考版本为 3b88a45360b4fdab85e2d4389fb4812f5867c1b7。
   https://github.com/linux-surface/intel-precise-touch/blob/3b88a45360b4fdab85e2d4389fb4812f5867c1b7/src/control.c

## BookScroll 1.1

从 work/touch23build 运行 py -B buildscroll.py BookScroll，工具与防误触版相同。
把生成的 BookScroll 放在 BookScroll.app/Contents/MacOS/ 下，保留包中的 Info.plist。
在 macOS 上给程序执行权限，用 codesign --force --sign - BookScroll.app 签名。
首次使用要以当前用户手工在“隐私与安全性”的“辅助功能”中允许此应用。
gain.txt 第一列为触屏，第二列为底座，第三列 1 表示发出同时含 X/Y 的无阶段像素事件，
0 表示保留原生滚动阶段。修改配置后重启该程序。设备选择依据为 SB1Multi 计数变化。
正常启动无需参数，不记录滚动轨迹。诊断模式 --measure 只输出有限的滚动样本。
Grid.html 本地显示双轴坐标，无需服务器。
