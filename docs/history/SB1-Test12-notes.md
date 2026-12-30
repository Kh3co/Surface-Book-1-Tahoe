# Surface Book 1 的 Wi‑Fi 连接测试 · Test12

适用于 macOS Tahoe 26.1（25B78）和 Darwin 25.1.0。已将实验版写入外接启动盘，尚未用 Surface 实测联网。

## 本轮依据

采集目录 `SB1-20260102-185004-ijsJoa` 的两次快照都显示 Test11。最后一次看到 79 次硬件扫描，最近一轮查到 12 个接入点。系统提交了 78 次扫描，已完成 77 次，还有一次正在刷新。驱动记录过拒绝更改地址的事件，但该标志只记录是否发生，不能确定具体时间和次数。

两次快照都没有 `wcl.joinRequests` 或 `wcl.joinRequestStatus`。两项都在驱动的加入网络入口记录。没有选中接入点的记录，关联 ID 为 0，数据端口未开放。没有证据表明路由器因密码错误拒绝连接。是否由私有地址切换失败导致，需要复测。

用户已通过蓝牙开关、连接音响和音频播放测试。Test12 保留原有蓝牙、UEFI、USB、核显、键盘和触摸板配置。对比 Test11，EFI 仅更换 AirportMarvell 的程序和 Info.plist，更新两份说明及配置文件里的版本注释。

## 改动

* 接受系统提交的本地单播地址或恢复出厂地址的请求。在服务线程等待当前扫描交出网卡，然后写入并回读地址，确认后同步至系统。命令格式参考 [Linux mwifiex 的 MAC_ADDRESS 处理](https://github.com/torvalds/linux/blob/master/drivers/net/wireless/marvell/mwifiex/sta_cmd.c#L384-L405)。
* 连接请求若与扫描或地址切换重叠，最多保留一个请求。地址未核对成功时尝试恢复，并阻止沿用旧地址继续加入。新请求与取消操作会使过期的关联任务失效。
* 固件字节未变，没有修改加密实现。采集脚本在第 5 步连续取 6 个样本，覆盖约 25 秒，统一日志仅输出事件类别、计数和有限的数字状态码。

## 复测

1. 安全弹出外接盘，在 Surface 上用它引导已安装的 macOS。沿用原来的网络与私有地址设置，不必重装、清除 NVRAM 或删除已保存的网络。
2. 尝试连接一次。若已连上，可打开网页确认能否访问互联网。运行 `/bin/bash /Volumes/SB1DIAG/SB1.command`。若仍失败，在显示 `[5/5]` 时从 Wi‑Fi 菜单再连接一次。
3. 等待“采集完成”，在 Finder 弹出该外接盘的所有宗卷。重点检查新目录里的 `07-association.txt` 和 `06-controller.txt`。如果机器无法正常引导，可在 Windows 恢复同一外接盘的 EFI，旧包在 `SB1DIAG/Recovery/SB1-Tahoe26.1-Test11-Marvell.zip`。

| 观测项 | 含义 |
| --- | --- |
| `mac.queued / confirmed / pending` | 已排队、已确认的累计次数和当前队列状态 |
| `mac.failure` | 0 无错误，1 超时，2 状态冲突，3 写入失败，4 查询失败，5 回包短，6 回读不一致，7 系统同步失败 |
| `mac.rollback` | 0 未尝试，1 已恢复，2 恢复未确认 |
| `wcl.joinRequests / joinStarted` | 系统已请求加入，或驱动已准备进入连接流程 |
| `wcl.joinWaitScan / joinWaitMac` | 请求遇到扫描或切换地址，已暂缓 |
| `wcl.joinDecodeFailed / joinAuthUnsupported` | 连接参数无法解析或认证类型不支持 |
| `endscan.selected / assoc.aid / port.open` | 接入点选择、关联 ID 和数据端口状态 |
| `IPv4` | 是否已获取地址，区分 DHCP、自分配和没有地址 |

## 本机检查

从源码包独立重编得到相同的程序和 Info.plist。OpenCore 1.0.8 配置检查无错误，25B78 未附加其他补丁的内核预链接通过，979 个导入全部解析。额外运行的全选项示例工具仍报告与 Test11 一致的 Intel82574LEthernet、AppleCpuPmCfgLock、XhciPortLimit1 三项失败，两次测试均完成 AirportMarvell 注入。注入成功不能证明实机会联网。

驱动初始化模拟、地址写入与恢复、扫描和延后连接模拟通过。两个编译单元对 HAL 对象大小的计算一致。重新打开启动盘后校验了 GPT 主表和备份表、全部 72 个 EFI 文件、脚本和 Test11 恢复包。

* 驱动 SHA-256 为 `766533a7198801fda500285fe4e8574704431c97c857067d59e4e54f6fce4976`
* EFI 包 SHA-256 为 `b833f23a1488aa37a858e7f93154a924a38f1c6a2ea8a3c4de2292a20a1754fd`
* 源码包 SHA-256 为 `0c83e8f71b4b88da4b64c2ebe52351633de03679e5dff8ead298f0780ac6cb17`
