<div align="center">

# FangTray

[![Windows build and simulated tests](https://github.com/Rinryu-Xia/FangTray/actions/workflows/windows.yml/badge.svg?branch=main)](https://github.com/Rinryu-Xia/FangTray/actions/workflows/windows.yml?query=branch%3Amain)

**See your Razer mouse battery in the Windows tray. Click to adjust DPI and polling rate.**

Viper and DeathAdder series · Windows 10 / 11 x64 · 简体中文 / English

<img src="tray.png" width="404" alt="Battery, charging and compact icons on dark and light taskbars">

**[Download for Windows x64](https://github.com/Rinryu-Xia/FangTray/releases/latest/download/ViperBattery.exe)** · [3.2.3 release notes and hashes](https://github.com/Rinryu-Xia/FangTray/releases/tag/v3.2.3) · [Device matrix](COMPATIBILITY.md) · [简体中文](README.md)

</div>

![Wireless Viper, charging DeathAdder and preferences. Sample readings rendered by the app.](preview-en.png)

FangTray is a portable Win32 utility. It runs as the current user, with no background service, account or network connection. The tray shows the battery percentage and a lightning bolt while charging. [Watch the charging indicator](https://github.com/Rinryu-Xia/FangTray/releases/download/v3.2.3/motion-en.mp4)

## Get started

1. Save `ViperBattery.exe` to a permanent folder. The original filename keeps existing startup shortcuts working. This release is unsigned. Check its SHA-256 against `SHA256SUMS.txt` on the release page before opening it.
2. Run the file. Drag the icon out of the hidden icons menu if necessary. **Right-click the icon and choose 界面语言 to switch to English.** Left-click for the main panel.
3. Click the model name to choose a preferred mouse. Automatic mode prefers wired devices. A green dot identifies the current mouse. A check marks the saved preference. Two units of the same model cannot be picked separately.

To update, quit via Settings, replace the executable in place and relaunch. To uninstall, disable launch at sign-in, quit and delete the file. Preferences remain in `HKCU\Software\ViperBatterySE`.

## Choose a tray style

**Right-click the icon → [Tray style](styles-panel-en.png)**. Selecting a style applies and saves it immediately. By default, FangTray uses the white System style on a transparent background. Turn on **Compact icon** for the smaller Windows notification icon.

**Fullscreen games** — When a foreground game or browser fills the display containing the taskbar, FangTray hides the wide overlay and keeps its native tray icon. After you exit fullscreen or switch back to the desktop, the wide icon returns when its slot is available. Your Compact icon preference stays unchanged.

**Use white on dark taskbars and black on light ones.** The transparent styles use a single color without an outline, so black strokes can disappear against a dark wallpaper. If the background changes often, try **D Contrast**.

| Style | Appearance |
| --- | --- |
| System | Pixel-aligned strokes. Straight digit stems are one pixel wide on a 16-pixel-high icon. |
| A Soft | Rounded Segoe UI Semibold numerals. |
| B Crisp | Heavier strokes for the mouse and digits. |
| C Pixel | Numerals on a 5 × 7 pixel grid. |
| D Contrast | Light digits on a dark plate or dark digits on a light plate. |

<details>
<summary>Compare all five styles at actual size and 4× zoom</summary>

![Wide and compact styles on dark and light taskbars, showing full charge and 85% while charging](tray-styles-en.png)

</details>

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

- **No battery reading** — Reopening within two seconds can reuse a recent complete reading. Move the mouse and click Refresh for a fresh scan. If necessary, try the original receiver or a USB data cable. The optional alert triggers at 15% or below when the mouse is not charging. It resets when charging starts or the battery reaches 20%.
- **Icon placement** — Wide mode checks placement on foreground changes without reading window titles or content. If a menu covers a stable slot, FangTray keeps the current layout. It falls back to compact mode if there is too little space or the slot cannot be located reliably. [Report a display issue](https://github.com/Rinryu-Xia/FangTray/issues/new?template=display.yml).
- **Motion** — The outer arc animates while the main panel is visible and charging below 100%. The inner arc tracks the actual battery level. Windows and app animation switches are respected.
- **Diagnostics** — Quit the running instance, then start `.\ViperBattery.exe --check` in a writable folder. The first eight samples go to a new `native-check.txt`. Existing files are never overwritten. Review before sharing. Omit device paths, serial numbers and personal details. [Report a device issue](https://github.com/Rinryu-Xia/FangTray/issues/new?template=device.yml).

## Build and verify

With MinGW-w64, `g++` and `windres` in PATH, run `.\build.cmd` and `.\test.cmd` in PowerShell. Run `.\bench.cmd` to build the standalone [offline benchmark](PERFORMANCE.md). It uses simulated devices and offscreen windows.

[Contributing](CONTRIBUTING.md) · [Changes](CHANGELOG.md) · [Security](SECURITY.md) · [Report vulnerabilities privately](https://github.com/Rinryu-Xia/FangTray/security/advisories/new)

FangTray is an independent project unaffiliated with Razer. Trademarks belong to their respective owners. See [protocol references](README.md#来源与授权) for OpenRazer, battery-deck and the Windows SDK. Original code is available under the [MIT license](LICENSE).
