# NetView

**English** | [**فارسی (Persian)**](README.fa.md) | [**Changelog / تاریخچه تغییرات**](CHANGELOG.md)

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011-0078D6?style=flat-square)](https://github.com/pouyaabsalan/NetView/releases)
[![Language](https://img.shields.io/badge/C%2B%2B-20%20%2F%20Direct2D-2EE58C?style=flat-square)](https://github.com/pouyaabsalan/NetView)
[![Size](https://img.shields.io/badge/Portable%20Size-~1.39%20MB-38BDF8?style=flat-square)](https://github.com/pouyaabsalan/NetView/releases)

**NetView** (formerly *NetViwe* in V 0.0.1–V 0.0.2) is an ultra-lightweight (~1.39 MB), zero-dependency native Windows internet & bandwidth monitor built in C++20 with Direct2D & DirectWrite, featuring a dark glassmorphic Windscribe-inspired UI, full **English (LTR)** & **Persian (RTL)** support (`Peyda` font with `Segoe UI` fallback), Kernel ETW per-app tracking, Watchlist monitoring, instant firewall blocks & speed caps, live Ping diagnostics, and a customizable Windows Taskbar readout.

**Developer:** **PouyaDev** (Pouya Absalan)

---

## Downloads (All Versions)

| Version | Release | Portable `.exe` | Easy Installer `.exe` |
|---|---|---|---|
| **V 0.0.3 (Latest)** | [v0.0.3](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.3) | `NetView.exe` (~1.39 MB) | `NetView-Setup.exe` (~1.88 MB) |
| **V 0.0.2** | [v0.0.2](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.2) | `NetViwe.exe` (~1.29 MB) | `NetViwe-Setup.exe` (~1.81 MB) |
| **V 0.0.1** | [v0.0.1](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.1) | `NetViwe.exe` (~1.25 MB) | `NetViwe-Setup.exe` (~1.79 MB) |

---

## Version Changes / تاریخچه تغییرات نسخه‌ها

### V 0.0.3 — NetView (Latest)
- **Brand Rename & UI Refinements**: Renamed all references from *NetViwe* to **NetView**, improved spacing & vertical separator (`↓ DL | ↑ UL`) inside summary cards, and added a **Hide IP** privacy toggle (`•••.•••.•••.•••`).
- **Collapsible Hamburger Drawer (`☰`)**: Animated slide-over navigation menu (**Dashboard**, **Watchlist**, **Limits & Quotas**, **History & Export**, **Settings**, **About / GitHub**) with quick `Hide IP`, `Metered / Hotspot Mode`, and `Export CSV` controls.
- **Dedicated Watchlist (Selected Apps Monitor)**: Star/pin (`★`) any apps or Windows services to monitor combined live speed, dedicated 60s sparkline, and totals, plus an `All | Watchlist` toggle on the floating mini-widget.
- **Per-App Speed Limits & Instant Block**: Download/Upload KB/s caps (`⚡`) and instant Windows Firewall block/unblock (`🔒`) per app or service, plus 1-click **Metered / Hotspot Mode** to block noisy background Windows services (`DoSvc`, `wuauserv`, `BITS`).
- **Data Usage Quotas & Independent Resets**: Daily / Weekly / Monthly / Custom quotas with selectable actions (**Notify Only**, **Throttle**, **Block Non-Watchlist**, **Block System**), scheduled auto-resets, per-card `↺` reset confirmations, and a configurable session-reset hotkey.
- **History & Export**: Daily / Weekly / Monthly per-app breakdowns with **CSV (UTF-8 BOM)** and **JSON** export.
- **Connection & Ping Monitor + Customizable Taskbar Readout**: Async ICMP Ping (`IcmpSendEcho`) with custom host/interval & Online/High-Latency/Offline indicators, plus customizable taskbar checkboxes next to the clock (`Ping ms`, `Download`, `Upload`, `Data Used`).

### V 0.0.2 — NetViwe
- **Since Install Counter & Reset**: Added total data consumption tracking since installation (`Since Install`) with a 1-click **Reset to 0** button.
- **Data Limit & Temporary System Internet Cutoff**: Added custom MB/GB data limit configuration with automatic temporary system-wide firewall cutoff when the limit is reached, warning notification, and 1-click **Restore Internet**.
- **Visual Limit Halo States**: Crisp white text in normal mode, **green halo** underneath text when a limit is active, and **red halo** underneath text when the limit is reached.
- **Windows 11 Taskbar / Start-Bar Widget**: Added an embedded live speed & usage widget docked on the Windows 11 taskbar alongside the floating desktop widget.
- **Manual Usage Mode & About Tab**: Added manual switching between **Full System** and **Apps & Windows Update Only**, plus an **About** tab with developer info (`Pouya Absalan`).

### V 0.0.1 — NetViwe (Initial Release)
- **Lightweight Native Core**: Built in C++20 + Direct2D + DirectWrite (~1.25 MB standalone `.exe`) with Windscribe-inspired dark navy & emerald UI.
- **Real-Time Speed & Per-App / Service Breakdown**: Live download/upload speed, 60-second sparkline, `GetIfTable2` adapter stats, and Kernel ETW per-process tracking separating apps (`IDMan.exe`, browsers) and Windows services (`Windows Update`, `Delivery Optimization`, `BITS`).
- **Desktop Floating Widget & System Tray**: Draggable translucent mini-widget with Always-on-Top support and System Tray menu.
- **Bilingual EN / FA + Peyda Font & Auto-Start**: Full Persian (RTL) & English (LTR) switching using the `Peyda` system font, Windows boot auto-start by default, and a single-file GUI installer (`NetViwe-Setup.exe`).

---

## معرفی فارسی (Persian Summary)

**NetView** یک نرم‌افزار فوق‌سبک (~۱.۳۹ مگابایت) و بومی برای ویندوز ۱۰ و ۱۱ است که با C++20 و Direct2D ساخته شده و بدون نیاز به هیچ پیش‌نیازی مصرف لحظه‌ای اینترنت، برنامه‌ها و سرویس‌های پرمصرف (مانند آپدیت ویندوز و دانلود منیجر) را پایش و کنترل می‌کند.

### خلاصه تغییرات نسخه‌ها (تیتر‌وار)
- **نسخه V 0.0.3 (جدیدترین — NetView)**:
  - تغییر نام به **NetView**، اصلاح فاصله و خط جداکننده بین دانلود و آپلود و افزودن قابلیت **مخفی‌سازی IP** (`Hide IP`).
  - منوی کشویی همبرگری (`☰`) شامل داشبورد، لیست منتخب، محدودیت و سهمیه، تاریخچه و خروجی، تنظیمات و درباره/گیت‌هاب.
  - بخش **Watchlist** برای پایش اختصاصی برنامه‌های ستاره‌دار به همراه نمودار زنده و دکمه تغییر حالت ویجت (`همه | منتخب`).
  - **محدودسازی سرعت (`⚡`)** و **مسدودسازی فوری (`🔒`)** برای هر برنامه یا سرویس + حالت تک‌کلیکی **هات‌اسپات (Hotspot Mode)**.
  - **سهمیه‌بندی (Quota)** روزانه/هفتگی/ماهانه/دلخواه با اقدامات اعلان، کاهش سرعت یا قطع اینترنت + دکمه ریست با تاییدیه و کلید میانبر ریست.
  - خروجی **CSV** و **JSON** از تاریخچه مصرف روزانه، هفتگی و ماهانه.
  - **پایش پینگ (Ping)** با آدرس و بازه دلخواه + **نمایشگر سفارشی کنار ساعت ویندوز** با چک‌باکس انتخابی (`Ping ms`، `دانلود`، `آپلود`، `حجم مصرفی`).
- **نسخه V 0.0.2 (NetViwe)**:
  - شمارنده مجموع مصرف **از زمان نصب** با دکمه **ریست صفر**، تعریف لیمیت حجم با **قطع موقت اینترنت سیستم**، هاله سبز/قرمز زیر نوشته‌ها، ویجت نوار استارت ویندوز ۱۱، تفکیک دستی مصرف و تب درباره.
- **نسخه V 0.0.1 (NetViwe)**:
  - نسخه پایه سبک با ظاهر الهام‌گرفته از Windscribe، پایش لحظه‌ای و تفکیک برنامه‌ها و آپدیت ویندوز، ویجت شناور دسکتاپ، استارت‌آپ پیش‌فرض، پشتیبانی کامل فارسی (RTL) و انگلیسی با فونت `Peyda` و نصاب تک‌فایل.

---

## Build from Source

Requires MSYS2 UCRT64 (`g++` 14+, `windres`, and Python 3):

```bat
cd src
build.bat
```

## License

MIT License — Copyright (c) 2026 **PouyaDev** (Pouya Absalan).
