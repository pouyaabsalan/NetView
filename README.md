# NetView (`V 0.0.3`)

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011-0078D6?style=flat-square)](https://github.com/pouyaabsalan/NetView/releases)
[![Language](https://img.shields.io/badge/C%2B%2B-20%20%2F%20Direct2D-2EE58C?style=flat-square)](https://github.com/pouyaabsalan/NetView)
[![Size](https://img.shields.io/badge/Size-~1.39%20MB-38BDF8?style=flat-square)](https://github.com/pouyaabsalan/NetView/releases)

**NetView** is an ultra-lightweight (~1.39 MB), zero-dependency native Windows network monitor written in C++20 with Direct2D & DirectWrite, featuring a Windscribe-inspired dark glassmorphic UI, full **English (LTR)** & **Persian (RTL)** localization (`Peyda` font with `Segoe UI` fallback), kernel-level per-app ETW tracking, Watchlist monitoring, instant firewall blocks & speed caps, live Ping diagnostics, and a customizable Windows Taskbar readout.

**Author:** PouyaDev (Pouya Absalan)

---

## Key Features

- **Real-Time Traffic & Live Sparklines**: Tracks live Download/Upload speeds and cumulative **Session**, **Today**, **This Month**, and **Since Install** counters with 60-second sparklines.
- **Per-App & Windows Service Tracking**: Uses Kernel ETW (`Microsoft-Windows-Kernel-Network`) and `EnumServicesStatusExW` to separate normal apps (`IDMan.exe`, browsers, etc.) from `svchost.exe` services (e.g., `Windows Update`, `Delivery Optimization`, `BITS`).
- **Collapsible Hamburger Drawer (`☰`)**: Quick navigation across **Dashboard**, **Watchlist**, **Limits & Quotas**, **History & Export**, **Settings**, and **About / GitHub**, plus quick **Hide IP** (`•••.•••.•••.•••`) and **Metered / Hotspot Mode** toggles.
- **Watchlist (Selected Apps Monitor)**: Pin (`★`) any apps/services to monitor their combined live speeds, dedicated sparkline, and totals, and switch the floating mini-widget between **All** and **Watchlist Only**.
- **Per-App Speed Limits & Instant Block**: Set individual Download/Upload caps (`⚡` KB/s) or instantly block/unblock (`🔒`) any app or Windows service via Windows Firewall (`INetFwPolicy2`).
- **Data Usage Quotas & Visual States**: Daily / Weekly / Monthly / Custom caps with configurable threshold actions (**Notify Only**, **Throttle**, **Block Non-Watchlist**, **Block System**), scheduled resets, per-card reset confirmations, and white / green-halo / red-halo status indicators.
- **Connection & Ping Monitor + Customizable Taskbar Readout**: Lightweight async ICMP ping monitor (`IcmpSendEcho`) for any domain or IP + customizable Windows Taskbar readout beside the clock (`Ping ms`, `↓ Download`, `↑ Upload`, `Data Used`).
- **History & Export**: Daily / Weekly / Monthly per-app breakdowns with **CSV (UTF-8 BOM)** and **JSON** export.

---

## Download & Install

Grab the latest binaries from the [**Releases**](https://github.com/pouyaabsalan/NetView/releases) page:
- **`NetView-Setup.exe`** — Single-file easy GUI installer (creates shortcuts, optional admin startup task, and Windows uninstaller).
- **`NetView.exe`** — Standalone portable executable (~1.39 MB, no external runtime required).

---

## Build from Source

Requires MSYS2 UCRT64 (`g++` 14+, `windres`, and Python 3 for compressing the installer payload):

```bat
cd src
build.bat
```

This produces `NetView.exe` and `NetView-Setup.exe` in the repository root.

---

## License

MIT License — Copyright (c) 2026 PouyaDev (Pouya Absalan).
