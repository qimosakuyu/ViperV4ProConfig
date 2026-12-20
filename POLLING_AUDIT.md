# 回报率核查：按连接区分，而不是按商品名合并

RC5 对应 [设备表](devices.c) / [离线回归](check-pid-matrix.c)。这是驱动支持清单，不是雷蛇全部历史 SKU 或实测认证。Hz 列是程序允许的**上限**，不表示每个中间档、每种固件都能生效。下表逐行给出处和证据限制；未找到数字的保留旧上限，不把未查到写成不支持。

- 8K 路径：5 个 USB、6 个无线鼠标 PID、3 个独立接收器 PID（00F1 有配对限制）。只有当前链路读到 V2 才提供高档；仅回读成功不能证明主机事件频率。
- 产品能力和 PID 是两类证据。雷蛇网页与手册通常不列 USB PID；原表用 [OpenRazer 鼠标定义](https://github.com/openrazer/openrazer/blob/d2ef6275b0a4b8accc30df10993dd0c2ed7f26dd/driver/razermouse_driver.h) 及 [配件定义](https://github.com/openrazer/openrazer/blob/d2ef6275b0a4b8accc30df10993dd0c2ed7f26dd/driver/razeraccessory_driver.h) 交叉核对。部分多语言手册截图只证明出现该档，不证明绝对上限。选购配件的能力不能直接写到原装 1K 接收器上。
- 00C3：官方说明 Smooth Touch 随附专用高回报率接收器；[USB 枚举记录](https://github.com/openrazer/openrazer/issues/2816) 与 [协议实现](https://github.com/openrazer/openrazer/blob/d2ef6275b0a4b8accc30df10993dd0c2ed7f26dd/driver/razermouse_driver.c#L2258-L2271) 对应此无线变体。保留 FF 独立保存值核对，读不到基线就不写，不切换到旧协议。00C2 有线与 00B7 普通接收器不跟着提升。
- 00E2 / 00E3：依据[官方双模规格](https://www.razer.com/newsroom/product-news/basilisk-v4-line)、[USB 实物枚举](https://github.com/openrazer/openrazer/issues/2958)及[第三方命令分支](https://github.com/iMacnucintosh/synapsex/blob/main/crates/razer-protocol/src/commands.rs#L158-L218)。实验性**仅回报率**，有线单写、无线双写，禁止配置导入、DPI、映射、SPI 等写入。不把无线第二条 SET 当作已验证的独立持久存储。
- [HyperPolling 无线接收器](https://www.razer.com/eu-en/gaming-mice-accessories/razer-hyperpolling-wireless-dongle) 和 [Mouse Dock Pro](https://www.razer.com/gaming-mice-accessories/razer-mouse-dock-pro) 是配件通道。底座或接收器的 8K 是上限，取决于配对鼠标、固件和连接。不能从代理 PID 单独判断配对型号；Naga V2 Pro 即使使用底座也限 1K。蓝牙和 2.4 GHz 不混用。

| PID | 名称 | 连接 | 驱动 Hz | 官方证据、适用条件或缺口 | 参考 |
|---|---|---|---:|---|---|
| 00E5 | Viper V4 Pro USB | USB | 8000 | 官方明确有线与无线均 8K | [雷蛇](https://www.razer.com/blog/razer-viper-line-which-one-is-right-for-you) |
| 00E6 | Viper V4 Pro Wireless | 2.4 GHz | 8000 | 官方明确有线与无线均 8K | [雷蛇](https://www.razer.com/blog/razer-viper-line-which-one-is-right-for-you) |
| 00C0 | Viper V3 Pro USB | USB | 1000 | 官方将 8K 限定为无线；有线保留 1K | [雷蛇](https://www.razer.com/gaming-mice/razer-viper-v3-pro) · [补充](https://www.razer.com/blog/razer-viper-line-which-one-is-right-for-you) |
| 00C1 | Viper V3 Pro Wireless | 2.4 GHz | 8000 | 随附高回报率接收器最高 8K | [雷蛇](https://www.razer.com/gaming-mice/razer-viper-v3-pro) |
| 00DE | Viper V3 Pro SE USB | USB | 1000 | 官方排除有线 8K；保留 1K | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/20579) |
| 00DF | Viper V3 Pro SE Wireless | 2.4 GHz | 1000 | 随附 1K，另购接收器可达 8K | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/20579) |
| 00B8 | Viper V3 HyperSpeed | 2.4 GHz | 1000 | 另购接收器可达 8K；普通接收器不提档 | [雷蛇](https://www.razer.com/gaming-mice/razer-viper-v3-hyperspeed) |
| 00A5 | Viper V2 Pro USB | USB | 1000 | 8K 是无线配件规格，不据此提高有线 | [雷蛇](https://www.razer.com/gaming-mice/razer-viper-v2-pro) · [补充](https://www.razer.com/eu-en/gaming-mice-accessories/razer-hyperpolling-wireless-dongle) |
| 00A6 | Viper V2 Pro Wireless | 2.4 GHz | 1000 | 另购接收器可达 8K | [雷蛇](https://www.razer.com/gaming-mice/razer-viper-v2-pro) |
| 009E | Viper Mini SE USB | USB | 1000 | 新版 8K 公告指无线；有线上限未单独确认 | [雷蛇](https://www.razer.com/newsroom/product-news/razer-8000-hz-wireless-polling-rate) |
| 009F | Viper Mini SE Wireless | 2.4 GHz | 8000 | 无线 8K，部分版本需更新固件 | [雷蛇](https://www.razer.com/newsroom/product-news/razer-8000-hz-wireless-polling-rate) |
| 0091 | Viper 8KHz | USB | 8000 | 原生有线 8K | [雷蛇](https://www.razer.com/gaming-mice/razer-viper-8kHz) |
| 008A | Viper Mini | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/VIPERMINI-000000138-en.pdf#page=15) |
| 007A | Viper Ultimate USB | USB | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/VIPERULTIMATE-00000122-es.pdf#page=19) |
| 007B | Viper Ultimate Wireless | 2.4 GHz | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/VIPERULTIMATE-00000122-es.pdf#page=19) |
| 0078 | Viper | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/3669) |
| 00BE | DeathAdder V4 Pro USB | USB | 8000 | 官方双模 8K | [雷蛇](https://www.razer.com/Gaming-mice/razer-deathadder-v4-pro) |
| 00BF | DeathAdder V4 Pro Wireless | 2.4 GHz | 8000 | 官方双模 8K | [雷蛇](https://www.razer.com/Gaming-mice/razer-deathadder-v4-pro) |
| 00B2 | DeathAdder V3 | USB | 8000 | 有线版 8K，不是 Pro 有线模式 | [雷蛇](https://www.razer.com/gaming-mice/razer-deathadder-v3) |
| 00B6 | DeathAdder V3 Pro USB | USB | 1000 | 未见有线高档依据，保留 1K | [雷蛇](https://www.razer.com/gaming-mice/razer-deathadder-v3-pro) · [补充](https://mysupport.razer.com/app/answers/detail/a_id/20273) |
| 00B7 | DeathAdder V3 Pro Wireless | 2.4 GHz | 1000 | 普通接收器；另购接收器可达 8K | [雷蛇](https://www.razer.com/gaming-mice/razer-deathadder-v3-pro) |
| 00C2 | DeathAdder V3 Pro USB (Alt) | USB | 1000 | 官方排除有线 8K | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/20273) |
| 00C3 | DeathAdder V3 Pro HyperPolling | 2.4 GHz | 8000 | 专用无线 8K；RC3 错限 1K，见上文 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/20273) |
| 00C4 | DeathAdder V3 HyperSpeed USB | USB | 1000 | 官方排除有线 8K | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/14235) |
| 00C5 | DeathAdder V3 HyperSpeed | 2.4 GHz | 1000 | 另购接收器可达 8K | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/14235) · [补充](https://www.razer.com/eu-en/gaming-mice-accessories/razer-hyperpolling-wireless-dongle) |
| 0084 | DeathAdder V2 | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/DEATHADDERV2-00000132-es.pdf#page=16) |
| 007C | DeathAdder V2 Pro USB | USB | 1000 | 手册示例为 1K，未拆分两种连接 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/DEATHADDERV2PRO-00000124-en.pdf#page=24) |
| 007D | DeathAdder V2 Pro Wireless | 2.4 GHz | 1000 | 手册示例为 1K，未拆分两种连接 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/DEATHADDERV2PRO-00000124-en.pdf#page=24) |
| 008C | DeathAdder V2 Mini | USB | 1000 | 手册列 1K | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/DEATHADDERV2MINI-000000140-en.pdf#page=17) |
| 00A1 | DeathAdder V2 Lite | USB | 1000 | 未找到型号专属官方数字；沿用旧值，非官方确认 | 见 PID 定义 |
| 009C | DeathAdder V2 X HyperSpeed | 2.4 GHz | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/DEATHADDERV2XHYPERSPEED-00000156-en.pdf#page=20) |
| 0098 | DeathAdder Essential (2021) | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/DeathAdderEssential-00000110-en.pdf#page=6) |
| 006E | DeathAdder Essential | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/DeathAdderEssential-00000110-en.pdf#page=6) |
| 0071 | DeathAdder Essential White | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/DEATHADDERESSENTIALWHITE-00000113-es.pdf#page=6) |
| 005C | DeathAdder Elite | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://www.razer.com/newsroom/product-news/razer-unleashes-the-deathadder-elite-gaming-mouse) |
| 00E2 | Basilisk V4 Pro USB | USB | 8000 | 双模 8K；仅回报率，单写 | [雷蛇](https://www.razer.com/gaming-mice/razer-basilisk-v4-pro) |
| 00E3 | Basilisk V4 Pro Wireless | 2.4 GHz | 8000 | 双模 8K；仅回报率，双写 | [雷蛇](https://www.razer.com/gaming-mice/razer-basilisk-v4-pro) |
| 00EA | Basilisk V4 HyperSpeed RX | 2.4 GHz | 1000 | 配置 1：125 / 500 / 1000，非 00:85 | [随附接收器实测记录](https://github.com/gh123man/OpenSnek/blob/9fc182bc7f5953020f9377523cdb5b2385e5149e/docs/research/BASILISK_V4_HYPERSPEED_USB.md) |
| 00EB | Basilisk V4 HyperSpeed USB | USB | 1000 | V2：125 / 250 / 500 / 1000 | [有线实测记录](https://github.com/gh123man/OpenSnek/blob/9fc182bc7f5953020f9377523cdb5b2385e5149e/captures/usb/2026-10-18-basilisk-v4-hyperspeed/README.md) |
| 0099 | Basilisk V3 | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/BASILISKV3-00000203-pt-BR.pdf#page=19) |
| 00CB | Basilisk V3 35K | USB | 1000 | 35K 手册显示 1K；35K 指 DPI，不等于轮询率 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/BASILISKV3-00000203-en.pdf#page=19) |
| 00AA | Basilisk V3 Pro USB | USB | 1000 | 选配无线 8K 不等于有线 8K | [雷蛇](https://www.razer.com/gaming-mice/razer-basilisk-v3-pro) · [补充](https://dl.razerzone.com/master-guides/RazerSynapse3/BASILISKV3PRO-00000170-zh-TW.pdf#page=23) |
| 00AB | Basilisk V3 Pro Wireless | 2.4 GHz | 1000 | 高档需另配兼容接收器或底座 | [雷蛇](https://www.razer.com/gaming-mice/razer-basilisk-v3-pro) · [补充](https://dl.razerzone.com/master-guides/RazerSynapse3/BASILISKV3PRO-00000170-zh-TW.pdf#page=23) |
| 00CC | Basilisk V3 Pro 35K USB | USB | 1000 | 选配无线 8K 不等于有线 8K | [雷蛇](https://www.razer.com/gaming-mice/razer-basilisk-v3-pro-35k) · [补充](https://dl.razerzone.com/master-guides/RazerSynapse4/BASILISKV3PRO35K-00000214-en.pdf#page=23) |
| 00CD | Basilisk V3 Pro 35K Wireless | 2.4 GHz | 1000 | 高档需另配兼容接收器或底座 | [雷蛇](https://www.razer.com/gaming-mice/razer-basilisk-v3-pro-35k) · [补充](https://dl.razerzone.com/master-guides/RazerSynapse4/BASILISKV3PRO35K-00000214-en.pdf#page=23) |
| 00D6 | Basilisk V3 Pro 35K Phantom USB | USB | 1000 | 选配无线 8K 不等于有线 8K；Phantom 按同系列，未独立证实 | [雷蛇](https://www.razer.com/gaming-mice/razer-basilisk-v3-pro-35k) |
| 00D7 | Basilisk V3 Pro 35K Phantom | 2.4 GHz | 1000 | 高档需另配兼容接收器或底座；Phantom 按同系列，未独立证实 | [雷蛇](https://www.razer.com/gaming-mice/razer-basilisk-v3-pro-35k) |
| 00B9 | Basilisk V3 X HyperSpeed | 2.4 GHz | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/9766) |
| 00D3 | Basilisk Mobile USB | USB | 1000 | 手册未分出有线上限；保留 1K | [雷蛇](https://www.razer.com/latam-es/gaming-mice/razer-basilisk-mobile/RZ01-04310100-R3G1) · [补充](https://dl.razerzone.com/master-guides/RazerSynapse4/BASILISKMOBILE-00000211-en.pdf#page=25) |
| 00D4 | Basilisk Mobile Wireless | 2.4 GHz | 1000 | 无线续航条件含 1K，不作为最高档证明 | [雷蛇](https://www.razer.com/latam-es/gaming-mice/razer-basilisk-mobile/RZ01-04310100-R3G1) · [补充](https://dl.razerzone.com/master-guides/RazerSynapse4/BASILISKMOBILE-00000211-en.pdf#page=25) |
| 0085 | Basilisk V2 | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/BASILISKV2-00000133-en.pdf#page=16) |
| 0086 | Basilisk Ultimate USB | USB | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/BASILISKULTIMATE-00000134-de.pdf#page=20) |
| 0088 | Basilisk Ultimate Wireless | 2.4 GHz | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/BASILISKULTIMATE-00000134-de.pdf#page=20) |
| 0083 | Basilisk X HyperSpeed | 2.4 GHz | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/BASILISKXHYPERSPEED-00000131-pt-BR.pdf#page=20) |
| 0064 | Basilisk | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://www.razer.com/newsroom/product-news/razer-takes-aim-at-fps-market-with-customizable-basilisk-mouse) |
| 0065 | Basilisk Essential | USB | 1000 | 手册示例为 1K | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/BASILISKESSENTIAL-00000101-en.pdf#page=15) |
| 00A3 | Cobra | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/13184) |
| 00AF | Cobra Pro USB | USB | 1000 | 选配无线 8K 不等于有线 8K | [雷蛇](https://www.razer.com/Gaming-mice/razer-cobra-pro) |
| 00B0 | Cobra Pro Wireless | 2.4 GHz | 1000 | 高档需另配兼容接收器或底座 | [雷蛇](https://www.razer.com/Gaming-mice/razer-cobra-pro) |
| 00DA | Cobra HyperSpeed USB | USB | 1000 | 选配无线 8K 不等于有线 8K | [雷蛇](https://www.razer.com/gaming-mice/razer-cobra-hyperspeed) |
| 00DB | Cobra HyperSpeed | 2.4 GHz | 1000 | 高档需另配兼容接收器或底座 | [雷蛇](https://www.razer.com/gaming-mice/razer-cobra-hyperspeed) |
| 00E7 | Naga V3 Pro USB | USB | 1000 | 标准协议；不使用底座高档 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/21025) · [有线记录](https://github.com/gh123man/OpenSnek/blob/9fc182bc7f5953020f9377523cdb5b2385e5149e/captures/usb/2026-10-18-naga-v3-pro-wired/README.md) |
| 00E8 | Naga V3 Pro Wireless | 2.4 GHz | 1000 | 标准协议；高档另配接收器 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/21025) · [接收器记录](https://github.com/gh123man/OpenSnek/blob/9fc182bc7f5953020f9377523cdb5b2385e5149e/captures/usb/2026-10-17-naga-v3-pro/README.md) |
| 00A7 | Naga V2 Pro USB | USB | 1000 | 手册列 1K，未据底座上限放宽 | [雷蛇](https://www.razer.com/gaming-mice-accessories/razer-mouse-dock-pro) · [补充](https://dl.razerzone.com/master-guides/RazerSynapse3/NAGAV2PRO-00000167-en.pdf#page=23) |
| 00A8 | Naga V2 Pro Wireless | 2.4 GHz | 1000 | 即使连接 Mouse Dock Pro 也限 1K | [雷蛇](https://www.razer.com/gaming-mice-accessories/razer-mouse-dock-pro) · [补充](https://dl.razerzone.com/master-guides/RazerSynapse3/NAGAV2PRO-00000167-en.pdf#page=23) |
| 00B4 | Naga V2 HyperSpeed | 2.4 GHz | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/NAGAV2HYPERSPEED-00000180-en.pdf#page=22) |
| 008F | Naga Pro USB | USB | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/NAGAPRO-00000143-en.pdf#page=25) |
| 0090 | Naga Pro Wireless | 2.4 GHz | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/NAGAPRO-00000143-en.pdf#page=25) |
| 0096 | Naga X | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/NAGAX-00000150-de.pdf#page=18) |
| 008D | Naga Left-Handed (2020) | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/NAGALEFT-HANDEDEDITION-00000141-en.pdf#page=19) |
| 0067 | Naga Trinity | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://www.razer.com/newsroom/product-news/razer-introduces-more-ways-to-customize-with-new-moba-mmo-gaming-mouse-keypad) |
| 0094 | Orochi V2 Wireless | 2.4 GHz | 1000 | 2.4 GHz 手册列 1K | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/4708) |
| 0095 | Orochi V2 Bluetooth | 蓝牙 | 125 | 固定只读策略；未用无线 1K 代替蓝牙实测 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/4708) |
| 00E0 | Orochi V2 (2026) Wireless | 2.4 GHz | 1000 | 沿用同系列 1K；未独立确认新版规格 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/4708) · [补充](https://dl.razerzone.com/master-guides/RazerSynapse3/OROCHIV2-00000148-en.pdf#page=21) |
| 0080 | Pro Click USB | USB | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/3802) |
| 0077 | Pro Click Wireless | 2.4 GHz | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/3802) |
| 009A | Pro Click Mini | 2.4 GHz | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/5763) |
| 00D0 | Pro Click V2 USB | USB | 1000 | 官方明确有线和 2.4 GHz 均为 1K | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/15007) |
| 00D1 | Pro Click V2 Wireless | 2.4 GHz | 1000 | 官方明确有线和 2.4 GHz 均为 1K | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/15007) |
| 00C7 | Pro Click V2 Vertical USB | USB | 1000 | 手册未明示有线上限；[第三方资料](https://www.lttlabs.com/products/mice/pro-click-v2-vertical)列 1K | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse4/PROCLICKV2VERTICALEDITION-00000199-en.pdf#page=23) |
| 00C8 | Pro Click V2 Vertical | 2.4 GHz | 1000 | 手册未明示无线上限；另有第三方 1K 资料 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse4/PROCLICKV2VERTICALEDITION-00000199-en.pdf#page=23) |
| 00B3 | HyperPolling Wireless Dongle | 配件 | 8000 | 无线代理最高 8K；须读到接收器保存值 | [雷蛇](https://www.razer.com/eu-en/gaming-mice-accessories/razer-hyperpolling-wireless-dongle) |
| 00F1 | Mouse Dock V2 Pro | 配件 | 8000 | 实验性，仅单一已确认 00E3 或 00E8；其他组合禁写 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/21069) · [00E3](https://github.com/infinityInfinite/secbird/issues/72) · [00E8](https://github.com/infinityInfinite/secbird/issues/61) |
| 00A4 | Mouse Dock Pro | 配件 | 8000 | 底座最高 8K；Naga V2 Pro 例外 | [雷蛇](https://www.razer.com/gaming-mice-accessories/razer-mouse-dock-pro) |
| 006C | Mamba Elite | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://mysupport.razer.com/app/answers/detail/a_id/3738) |
| 0073 | Mamba Wireless USB | USB | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://www.razer.com/newsroom/product-news/razer-raises-the-level-cap-with-best-in-class-peripherals-kraken-tournament-edition-blackwidow-elite-mamba-wireless) |
| 0072 | Mamba Wireless | 2.4 GHz | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://www.razer.com/newsroom/product-news/razer-raises-the-level-cap-with-best-in-class-peripherals-kraken-tournament-edition-blackwidow-elite-mamba-wireless) |
| 0070 | Lancehead Wireless USB | USB | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/LANCEHEADWIRELESS-00000112-en.pdf#page=6) |
| 006F | Lancehead Wireless | 2.4 GHz | 1000 | 产品资料列 1K，未逐连接标上限 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/LANCEHEADWIRELESS-00000112-en.pdf#page=6) |
| 0062 | Atheris | 2.4 GHz | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse/Atheris-00000097-en.pdf#page=6) |
| 006B | Abyssus Essential | USB | 1000 | 该型号规格或手册列 1K，未见本链路高档依据 | [雷蛇](https://dl.razerzone.com/master-guides/RazerSynapse3/AbyssusEssential-00000107-zh-CN.pdf#page=6) |

## RC5 新增路径及后续解锁范围

- **已解锁标准配置（DPI / 5 档位 / 休眠与电量 / 按键映射）**：`00EA`、`00EB`（Basilisk V4 HyperSpeed，最高 33K DPI、12 键映射）与 `00E7`、`00E8`（Naga V3 Pro，最高 50K DPI、`MAX_MAP_BUTTONS` 扩至 40 以容纳 33 键可换侧板槽位）已解除 `DEV_POLL_ONLY`，但**继续保持 `0B:86` SPI 与帧同步禁写**，且保留各自独立回报率路由与 250 Hz 限制。
- **仍保持仅回报率（`DEV_POLL_ONLY`）**：`00F1`（Mouse Dock V2 Pro）以及 `00E2`/`00E3`（Basilisk V4 Pro）仍只开放回报率写入，单独校验 TXID、命令、长度、参数与档位，禁止配置导入、DPI、按键、SPI 或帧同步写入。产品规格、其他项目的设备记录和本仓库的离线模拟是三类证据，不可互相代替。

- [Basilisk V4 HyperSpeed](https://www.razer.com/newsroom/product-news/basilisk-v4-line)：00EA 使用 00:8E/0E、长度 2、首字节 01、次字节 01/02/08。底栏显示 P1。00EB 按上表电缆实测选择 00:C0/40、长度 2、首字节 00，不将二者互相回退。不同于 V4 Pro。
- Naga V3 Pro：00E7 和 00E8 均采用 00:85/05、长度 1，保守使用 125/500/1000。两份可逆硬件记录与 [OpenRazer 变更提案](https://github.com/openrazer/openrazer/pull/2945) 一致；不据其他项目的通用高档配置尝试 8K。记录直接验证了 1000→500→1000，125 档来自标准协议，未逐档认证。
- Mouse Dock V2 Pro：上表两份公开报告分别显示 00:BF 配对查询与 00:C0 的有效回复。仅采纳两槽中恰好一个在线、且型号匹配的情况。00:40 单写参考 [Secbird 的轮询实现](https://github.com/infinityInfinite/secbird/blob/a1df8528853e6b5787b3d7480809b02359ecc139/crates/secbird-core/src/features.rs#L334-L366)。这是协议推断，不是本机实测或官方写包规范。写入前在通信锁内重查，写后核对回包和对象，禁止直接裸写或对 BUSY 重发；对象变化不补写、草稿不移交。配对查询不能阻止无线端恰在写入时更换鼠标，也无法识别同型号的两只实体鼠标。测试期间不要换配对。
- 未开放：蓝牙 [068E:00EC](https://github.com/gh123man/OpenSnek/blob/9fc182bc7f5953020f9377523cdb5b2385e5149e/docs/research/BASILISK_V4_HYPERSPEED_BT.md) / [068E:00E9](https://github.com/gh123man/OpenSnek/blob/9fc182bc7f5953020f9377523cdb5b2385e5149e/docs/DEVICE_SUPPORT.md#naga-v3-pro) 并非 1532 USB 接口，无可验证的蓝牙回报率写法。00E4 同样没有套用 USB 写法。
- [Boomslang 20 周年版](https://www.razer.com/gaming-mice/razer-boomslang-20th-anniversary-edition)：官方无线最高 8K，未取得可信 PID 与命令映射。00E4 等蓝牙型号也不按有线协议写。
- 无法穷举所有已停产、地区限定及后续固件 SKU。未列入驱动能力表的 PID 维持只读。没有发现有充分证据应单独改为 2K 或 4K 上限的现有 PID。

## 复验

运行 build.ps1。check-pid-matrix.c 在 91 个模拟配置上执行 413 次顺序切换，另对 14 条高档路径各做 30 个双向跨档组合及同样的丢确认恢复；77 个其余 PID 各拒绝 3 个高档目标。前述数字不包含实物测试。中英文自检额外检查新增型号下拉框及低档对照。对真机请记录 PID、连接方式、固件及初值，按支持范围分档应用、刷新并重新测速；测试后手动恢复。Windows 移动事件的时间间隔不能替代 USB 总线测量。
