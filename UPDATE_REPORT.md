# RazerConfig L3 更新报告与支持设备总表（2026-12-18）

> 历史快照。当前上限以 [逐 PID 核查表](POLLING_AUDIT.md) 为准；下文 00C3 的 1K 限制已在 RC4 修正，00E2/00E3 为后续新增。

本报告记录历史版本的离线验收，不是 v1.0.5 的测试结果（前置核心提交 `6992e6b`），基于离线模拟测试与双语界面自检（未连接实机鼠标/接收器），通过 `-Wall -Wextra -Werror` 零警告编译及两路独立盲审（需求与逻辑盲审 **97/100 PASS**、边界与压测盲审 **96/100 PASS**，阻断缺陷 0）。

## 一、历史版本核心更新内容

1. **设备能力位掩码重构（`devices.h` / `devices.c`）**：统一拆分无线、接收器、充电电池、干电池、原生高回报率、8K 代理接收器、可配置接收器灯效、蓝牙固定回报率与 SPI 白名单能力位，并开放 `knownRazerDevices()` 只读接口用于全表不变量回归检查。
2. **接收器与机型精细门控（`settings.c` / `main.c` / `profile.c` / `transport.c`）**：
   - 纳入 Mouse Dock Pro（`0x00A4`）与 HyperPolling 8K 接收器（`0x00B3`）代理上限提示（35K DPI 受配对鼠标限制）。
   - 10 款 AA/AAA 干电池 PID 跳过 `07:84` 充电查询并在界面标明干电池（`0x00E0` 暂待公开 OpenRazer/FreeRazer 数据库进一步确认）。
   - 蓝牙 `0x0095` 固定 125 Hz 只读，导入配置文件时 key 0 绝不穿透下发写包。
   - 仅 6 款确认带可配置指示灯或 RGB 灯的接收器/底座（`0x00B3`、`0x00A4`、`0x00E6`、`0x00C1`、`0x00BF`、`0x009F`）开放接收器 LED 控制。
   - Gen-3 机型（如 Viper V4 Pro `0x00E5`/`0x00E6`、Focus X 26K 等）屏蔽未证实的旧版 SPI 寄存器；未知 `VID 0x1532` PID 继续保持严格只读且界面编辑项与应用按钮自动标灰。
3. **内存安全与容错收口**：新增零依赖有界宽字符辅助函数 `copyWide` 与 `appendWide`，替换 `main.c`、`diagnostics.c`、`transport.c` 中全部无界 `lstrcpyW`/`lstrcatW`；`readStagesFixedLen` 使用具名状态常量区分空表回退与畸形 1-5 档表；`readCustomCurve` 校验点数等于 `CURVE_POINTS`；`writeCustomCurve` 退出模式 3 失败时自动重试一次并暴露 `lastCurveRestoreFailed()`。
4. **离线验收回执**：`check-settings.exe` **3843/3843 PASS**、`check-transport.exe` **64/64 PASS**、`--selftest --en/--zh` 全部 **PASS**，`RazerConfig.exe`（161,792 字节，SHA256 `58F4E3DA1D16D00B13B1A5A900C6BD822874D4C63291C6CC0FE4B46897BDB3DB`）。

## 二、支持设备数量总览

- **已收录可读写 PID 总计：84 个**（其中 **82 个鼠标端/原装接收器 PID** + **2 个独立 8K 代理接收器/底座 PID** `0x00B3` / `0x00A4`）。
- **覆盖独立鼠标型号：57 款**（覆盖毒蝰、炼狱蝰蛇、巴塞利斯蛇、眼镜蛇、那伽梵蛇、八岐大蛇、Pro Click 及曼巴/锐蝮蛇/狂蛇等 7 大系列）。
- **未收录的 `VID 0x1532` 设备**：仍支持连接识别、状态查看与配置文件导出，但默认**严格只读且编辑项与应用按钮自动标灰**，防止对未知寄存器误写。

## 三、每款支持设备的基础设置逐项说明

所有已收录鼠标均支持通用基础项：多档或单档 DPI 读写（按表内上限自动限幅）、回报率读写（蓝牙固定 125 Hz 只读）、LOD 抬升距离（自动探测是否支持非对称 LOD）、休眠/低电量阈值（无线带电池机型）、按键与按键映射读写以及 `.rzp`/`.v3p` 配置导入导出。

### 毒蝰系列（Viper）（16 个 PID）

