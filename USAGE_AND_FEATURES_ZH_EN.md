# ViperV4ProConfig 毒蝰 V4 Pro 独立纯 C 轻量驱动
> ViperV4ProConfig — Standalone Pure-C Win32 Driver for Razer Viper V4 Pro

## 1. 仓库定位与硬件范围 / Overview & Hardware Scope

- **适用型号 / Supported Models**: Razer Viper V4 Pro（毒蝰 V4 Pro），USB PID 0x00E5 / 无线 PID 0x00E6 / Razer Viper V4 Pro (USB PID 0x00E5 / Wireless PID 0x00E6)
- **光学传感器 / Optical Sensor**: Focus Pro 50K Gen-3 (Chip ID 0x5A)
- **配套仓库 / Companion Repo**: https://github.com/qimosakuyu/ViperV4ProFirmwareTools
- **开源协议 / License**: 原样保留原作者 Qiye-Theideamaker & loannes 的非商用/禁止转卖/署名协议（LICENSE），底层 RazerConfig 框架遵循非商用个人使用与实质衍生协议（Non-Commercial Personal Use & Substantive Derivative License） (Preserves Qiye-Theideamaker & loannes Non-Commercial, No-Repost, Attribution-Required License (LICENSE) verbatim; base RazerConfig Win32 framework follows the Non-Commercial Personal Use & Substantive Derivative License)
- **开源致谢 / Upstream Attribution**: Focus Pro 50K Gen-3 0B:86 协议、寄存器表、Block_A102 板载持久化与 40 脉冲 Frame Sync 方案源自原作者 Qiye-Theideamaker & loannes（https://github.com/Qiye-Theideamaker & loannes/ViperV4Pro-OpenConfig）。致敬开源。
  - *EN*: Focus Pro 50K Gen-3 0B:86 protocol, register map, Block_A102 Flash persistence, and 40-pulse Frame Sync are derived from original author Qiye-Theideamaker & loannes (https://github.com/Qiye-Theideamaker & loannes/ViperV4Pro-OpenConfig).

## 2. 功能详解（开/关对比 + 专业术语 + 大白话 + English）

### 2.1 0B:86 实时 SPI 寄存器通道 / 0B:86 Livehook SPI Bridge

- **开了有什么用（ON）**: 刷入魔改解放固件：在原厂固件的厂商自定义 HID 命令 0B:86 上挂载安全白名单转发钩子，允许开源驱动实时读取和微调光学传感器底层寄存器，同时完整保留原厂无线/有线协议与雷云基础兼容。
- **关了有什么用（OFF）**: 刷回离线合成的官方回滚包（Stock Rollback）：保留经离线字节核对的雷蛇官方原版代码段，并递增版本号以绕过降级拦截（未做真机实测，实机降级恢复需自行验证）。
- **专业术语说明**: 通过离线二进制差分与 Thumb/ARM 机器码注入，在 MCU 的 HID 报告分派路径中拦截 0B:86 私有子命令并路由至片上 SPI 传感器读写接口（带安全白名单与状态码校验）；配套回滚包仅保留原厂原始代码段并微调版本号以便官方刷写器覆盖还原。
- **大白话说明**: 官方固件把传感器很多隐藏开关锁死了，不让软件改。刷入魔改固件相当于给鼠标开了一扇带白名单的安全后门，让我们自己的轻量纯 C 驱动能直接调底层开关；不想玩了可用提前生成的回滚包退回原厂代码段（切勿拿唯一主力鼠标盲刷未经真机验证的实验固件）。
- **English Guide**: **Unlocked Livehook Firmware:** Injects a whitelisted 0B:86 HID-to-SPI bridge into the stock MCU firmware so lightweight open-source drivers can tune sensor registers directly without breaking stock USB/RF functions. **Stock Rollback:** Restores offline-verified stock firmware code sections (physical rollback unverified on hardware).

### 2.2 40 脉冲帧同步 / 16K 锁频 / 自由异步 / Frame Sync, 16K Lock & Free Async

- **开了有什么用（ON）**: 开启 Frame Sync（帧同步）或 16K 锁频：通过底层 SPI 寄存器强制传感器内部图像采集帧率与无线/有线回报节拍锁定，或锁死在 16000 FPS 高帧率，消除传感器动态降频带来的手感发飘。
- **关了有什么用（OFF）**: 切回 Free Async（自由异步）或 Stock Reset（恢复原厂）：恢复传感器原厂自适应变频策略，静态或慢速移动时自动降帧省电，无线续航回到官方水平。
- **专业术语说明**: 直接写入光学传感器内部帧率控制与同步寄存器（如 Focus Pro 50K Gen-3 的 24:0x40/0x41/0x46 + 6:0x53 配合 40-pulse 软重训，或 PAW3950 的帧率/同步寄存器组），解除原厂固件为功耗做的动态降帧限制，保证高速甩枪与微调起始阶段维持恒定帧率与零相位漂移。
- **大白话说明**: 原厂鼠标为了省电，你手慢下来时传感器会偷偷降帧，突然甩枪那一瞬间偶尔会有轻微滞后感。开了帧同步或 16K 锁频就是让传感器一直保持满血高帧率待命，急停微调更脆；关了/恢复原厂就更省电。
- **English Guide**: **Frame Sync / 16K Lock ON:** Locks the optical sensor's internal capture rate to the polling cadence (using 40-pulse soft-retrain on Gen-3) or pins it at 16,000 FPS to eliminate dynamic downclocking latency. **Free Async / Stock Reset:** Restores adaptive factory frame-rate scaling for maximum wireless battery life.

### 2.3 独立传感器 FPS 锁定（含防掉帧保护） / Independent Sensor FPS Override (with Guard)

- **开了有什么用（ON）**: 开启独立传感器 FPS：手动指定传感器底层扫描帧率（且驱动强制要求目标 FPS 不低于当前回报率 targetFps >= curPollingHz），兼顾恒定手感与可控功耗。
- **关了有什么用（OFF）**: 关闭覆盖（原厂自动）：交给传感器内部固件按移动速度自动升降扫描帧率。
- **专业术语说明**: 通过传感器帧周期寄存器覆写固定扫描频率。驱动层内置安全护栏（targetFps >= curPollingHz），防止传感器帧率低于 USB/RF 回报率引发零位移空包（Empty Reports）与频谱混叠。
- **大白话说明**: 可以自己定传感器每秒拍多少张路面照片，不用非得拉满 16K 费电，也不会被原厂乱降频。驱动自带保护，不让你把帧率设得比回报率还低，防止出现假高回报率空包。
- **English Guide**: **ON:** Pins sensor capture FPS to a chosen fixed value while enforcing targetFps >= curPollingHz in the driver to prevent empty reports or aliasing. **OFF:** Lets the sensor dynamically scale FPS with hand speed.

### 2.4 板载 Flash 掉电持久化 / Onboard Flash Persistence (Block_A102)

- **开了有什么用（ON）**: 点击写入 Flash（op=3 保存）：把当前所有 Gen-3 底层寄存器参数永久烧录进鼠标主控的 Block_A102 扇区；拔线、关机、换电脑、不开任何驱动都会自动生效。
- **关了有什么用（OFF）**: 不写 Flash（仅 RAM 临时生效）或点击清除（op=3 0xFF）：只做临时测试，鼠标重启或断电后自动恢复出厂默认，安全试错零风险。
- **专业术语说明**: 通过魔改固件新增的 0B:86 op=3/op=4 指令，将打包后的寄存器配置结构体（flags/deadzone/landing/fpsOverride）写入主控片上 Flash 的 Block_A102 保留块（含 0xA5 有效魔数），每次 MCU 上电或传感器复位后由固件自动重放。
- **大白话说明**: 普通改寄存器关机就没了；开了板载持久化就是直接写进鼠标肚子里，去网吧、换电脑、彻底关掉驱动，你的魔改参数照样全生效。想试手感时先别写 Flash，试满意了再点保存。
- **English Guide**: **Save to Flash (op=3):** Permanently stores Gen-3 register overrides in MCU onboard Flash (Block_A102, magic 0xA5) so settings survive power cycles, reboots, and driver-free PCs. **RAM-Only / Clear (op=3 0xFF):** Safe temporary testing that resets to stock on reboot.

### 2.5 直线修正 / Angle Snapping

- **开了有什么用（ON）**: 开启直线修正：传感器内部算法会把接近水平或垂直的轻微手抖拉直，画直线、拉横向爆头线更稳。
- **关了有什么用（OFF）**: 关闭直线修正（FPS 推荐）：100% 输出真实手部微调轨迹，斜向微调和精细跟枪完全不被算法干预。
- **专业术语说明**: 使能光学传感器内部直线预测滤波器（如 Gen-3 寄存器 0:0x56 写入 0x0D，关闭为 0x00），对低幅值正交轴分量施加抑制阈值以拟合水平/垂直直线。
- **大白话说明**: 开了以后系统会帮你把歪一点的横线/竖线强行掰直，适合绘图或只拉纯水平线；但打 FPS 精细跟枪和斜着拉枪时会感觉被吸附发黏，竞技玩家默认关掉。
- **English Guide**: **ON:** Enables on-sensor straight-line prediction (e.g., Gen-3 reg 0:0x56 = 0x0D) to smooth out minor vertical/horizontal wobble. **OFF (Recommended for FPS):** Raw unmodified 1:1 tracking with zero line magnetism.

### 2.6 禁用传感器休眠 / Disable Sensor Rest Mode

- **开了有什么用（ON）**: 开启禁用休眠：传感器永不进入 Rest1/Rest2/Rest3 低功耗降频态，架枪几秒不动再瞬间拉枪零唤醒延迟。
- **关了有什么用（OFF）**: 关闭禁用休眠（原厂默认）：鼠标静止片刻后自动降频休眠，大幅延长无线续航，轻微移动即可唤醒。
- **专业术语说明**: 置位光学传感器休眠禁止标志位（如 Gen-3 寄存器 0:0x40 bit7，或 PAW3950 对应 Run/Rest 控制位），阻止内部状态机从 Run 态切入低帧率 Rest 态，彻底消除静止架点后的首帧唤醒延迟。
- **大白话说明**: 打狙架点不动时，原厂鼠标过一会儿会让传感器打个盹，突然出人拉枪那一下会慢半拍。开了禁用休眠就是让传感器一直瞪大眼睛不睡觉，架枪秒拉最跟手；代价是无线掉电会明显变快。
- **English Guide**: **ON:** Forces the sensor to stay in active Run mode (e.g., Gen-3 reg 0:0x40 bit7), eliminating wake-up lag after holding an angle stationary. **OFF (Stock):** Allows automatic Rest1/2/3 sleep states for much longer wireless battery life.

### 2.7 CPI 降档控制 / CPI Downshift Control

- **开了有什么用（ON）**: 关闭/抑制 CPI 自动降档：防止传感器在特定低速或高 DPI 工况下内部切换分频档位，保证整个速度区间内分辨率与响应一致。
- **关了有什么用（OFF）**: 维持原厂 CPI 降档策略：保持雷蛇出厂默认的内部动态分辨率/功耗管理行为。
- **专业术语说明**: 控制光学传感器内部 CPI 动态降档/分频控制位（如 Gen-3 寄存器 5:0x44 bit6），抑制低速或过渡区间的内部档位切换引起的微小灵敏度非线性变化。
- **大白话说明**: 防止传感器在慢速微调时自己悄悄换挡导致手感忽快忽慢。追求极致一致手感的玩家建议禁用降档；日常使用保持原厂即可。
- **English Guide**: **Force Off / Disable Downshift:** Prevents internal sensor CPI divider shifts across speed transitions for uniform micro-adjustment feel (e.g., Gen-3 reg 5:0x44 bit6). **Stock:** Retains factory dynamic management.

### 2.8 死区阈值 / Deadzone (Focus Pro 50K Gen-3)

- **开了有什么用（ON）**: 设为 Low (0x20) 或 High (0x28)：过滤极微小的传感器底噪或桌面震动，防止高敏下光标静止微颤。
- **关了有什么用（OFF）**: 设为 Off (0x00，推荐)：完全关闭死区过滤，哪怕 1 个 Count 的极细微压枪与微调也立刻响应。
- **专业术语说明**: 写入 Focus Pro 50K Gen-3 寄存器 6:0x6B（掩码 0x3F）：0x00=关闭，0x20=低死区，0x28=高死区。用于滤除亚像素光学噪声或高增益表面抖动。
- **大白话说明**: 死区就是把特别小的手抖直接当成没动。除非你的鼠标垫反光太强导致手不动光标自己颤，否则打 FPS 一定要关掉（0x00），这样极细微的拉枪才不会发涩。
- **English Guide**: **Low (0x20) / High (0x28):** Filters tiny micro-movements/surface noise via Gen-3 reg 6:0x6B (mask 0x3F). **Off (0x00, Recommended):** Immediate 1-count micro-adjustment response.

### 2.9 着陆响应 / Landing Response (Focus Pro 50K Gen-3)

- **开了有什么用（ON）**: 切换零阻尼裸感（00/00）或 V3P 干脆档（02/02）：削弱原厂落地阻尼，抬鼠回落瞬间更干脆跟手。
- **关了有什么用（OFF）**: 默认原厂柔稳档（02/20）：保持 Focus Pro 50K Gen-3 出厂标定的落地恢复与防跳抑制。
- **专业术语说明**: 联合写入 Gen-3 寄存器 12:0x4D 与 24:0x54（支持 00/00 零阻尼裸感、02/02 V3P 干脆档、02/20 V4P 原厂柔稳档），精细调节传感器重新贴近表面时的表面锁定门槛与恢复滤波。
- **大白话说明**: 专门管抬起鼠标再放回垫子那一瞬间的手感。原厂默认是 02/20 柔稳防跳，觉得偏黏可以切 02/02 或 00/00 裸感试试。
- **English Guide**: **Tuned (00/00 Zero-Damping or 02/02 V3P Crisp):** Reduces factory landing damping via Gen-3 regs 12:0x4D + 24:0x54 for snappier touchdown feel. **Stock (02/20 Soft):** Factory V4 Pro landing calibration.

### 2.10 回报率 / Polling Rate (125Hz - 8000Hz)

- **开了有什么用（ON）**: 提高回报率（如 2000Hz / 4000Hz / 8000Hz）：鼠标向电脑汇报坐标的间隔缩短（8000Hz 为 0.125ms 一次），高刷显示器下准星拖影与输入抖动更小。
- **关了有什么用（OFF）**: 降低回报率（如 1000Hz / 500Hz）：USB 中断占用与 CPU 唤醒频率大幅下降，无线鼠标续航显著变长，老游戏或弱 CPU 不易掉帧。
- **专业术语说明**: 控制 USB HID 中断端点或 2.4GHz 接收器的轮询周期（1000Hz=1.0ms，4000Hz=0.25ms，8000Hz=0.125ms）。高轮询率可压缩采样与帧提交之间的相位量化误差，但对主机 USB 控制器中断调度和无线射频发射占空比要求更高。
- **大白话说明**: 数字越高，鼠标往电脑传坐标越勤快，高刷屏甩枪更丝滑；但越费电、也更吃 CPU。无线日常 2000Hz/4000Hz 最均衡，1000Hz 最省电稳妥，8000Hz 适合高配高刷硬核 FPS。
- **English Guide**: **Higher (2000Hz–8000Hz):** Shortens USB/RF report intervals down to 0.125ms for lower input jitter on high-refresh monitors, at the cost of higher CPU interrupt load and faster wireless battery drain. **Lower (500Hz–1000Hz):** Maximizes battery life and game compatibility with minimal CPU overhead.

### 2.11 DPI / CPI 档位与独立 X/Y 轴 / DPI Stages & Independent X/Y

- **开了有什么用（ON）**: 启用多档位或独立 X/Y DPI：可一键切换桌面/游戏灵敏度，或分别微调横向（X）与纵向（Y）灵敏度，压枪与横向拉枪手感互不干扰。
- **关了有什么用（OFF）**: 单档位且锁定 X=Y：防误触切档，横纵移动比例严格 1:1，肌肉记忆最稳定。
- **专业术语说明**: 配置光学传感器每英寸计数分辨率（Counts Per Inch）及水平/垂直轴独立缩放寄存器。高原生 DPI（如 1600/3200）配合较低游戏内灵敏度可降低微小位移时的角分辨率量化阶梯感（Pixel Skipping）。
- **大白话说明**: DPI 就是鼠标移一英寸光标走多少格。开独立 X/Y 可以让上下压枪和左右拉枪速度分开调；怕误触切速度就只留 1 个档位、X 和 Y 保持一样。
- **English Guide**: **ON (Multi-Stage / Split X-Y):** Enables quick sensitivity switching and independent horizontal/vertical scaling for recoil control. **OFF (Single Stage, X=Y):** Prevents accidental DPI switches and preserves strict 1:1 muscle memory.

### 2.12 抬鼠高度与非对称中止 / Lift-Off Distance (LOD) & Asymmetric Cut-Off

- **开了有什么用（ON）**: 设为低档（1mm）或开启非对称中止：抬起鼠标复位时传感器更快停止追踪，且放下（Landing）高度可单独设得更低，减少抬鼠二次落点时的准星微跳。
- **关了有什么用（OFF）**: 设为默认/高档或关闭非对称中止：对粗糙布垫、玻璃垫或厚脚贴兼容性最好，不会出现快速扫鼠时突然断触丢帧。
- **专业术语说明**: 调节传感器光学表面检测阈值（Lift-Off / Landing Cut-Off Height）。非对称中止允许抬起停止追踪距离大于落下恢复追踪距离，从而抑制高速抬放复位阶段的伪位移脉冲。
- **大白话说明**: 低 LOD 让鼠标一离开垫子就立刻停住，抬鼠回中不飘准星；但垫子表面纹理特殊或脚贴太厚时，调太低可能断触，关掉非对称或调高一档就稳了。
- **English Guide**: **Low / Asymmetric ON:** Stops tracking immediately on lift and delays re-engagement on landing to prevent cursor jitter during mouse resets. **Default / Asymmetric OFF:** Best surface tolerance for textured pads, glass pads, or thicker skates.

### 2.13 传感器角度校准 / Sensor Rotation (Angle Tuning)

- **开了有什么用（ON）**: 设置旋转角度（如 -10° 到 +10°）：补偿每个人握鼠标时手腕自然偏斜的角度，让水平扫鼠轨迹真正贴合屏幕水平线。
- **关了有什么用（OFF）**: 设为 0°（原厂默认）：按传感器物理安装方向直接输出坐标。
- **专业术语说明**: 在固件或驱动管线中对原始 (dX, dY) 位移矢量施加二维旋转矩阵变换，修正握姿倾角带来的横向扫动斜率偏差。
- **大白话说明**: 很多人握鼠标其实微微歪着几度，横着拉枪准星会斜着往上或往下飘。调一下角度校准就能把歪掉的拉枪线掰平；习惯原始手感的保持 0 度即可。
- **English Guide**: **Non-Zero Angle:** Applies a 2D rotation correction to raw (dX, dY) motion to compensate for natural wrist tilt. **0° (Off):** Raw physical sensor orientation.

### 2.14 无线休眠与低电量模式 / Wireless Sleep & Low-Power Threshold

- **开了有什么用（ON）**: 设置较短休眠时间与合理低电量阈值：离开电脑时自动省电，电量告急时提醒充电。
- **关了有什么用（OFF）**: 拉长休眠时间或关闭低电降频：避免打游戏暂停间隙突然休眠或低电量时性能被偷偷砍半。
- **专业术语说明**: 配置无线鼠标 MCU 进入深度休眠的空闲超时（分钟）以及触发低电量节电模式的电池百分比阈值。
- **大白话说明**: 管鼠标闲着多久开始睡觉、剩多少电开始省电。打排位怕切出去回个消息鼠标睡着，就把休眠时间拉长点。
- **English Guide**: **Configured:** Balances wireless battery endurance with idle timeout and low-battery alerts. **Extended / High Threshold:** Prevents unintended sleep or power-saving throttling mid-match.

### 2.15 本地配置档与离线自检 / Local Profiles & Offline Diagnostics

- **开了有什么用（ON）**: 使用多套配置档与 --selftest：不同游戏一键切换整套参数，并可随时导出诊断日志排查通信问题。
- **关了有什么用（OFF）**: 单配置即开即用：改完直接关闭软件，零后台常驻进程、零内存占用。
- **专业术语说明**: 纯 Win32 C 单文件架构（约 310KB，无 .NET/Electron/常驻服务），支持本地配置持久化与无硬件离线自检（--selftest --zh / --en）。
- **大白话说明**: 整个驱动就是一个两百多 KB 的小单文件，不装雷云、不开后台服务、不占内存。调完直接关掉就行，也能存几套方案给不同游戏切着用。
- **English Guide**: **Zero-Bloat Standalone EXE (~310 KB):** Pure Win32 C with no background daemon, no telemetry, multi-profile save/load, and built-in offline diagnostics (--selftest).

## 3. 使用说明与安全回滚 / Usage & Safe Rollback Guide

### 中文使用步骤
1. 从本仓库 GitHub Releases 下载最新可执行文件，先核对 SHA-256 校验值。
2. 退出雷云（Razer Synapse）及相关后台服务，避免双驱动争抢 HID 句柄。
3. 双击运行轻量驱动；基础参数（DPI、回报率、LOD、角度校准等）在原厂固件上直接可用；底层 SPI 寄存器 / 帧同步 / 板载持久化需先刷入配套解放固件。
4. 调完参数后可直接关闭窗口，驱动零后台常驻；如需离线自检，可在终端执行 `--selftest --zh` 或 `--selftest --en`。

### English Quick Start
1. Download the latest executable from GitHub Releases and verify its SHA-256 checksum.
2. Exit Razer Synapse and background helper services to prevent HID handle contention.
3. Launch the standalone executable. Standard settings (DPI, polling rate, LOD, rotation) work on stock firmware; low-level SPI tuning, Frame Sync, and Flash persistence require the paired unlocked firmware.
4. Close the window after applying settings—zero background processes remain. Run `--selftest --en` in a terminal for offline verification.

> **验证说明 / Verification Notice**: 所有构建、反汇编/模拟测试及校验均在离线环境完成；未标注实机验证的版本默认 `physical_confirmation: false`，刷机前请务必保留对应官方回滚包。 / All builds, emulation tests, and checksum audits are performed offline; unless explicitly stated otherwise, `physical_confirmation: false`—always keep the stock rollback package on hand.

## 4. 为什么没有 20K 锁相档？以及毒蝰 V4 Pro vs 毒蝰 V3 Pro 深度对比
## 4. Why 16K Is the PLL Ceiling & Viper V4 Pro vs Viper V3 Pro Comparison

### 4.1 能不能强行写 20,000 FPS（20K）？大白话实话实说
- **硬结论**：在锁相模式（Frame Sync）下**不能**写 20K，16K 已经是 Focus Pro 50K Gen-3 芯片 `b24:0x41` 锁相分频器的物理天花板。
- **专业原因**：V4 Pro 的锁相基准拍本身就是 16K（由原厂 `ModeA_8K` 发 40 个 `125 µs` 硬件脉冲锁相训练得出），`b24:0x41` 是 2 的幂次分频寄存器：`0x10`=16K（不分频，已到顶）、`0x11`=8K（/2）、`0x12`=4K（/4）、`0x13`=2K（/8）、`0x14`=1K（/16）。它下面没有 20K 对应的分频档，硬写未定义字节只会让锁相环失锁、光标乱跳。
- **想突破 16K 锁相上限的正确玩法**：开启 **自由异步高响应（Free Async）**（关掉 `b24:0x40`/`b24:0x46` 锁相，通过 `b7:40` 事务把 `b6:0x53` 设为 `0x01`），再把静止死区设 `0x00`、落地平滑设 `00/00`、关掉 CPI 降档。这样传感器彻底脱离 16K 锁相框，按芯片原生高响应周期自由冲刺。
- **English Summary**: On Focus Pro 50K Gen-3, `b24:0x41` is a power-of-2 divider on a 16K base (`0x10`=16K max, `0x11`=8K, `0x12`=4K, `0x13`=2K, `0x14`=1K). Writing an undefined value for 20K breaks PLL lock. To go beyond 16K lock, use **Free Async** (`b6:0x53=0x01`) with `0x00` deadzone and `00/00` landing.

### 4.2 毒蝰 V4 Pro（Gen-3）vs 毒蝰 V3 Pro（PAW3950）大白话 + 专业对比

| 对比维度 | 毒蝰 V3 Pro (00C0/00C1) | 毒蝰 V4 Pro (00E5/00E6) | 大白话差距 |
| --- | --- | --- | --- |
| 光学传感器 | Focus Pro 35K Gen-2 (PAW3950) | Focus Pro 50K Gen-3 (Chip ID 0x5A) | 换代新芯片，V3 的 `b7:42`/`b13:48` 寄存器在 V4 上全失效 |
| 帧同步实现 | 魔改固件用 nRF52840 GPIOTE+PPI+TIMER4 闭环调 `07:42` 周期 | 原厂内置 40 拍 `125 µs` 硬件脉冲锁相，魔改单字节切 `b24:0x41=0x10` 即 16K | V3 靠外挂软闭环追节奏；V4 原厂自带硬件锁相，切换更干脆 |
| 掉电持久化 | 0B:86 寄存器改完在 RAM 生效，断电/换电脑需重下发 | 复用原厂 `Block_A102 +0x34..+0x3B`（CRC16 保护）写片上 Flash | V4 改完刻进鼠标肚子里，关机/去网吧不开驱动全保留 |
| 原厂出厂手感 | 死区 `0x20`，无重度落地平滑，出厂偏脆 | 死区 `0x28`，重度落地平滑 `12:4D=02 / 24:54=20`，出厂偏柔偏黏 | 很多人觉得 V4 刚拆封比 V3 黏，把死区改 `0x20`、落地改 `02/02` 秒变 V3 手感，全改 `0` 就是极限裸感 |
| 最高原生 DPI | 35,000 DPI | 50,000 DPI（反汇编实证原生支持 1-DPI 步进） | V4 支持 1 步进精准对齐灵敏度 |
| 固件安全边界 | nRF52840 直接刷写，无双槽 | MCUboot 双槽自动 swap（仅 SHA-256 TLV），接收器纯原厂不动 | V4 有官方双槽护体，回滚更稳 |

### 4.3 四档大白话手感抄作业（推荐直接按需求选）
1. **原厂柔稳（死区 0x28 / 落地 02-20）**：最像刚拆封的 V4 Pro，压枪稳、不挑垫子。
2. **V3 Pro 经典手感（死区 0x20 / 落地 02-02 + 关降档）**：去掉 V4 发黏感，最接近毒蝰 V3 Pro 干脆手感。
3. **16K 极脆锁相（死区 0x00 / 落地 02-02 + 关降档 + 16K 锁相）**：跟枪最稳同时起手最脆，打瓦/CS/Apex 主力推荐。
4. **自由异步零阻尼裸感（死区 0x00 / 落地 00-00 + 关降档 + 自由异步）**：彻底解开锁相与平滑，原始冲劲拉满，适合极致裸感玩家。
<!-- PRESET_PLAIN_GUIDE -->
<!-- PRESET_ROLES_AND_16K_WHY -->
### 一眼看懂：哪档最强、哪档最省电、哪档最兼顾？ / At a Glance: Strongest vs Battery vs Balanced

| 定位标签 / Role | 对应预设 / Preset | 一句话结论 / Why |
| --- | --- | --- |
| **最省电 / Best Battery** | **① V4P 原厂柔稳** | 保留原厂自适应降帧与休眠策略，续航与官方原厂策略基本持平，玻璃垫/震动桌面最稳。 |
| **最兼顾（手感+续航）/ Best Balance** | **② V3P 经典干脆** | 去掉 V4 Pro 发黏的厚重落地平滑（02/02）并关掉 CPI 降档，手感秒变毒蝰 V3 Pro 干脆味，同时不开 16K 高频，续航几乎不掉。 |
| **性能解放最强（锁相天花板·主力推荐）/ Strongest Locked** | **③ 16K 极脆锁相** | 死区归零 + 关降档 + 拉满芯片锁相物理天花板 16,000 FPS，长跟枪均匀度与急停跟手度综合最强；代价是无线掉电明显加快。 |
| **性能解放最强（破锁相原始冲劲）/ Strongest Raw Uncapped** | **④ 自由异步裸感** | 拆光全部落地平滑（00/00）、死区（0）与 40 拍锁相框（b6:53=0x01），脱离 16K 锁相限制，起手原始冲劲最大；代价是重拍鼠标落点可能微跳、慢速跟枪均匀度略低于 ③ 档。 |

### 为什么毒蝰 V4 Pro 锁相最高只有 16K（不像 V3 Pro 能写 20K / 13K）？ / Why 16K Max Instead of 20K?
- **芯片硬件分频架构决定**：毒蝰 V3 Pro（PAW3950）暴露的是连续周期计数器 `07:42`，调数字就能凑出 13K（`0x1A`）或 20K（`0x11`）；而毒蝰 V4 Pro（Focus Pro 50K Gen-3，芯片 ID `0x5A`）彻底取消了 `07:42`，改为原厂 40 拍 `125 µs` 硬件脉冲锁相分频器 `b24:0x41`。
- **16K 已是分频器 `/1` 物理封顶**：`b24:0x41` 仅支持 16K 基准拍的 2 的幂次整数分频——`0x10` = 16K（/1 到顶）、`0x11` = 8K（/2）、`0x12` = 4K（/4）、`0x13` = 2K（/8）、`0x14` = 1K（/16）。硬件上既算不出 13K，也没有 20K 分频档；强写未定义字节（如 `0x0F`）只会导致锁相环失锁、光标乱跳。
- **想突破 16K 锁相上限怎么选**：直接选 **④ 自由异步裸感**，关闭锁相环并写入 `b6:0x53 = 0x01`，让传感器脱离 16K 锁相框自由运行（不虚标假 20K）。
- **English**: Unlike Viper V3 Pro's continuous period counter (`07:42`), Viper V4 Pro (Focus Pro 50K Gen-3, Chip ID `0x5A`) uses a power-of-2 divider (`b24:0x41`) locked to a 16K base clock (`0x10`=16K max `/1`, `0x11`=8K `/2`, `0x12`=4K `/4`, `0x13`=2K `/8`, `0x14`=1K `/16`). Writing an undefined value breaks PLL lock. Use **Preset 4 (Free Async Raw)** to uncap beyond 16K lock.

## 5. 四档一键手感预设彻底讲透（不讲虚词，全大白话 + 中英对照）
## 5. Plain-Language Guide to the 4 One-Click Feel Presets (ZH / EN)

很多玩家看到「柔稳 / 干脆 / 锁相 / 自由异步」还是不知道自己该点哪个。下面直接用**打游戏时手底下的真实感觉**把 4 档讲透，每一档都列清：**实际手感、适合什么游戏/垫子、背后改了哪 5 个参数、有什么代价**。

### 3 秒选档对照表 / 3-Second Quick Picker

| 你的需求 / Your Goal | 直接点哪档 / Pick This |
| --- | --- |
| 刚拆封习惯原厂，或者用玻璃垫/粗垫、桌面容易震动怕光标抖 | **① V4P 原厂柔稳** |
| 以前用毒蝰 V3 Pro，觉得 V4 Pro 刚上手有点发黏、想秒变 V3 手感 | **② V3P 经典干脆** |
| 打瓦罗兰特 / CS2 / Apex 主力竞技，想要**跟枪最稳 + 起手最脆** | **③ 16K 极脆锁相（最推荐）** |
| 讨厌一切滤波和锁相框，追求**最原始、最冲、零阻尼**的极限裸感 | **④ 自由异步裸感** |

---

### ① V4P 原厂柔稳（V4P Stock Soft）
- **手底下实际感觉**：
  - 鼠标像加了一层轻微的「防抖缓冲垫」。小范围微调时不会因为手轻微发抖而晃，抬起鼠标再放回鼠标垫的瞬间准星特别稳、几乎不跳；但连续急停微调和快速抬放时，老玩家会觉得有一点点「发黏、起步慢半拍」。
- **适合谁 / 什么场景**：
  - 喜欢 V4 Pro 出厂原味手感的人；低敏大幅度抬鼠怕落点飘的人；用玻璃垫、硬垫或桌子和机箱共振大、怕光标静止时自己发颤的人。
- **背后到底改了哪 5 个参数**：
  - 静止死区：`40`（`6:0x6B = 0x28`，过滤掉极微小的手抖和底噪）
  - 落地平滑：`02 / 20`（`12:0x4D = 0x02, 24:0x54 = 0x20`，重度落地缓冲）
  - CPI 静置降档：`默认开启`（`5:0x44 = 0x44`）
  - 独立传感器 FPS：`自动跟随回报率`（`fpsOverride = 0`）
  - 帧同步锁相：`原厂 8K 锁相`（`40 拍硬件锁相，b24:0x41 = 0x11`）
- **代价 / 缺点**：
  - 无副作用，最省电、最不挑垫子；唯一缺点是微调起手不够脆，比 V3 Pro 略显发黏。
- **English**: Factory out-of-the-box feel. Heavy touchdown damping (`02/20`) and higher rest deadzone (`40`) filter out desk vibration and micro-tremor, making it steady on glass/rough pads and best for battery life, at the cost of a slightly "sticky" start on tiny micro-adjustments.

---

### ② V3P 经典干脆（V3P Classic Crisp）
- **手底下实际感觉**：
  - 把 V4 Pro 原厂那层厚重的落地缓冲剥掉一大半，静止死区也退回到毒蝰 V3 Pro 的出厂标准。抬鼠标再放下瞬间干脆利落，不再发黏；小幅度拉枪和压枪过渡很均匀，**手感最接近毒蝰 V3 Pro 原厂**。
- **适合谁 / 什么场景**：
  - 从毒蝰 V3 Pro 换到 V4 Pro、怎么用都觉得别扭发黏的玩家；想要明显变跟手、但又不想把防抖全关光（留一点容错率）的 CS2 / 瓦罗兰特 / Apex 玩家。
- **背后到底改了哪 5 个参数**：
  - 静止死区：`32`（`6:0x6B = 0x20`，对齐 V3 Pro 出厂基线）
  - 落地平滑：`02 / 02`（`12:0x4D = 0x02, 24:0x54 = 0x02`，大幅减轻落地黏滞感）
  - CPI 静置降档：`关闭`（`5:0x44 = 0x04`，慢速微调不偷偷换挡）
  - 独立传感器 FPS：`自动跟随回报率`（`fpsOverride = 0`）
  - 帧同步锁相：`原厂 8K 锁相`（`40 拍硬件锁相，b24:0x41 = 0x11`）
- **代价 / 缺点**：
  - 续航几乎和原厂持平，稳定性极高；只是没开 16K 高频，极细微长跟枪不如第 ③ 档那么凌厉。
- **English**: Strips away V4 Pro's heavy landing damping (`02/02`), lowers rest deadzone to Viper V3 Pro's baseline (`32`), and disables CPI downshift while keeping stock 40-pulse 8K lock. Instantly removes the "sticky" V4 feeling with near-stock battery life.

---

### ③ 16K 极脆锁相（16K Crisp Lock · 主力竞技最推荐）
- **手底下实际感觉**：
  - **彻底关掉死区**后，手指只要动 1 毫米甚至更小，准星立刻跟着走，零起步阻力；同时把传感器锁相分频直接拉到 Focus Pro 50K Gen-3 的**硬件锁相天花板 16,000 FPS**，传感器每秒拍 16,000 张表面照片并严格踩着无线发包节拍输出。长跟枪像吸在目标上一样顺滑，急停点射又极其干脆。
- **适合谁 / 什么场景**：
  - 绝大多数追求满血性能的 FPS 主力玩家（Apex / OW2 长跟枪、瓦罗兰特 / CS2 极细微定位、240Hz–540Hz 高刷显示器）。
- **背后到底改了哪 5 个参数**：
  - 静止死区：`0`（`6:0x6B = 0x00`，彻底关闭死区，1 个 Count 微调即刻响应）
  - 落地平滑：`02 / 02`（保留最轻微的一点防落地跳帧，既脆又不乱跳）
  - CPI 静置降档：`关闭`（`5:0x44 = 0x04`）
  - 独立传感器 FPS：`16,000 FPS`（`fpsOverride = 4`，16K 锁相天花板）
  - 帧同步锁相：`16K 极脆锁相`（不打断原厂 40 拍锁相，单字节切 `b24:0x41 = 0x10`）
- **代价 / 缺点**：
  - 传感器满血跑 16K，**无线续航会明显比原厂短**；另外因为死区归零，如果鼠标垫特别反光或桌子剧烈震动，手松开鼠标时极少数情况可能看到光标微微抖 1 像素（换成 ② 档或把死区改回 32 即可）。
- **English**: Recommended daily competitive preset. Zero rest deadzone (`0`) gives instant 1-count micro-tracking, light landing (`02/02`) prevents touchdown jumps, CPI downshift is off, and `b24:0x41 = 0x10` pins the hardware 40-pulse PLL at its 16,000 FPS ceiling. Trade-off: noticeably faster wireless battery drain.

---

### ④ 自由异步裸感（Free Async Raw）
- **手底下实际感觉**：
  - **把所有滤波、缓冲、死区、锁相框全拆光**。落地平滑全归零（`00/00`），抬鼠放下没有任何过渡修饰；同时关掉 40 拍锁相，让传感器进入自由异步高响应态（`b6:0x53 = 0x01`），彻底脱离 16K 锁相限制，甩枪起手冲劲最大、最「原始野性」。
- **适合谁 / 什么场景**：
  - 极其反感任何硬件锁相或平滑、喜欢老派高冲劲异步手感的硬核 FPS 玩家；使用平整布垫且控鼠非常稳的玩家。
- **背后到底改了哪 5 个参数**：
  - 静止死区：`0`（`6:0x6B = 0x00`）
  - 落地平滑：`00 / 00`（`12:0x4D = 0x00, 24:0x54 = 0x00`，彻底零阻尼）
  - CPI 静置降档：`关闭`（`5:0x44 = 0x04`）
  - 独立传感器 FPS：`自动`（交由自由异步高响应态控制）
  - 帧同步锁相：`自由异步高响应`（`b24:0x40 = 0x00, b24:0x46 = 0x00`，事务提交 `b6:0x53 = 0x01`）
- **代价 / 缺点**：
  - 因为彻底关闭了落地平滑和帧同步，部分人在**重重拍鼠放下**时可能会感觉到轻微落点微跳，慢速长跟枪的帧间隔均匀度也不如 ③ 档 16K 锁相；从本档切回 ①/②/③ 锁相档时，驱动会自动执行一次 4K→8K 软重训（约 0.4 秒），无需手动重启鼠标。
- **English**: Removes every damper and unlocks the 40-pulse PLL (`b24:40=0x00, b6:53=0x01`, zero deadzone `0`, zero landing `00/00`). Delivers maximum raw, snappy, unbuffered feel. Trade-off: less uniform slow-tracking intervals than 16K Lock and possible tiny touchdown jitters on hard resets. Switching back to locked presets triggers an automatic ~0.4s 4K→8K soft retrain.

---

### 附：点完一键预设后怎么真正生效？
1. 在第 5 页点击 ① / ② / ③ / ④ 任意一档（软件会帮你自动填好所有下拉框）。
2. 点窗口底部的 **「应用」**（把死区、落地平滑、CPI 降档、独立帧率写入鼠标）。
3. 再点第 5 页的 **「应用并存板载」**（把锁相/16K/自由异步状态写入板载 Flash Block_A102）。
4. 以后关机、拔线、换电脑、不开任何驱动，这套手感都会永久留在鼠标里；想恢复原厂随时点 **「清除恢复原厂」**。
