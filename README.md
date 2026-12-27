<div align="center">

# FangTray

[![Windows 构建与模拟测试](https://github.com/Rinryu-Xia/FangTray/actions/workflows/windows.yml/badge.svg?branch=main)](https://github.com/Rinryu-Xia/FangTray/actions/workflows/windows.yml?query=branch%3Amain)

**在 Windows 任务栏看雷蛇鼠标电量，点开就能调 DPI 和回报率。**

适用于毒蝰 Viper 与炼狱蝰蛇 DeathAdder · Windows 10 / 11 x64 · 简体中文 / English

<img src="tray.png" width="404" alt="深浅色任务栏上的电量、充电闪电和紧凑图标示例">

**[下载 Windows x64 版](https://github.com/Rinryu-Xia/FangTray/releases/latest/download/ViperBattery.exe)**　·　[3.2.3 更新与校验](https://github.com/Rinryu-Xia/FangTray/releases/tag/v3.2.3)　·　[查找我的型号](COMPATIBILITY.md)　·　[English](README.en.md)

</div>

![从左至右依次为毒蝰无线模式、炼狱蝰蛇充电模式、设置页。图中为演示数据。](preview-cn.png)

单文件运行，无需管理员权限或后台服务。托盘数字显示电量百分比，充电时旁边会出现闪电。上图使用演示数据。[查看充电动效](https://github.com/Rinryu-Xia/FangTray/releases/download/v3.2.3/motion-cn.mp4)

## 开始使用

1. 下载 `ViperBattery.exe` 并放到固定目录。文件名沿用早期版本，方便保留已有的启动项。程序尚未做数字签名，运行前可按[安全说明](SECURITY.md)核对 SHA-256。
2. 双击运行。图标若在右下角的 **∧** 里，把它拖到任务栏常驻区。**左键**打开面板，**右键**进入设置。
3. 同时连接多只鼠标时，点面板顶部的型号，选择自动切换或优先显示的型号。自动模式优先有线设备。绿色圆点标记当前显示的鼠标，勾号标记偏好。暂不区分两只相同型号的鼠标。

**升级**　右键图标 → 退出插件 → 用新版覆盖原路径的程序，再双击启动。偏好和原路径的登录启动项会保留。

**卸载**　关闭「登录时自动启动」，退出后删除程序。[偏好存储位置](SECURITY.md#本地数据)

## 选择托盘样式

**右键图标 → [托盘样式](styles-panel-cn.png)**，点选后立即生效并保存。默认使用白色「系统」样式和透明背景。开启「紧凑显示」可改用 Windows 原生小图标。

**全屏游戏**　当前台游戏或浏览器覆盖任务栏所在的整块屏幕时，FangTray 会收起宽图标，只保留 Windows 原生托盘图标。退出全屏或切回桌面后，宽图标会在托盘位置可用时自动恢复。这个过程不会更改「紧凑显示」设置。

**深色任务栏建议用白线，浅色任务栏用黑线。** 透明样式已去掉反色描边，黑线在暗色背景上可能看不清。若任务栏随壁纸变色，试试带底色的「D 高对比」。

| 样式 | 显示特点 |
| --- | --- |
| 系统 | 笔画对齐像素，在 16 像素高的图标上，数字直笔画宽 1 像素 |
| A 圆润 | 使用 Segoe UI Semibold 的数字轮廓 |
| B 清晰 | 加粗鼠标和数字，适合想让读数更醒目的用户 |
| C 像素 | 采用 5 × 7 点阵数字，边缘分明 |
| D 高对比 | 图标自带底色，数字与背景明暗相反 |

<details>
<summary>查看五款样式的原尺寸与 4 倍放大对照</summary>

![深浅色背景上的五款样式，含宽图标与紧凑图标，示例为满电和充电中的 85%](tray-styles-cn.png)

</details>

## 我的鼠标能用哪些功能？

| 连接方式 | 托盘和面板 | 调节功能 |
| --- | --- | --- |
| 可充电鼠标的 USB 数据线或 2.4 GHz 接收器 | 电量与设备报告的充电状态 | 读到当前值后开放对应调节 |
| 干电池鼠标的 2.4 GHz 接收器 | 电量、低电提醒 | 取决于型号 |
| 纯有线型号 | USB 供电标记 | 视型号支持 DPI 和回报率 |
| 共享接收器 `00B3`、部分蓝牙设备 | 实验性读取 | 只读 |

[完整兼容表](COMPATIBILITY.md)列出 **26 个型号配置和 41 个 USB 产品 ID**。目前有 DeathAdder V3 Pro、Viper V3 Pro SE 的实机记录，其他配置仍需用户验证。高回报率还取决于接收器和固件。

## 调节手感

| 操作 | 方法 |
| --- | --- |
| 更改 DPI | 选预设、点 ± 或输入整数。用 ↑ / ↓ 每次调 50，点「应用 DPI」或在输入框按 Enter。X、Y 会设为同一个值。 |
| 更改回报率 | 选档后点「应用回报率」。显示的报告间隔按 `1000 ÷ Hz` 计算，只代表理论间隔。 |
| 取消选择 | 箭头左侧是当前值，右侧是待应用值。点这一行的 × 即可取消。两项分别提交。 |
| 找回上次 DPI | 确认修改成功后，点「填入上次」再应用。换鼠标会清除记录。 |
| 键盘导航 | Tab / Shift + Tab 切换焦点，← / → 切换同组档位，Esc 返回或收起。 |

程序在提交前复核设备身份和当前值，提交后读回确认。请避免多个鼠标工具同时修改设置。如出现短暂断连、固件取整或未确认提示，请先刷新读数。程序不会在启动时自动写入上次的设置。

## 常见问题

<details>
<summary>切换窗口时图标被遮住，或者只显示小图标</summary>

宽图标会随窗口切换校准位置。菜单等临时遮住任务栏时，若托盘位置未变，程序会保留原布局。空间不足或无法可靠定位时会回退到紧凑图标。如果问题持续，请[反馈显示问题](https://github.com/Rinryu-Xia/FangTray/issues/new?template=display.yml)，注明样式、线条颜色、缩放比例和复现步骤。

</details>

<details>
<summary>电量停在旧值、显示横线、调节不可用</summary>

快速重开面板时可能复用两秒内的完整读数。先移动鼠标唤醒，再点面板右下角刷新，即可强制重新扫描。尝试原装接收器或支持数据传输的 USB 线，并对照[兼容表](COMPATIBILITY.md)的 PID。蓝牙电量依赖 Windows 更新。低电提醒默认关闭，开启后在未充电且电量不超过 15% 时提醒，充电或恢复至 20% 后重置。

需要进一步诊断时，见[生成本地日志](CONTRIBUTING.md#设备反馈)。[反馈设备问题](https://github.com/Rinryu-Xia/FangTray/issues/new?template=device.yml)

</details>

<details>
<summary>怎么关闭动效？后台会一直画动画吗？</summary>

右键 → 设置 → 关闭「界面动效」。Windows 禁用动画时也会停止。只有充电且未充满、主面板可见时，电量环外侧才会循环播放流光。内圈表示真实电量。托盘图标始终静止。

</details>

## 开发与验证

使用带 `g++` 和 `windres` 的 MinGW-w64，在 Windows x64 源码目录中运行

```powershell
.\build.cmd
.\test.cmd
```

另可运行 `.\bench.cmd` 编译独立的离线基准程序。它使用模拟设备和屏幕外窗口，测试场景与数据见[性能报告](PERFORMANCE.md)。

[构建、预览与反馈](CONTRIBUTING.md)　·　[更新记录](CHANGELOG.md)　·　[安全与隐私](SECURITY.md)　·　[MIT 许可证](LICENSE)

## 来源与授权

项目独立实现，未获 Razer 背书。产品名称及商标归相应权利人。设备 ID、协议和上限参考 [OpenRazer 设备表](https://github.com/openrazer/openrazer/blob/master/driver/razermouse_driver.h)、[驱动命令](https://github.com/openrazer/openrazer/blob/master/driver/razermouse_driver.c)、[报文结构](https://github.com/openrazer/openrazer/blob/master/driver/razerchromacommon.c)、[型号信息](https://github.com/openrazer/openrazer/blob/master/daemon/openrazer_daemon/hardware/mouse.py)和[接收器说明](https://github.com/openrazer/openrazer/wiki/Unknown-commands)。蓝牙属性参考 [battery-deck](https://github.com/nmkha16/battery-deck) 和 [Windows SDK](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/devquery.h)。这些项目各自的授权保持不变。FangTray 原创代码使用 [MIT 许可证](LICENSE)。