| PID | 设备名称 | 连接与供电 | 最高 DPI | 最高回报率与协议 | 接收器 LED / 高级 SPI 门控 |
|---|---|---|---|---|---|
| `0x00E5` | Viper V4 Pro USB | USB 有线 / 双模锂电（支持充电状态） | 50,000 | 8000 Hz（原生 V2 协议，禁止回退旧写包） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00E6` | Viper V4 Pro Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 50,000 | 8000 Hz（原生 V2 协议，禁止回退旧写包） | 支持接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00C0` | Viper V3 Pro USB | USB 有线 / 双模锂电（支持充电状态） | 35,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00C1` | Viper V3 Pro Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 35,000 | 8000 Hz（原生 V2 协议，禁止回退旧写包） | 支持接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00DE` | Viper V3 Pro SE USB | USB 有线 / 双模锂电（支持充电状态） | 35,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00DF` | Viper V3 Pro SE Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 35,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00B8` | Viper V3 HyperSpeed | 2.4G 无线 / 干电池（跳过充电查询） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00A5` | Viper V2 Pro USB | USB 有线 / 双模锂电（支持充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00A6` | Viper V2 Pro Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x009E` | Viper Mini SE USB | USB 有线 / 双模锂电（支持充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x009F` | Viper Mini SE Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 30,000 | 8000 Hz（原生 V2 协议，禁止回退旧写包） | 支持接收器 LED；允许 0B:86 Livehook 探测 |
| `0x0091` | Viper 8KHz | 纯 USB 有线（无电池） | 20,000 | 8000 Hz（原生 V2 协议，禁止回退旧写包） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x008A` | Viper Mini | 纯 USB 有线（无电池） | 8,500 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x007A` | Viper Ultimate USB | USB 有线 / 双模锂电（支持充电状态） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x007B` | Viper Ultimate Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0078` | Viper | 纯 USB 有线（无电池） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |

### 炼狱蝰蛇系列（DeathAdder）（19 个 PID）

| PID | 设备名称 | 连接与供电 | 最高 DPI | 最高回报率与协议 | 接收器 LED / 高级 SPI 门控 |
|---|---|---|---|---|---|
| `0x00BE` | DeathAdder V4 Pro USB | USB 有线 / 双模锂电（支持充电状态） | 45,000 | 8000 Hz（原生 V2 协议，禁止回退旧写包） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00BF` | DeathAdder V4 Pro Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 45,000 | 8000 Hz（原生 V2 协议，禁止回退旧写包） | 支持接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00B2` | DeathAdder V3 | 纯 USB 有线（无电池） | 30,000 | 8000 Hz（原生 V2 协议，禁止回退旧写包） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00B6` | DeathAdder V3 Pro USB | USB 有线 / 双模锂电（支持充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00B7` | DeathAdder V3 Pro Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00C2` | DeathAdder V3 Pro USB (Alt) | USB 有线 / 双模锂电（支持充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00C3` | DeathAdder V3 Pro Wireless (Alt) | 2.4G 无线 / 锂电（支持电量与充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00C4` | DeathAdder V3 HyperSpeed USB | USB 有线 / 双模锂电（支持充电状态） | 26,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00C5` | DeathAdder V3 HyperSpeed | 2.4G 无线 / 锂电（支持电量与充电状态） | 26,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0084` | DeathAdder V2 | 纯 USB 有线（无电池） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x007C` | DeathAdder V2 Pro USB | USB 有线 / 双模锂电（支持充电状态） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x007D` | DeathAdder V2 Pro Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x008C` | DeathAdder V2 Mini | 纯 USB 有线（无电池） | 8,500 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00A1` | DeathAdder V2 Lite | 纯 USB 有线（无电池） | 6,400 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x009C` | DeathAdder V2 X HyperSpeed | 2.4G 无线 / 干电池（跳过充电查询） | 14,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0098` | DeathAdder Essential (2021) | 纯 USB 有线（无电池） | 6,400 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x006E` | DeathAdder Essential | 纯 USB 有线（无电池） | 6,400 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0071` | DeathAdder Essential White | 纯 USB 有线（无电池） | 6,400 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x005C` | DeathAdder Elite | 纯 USB 有线（无电池） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |

### 巴塞利斯蛇系列（Basilisk）（17 个 PID）

| PID | 设备名称 | 连接与供电 | 最高 DPI | 最高回报率与协议 | 接收器 LED / 高级 SPI 门控 |
|---|---|---|---|---|---|
| `0x0099` | Basilisk V3 | 纯 USB 有线（无电池） | 26,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00CB` | Basilisk V3 35K | 纯 USB 有线（无电池） | 35,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00AA` | Basilisk V3 Pro USB | USB 有线 / 双模锂电（支持充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00AB` | Basilisk V3 Pro Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00CC` | Basilisk V3 Pro 35K USB | USB 有线 / 双模锂电（支持充电状态） | 35,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00CD` | Basilisk V3 Pro 35K Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 35,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00D6` | Basilisk V3 Pro 35K Phantom USB | USB 有线 / 双模锂电（支持充电状态） | 35,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00D7` | Basilisk V3 Pro 35K Phantom | 2.4G 无线 / 锂电（支持电量与充电状态） | 35,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00B9` | Basilisk V3 X HyperSpeed | 2.4G 无线 / 干电池（跳过充电查询） | 18,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00D3` | Basilisk Mobile USB | USB 有线 / 双模锂电（支持充电状态） | 18,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00D4` | Basilisk Mobile Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 18,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0085` | Basilisk V2 | 纯 USB 有线（无电池） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0086` | Basilisk Ultimate USB | USB 有线 / 双模锂电（支持充电状态） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0088` | Basilisk Ultimate Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0083` | Basilisk X HyperSpeed | 2.4G 无线 / 干电池（跳过充电查询） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0064` | Basilisk | 纯 USB 有线（无电池） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0065` | Basilisk Essential | 纯 USB 有线（无电池） | 6,400 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |

