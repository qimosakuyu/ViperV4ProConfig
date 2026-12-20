# ViperV4ProConfig · Razer Viper V4 Pro 轻量原生驱动（RazerConfig 衍生版）

> **致敬开源与原作者署名 / Attribution & Open-Source Credit**
>
> 本项目为基于 **[RazerConfig](https://github.com/qimosakuyu/RazerConfig)** 纯 C 原生 Win32 驱动架构二次开发的独立版本，专门面向 **Razer Viper V4 Pro（有线 `0x00E5` / 无线 `0x00E6`）** 的 **Focus Pro 50K Gen-3** 传感器协议适配。
>
> Viper V4 Pro 的 Focus Pro 50K Gen-3 寄存器映射、`0B:86` Livehook 与板载 Flash 持久化协议（`Block_A102`）、40 拍硬件帧同步锁相软重训机制以及 `16K` 高频锁相 / 独立传感器 FPS 解耦方案，**原作者均为 [`Qiye-Theideamaker`](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)**：
>
> - **原仓库 / Original Repository**: https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig
> - **配套固件工具仓库 / Firmware Tools Repo**: https://github.com/qimosakuyu/ViperV4ProFirmwareTools
> - **许可协议 / License**: 本二次开发版本严格继承并完整保留原作者的 **Non-Commercial, No-Repost, Attribution-Required License（非商业 · 禁止转载 · 署名二次开发许可协议）**，详见仓库根目录 [`LICENSE`](LICENSE)（`RazerConfig` 基础框架原始 MIT 声明留存于 [`LICENSE.RazerConfig-MIT`](LICENSE.RazerConfig-MIT)）。**严禁任何形式商用、盈利、代刷/代调或未经授权转载。**

---

## 为什么单独发布一版？ / Why a Separate Release?

1. **许可协议严格隔离**：主仓库 `RazerConfig` 为 MIT 协议；而 Viper V4 Pro Gen-3 协议源自 `Qiye-Theideamaker/ViperV4Pro-OpenConfig`（非商业 · 署名 · 同等条件共享）。单独成仓可严格遵守原作者协议，不污染主仓许可边界。
2. **原生轻量体验**：纯 C Win32 x64 单文件（约 `239 KB`，零 .NET 运行时依赖），延续 `RazerConfig` 五页竞技布局（基础设置 / 高级传感器 / 按键 / 按键映射 / 帧同步）与中英文一键切换。
3. **传感器寄存器隔离**：`0x00E5` / `0x00E6` 使用专属能力位 `DEV_SPI_GEN3_V4P`，屏蔽 PAW3950 专属命令（`13:48` / `13:4F` / `0B:86 op=0x10..0x12`），仅走已实证的 Focus Pro 50K Gen-3 `0B:86 op=1/2/3/4` 协议。

## 支持功能（Viper V4 Pro `0x00E5` / `0x00E6`）

- **基础设置（原厂协议开箱即用）**：125–8000 Hz 原生 V2 回报率、最高 50,000 DPI 5 档独立 X/Y、对称/非对称 LOD、动态灵敏度与 5 点自定义曲线、传感器角度微调（-44°~+44°）、无线休眠、低电量阈值、接收器指示灯、按键层对比与映射、`.rzp` 配置导出导入。
- **高级传感器（需刷入基于 `PatchBuilderV7` 的 V4 Pro Livehook 固件，修改自动落盘板载 Flash `Block_A102`）**：
  - **独立传感器帧率 (`fpsOverride`)**：自动跟随 / `2000` / `4000` / `8000` / `16000 FPS`（内置防呆护栏：禁止传感器 FPS 低于当前 USB 回报率）。
  - **CPI 静置降档 (`5:0x44` bit 6)**：默认开 / 关闭。
  - **落地平滑 (`12:0x4D` + `24:0x54`)**：零阻尼极限裸感 (`00/00`) / V3P 干脆微平滑 (`02/02`) / V4P 原厂柔稳 (`02/20`)。
  - **静止死区 (`6:0x6B` mask `0x3F`)**：全关 Raw (`0`) / V3P 均衡 (`32`) / V4P 原厂 (`40`)。
  - **直线修正 (`0:0x56`)**：关 (`0x00`) / 开 (`0x0D`)。
  - **禁止传感器休眠 (`0:0x40` bit 7)**：关 / 开。
- **帧同步页（Tab 5）**：
  - **关闭（自由异步 · 类 V3 冲劲）**：写板载 `frameSyncOff=1` 并切 `b24:40=0x00, b24:41=0x11, b24:46=0x00, b6:53=0x01`。
  - **开启（原厂 40 拍硬件锁相）**：先清零板载 `frameSyncOff`，再按当前回报率触发邻近档软重训并回读校验 `b24:40/46`。
  - **开启 + 16K 高频锁相**：锁相后切 `b24:41=0x10` 并写入板载 `oc16k=1`。
  - **实时遥测与一键还原**：显示传感器 PID (`0x5A`)、SQUAL、`b24:40/41/46`、`b0:0F/10` 与 `Block_A102` 持久化状态；点击 Reset 按钮可清空板载持久化并恢复 V4P 原厂传感器基线。

## 本地编译与离线验收 / Build & Offline Verification

```powershell
$env:RAZERCONFIG_GCC = "<path-to-mingw64-gcc.exe>"
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

当前版本已通过完整离线自动化回归（`physical_confirmation: false`，未连接实体 Viper V4 Pro 鼠标）：
- `check-settings.c`: **4531** 项离线模拟校验 PASS（含 Viper V4 Pro `0x00E6` Gen-3 寄存器、板载 Flash `op=3/4`、FPS 防呆护栏、Frame Sync 自由异步/16K/原厂还原全链路）
- `check-transport.c`: **145** 项模拟传输层、TXID 隔离、Gen-3 `op=1/2/3/4` 白名单与 PAW3950 `0x10/0x11/0x12` 拦截校验 PASS
- `check-polling.c` & `check-pid-matrix.c`: **91/91** 机型矩阵、**413** 次回报率切换 PASS
- `ViperV4ProConfig.exe --selftest --en` / `--selftest --zh` & AMD64 PE 头校验 PASS

## 风险与免责声明 / Disclaimer

本软件按“现状（AS IS）”提供，与 Razer Inc. 无任何隶属或授权关系，仅限个人非商业学习与自有硬件测试使用。刷写第三方固件或修改传感器寄存器存在设备异常或违反赛事/反作弊规则的风险，使用者须自行承担全部责任。

<!-- BILINGUAL_GUIDE_LINK -->
## 中英使用说明与功能详解 / Bilingual Usage & Feature Guide

- 完整功能开/关对比、专业术语说明、大白话解读及中英使用步骤，请查看：[USAGE_AND_FEATURES_ZH_EN.md](./USAGE_AND_FEATURES_ZH_EN.md)
- Full Chinese/English feature breakdown (ON vs OFF, technical + plain language) and step-by-step usage guide: [USAGE_AND_FEATURES_ZH_EN.md](./USAGE_AND_FEATURES_ZH_EN.md)
<!-- PRESET_PLAIN_GUIDE -->
<!-- PRESET_ROLES_AND_16K_WHY -->
### 一眼看懂：哪档最强、哪档最省电、哪档最兼顾？ / At a Glance: Strongest vs Battery vs Balanced

| 定位标签 / Role | 对应预设 / Preset | 一句话结论 / Why |
| --- | --- | --- |
| **最省电 / Best Battery** | **① V4P 原厂柔稳** | 保留原厂自适应降帧与休眠策略，续航 100% 等同官方原厂最长水平，玻璃垫/震动桌面最稳。 |
| **最兼顾（手感+续航）/ Best Balance** | **② V3P 经典干脆** | 去掉 V4 Pro 发黏的厚重落地平滑（02/02）并关掉 CPI 降档，手感秒变毒蝰 V3 Pro 干脆味，同时不开 16K 高频，续航几乎不掉。 |
| **性能解放最强（锁相天花板·主力推荐）/ Strongest Locked** | **③ 16K 极脆锁相** | 死区归零 + 关降档 + 拉满芯片锁相物理天花板 16,000 FPS，长跟枪均匀度与急停跟手度综合最强；代价是无线掉电明显加快。 |
| **性能解放最强（破锁相原始冲劲）/ Strongest Raw Uncapped** | **④ 自由异步裸感** | 拆光全部落地平滑（00/00）、死区（0）与 40 拍锁相框（b6:53=0x01），脱离 16K 锁相限制，起手原始冲劲最大；代价是重拍鼠标落点可能微跳、慢速跟枪均匀度略低于 ③ 档。 |

### 为什么毒蝰 V4 Pro 锁相最高只有 16K（不像 V3 Pro 能写 20K / 13K）？ / Why 16K Max Instead of 20K?
- **芯片硬件分频架构决定**：毒蝰 V3 Pro（PAW3950）暴露的是连续周期计数器 `07:42`，调数字就能凑出 13K（`0x1A`）或 20K（`0x11`）；而毒蝰 V4 Pro（Focus Pro 50K Gen-3，芯片 ID `0x5A`）彻底取消了 `07:42`，改为原厂 40 拍 `125 µs` 硬件脉冲锁相分频器 `b24:0x41`。
- **16K 已是分频器 `/1` 物理封顶**：`b24:0x41` 仅支持 16K 基准拍的 2 的幂次整数分频——`0x10` = 16K（/1 到顶）、`0x11` = 8K（/2）、`0x12` = 4K（/4）、`0x13` = 2K（/8）、`0x14` = 1K（/16）。硬件上既算不出 13K，也没有 20K 分频档；强写未定义字节（如 `0x0F`）只会导致锁相环失锁、光标乱跳。
- **想突破 16K 锁相上限怎么选**：直接选 **④ 自由异步裸感**，关闭锁相环并写入 `b6:0x53 = 0x01`，让传感器脱离 16K 锁相框自由运行（不虚标假 20K）。
- **English**: Unlike Viper V3 Pro's continuous period counter (`07:42`), Viper V4 Pro (Focus Pro 50K Gen-3, PID `0x5A`) uses a power-of-2 divider (`b24:0x41`) locked to a 16K base clock (`0x10`=16K max `/1`, `0x11`=8K `/2`, `0x12`=4K `/4`, `0x13`=2K `/8`, `0x14`=1K `/16`). Writing an undefined value breaks PLL lock. Use **Preset 4 (Free Async Raw)** to uncap beyond 16K lock.

## 四档一键手感预设速查（大白话版） / 4 One-Click Feel Presets

- **① V4P 原厂柔稳**（死区 40 / 落地 02-20 / 8K 锁相）：原厂出厂味，最稳最省电，玻璃垫或桌子易震动不飘；缺点是微调起手略黏。
- **② V3P 经典干脆**（死区 32 / 落地 02-02 / 关降档 / 8K 锁相）：去掉 V4 发黏感，最像毒蝰 V3 Pro 原厂干脆手感，续航接近原厂。
- **③ 16K 极脆锁相（主力推荐）**（死区 0 / 落地 02-02 / 关降档 / 16K 锁相）：1 像素微调零阻力 + 芯片锁相天花板 16,000 FPS，跟枪最稳且起手最脆；代价是无线更费电。
- **④ 自由异步裸感**（死区 0 / 落地 00-00 / 关降档 / 自由异步）：拆光全部平滑与锁相框，原始冲劲拉满；代价是重拍鼠标落地可能微跳，慢速跟枪均匀度略低于 16K 锁相。

详细逐项对比（实际手感、适合游戏/垫子、背后 5 个寄存器参数、代价及中英双语步骤）见：[USAGE_AND_FEATURES_ZH_EN.md](./USAGE_AND_FEATURES_ZH_EN.md#5-四档一键手感预设彻底讲透不讲虚词全大白话--中英对照)
