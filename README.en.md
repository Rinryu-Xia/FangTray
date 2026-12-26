<div align="center">

# FangTray

**See your Razer mouse battery in the Windows tray. Click to adjust DPI and polling rate.**

Viper and DeathAdder series · Windows 10 / 11 x64 · 简体中文 / English

<img src="tray.png" width="404" alt="Battery, charging and compact icons on dark and light taskbars">

**[Download for Windows](https://github.com/Rinryu-Xia/FangTray/releases/latest/download/ViperBattery.exe)** · [Release notes and hashes](https://github.com/Rinryu-Xia/FangTray/releases/latest) · [Device matrix](COMPATIBILITY.md) · [简体中文](README.md)

</div>

![Wireless Viper, charging DeathAdder and preferences. Sample readings rendered by the app.](preview-en.png)

FangTray is a portable Win32 utility. It runs as the current user, with no background service, account or network connection. The thin tray outline is white by default. You can switch to black or use the compact Windows icon. [Watch the charging indicator](https://github.com/Rinryu-Xia/FangTray/releases/download/v3.2.0/motion-en.mp4)

## Get started

1. Save `ViperBattery.exe` to a permanent folder. The original filename keeps existing startup shortcuts working. This release is unsigned. Check its SHA-256 against `SHA256SUMS.txt` on the release page before opening it.
2. Run the file. Drag the icon out of the hidden icons menu if necessary. **Right-click the icon and choose 界面语言 to switch to English.** Left-click for the main panel.
3. Click the model name to choose a preferred mouse. Automatic mode prefers wired devices. A green dot identifies the current mouse. A check marks the saved preference. Two units of the same model cannot be picked separately.

To update, quit via Settings, replace the executable in place and relaunch. To uninstall, disable launch at sign-in, quit and delete the file. Preferences remain in `HKCU\Software\ViperBatterySE`.

## Check your device

The [matrix](COMPATIBILITY.md) covers 26 model profiles and 41 USB product IDs. Physical testing so far covers specific functions on DeathAdder V3 Pro and Viper V3 Pro SE. Other profiles still need hardware confirmation.

- **USB or 2.4 GHz** displays battery status when reported. Wired-only models show USB power. Controls appear when the corresponding setting can be read.
- **Shared receiver 00B3 and selected Bluetooth LE connections** have experimental read-only support. Bluetooth depends on the battery property exposed by Windows.
- **Polling rates** include 125, 500 and 1000 Hz, with 2000, 4000 or 8000 Hz on selected interfaces. The interval is calculated from the selected rate. Actual event frequency depends on hardware and firmware.

## Make adjustments

| Action | How |
| --- | --- |
| Change DPI | Pick a preset or type a value. ↑ and ↓ step by 50. Click Apply DPI or press Enter in the field. Both axes take the same value. |
| Change polling rate | Select a rate, then click Apply rate. DPI and rate are submitted separately. |
| Review or cancel | The arrow points from the current value to the proposed value. Click × to discard it. Previous fills the last confirmed equal-axis DPI for review. |
| Navigate | Tab or Shift + Tab moves focus. ← and → cycle presets. Esc goes back or closes the panel. |

FangTray checks the connected device and its settings again before writing, then reads back the result. If the mouse reconnects or a value is unconfirmed, refresh before trying again. Avoid simultaneous edits in other utilities. No saved DPI or polling rate is automatically applied at startup.

## Troubleshooting

- **No battery reading** — Move the mouse, refresh, then try the original receiver or a USB data cable. Battery reads normally run every five seconds. The optional low battery alert triggers at 15% or below and resets on charging or at 20%.
- **Icon placement** — Compact mode uses the native notification icon. Wide mode monitors foreground changes for alignment without reading window titles or content. [Report a display issue](https://github.com/Rinryu-Xia/FangTray/issues/new?template=display.yml).
- **Motion** — The outer arc animates while the main panel is visible and charging below 100%. The inner arc tracks the actual battery level. Windows and app animation switches are respected.
- **Diagnostics** — Quit the running instance, then start `.\ViperBattery.exe --check` in a writable folder. The first eight samples go to a new `native-check.txt`. Existing files are never overwritten. Review before sharing. Omit device paths, serial numbers and personal details. [Report a device issue](https://github.com/Rinryu-Xia/FangTray/issues/new?template=device.yml).

## Build and verify

With MinGW-w64, `g++` and `windres` in PATH, run `.\build.cmd` and `.\test.cmd` in PowerShell. The tests use simulated hardware. See [contributing](CONTRIBUTING.md), [benchmarks](PERFORMANCE.md), [changes](CHANGELOG.md) and [security](SECURITY.md). [Report vulnerabilities privately](https://github.com/Rinryu-Xia/FangTray/security/advisories/new).

FangTray is an independent project unaffiliated with Razer. Trademarks belong to their respective owners. See [protocol references](README.md#来源与授权) for OpenRazer, battery-deck and the Windows SDK. Original code is available under the [MIT license](LICENSE).
