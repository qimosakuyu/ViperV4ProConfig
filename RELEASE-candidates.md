# ViperV4ProConfig · 发行说明核验候选 / Release-note candidate

> **上游共同作者 / Upstream co-authors: Qiye-Theideamaker & loannes** · [ViperV4Pro-OpenConfig](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig) · [LICENSE 原文](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig/blob/9545b5d84177ef7feb7268dc32ecc1583007fea2/LICENSE)。本仓保留上游许可原文，双署名依据[上游说明](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig/blob/9545b5d84177ef7feb7268dc32ecc1583007fea2/README.md)。仅限非商用。

仅供审阅，未修改历史 Release。公开文案核对基线：`a8085314e79565b5c7ba6240c42b269ec3d7e542`。核对范围见[仓库版本说明](https://github.com/qimosakuyu/ViperV4ProConfig/releases)。

| 工具 / Tool | 适用范围 / Scope |
|---|---|
| [RazerConfig](https://github.com/qimosakuyu/RazerConfig) · RazerConfig.exe | 日常主力，按型号和连接方式选择支持项。 / Main for supported stock settings. |
| [ViperConfig](https://github.com/qimosakuyu/ViperConfig) · ViperConfig.exe | 毒蝰 V3 Pro 专用。 / Viper V3 Pro specialist. |
| [ViperV4ProConfig](https://github.com/qimosakuyu/ViperV4ProConfig) · ViperV4ProConfig.exe | 毒蝰 V4 Pro 专用（有线 00E5 / 接收器 00E6），不是炼狱蝰蛇 V4 Pro（00BE / 00BF）。 / Viper V4 Pro, not DeathAdder V4 Pro. |

Windows x64。同一时间只运行一套。普通调参不用刷固件；DPI、回报率、LOD 和按键等支持情况以型号、连接方式和读取状态为准。 / Use one tool at a time. Supported stock settings do not require a firmware update.

## 公开附件和离线记录 / Public assets and test records

| 公开标签 / Published tag | 附件 / Asset | SHA-256 | 附带 SHA256SUMS.txt |
|---|---|---|---|
| [v1.1.1](https://github.com/qimosakuyu/ViperV4ProConfig/releases/tag/v1.1.1) | `ViperV4ProConfig.exe` · 242,688 B | `1c5c5231a54a77b69ccbefce0592ecec957ef214b7ec0f1ef22b569b97d837f6` | 无 / No |
| [v1.1.2-rc2](https://github.com/qimosakuyu/ViperV4ProConfig/releases/tag/v1.1.2-rc2) | `ViperV4ProConfig.exe` · 330,752 B | `cf006ad1e3c0710d033f017b97698b2602ded86bdf5a42bcf07956724a60e61b` | 有 / Yes |

- **v1.1.1**：历史发行说明有离线检查，但未列细分项数，本轮未重跑旧标签。
- **v1.1.2-rc2**：公开预发：4561 项设置检查、191 项传输检查；[CI Gate #52047209270](https://github.com/qimosakuyu/ViperV4ProConfig/actions/runs/52047209270)。该版口径的回报率日志为 26 条 PASS。4562 项设置检查只对应本地 LAB3 及后续候选。

没有独立校验清单附件的标签，请直接核对 GitHub 公开附件摘要。摘要只对应各自标签的 EXE，不能用于本地重编，不代表真机已验收。 / Public asset digests identify the matching builds only.

LAB3 及后续候选构建、mock 结果和摘要不得套到历史标签。本轮未对历史稳定版源码做完整回归，未验收真机刷写、掉电或恢复。

驱动测试注释里的 `v1.13.02` 标识传感器矩阵映射规格，公开固件工具的历史参考基线是 `ViperV4ProFirmwareTools v1.13.00`。不是同一版本号，也不等于真机兼容结论。

## 署名与许可 / Attribution and license

Focus Pro 50K Gen-3 传感器映射、持久化和帧同步协议源自共同作者 **Qiye-Theideamaker** 与 **loannes** 的 [ViperV4Pro-OpenConfig](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)。[上游许可原文](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig/blob/9545b5d84177ef7feb7268dc32ecc1583007fea2/LICENSE) 要求显著署名并链接原仓，仅限非商业使用，衍生作品延续同等非商用与署名限制，禁止未经书面授权原样转载。不是通用宽松开源许可，以许可原文为准。

Credit goes to upstream co-authors **Qiye-Theideamaker** and **loannes**. The upstream terms require attribution with the original repository link, non-commercial use, the same non-commercial and attribution restrictions for derivatives, and no unauthorized verbatim reposting. See the source license text.


## 编辑备注（不放入旧标签正文）

本地 LAB3 UI 候选仅做配置界面回归。F2 将当前回报率与已保存值分开，未确认显示 -1；刷新按上次读取状态区分撤销与重连。以上改动不属于旧版发布说明。本文不包含新版本号、正式附件或发布授权。
