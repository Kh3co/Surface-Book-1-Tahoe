# 从公开模板生成 EFI

本项目按初代纯核显 Surface Book 和 OpenCore 1.0.8 制作。准备 Python 3.10 以上版本和本机专用的 OpenCore 配置。解压后在含 `EFI` 和 `tools` 的目录运行命令。

## 准备机器身份

脚本仅读取私有 plist 的 `PlatformInfo → Generic`。需要机型 `MacBookAir8,1`、字符串 `SystemSerialNumber` 和 `MLB`、有效的 `SystemUUID` 以及六字节 Data 类型的 `ROM`。已有系统请沿用自己的配置。新建身份时可参考 [OpenCore 平台信息说明](https://dortania.github.io/OpenCore-Install-Guide/config-laptop.plist/skylake.html#platforminfo)。请将私有文件和生成结果放在仓库外。

## 两种输出

将下方路径改为自己的路径。输出目录必须尚不存在。脚本只生成文件，不挂载、不写入启动分区，也不修改固件启动顺序。

~~~sh
python3 tools/prepare.py --identity ../private/config.plist --output ../MyUSB
python3 tools/prepare.py --identity ../private/config.plist --output ../MyInternal --internal
~~~

- **U 盘** 对应 Test47，带 `EFI/BOOT` 和 `EFI/OC`。用同版 ocvalidate 检查生成的 `EFI/OC/config.plist`，再在备用 U 盘上测试。
- **内盘** 对应 Test48，只生成 `EFI/OC`。先备份原 ESP 和启动项，保留 `EFI/Microsoft`、原 `EFI/BOOT` 及其他系统文件。固件需有指向 `\EFI\OC\OpenCore.efi` 的启动项，并按需调整顺序。复制文件本身不会创建启动项。
- 若启用了磁盘加密，请预先确认恢复密钥在手边。无法进入系统时，优先从保留的外置盘或 Windows Boot Manager 返回原环境。

## 可选的 Factory Mode

默认生成结果禁用菜单工具和自动恢复驱动。要启用菜单，可在上面的命令中加入 `--esp` 和**目标 EFI 分区的 GPT 唯一 GUID**。可通过 Windows 的 Get-Partition 的 Guid 字段或 macOS 的 diskutil info 的 Disk / Partition UUID 核对。整盘 GUID、分区类型 GUID 和 SMBIOS UUID 都不能代替它。换盘需重新生成。

脚本把分区标识写入两个 EFI 组件，初始文件 `EFI/OC/FactoryMode.txt` 记录 OFF。用菜单选 On 并确认后，后续经该 OpenCore 启动时会尝试恢复工厂模式。选 Off 关闭并保存。只有明确需要初始自动恢复时才附加 `--restore-on-boot`。禁用组件不会主动退出已经生效的 EC 模式，撤下前可先通过菜单切到 Off 并核对实际状态。此功能发生在选择操作系统前，也会影响从这里进入的 Windows。

## 构建与核验

- 在源码仓库的 `src/FactoryMode` 下设置 `ZIG`、`EDK2_INCLUDE` 和 `OC_INCLUDE`，分别指向 Zig 可执行文件、含 X64 的 MdePkg/Include 和 OpenCorePkg/Include。运行 test.ps1 做主机模拟，build.ps1 生成工具和自动恢复驱动。
- 本次把原配置填回后，对比两版文件集合与配置内容。两个工具与按各自分区直接编译的同版程序对比，只忽略 PE 编译时间戳。保留的上游说明加了 Test44 版本注记。
- 内核扩展与 UEFI 组件没有统一的一键构建环境。原始系统镜像、内核缓存、编译器和开发 SDK 需另备。
