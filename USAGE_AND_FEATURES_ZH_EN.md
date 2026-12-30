# ViperV4ProConfig 毒蝰 V4 Pro 独立纯 C 轻量驱动

> **毒蝰 V4 Pro 专用版 / Viper V4 Pro specialist · LAB3 源码候选，非正式发行版** · [版本、校验与适用范围 / Verification](VERIFICATION.md)
> 基于 [Qiye-Theideamaker & loannes 的 ViperV4Pro-OpenConfig](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)。保留原署名与非商业、禁止原样转载等许可限制，见 LICENSE。

> ViperV4ProConfig — Standalone Pure-C Win32 Driver for Razer Viper V4 Pro

## 1. 仓库定位与硬件范围 / Overview & Hardware Scope

- **适用型号 / Supported Models**: Razer Viper V4 Pro（毒蝰 V4 Pro），USB PID 0x00E5 / 无线 PID 0x00E6 / Razer Viper V4 Pro (USB PID 0x00E5 / Wireless PID 0x00E6)
- **光学传感器 / Optical Sensor**: Focus Pro 50K Gen-3 (Chip ID 0x5A)
- **配套仓库 / Companion Repo**: https://github.com/qimosakuyu/ViperV4ProFirmwareTools
- **开源协议 / License**: 原样保留原作者 Qiye-Theideamaker & loannes 的非商用/禁止转卖/署名协议（LICENSE），底层 RazerConfig 框架遵循非商用个人使用与实质衍生协议（Non-Commercial Personal Use & Substantive Derivative License） (Preserves Qiye-Theideamaker & loannes Non-Commercial, No-Repost, Attribution-Required License (LICENSE) verbatim; base RazerConfig Win32 framework follows the Non-Commercial Personal Use & Substantive Derivative License)
- **开源致谢 / Upstream Attribution**: Focus Pro 50K Gen-3 0B:86 协议、寄存器表、Block_A102 板载持久化与 40 脉冲 Frame Sync 方案源自原作者 Qiye-Theideamaker & loannes（https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig）。致敬开源。
  - *EN*: Focus Pro 50K Gen-3 0B:86 protocol, register map, Block_A102 Flash persistence, and 40-pulse Frame Sync are derived from original author Qiye-Theideamaker & loannes (https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig).

## 2. 看懂界面 / Read the interface

进入离线预览：`ViperV4ProConfig.exe --preview --zh`。英文用 `--en`。直接双击不是预览。标题和右下角标有模拟状态。F1 查看已读字段，F2 对比上次读取值与草稿；预览中 F3 模拟缩放。没有读数不等于功能不存在。

Use the preview switch to explore the UI without contacting hardware. F1 shows field availability, F2 summarizes the pending draft, and F3 simulates scaling in preview. A missing reading is not a negative capability test.

| 页面 / Tab | 看什么 / What to check |
|---|---|
| 基础设置 / Basic | DPI 档数、当前档与 X/Y 分别核对。回报率区分当前值、保存值与待应用值；均不等于主机实测频率。 / Check active stage and axes separately. Effective, stored and draft Hz are not measured host rates. |
| 高级传感器 / Advanced | 直线修正、角度、休眠、降档、死区和落地平滑随设备能力变化。手感和耗电未实测。 / Sensor options depend on the device. No latency or battery estimates are implied. |
| 按键与按键映射 / Buttons & Mapping | 先分清目标与来源；历史配置不代表完整按键备份。 / A profile is not a full backup of mappings. |
| 帧同步 / Frame Sync | 下拉框是拟选模式，状态区反映最近读取值。板载设置是独立操作；重置设置不是恢复固件。 / The selector is a draft. Readback is separate. Resetting settings does not restore firmware. |

## 3. 四个预设 / Presets

| 预设 / Preset | 帧同步选择 / Mode draft | 主要差异 / Intent |
|---|---|---|
| ① V4P 原厂柔稳 / V4P Stock | 8K | 偏柔稳的死区与落地组合，不是恢复出厂的命令。 / Soft profile, not a factory reset. |
| ② V3P 经典干脆 / V3P Crisp | 8K | 换用另一组死区、落地和降档选择，不等于换成 V3 硬件。 / Alternate filtering, not V3 hardware emulation. |
| ③ 16K 极脆锁相 / 16K Lock | 16K | 指传感器模式，不代表 USB 16,000 Hz。 / A sensor preset, not a USB report rate. |
| ④ 自由异步裸感 / Free Raw | 异步 / Async | 异步组合，不承诺延迟、精度或续航。 / No measured performance claims. |

按钮只填入草稿。F2 不覆盖独立帧同步操作。选择模式、命令响应、回读匹配、完全断电后仍保持是四件不同的事。预览不验证任何真机环节。

Presets only fill drafts. F2 excludes independent Frame Sync actions. A selection, an acknowledgement, a readback and persistence after power loss are different observations.

## 4. 文件与历史 / Files and history

请按 [VERIFICATION.md](VERIFICATION.md) 区分已发布版本与源码候选。普通调参无需更新固件。勿运行实验更新器；同名文件、进度百分比和文件哈希均不能证明硬件可恢复。

See [verification](VERIFICATION.md) for release identities and the limits of profile history. Do not run experimental updaters. A matching file digest does not establish recovery.
