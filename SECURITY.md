# 安全与隐私

请通过 [GitHub 私密漏洞报告](https://github.com/Rinryu-Xia/FangTray/security/advisories/new) 提交安全问题。如入口不可用，请只在普通 Issue 中请求开启私密报告，勿公开漏洞细节、个人日志或设备路径。

- 仅从本仓库 Releases 下载。当前版本未做 Authenticode 签名。用 PowerShell 运行 `Get-FileHash .\ViperBattery.exe -Algorithm SHA256`，与同一版本的 SHA256SUMS.txt 比对。校验值可检查文件一致性，不能独立证明发布者身份。
- 不需要管理员权限。默认不记录日志，不联网。使用 --check 时会在工作目录新建 native-check.txt，已有文件时跳过。请先检查内容再分享。
- 仅在用户提交时尝试修改设备。共享接收器 00B3 和蓝牙只读。请确认型号与当前数值再应用。尚无充分实机数据时，建议只读使用。
- 此工具使用非官方协议，可能遇到设备不响应、设置被取整或短时断开。若出现异常请停止调节、重新连接设备并用厂商工具核对。
