# ViperV4ProConfig

> **上游共同作者 / Upstream co-authors: Qiye-Theideamaker & loannes** · [ViperV4Pro-OpenConfig](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig) · [LICENSE 原文](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig/blob/9545b5d84177ef7feb7268dc32ecc1583007fea2/LICENSE)。本仓保留上游许可原文，双署名依据[上游说明](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig/blob/9545b5d84177ef7feb7268dc32ecc1583007fea2/README.md)。仅限非商用。

> [!WARNING]
> **使用前必读 · 非官方 · 本批仅离线验证**　这是 Windows 配置工具，不是官方驱动。普通调参无需刷固件。误写可能导致按键失效、指针异常或设置丢失。
> [完整风险和责任边界 / Read before use](DISCLAIMER.md) · [许可 / License](LICENSE) · [反馈 / Issues](https://github.com/qimosakuyu/ViperV4ProConfig/issues)
> Unofficial Windows configuration tool. Settings may be lost or impair input. Offline checks only; no hardware validation.

**v1.1.3 · Windows x64** · [ViperV4ProConfig.exe](https://github.com/qimosakuyu/ViperV4ProConfig/releases/download/v1.1.3/ViperV4ProConfig.exe) · [SHA256SUMS.txt](https://github.com/qimosakuyu/ViperV4ProConfig/releases/download/v1.1.3/SHA256SUMS.txt) · [Release](https://github.com/qimosakuyu/ViperV4ProConfig/releases/tag/v1.1.3)

371,712 B · SHA-256: `e633397ca6d56c580597ae0f9f0f49301ded57a0c04838c576e444f2ae243ce5`

PowerShell：`Get-FileHash .\ViperV4ProConfig.exe -Algorithm SHA256`，核对一致后再运行。仅离线验证，未做真机验收。 / Offline tests only; not hardware tested.

> **毒蝰 V4 Pro 专用版 / V4 Pro specialist · v1.1.3 正式版** · [版本、校验与适用范围 / Verification](VERIFICATION.md)

| 工具 / Tool | 适用范围 / Scope |
|---|---|
| [RazerConfig](https://github.com/qimosakuyu/RazerConfig/releases/latest) · RazerConfig.exe | 日常主力，按型号和连接方式选择支持项。 / Main for supported stock settings. |
| [ViperConfig](https://github.com/qimosakuyu/ViperConfig/releases/latest) · ViperConfig.exe | 毒蝰 V3 Pro 专用。 / Viper V3 Pro specialist. |
| [ViperV4ProConfig](https://github.com/qimosakuyu/ViperV4ProConfig/releases/latest) · ViperV4ProConfig.exe | 毒蝰 V4 Pro 专用（有线 00E5 / 接收器 00E6），不是炼狱蝰蛇 V4 Pro（00BE / 00BF）。 / Viper V4 Pro, not DeathAdder V4 Pro. |

Windows x64。同一时间只运行一套。普通调参不用刷固件；DPI、回报率、LOD 和按键等支持情况以型号、连接方式和读取状态为准。 / Use one tool at a time. Supported stock settings do not require a firmware update.

![界面参考，非本轮实机截图 / Reference preview](assets/preview.png)

## 署名与许可 / Attribution and license

Focus Pro 50K Gen-3 传感器映射、持久化和帧同步协议源自共同作者 **Qiye-Theideamaker** 与 **loannes** 的 [ViperV4Pro-OpenConfig](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)。[上游许可原文](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig/blob/9545b5d84177ef7feb7268dc32ecc1583007fea2/LICENSE) 要求显著署名并链接原仓，仅限非商业使用，衍生作品延续同等非商用与署名限制，禁止未经书面授权原样转载。不是通用宽松开源许可，以许可原文为准。

Credit goes to upstream co-authors **Qiye-Theideamaker** and **loannes**. The upstream terms require attribution with the original repository link, non-commercial use, the same non-commercial and attribution restrictions for derivatives, and no unauthorized verbatim reposting. See the source license text.


## 历史版本与离线记录 / Previous builds

| 公开标签 / Published tag | 附件 / Asset | SHA-256 | 附带 SHA256SUMS.txt |
|---|---|---|---|
| [v1.1.1](https://github.com/qimosakuyu/ViperV4ProConfig/releases/tag/v1.1.1) | `ViperV4ProConfig.exe` · 242,688 B | `1c5c5231a54a77b69ccbefce0592ecec957ef214b7ec0f1ef22b569b97d837f6` | 无 / No |
| [v1.1.2-rc2](https://github.com/qimosakuyu/ViperV4ProConfig/releases/tag/v1.1.2-rc2) | `ViperV4ProConfig.exe` · 330,752 B | `cf006ad1e3c0710d033f017b97698b2602ded86bdf5a42bcf07956724a60e61b` | 有 / Yes |
| [v1.1.2](https://github.com/qimosakuyu/ViperV4ProConfig/releases/tag/v1.1.2) | `ViperV4ProConfig.exe` · 368,128 B | `aba86cd687cebd5b32d8185c84ddf1ef38338dd185d4849cf66c164fdfbfb0ad` | 有 / Yes |

- **v1.1.1**：历史发行说明有离线检查，但未列细分项数，本轮未重跑旧标签。
- **v1.1.2-rc2**：公开预发：4561 项设置检查、191 项传输检查；[CI Gate #52047209270](https://github.com/qimosakuyu/ViperV4ProConfig/actions/runs/52047209270)。该版口径的回报率日志为 26 条 PASS。4562 项设置检查不属于该历史预发版。

没有独立校验清单附件的标签，请直接核对 GitHub 公开附件摘要。摘要只对应各自标签的 EXE，不能用于本地重编，不代表真机已验收。 / Public asset digests identify the matching builds only.

## 使用说明 / Usage

- `ViperV4ProConfig.exe --preview --zh` 或 `ViperV4ProConfig.exe --preview --en` 使用模拟数据，不访问物理 HID；直接双击不是离线预览。
- F1 看读回状态；F2 看待应用差异、未确认保存值及覆盖范围；F3 只在预览中模拟缩放；Ctrl+Shift+D 会用诊断文字替换剪贴板。
- `%LOCALAPPDATA%\MouseSuiteHistory` 保存同工具同 PID 的部分已读设置；不能确认的字段可能省略。导入只生成草稿，请先用 F2 核对。它不是完整键位备份、事务回滚或固件备份。
- 预览或界面显示在线时，手动刷新可撤回待重试的回报率保存。若已显示离线，重连后按设备身份和回读结果处理。该行为仅在离线回归与桌面模拟中检查过。
- 离线结果不是设备写入、断电保持或恢复验收。 / Local mock results are not hardware acceptance.

[发行说明校订稿，仅供审阅](RELEASE-candidates.md) · [草稿行为与验证边界](VERIFICATION.md)

## 构建与资料 / Build and documentation

- Windows PowerShell：`.\build.ps1`。构建回归使用离线模拟检查。
- [中英功能资料 / Technical feature notes](USAGE_AND_FEATURES_ZH_EN.md)。高级传感器能力取决于型号、连接和固件支持，并非通用功能。

驱动测试注释里的 `v1.13.02` 标识传感器矩阵映射规格，公开固件工具的历史参考基线是 `ViperV4ProFirmwareTools v1.13.00`。不是同一版本号，也不等于真机兼容结论。

<!-- LEGAL-NOTICE:START -->
## 安全红线与免责声明 / Safety Redline & Disclaimer
- **使用前自检 / Pre-Use Check**：修改底层寄存器前请先导出配置备份；知晓非官方工具可能影响保修，风险自担。
- **非官方与零原厂二进制 / Non-Affiliation & No Binaries**：独立社区研究项目，与 Razer Inc. 及 PixArt Imaging 无隶属关系，不含亦不分发任何受版权保护的原厂固件镜像；依据本仓 [LICENSE](LICENSE)（非商用许可）按原样（AS-IS）提供，反作弊与赛事合规由用户自负。
- **免费防骗 / Free & Anti-Scam**：完整源码与脚本均在 GitHub 免费获取，严禁商用与二手平台付费倒卖；作者不提供付费售后，请警惕二次打包篡改。
- **权利人通道与完整条款 / Contact & Full Terms**：权利人如有异议请通过 [GitHub Issues](https://github.com/qimosakuyu/ViperV4ProConfig/issues) 联系核实处理；完整条款见 [DISCLAIMER.md](https://github.com/qimosakuyu/qimosakuyu/blob/main/DISCLAIMER.md)。
<!-- LEGAL-NOTICE:END -->
