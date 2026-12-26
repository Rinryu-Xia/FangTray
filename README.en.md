# FangTray 3.0.1

[简体中文](README.md) · [Device matrix](COMPATIBILITY.md) · [MIT](LICENSE)

A native Windows 10/11 tray utility for Razer Viper and DeathAdder mice. The transparent icon shows battery level and charging state. Wired-only mice get a USB power indicator. No background service, telemetry or administrator access is required.

![Device controls and preferences with sample values](preview-en.png)

## Quick start

Run `ViperBattery.exe` from a permanent folder. The name preserves compatibility with older startup entries. Drag the icon out of the hidden tray if needed.

- Left-click for battery, sensitivity and polling rate. Select a preferred model at the top. Automatic mode tries wired devices first and falls back to responsive devices. Identical models are grouped.
- Select a DPI preset or enter a number and click **Apply**. Enter in the input field also commits. X and Y are set together. **Previous** fills the last equal-axis value for review.
- Select a rate and click **Apply rate** separately. The illustration shows a pending 500 Hz selection while the mouse still reports 1000 Hz. The interval is calculated from the selection. It does not measure USB traffic.
- Right-click for sign-in startup, icon color and size, language, and optional 15% battery alerts. Esc returns or dismisses.

## Verification and limits

See the [device matrix](COMPATIBILITY.md) for hardware evidence and limitations. Entries are protocol profiles. Only DeathAdder V3 Pro PID 00C3 was physically tested for rate changes at 1000 → 500 → 1000 Hz. High rates require compatible hardware and firmware. A device may briefly disconnect or round a value. A failed verification can still mean the device changed. Refresh before retrying. Avoid concurrent writes from other utilities. Settings are never reapplied automatically.

USB battery queries normally run every 5 seconds. Hidden panels reduce detail queries to roughly 15 seconds on stable battery devices. The app refreshes when opened and verifies device identity and values before writes. Bluetooth battery support is experimental.

## Build and test

Use MinGW-w64 on Windows x64 with g++ and windres on PATH. Run `.\build.cmd`, then `.\test.cmd` in PowerShell. Tests simulate feature reports and draw an offscreen window. Run tests locally. Simplified Chinese is the default. Shared receiver 00B3 is read-only. Move any existing native-check.txt before diagnostics.

Quit any running instance before launching `.\ViperBattery.exe --check` from a writable directory. The first eight samples go to `native-check.txt`. Check the file before sharing. Do not send serial numbers or device paths.

To remove, disable launch at sign-in, quit and delete the binary. Preferences remain at `HKCU\Software\ViperBatterySE`. The Run value is named `ViperMouseBatterySE`.

This independent project has no affiliation with Razer. See [protocol references](README.md#来源与授权) for the OpenRazer, battery-deck and Windows SDK references. Trademarks belong to their respective owners.
