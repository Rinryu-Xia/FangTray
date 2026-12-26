# 安全与隐私 · Security

**[私密报告漏洞 / Report a vulnerability privately](https://github.com/Rinryu-Xia/FangTray/security/advisories/new)**

安全问题请通过上面的入口提交，附上版本、受影响功能、复现条件和可能的影响。请勿在公开 Issue 里发布漏洞细节、设备路径、序列号或个人日志。一般兼容性和显示问题请使用[问题模板](https://github.com/Rinryu-Xia/FangTray/issues/new/choose)。

## 下载与核对

从[官方仓库的 Releases](https://github.com/Rinryu-Xia/FangTray/releases/latest)下载同一版本的 `ViperBattery.exe` 和 `SHA256SUMS.txt`。在下载目录打开 PowerShell，运行

```powershell
Get-FileHash -LiteralPath .\ViperBattery.exe -Algorithm SHA256
```

核对结果与校验文件中 `ViperBattery.exe` 一行的完整散列值。若不一致，请停止运行。发布文件目前没有 Authenticode 签名，散列值只能检查文件一致性，无法单独证明发布者身份。也可按[构建说明](CONTRIBUTING.md)从源代码编译。

## 本地数据

- 程序无需管理员权限，不安装驱动或服务，不主动联网，默认不写日志。宽图标模式接收 Windows 前台切换通知以校准托盘，不读取窗口标题、按键内容或鼠标轨迹。紧凑模式停用该通知。
- 偏好存放在 `HKCU\Software\ViperBatterySE`。开启登录启动时会在 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 保存名为 `ViperMouseBatterySE` 的当前程序路径。移动程序前请关闭此项，在新位置重新开启。
- 手动传入 `--check` 时尝试在工作目录新建 `native-check.txt`，已有文件会跳过。最多记录 8 次型号、产品 ID、连接、电量、DPI、回报率和托盘状态等读数。分享前请自行检查并删除无关信息。
- 卸载时关闭自启、退出并删除程序。偏好可保留。若要彻底清理，只需移除上述程序专用的偏好键和自行生成的诊断文件。

## 设备操作边界

应用通过非官方协议查询鼠标。读取也需要发送 HID 查询报文。修改 DPI 或回报率需要用户主动提交，读取失败时不提供对应调节。共享接收器 `00B3` 和蓝牙只读。软件不会自动刷写固件或批量应用配置。

不同固件可能取整、拒绝设置或短暂重连。未确认写入时，设置可能已经改变。请先重新读取当前值，再决定是否继续。对于尚无实机记录的型号，建议先只查看读数。

## English

Use [private vulnerability reporting](https://github.com/Rinryu-Xia/FangTray/security/advisories/new) for security issues. Do not post exploit details or personal logs publicly. Verify the executable against the matching release checksums. Releases are unsigned. The utility runs without elevation, keeps preferences in the current user's registry and does not send telemetry. Hardware queries use HID reports. Changes require explicit submission. Shared receivers and Bluetooth are read-only.
