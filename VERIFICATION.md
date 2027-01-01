# ViperV4ProConfig · 毒蝰 V4 Pro 专用版 / Viper V4 Pro specialist

基于 [Qiye-Theideamaker & loannes 的 ViperV4Pro-OpenConfig](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)。保留原署名与非商业、禁止原样转载等许可限制，见 LICENSE。

**v1.1.3 · Windows x64** · [ViperV4ProConfig.exe](https://github.com/qimosakuyu/ViperV4ProConfig/releases/download/v1.1.3/ViperV4ProConfig.exe) · [SHA256SUMS.txt](https://github.com/qimosakuyu/ViperV4ProConfig/releases/download/v1.1.3/SHA256SUMS.txt) · [Release](https://github.com/qimosakuyu/ViperV4ProConfig/releases/tag/v1.1.3)

371,712 B · SHA-256: `e633397ca6d56c580597ae0f9f0f49301ded57a0c04838c576e444f2ae243ce5`

PowerShell：`Get-FileHash .\ViperV4ProConfig.exe -Algorithm SHA256`，核对一致后再运行。仅离线验证，未做真机验收。 / Offline tests only; not hardware tested.

主力版是日常入口，专用版只在对应需求下选用。请只运行一套配置工具。普通调参无需刷固件。Only one configuration tool at a time. No firmware update required for ordinary settings.

- 离线预览 / Preview：`ViperV4ProConfig.exe --preview --zh`，英文用 `--en`。直接双击不是预览。
- F1 查看读取状态；F2 查看 DPI、回报率与待应用类别；预览时 F3 在三档模拟缩放间循环。Ctrl+Shift+D 会替换剪贴板，复制诊断字段。
- 自动历史路径：`%LOCALAPPDATA%\MouseSuiteHistory`。适用本工具同 PID 的已读配置字段，不含完整按键映射或全部独立操作；不是事务回滚，也不是固件备份。未确认的 DPI、缺少成对读数的抬升/落地距离和不可选的自定义占位项可能省略。导入历史只生成草稿，回报率优先采用已读的保存值；请用 F2 核对后再决定是否应用。普通配置仍支持旧格式。
- 无真机承诺。F1/F2 reflect readback and pending edits; preview data is simulated. History is a partial settings snapshot, not a firmware recovery image.

## 历史文件 / GitHub release digests

- [v1.1.1](https://github.com/qimosakuyu/ViperV4ProConfig/releases/tag/v1.1.1) · ViperV4ProConfig.exe · `sha256:1c5c5231a54a77b69ccbefce0592ecec957ef214b7ec0f1ef22b569b97d837f6`
- [v1.1.2](https://github.com/qimosakuyu/ViperV4ProConfig/releases/tag/v1.1.2) · ViperV4ProConfig.exe · `sha256:aba86cd687cebd5b32d8185c84ddf1ef38338dd185d4849cf66c164fdfbfb0ad`
- [v1.1.2-rc2](https://github.com/qimosakuyu/ViperV4ProConfig/releases/tag/v1.1.2-rc2) · ViperV4ProConfig.exe · `sha256:cf006ad1e3c0710d033f017b97698b2602ded86bdf5a42bcf07956724a60e61b`

以上校验值只对应各自标签下的 EXE，不适用于本次正式版或本地重编文件。

## 操作边界 / Draft behavior

1. F2 只读草稿。回报率有两种值：设备当前使用的值和设备报告已保存的值。待重试时没有确认的保存值会显示为 `-1`；这不是频率。计数不含独立操作。
2. 界面显示在线或正在预览时，手动刷新会撤销待保存重试；已显示离线时，刷新用于重连，同一设备回读确认后再清除重试。判断依据是上次读到的状态，不保证即时发现休眠。
3. 导入不含回报率的配置不应清掉原重试。历史快照有工具及 PID 限制，不能代替同一物理设备的身份核对。空白、超范围或尚未输入完的阈值切换语言/缩放后仍保留；请先纠正再检查。

F2 inspects drafts only. A stored value of -1 means unconfirmed. Manual refresh discards retry state in preview or when last seen online. Reconnecting from a known offline state preserves the retry for readback. Importing a profile without a polling field does not cancel it.

[历史版本发行说明校订稿](RELEASE-candidates.md) 只供审阅，不是新版本公告。配置工具不包含固件恢复服务。旧合集中的 31 个更新器均暂停使用；硬件异常请核对型号并联系[雷蛇支持](https://mysupport.razer.com/)。
