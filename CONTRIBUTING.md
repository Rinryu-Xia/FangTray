# 参与 FangTray

欢迎反馈毒蝰和炼狱蝰蛇系列的读数、托盘显示和交互问题。只读测试同样有价值。无需为了反馈临时更改鼠标设置。

## 设备反馈

[设备兼容性](https://github.com/Rinryu-Xia/FangTray/issues/new?template=device.yml)　·　[托盘和界面](https://github.com/Rinryu-Xia/FangTray/issues/new?template=display.yml)　·　[私密报告安全问题](https://github.com/Rinryu-Xia/FangTray/security/advisories/new)

请提供程序版本、Windows 版本、型号、连接方式和现象。USB 产品 ID 是硬件 ID 中 `PID_` 后的四位十六进制数字，例如 `00C3`。只贴这四位即可。

需要读数时，从设置退出程序。在程序所在的可写目录打开 PowerShell，运行

```powershell
.\ViperBattery.exe --check
```

查看当前目录新建的 `native-check.txt`。程序最多写入前 8 次采样，之后仍常驻托盘。若文件已存在，先移走旧文件再启动。只摘录有关字段，去掉用户名、序列号、设备路径和不相关的桌面内容。

显示问题请注明缩放比例、是否多屏、是否隐藏任务栏、线条颜色、紧凑模式状态，以及切换哪些窗口时出现。无需上传完整桌面截图。

## 在 Windows 上构建

仓库使用 C++17、Win32、GDI+ 和 Windows HID。将 MinGW-w64 的 `bin` 加入 PATH。发布构建使用 x64 WinLibs GCC 16.1.0。以下脚本从各自所在目录工作。

| 命令 | 结果 |
| --- | --- |
| `.\check.cmd` | 依次构建、运行模拟测试、生成双语状态图，任何一步失败即停止 |
| `.\build.cmd` | 生成单文件 `ViperBattery.exe` |
| `.\test.cmd` | 运行模拟设备、托盘、缓存、交互和退出测试 |
| `.\gallery.cmd --all` | 重绘首页预览、充电相位和 100%、125%、150%、200% 状态图 |
| `.\gallery.cmd --video` | 额外生成两份 576 × 772 的 BGRA 帧，30 fps，每份约 366 MiB |
| `.\bench.cmd` | 编译[离线性能基准](PERFORMANCE.md) |

测试使用模拟的设备应答和屏幕外窗口。无需连接真鼠标。字体和光栅化结果可能因 Windows 环境而异。`ci/windows.yml` 是可选的只读构建检查模板，默认不运行，也不发布软件。

## 提交代码

- 新增型号请说明 PID 来源、连接类型和测试范围，同时更新 `devices.h`、兼容表、边界测试。区分协议推断和实机结果。
- 设备写入必须保留显式提交、身份复核、失败处理与读回确认。蓝牙和共享接收器保持只读。
- 界面改动请检查两种语言、键盘操作、高缩放、离线和只读状态。请勿提交临时程序、原始视频、诊断日志或私人路径。
- 请说明改动目的和复现方式，附上实际运行的检查。仅贡献有权按 [MIT](LICENSE) 发布的代码或素材。