### 眼镜蛇系列（Cobra）（5 个 PID）

| PID | 设备名称 | 连接与供电 | 最高 DPI | 最高回报率与协议 | 接收器 LED / 高级 SPI 门控 |
|---|---|---|---|---|---|
| `0x00A3` | Cobra | 纯 USB 有线（无电池） | 8,500 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00AF` | Cobra Pro USB | USB 有线 / 双模锂电（支持充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00B0` | Cobra Pro Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00DA` | Cobra HyperSpeed USB | USB 有线 / 双模锂电（支持充电状态） | 26,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00DB` | Cobra HyperSpeed | 2.4G 无线 / 锂电（支持电量与充电状态） | 26,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |

### 那伽梵蛇系列（Naga）（8 个 PID）

| PID | 设备名称 | 连接与供电 | 最高 DPI | 最高回报率与协议 | 接收器 LED / 高级 SPI 门控 |
|---|---|---|---|---|---|
| `0x00A7` | Naga V2 Pro USB | USB 有线 / 双模锂电（支持充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00A8` | Naga V2 Pro Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00B4` | Naga V2 HyperSpeed | 2.4G 无线 / 干电池（跳过充电查询） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x008F` | Naga Pro USB | USB 有线 / 双模锂电（支持充电状态） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0090` | Naga Pro Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0096` | Naga X | 纯 USB 有线（无电池） | 18,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x008D` | Naga Left-Handed (2020) | 纯 USB 有线（无电池） | 20,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0067` | Naga Trinity | 纯 USB 有线（无电池） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |

### 八岐大蛇 / Pro Click / 独立 8K 接收器与底座（12 个 PID）

| PID | 设备名称 | 连接与供电 | 最高 DPI | 最高回报率与协议 | 接收器 LED / 高级 SPI 门控 |
|---|---|---|---|---|---|
| `0x0094` | Orochi V2 Wireless | 2.4G 无线 / 干电池（跳过充电查询） | 18,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0095` | Orochi V2 Bluetooth | 蓝牙无线 / 干电池（跳过充电查询） | 18,000 | 125 Hz 固定只读（蓝牙） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00E0` | Orochi V2 (2026) Wireless | 2.4G 无线 / 干电池（跳过充电查询） | 18,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器；干电池标识待公开库实机确认 |
| `0x0080` | Pro Click USB | USB 有线 / 双模锂电（支持充电状态） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0077` | Pro Click Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x009A` | Pro Click Mini | 2.4G 无线 / 干电池（跳过充电查询） | 12,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00D0` | Pro Click V2 USB | USB 有线 / 双模锂电（支持充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00D1` | Pro Click V2 Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00C7` | Pro Click V2 Vertical USB | USB 有线 / 双模锂电（支持充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00C8` | Pro Click V2 Vertical | 2.4G 无线 / 锂电（支持电量与充电状态） | 30,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x00B3` | HyperPolling Wireless Dongle | 独立 8K 接收器/底座（无线代理） | 35,000 | 8000 Hz（原生 V2 协议，禁止回退旧写包） | 35K DPI 受配对鼠标限制；支持接收器 LED；允许 0B:86 Livehook 探测 |
| `0x00A4` | Mouse Dock Pro | 独立 8K 接收器/底座（无线代理） | 35,000 | 8000 Hz（原生 V2 协议，禁止回退旧写包） | 35K DPI 受配对鼠标限制；支持接收器 LED；允许 0B:86 Livehook 探测 |

### 经典与早期型号（Mamba / Lancehead / Atheris / Abyssus）（7 个 PID）

| PID | 设备名称 | 连接与供电 | 最高 DPI | 最高回报率与协议 | 接收器 LED / 高级 SPI 门控 |
|---|---|---|---|---|---|
| `0x006C` | Mamba Elite | 纯 USB 有线（无电池） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0073` | Mamba Wireless USB | USB 有线 / 双模锂电（支持充电状态） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0072` | Mamba Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0070` | Lancehead Wireless USB | USB 有线 / 双模锂电（支持充电状态） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x006F` | Lancehead Wireless | 2.4G 无线 / 锂电（支持电量与充电状态） | 16,000 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x0062` | Atheris | 2.4G 无线 / 干电池（跳过充电查询） | 7,200 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
| `0x006B` | Abyssus Essential | 纯 USB 有线（无电池） | 7,200 | 1000 Hz（自动探测 V2 / 经典协议） | 无接收器 LED；屏蔽旧版 SPI 寄存器 |
