# ViperV4ProConfig

**Windows x64 · Stable `v1.1.1` / Pre-release `v1.1.2-rc1`** | [Releases](https://github.com/qimosakuyu/ViperV4ProConfig/releases)

Standalone, zero-bloat Win32 configuration utility for **Razer Viper V4 Pro** (`0x00E5` USB / `0x00E6` Wireless) and Razer gaming mice, built on the `RazerConfig` Win32 HID transport.

> **Offline Verification Notice**: All automated build, mock-transport, and protocol tests run strictly offline without touching physical USB/HID hardware (`physical_flash_verified: false`).

## Attribution & License

Focus Pro 50K Gen-3 sensor register map, `0B:86` Flash persistence (`op=3` / `op=4`), and Frame Sync protocol are originally authored by:
- **Qiye-Theideamaker & loannes** — [ViperV4Pro-OpenConfig](https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)（共同作者 / Co-authors: Qiye-Theideamaker & loannes）

This repository is distributed under the **Non-Commercial, No-Repost, Attribution-Required License** (see `LICENSE`).

## Key Features

- **Viper V4 Pro (Focus Pro 50K Gen-3, `0x00E5` / `0x00E6`)**:
  - Live `0B:86` SPI tuning (`op=1` write / `op=2` read with readback verification) for Frame Rate presets, Deadzone, Landing, Rest Disable, and 16K Overclock / Frame Sync control.
  - Onboard Flash persistence (`op=3` 6-byte write/clear, `op=4` 7-byte read with strict `out[6] <= 4` validation).
  - Native 50,000 DPI (1-DPI step), 8000 Hz HyperPolling V2, 26-level asymmetric LOD (`0B:05/85`), Dynamic Sensitivity curves, and receiver LED control.
- **Multi-Sensor Safety Matrix**:
  - **Focus Pro Gen-1/Gen-2 (`DEV_SPI_ALLOW`)**: Full `0B:86` SPI & Frame Sync support on verified Focus Pro models.
  - **8K Proxy Receivers (`0x00B3` / `0x00A4`)**: Dynamic `probeSensorHook()` verification gate (`proxySpiVerified`) — never unlocks raw SPI unconditionally.
  - **PAW3399 (`DEV_SPI_PAW3399`: `007A/7B/7C/7D/84/91`)**: Whitelisted `0D:48` Motion Sync, `00:40` Rest Disable, and `07:42` FPS presets.
  - **Focus X 26K (`DEV_SPI_FOCUSX26K`: `00C4/00C5`)**: Whitelisted `00:40` Rest Disable and `07:42` + `06:62` FPS presets.
  - **PMW3389 (`DEV_SPI_PMW3389`: `0x0078` Viper)**: Whitelisted bank-0 (`reg < 0x7F`) access for Rest Disable (`0x10`), Angle Tune (`0x11`), Angle Snap (`0x42`), and Lift Config (`0x63`).
  - **Unknown VID `0x1532` PIDs**: Strictly read-only at the transport layer (zero write packets emitted).

## Offline Build & Verification (Windows)

Requires MinGW-w64 / GCC, TCC, or Zig (`gcc / tcc / zig`) in `PATH` and PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

`build.ps1` compiles `ViperV4ProConfig.exe` and runs the full offline suite (`check-settings`, `check-transport`, `check-pid-matrix`, `check-polling`, and `--selftest --en` / `--selftest --zh`) with mocked HID transport.

---

## 中文说明

**ViperV4ProConfig** 是面向 **雷蛇毒蝰 V4 Pro**（`0x00E5` 有线 / `0x00E6` 无线）及多款雷蛇鼠标的独立轻量 Win32 驱动工具，无需安装雷云即可管理 DPI、回报率、非对称静默高度、按键映射与传感器高级参数。

- **协议致谢**：Focus Pro 50K Gen-3 传感器寄存器映射、`0B:86` Flash 持久化（`op=3`/`op=4`）与帧同步协议原作者为 **Qiye-Theideamaker & loannes**（`ViperV4Pro-OpenConfig`），本仓遵循署名、非商用、禁止二次搬运协议（详见 `LICENSE`）。
- **传感器分级门禁**：
  - `0x00E5 / 0x00E6`（Focus Pro 50K Gen-3）：支持 6 字节统一 `op=3` 写入/清除持久化、`op=4` 读取越界校验及写后回读核验。
  - `0x00B3 / 0x00A4`（8K 代理接收器）：取消无条件 SPI 放行，改为 `probeSensorHook` 动态探测通过后才解锁。
  - `PAW3399`（6 款 PID）、`Focus X 26K`（`00C4/00C5`）、`PMW3389`（`0078`）：分别按独立能力位与寄存器白名单精准放行，未登记 PID 传输层默认只读。
- **离线构建与自检**：在仓库根目录运行 `powershell -ExecutionPolicy Bypass -File .\build.ps1`，全流程使用离线 Mock 传输层，不触碰任何物理鼠标硬件。

<!-- LEGAL-NOTICE:START -->
## 安全红线与免责声明 / Safety Redline & Disclaimer
- **使用前自检 / Pre-Use Check**：修改底层寄存器前请先导出配置备份；知晓非官方工具可能影响保修，风险自担。
- **非官方与零原厂二进制 / Non-Affiliation & No Binaries**：独立社区研究项目，与 Razer Inc. 及 PixArt Imaging 无隶属关系，不含亦不分发任何受版权保护的原厂固件镜像；依据本仓 [LICENSE](LICENSE)（非商用许可）按原样（AS-IS）提供，反作弊与赛事合规由用户自负。
- **免费防骗 / Free & Anti-Scam**：完整源码与脚本均在 GitHub 免费获取，严禁商用与二手平台付费倒卖；作者不提供付费售后，请警惕二次打包篡改。
- **权利人通道与完整条款 / Contact & Full Terms**：权利人如有异议请通过 [GitHub Issues](https://github.com/qimosakuyu/ViperV4ProConfig/issues) 联系核实处理；完整条款见 [DISCLAIMER.md](https://github.com/qimosakuyu/qimosakuyu/blob/main/DISCLAIMER.md)。
<!-- LEGAL-NOTICE:END -->
