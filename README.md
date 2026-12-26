# FangTray 3.0.1

[下载 Windows x64 版本](https://github.com/Rinryu-Xia/FangTray/releases/latest) · [安全说明](SECURITY.md) · [English](README.en.md) · [型号与测试范围](COMPATIBILITY.md) · [更新记录](CHANGELOG.md) · [MIT](LICENSE)

Windows 10 / 11 的雷蛇毒蝰与炼狱蝰蛇托盘工具。用一枚透明底的鼠标图标显示剩余电量，充电时附上闪电标记。纯有线鼠标显示供电状态。默认简体中文，支持英文。共享接收器和蓝牙仅可读取。原生 C++ / Win32，单文件运行，无需额外服务或管理员权限。

![主面板与设置页，示例数据](preview-cn.png)

图中当前回报率是 1000 Hz，500 Hz 是等待应用的选择。报告间隔按所选档位计算，不测量实际 USB 事件频率。

## 使用

1. 将 `ViperBattery.exe` 放在固定目录运行。为兼容旧版启动项，保留了原文件名。若图标藏在托盘折叠区，可拖到任务栏。系统空间不足时自动使用紧凑图标。
2. 左键打开主面板，点型号选择优先显示的鼠标。默认优先有线，无响应时尝试下一台。选择按型号保存，同时连着两只相同型号时无法单独指定。鼠标休眠时先移动鼠标，再点刷新。
3. 选预设或输入 DPI 后点「应用」。也可以在输入框按回车，或用上下键按 50 调整。应用时 X、Y 设为同一个数。可用「填入上次」找回上一个相同轴值，再点应用。固件可能对数值取整。
4. 点回报率档位，再点「应用回报率」。DPI 和回报率分开提交。基础档为 125、500、1000 Hz，部分接口增加 2000、4000、8000 Hz。高档依赖固件与接收器。切换可能让鼠标短时断开，重新连接后请检查当前值。
5. 右键进入设置，可切换黑白线条、紧凑模式、中英文、登录自启及低电量提醒。低电量提醒默认关闭，开启后在未充电且电量 ≤15% 时通知一次，充电或恢复至 20% 后重置。Esc 返回或收起。

## 兼容性

[兼容表](COMPATIBILITY.md)区分实机验证与协议适配。只有能读取对应设置时才启用调节。写入前重新核对设备路径、配置、DPI 和回报率，写入后读回实际值。设备未应答时无法保证更改未生效，请先刷新再操作。避免与其他鼠标软件同时更改同一设置。程序不自动套用历史值，也不承诺重启后固件仍保留设置。

电量通常每 5 秒读取，隐藏时稳定设备的 DPI 与回报率通常约每 15 秒刷新。纯有线或离线时后台约 12 秒一次。插拔、唤醒、展开面板与手动刷新会重新扫描。蓝牙依赖 Windows 更新，详见兼容表。

## 从源码构建

在 Windows x64 安装带 g++、windres 的 MinGW-w64，将 bin 目录加入 PATH。解压全部文件后在源目录的 PowerShell 运行

```powershell
.\build.cmd
.\test.cmd
```

构建生成 `ViperBattery.exe`，测试使用模拟 HID 应答和屏幕外窗口，覆盖设备表、回报率编码、校验失败、DPI 边界、面板交互和 GDI 资源。运行中的程序请先从设置退出，再覆盖同一路径的文件。请在本地运行测试。

## 诊断和卸载

若设备不可用，请核对 PID，尝试原装接收器或数据线，检查是否有其他程序占用设备。需要日志时先从设置退出，在可写目录运行 `.\ViperBattery.exe --check`。若日志文件已存在，请先将其移走。前 8 次采样写入当前目录的 `native-check.txt`，包括型号、PID、连接、电量、DPI、回报率及托盘状态。共享接收器记录所识别的配对 PID。提交问题前自行检查日志，不要上传序列号或完整设备路径。

程序不联网，不收集按键或鼠标轨迹。偏好保存在 `HKCU\Software\ViperBatterySE`，登录自启使用当前用户 Run 项 `ViperMouseBatterySE`。卸载前先关闭登录自启、退出，再删除程序。偏好可保留，或自行移除上述偏好键。

## 来源与授权

项目独立实现，未获 Razer 背书。产品名称及商标归相应权利人。设备 ID、协议和上限参考 [OpenRazer 设备表](https://github.com/openrazer/openrazer/blob/master/driver/razermouse_driver.h)、[驱动命令](https://github.com/openrazer/openrazer/blob/master/driver/razermouse_driver.c)、[报文结构](https://github.com/openrazer/openrazer/blob/master/driver/razerchromacommon.c)、[型号信息](https://github.com/openrazer/openrazer/blob/master/daemon/openrazer_daemon/hardware/mouse.py)和[接收器说明](https://github.com/openrazer/openrazer/wiki/Unknown-commands)。蓝牙属性参考 [battery-deck](https://github.com/nmkha16/battery-deck) 和 [Windows SDK](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/devquery.h)。这些项目各自的授权保持不变。FangTray 原创代码使用 [MIT 许可证](LICENSE)。

