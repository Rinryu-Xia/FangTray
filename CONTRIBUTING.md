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

## 托盘显示反馈

请注明 Windows 和 FangTray 版本、缩放比例、多屏与自动隐藏设置，以及出现问题时切换了哪些窗口。右键图标 → [托盘样式](styles-panel-cn.png)，记下样式名称、「白色线条」和「紧凑显示」的状态。

黑线在深色背景上可能很难辨认。可以先用白线或「D 高对比」对照，再说明图标是变暗、变小、移位还是消失。若提供截图，只需截取图标所在的小块区域，避免公开完整桌面。

## 在 Windows 上构建

仓库使用 C++17、Win32、GDI+ 和 Windows HID。将 MinGW-w64 的 `bin` 加入 PATH。发布构建使用 x64 WinLibs GCC 16.1.0。以下脚本从各自所在目录工作。

| 命令 | 结果 |
| --- | --- |
| `.\check.cmd` | 依次构建、运行模拟测试、生成双语状态图，任何一步失败即停止 |
| `.\build.cmd` | 生成单文件 `ViperBattery.exe` |
| `.\test.cmd` | 运行模拟设备、托盘、缓存、交互和退出测试 |
| `.\gallery.cmd --all` | 重绘中英文首页预览、样式选择页、五款图标对照、充电相位和 100%、125%、150%、200% 状态图 |
| `.\gallery.cmd --video` | 额外生成两份 576 × 772 的 BGRA 帧，30 fps，每份约 366 MiB |
| `.\bench.cmd` | 编译独立的离线基准程序 `bench.exe`，运行参数见[性能报告](PERFORMANCE.md) |

测试与基准程序使用模拟设备应答和屏幕外窗口，无需连接真鼠标。提交性能对比时请写明版本、场景、屏幕 DPI、预热与采样时间，区分私有内存和工作集。实际任务栏的遮挡、缩放与对比度仍需在桌面上核验。

## Windows 自动检查

[Windows checks](https://github.com/Rinryu-Xia/FangTray/actions/workflows/windows.yml) 在推送和拉取请求时运行。有写入权限的维护者也可在该页面选择 **Run workflow**，指定分支后手动运行。

[工作流](.github/workflows/windows.yml) 使用 GitHub 托管的标准 `windows-2025` 环境，校验 WinLibs GCC 16.1.0 x64 压缩包的 SHA-256，再分别执行构建、模拟回归和双语预览。它只申请仓库内容读取权限，不保留检出凭据，不发布正式版本。更新工具链时请同时核对下载地址、校验值和版本号，引用的 Actions 要固定到完整提交 SHA。

打开一次运行的 **Summary → Artifacts** 查看产物，保留 3 天。

| 产物 | 内容 |
| --- | --- |
| `FangTray-windows-x64` | 检查成功后提供 `ViperBattery.exe` 和 `SHA256SUMS.txt`。日常使用请下载[正式版](https://github.com/Rinryu-Xia/FangTray/releases/latest)。 |
| `windows-evidence` | 工具链、构建、模拟测试和预览日志。成功时含 18 张 PNG，失败时尽量保留已生成的证据。 |

排查失败时先看首个失败步骤和对应日志。若构建成功但模拟测试失败，仍会尝试生成预览，整次检查保持失败。可在本地运行“在 Windows 上构建”中的对应命令复现。CI 不连接实体鼠标，不运行 `--check`。请勿把个人诊断文件、真实设备路径或桌面截图加入上传列表。

## 提交代码

- 新增型号请说明 PID 来源、连接类型和测试范围，同时更新 `devices.h`、兼容表、边界测试。区分协议推断和实机结果。
- 设备写入必须保留显式提交、身份复核、失败处理与读回确认。蓝牙和共享接收器保持只读。
- 界面改动请检查两种语言、键盘操作、高缩放、离线和只读状态。托盘改动请检查[五款样式](tray-styles-cn.png)在深浅背景、宽图标和紧凑模式下的表现，特别留意个位数、100% 和充电闪电的间距。
- 请勿提交临时程序、原始视频、诊断日志或私人路径。
- 请说明改动目的和复现方式，附上实际运行的检查。仅贡献有权按 [MIT](LICENSE) 发布的代码或素材。
