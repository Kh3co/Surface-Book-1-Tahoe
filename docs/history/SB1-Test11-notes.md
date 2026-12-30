# 初代 Surface Book · Test11 无线诊断

## Test10 实机

系统为 Tahoe 26.1 25B78。Test10 的 1D98185D 驱动已加载，en1 处于开启状态。固件共完成 30 条命令，超时及固件错误均为 0。mw8897.scan.count 为 1，mw8897.scan.aps 为 12。这个计数指上次扫描解析出的接入点记录数，多个接入点可使用同一网络名。旧脚本没有记录进入系统列表的条数。

HS06 内置端口上的 USB 1286:204C 仍在，BlueToolFixup 2.7.2 已加载。蓝牙报告却显示 UART、BCM_4350C2、v0 c0，状态 Off。两项蓝牙 NVRAM 键均没有读到。未能从该次采集确认具体关断原因。旧崩溃报告里有两次 HID 终止错误和 Test09 的 UD2，未见这次 Test10 启动的新崩溃。

## Test11 修改

- 将事件回调安装时机移至硬件初始化清零之后。无线电准备完成、扫描服务启动且用户已开启时才置 IFF_RUNNING，关闭时清除。让未关联状态下重复的 S_SCAN 请求进入固件队列，前台扫描完成后通知 WCL。
- 只在实际关联成功后转交对应接入点缓存的 BSS 信息，保留端口授权判断。原驱动没有把私有地址同步到芯片的实现。请求切换地址时返回不支持，避免只改 BSD 一侧造成地址不一致。未修改系统的隐私设置。
- 加入不含网络名称的 mw8897.wcl 计数器。requests、accepted、beacons、results、completed 分别记录请求、接受、信标、成功提交及完成次数。提交成功不保证菜单已显示。前 128 次逐条更新，之后每 32 次更新。
- 针对 USB 蓝牙，按 [BlueToolFixup 文档](https://github.com/acidanthera/BrcmPatchRAM#bluetoolfixupkext) 和 [2.7.2 版本记录](https://github.com/acidanthera/BrcmPatchRAM/blob/2.7.2/Changelog.md) 加入 -btlfxboardid，以及 1 字节 bluetoothExternalDongleFailed 和 14 字节 bluetoothInternalControllerInfo 的全零初值。使用 OpenCore NVRAM Add，未添加强制删除项。首次引导可能把缺失变量写入固件。未清空 NVRAM，未改 SMBIOS、端口映射或内置 EFI。这是一次组合测试，无法单独判定每项的效果。
- 驱动保留 1.1.0 版本号并标记 SB1-26.1-Test11。仅匹配 Darwin 25.1.0。固件保持不变。

## 离线验证

测试样例重现 Test10 的未就绪、停留在 S_SCAN 不再排队。Test11 通过重复扫描、忙状态、完成、频道筛选、超时、异常输入和关闭再开启检查。测试使用模拟的 IOKit 和固件接口。另对驱动二进制复测了网络接口注册的 5 个路径。979 个导入均解析，虚表无差异，OpenCore 注入和 ocvalidate 通过。通用测试工具的额外内核修改仍有与 Test10 相同的失败项，包括 AppleCpuPmCfgLock。没有改变这些设置。

驱动 UUID 42EC50AC-97C2-3C4E-854E-8B1928003B33。源码包独立重编译结果一致。USB 上 72 个文件的 SHA-256 均核对成功。GPT 主副表及分区偏移已复核。SB1DIAG/Recovery 保留 Test07、Test10 压缩包。蓝牙变量可能在换回旧 EFI 后仍然保留。

## 上机

用外接 OpenCore 进入内置系统。打开 Wi-Fi 菜单等待约 20 秒，如能看到网络可用 WPA2 个人版热点验证。单独检查蓝牙开关能否维持开启和发现处于配对模式的设备。再运行下方命令，等待采集完成，从 Finder 弹出这块外置盘的全部宗卷。

    /bin/bash /Volumes/SB1DIAG/SB1.command
