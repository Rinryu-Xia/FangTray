# FangTray 3.2 · 设备兼容表 / Device matrix

[返回首页](README.md) · [English](README.en.md) · [反馈型号或读数](https://github.com/Rinryu-Xia/FangTray/issues/new?template=device.yml)

26 个型号配置，41 个 USB 产品 ID（VID 1532）。这是程序的协议覆盖范围，实机验证记录单列如下。

- **DeathAdder V3 Pro · 00C3** 先前版本实机验证 2.4 GHz 电量、DPI 读取、回报率 1000 → 500 → 1000 Hz，每次均读回确认。写命令应答未完整匹配，判断结果依据设备后续读数。未实测更高档位及断电后持久性。
- **Viper V3 Pro SE · 00DE / 00DF** 先前版本实测有线充电与无线电量。回报率写入待实测。
- 其余型号均待实机验证。本版未在实机上改动 DPI。模拟测试检查编码及软件逻辑，不能证明固件接受对应命令。

## 如何查找 / Find your mouse

在设备管理器中找到鼠标或接收器，打开「属性 → 详细信息 → 硬件 ID」。确认含有 `VID_1532`，搜索 `PID_` 后的四位数字。插线和无线使用的 PID 可能不同。★ 标在具体连接接口后，同一型号另一种连接的档位可能更少。

Find `VID_1532` in Device Manager → Properties → Details → Hardware IDs and search for the four digits after `PID_`. USB and wireless modes can have different IDs. USB means bus power, 充电 means rechargeable and 换电池 means replaceable cells.

## 接口与档位 / Interfaces and rates

基础档 125 / 500 / 1000 Hz。带 ★ 的接口另提供 2000 / 4000 / 8000 Hz。表中数字为十六进制 PID。DPI 为程序输入上限，固件可能另有限制。USB 供电款无电量。早期 2013、1800 仅实现回报率。

Standard rates are 125 / 500 / 1000 Hz. ★ adds 2000 / 4000 / 8000 Hz. The DPI column gives the app limit. A dash means the interface or control is unavailable. Profiles require device testing. Only PID 00C3 has had a physical rate round trip at 1000 and 500 Hz.

| 型号 / Model | USB PID | 2.4 GHz PID | DPI | 供电 |
| --- | --- | --- | ---: | --- |
| DeathAdder 1800 | 0038 | — | — | USB |
| DeathAdder 2000 | 004F, 005F | — | 2000 | USB |
| DeathAdder 2013 | 0037 | — | — | USB |
| DeathAdder 3500 | 0054 | — | 3500 | USB |
| DeathAdder Chroma | 0043 | — | 10000 | USB |
| DeathAdder Elite | 005C | — | 16000 | USB |
| DeathAdder Essential | 006E, 0071, 0098 | — | 6400 | USB |
| DeathAdder V2 | 0084 | — | 20000 | USB |
| DeathAdder V2 Lite | 00A1 | — | 8500 | USB |
| DeathAdder V2 Mini | 008C | — | 8500 | USB |
| DeathAdder V2 Pro | 007C | 007D | 20000 | 充电 |
| DeathAdder V2 X HyperSpeed | — | 009C | 14000 | 换电池 |
| DeathAdder V3 | 00B2 ★ | — | 30000 | USB |
| DeathAdder V3 HyperSpeed | 00C4 | 00C5 | 26000 | 充电 |
| DeathAdder V3 Pro | 00C2, 00B6 | 00C3 ★, 00B7 | 30000 | 充电 |
| DeathAdder V4 Pro | 00BE ★ | 00BF ★ | 45000 | 充电 |
| Viper | 0078 | — | 16000 | USB |
| Viper 8KHz | 0091 ★ | — | 20000 | USB |
| Viper Mini | 008A | — | 8500 | USB |
| Viper Mini Signature Edition | 009E | 009F ★ | 30000 | 充电 |
| Viper Ultimate | 007A | 007B | 20000 | 充电 |
| Viper V2 Pro | 00A5 | 00A6 | 30000 | 充电 |
| Viper V3 HyperSpeed | — | 00B8 | 30000 | 换电池 |
| Viper V3 Pro | 00C0 | 00C1 ★ | 35000 | 充电 |
| Viper V3 Pro SE | 00DE | 00DF | 35000 | 充电 |
| Viper V4 Pro | 00E5 ★ | 00E6 ★ | 50000 | 充电 |

## 特殊连接与已知限制

- **HyperPolling 00B3** 属实验性支持，只有读到唯一活动配对并匹配支持的无线型号和事务类型后才尝试。每次访问再次核对配对，未知或多设备配对将跳过。仅提供读取，禁止写入 DPI 和回报率。
- **Bluetooth LE** 仅尝试读取 DeathAdder V2 Pro 与 V2 X HyperSpeed 的 Windows 蓝牙电量属性。系统必须提供匹配名称、连接状态与有效电量。只显示首个匹配项，不支持 DPI 或回报率写入。
- 直接连接需匹配鼠标 HID 集合与 91 字节 Feature Report。早期 DeathAdder 3.5G、非表列 PID、异构接收器和其他系列未适配。设置不可读时会禁用相应调节。
- 型号和协议参考见 [README](README.md#来源与授权)。如需反馈，提供型号、连接方式、PID、Windows 和程序版本及读数即可。
