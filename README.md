# NetView

**English** | [**فارسی (Persian)**](README.fa.md) | [**Changelog / تاریخچه تغییرات**](CHANGELOG.md)

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011-0078D6?style=flat-square)](https://github.com/pouyaabsalan/NetView/releases)
[![Size](https://img.shields.io/badge/Portable%20Size-~1.51%20MB-38BDF8?style=flat-square)](https://github.com/pouyaabsalan/NetView/releases)
[![Telegram](https://img.shields.io/badge/Telegram-@pouyaabsalandev-26A5E4?style=flat-square)](https://t.me/pouyaabsalandev)

**NetView** is a lightweight, standalone Windows network monitor and bandwidth manager built to track real-time internet speeds, identify which applications or Windows services are consuming data, enforce speed limits or firewall blocks, monitor connection latency, and prevent unexpected quota overages.

**Developer:** **PouyaDev** (Pouya Absalan)  
**Telegram Channel:** [t.me/pouyaabsalandev](https://t.me/pouyaabsalandev)

---

## Interface Preview

<p align="center">
  <img src="assets/screenshot.png" alt="NetView Interface" width="380" />
</p>

---

## Key Features

- **Real-Time Traffic & Cumulative Tracking**: Live download/upload speeds, 60-second traffic graph, and persistent **Session**, **Today**, **This Month**, and **Since Install** counters with one-click reset confirmations.
- **Per-App & Service Attribution**: Identifies active applications and Windows background services (such as Windows Update, Delivery Optimization, and BITS) with live speeds and total usage.
- **Watchlist (Selected Apps Monitor)**: Pin (`★`) specific apps or services to track their combined speed, dedicated graph, and totals independently, and switch the floating desktop mini-widget between **All** and **Watchlist**.
- **Per-App Speed Limits & Instant Blocking**: Apply individual download/upload speed caps (`⚡`) or instantly block/unblock (`🔒`) network access for any app or service, plus a 1-click **Metered / Hotspot Mode** that blocks heavy Windows background services while leaving your Watchlist untouched.
- **Data Usage Quotas & Cutoff Protection**: Configure Daily, Weekly, Monthly, or Custom usage quotas with selectable actions (**Notify Only**, **Throttle**, **Block Non-Watchlist**, or **Block System**), automatic reset schedules, and visual status indicators.
- **Connection & Multi-IP Ping Monitor + Customizable Taskbar Readout**: Optional ICMP ping monitor supporting multiple custom IPs and domains with per-target live latency and primary target selection (`★`), alongside a customizable taskbar readout next to the system clock (`Ping ms`, `Download`, `Upload`, `Data Used`).
- **Privacy & Export**: 1-click Eye icon next to the local IP to mask it (`•••.•••.•••.•••`), bilingual English (LTR) & Persian (RTL) interface, CSV/JSON history export, and built-in GitHub Releases auto-updater with automatic data migration across versions.

---

## Downloads

| Version | Release | Portable `.exe` | Easy Installer `.exe` |
|---|---|---|---|
| **V 0.0.5 (Latest)** | [v0.0.5](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.5) | `NetView.exe` (~1.51 MB) | `NetView-Setup.exe` (~1.96 MB) |
| **V 0.0.4** | [v0.0.4](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.4) | `NetView.exe` (~1.45 MB) | `NetView-Setup.exe` (~1.91 MB) |
| **V 0.0.3** | [v0.0.3](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.3) | `NetView.exe` (~1.39 MB) | `NetView-Setup.exe` (~1.88 MB) |
| **V 0.0.2** | [v0.0.2](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.2) | `NetView-v0.0.2.exe` (~1.29 MB) | `NetView-Setup-v0.0.2.exe` (~1.81 MB) |
| **V 0.0.1** | [v0.0.1](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.1) | `NetView-v0.0.1.exe` (~1.25 MB) | `NetView-Setup-v0.0.1.exe` (~1.79 MB) |

---

## Version History / تاریخچه تغییرات نسخه‌ها

### V 0.0.5
- **Optional Multi-IP Ping Monitor**: Added enable/disable toggle for ping monitoring and support for adding any number of custom IPs or domains, viewing live latency per target, picking a primary target (`★`), and removing targets.
- **Complete App Locking & Custom `.exe` Blocking**: Fixed app firewall locking so Windows Firewall profiles are ensured active, full executable paths are resolved and persisted across restarts, pre-existing active TCP sockets are terminated immediately, and any `.exe` can be added directly via `+ Add App (.exe)`.
- **Reliable Startup After Reboot**: Fixed post-shutdown/reboot auto-start across different PCs and laptops by configuring battery-safe Task Scheduler XML triggers (`DisallowStartIfOnBatteries=false`), interactive user SID + working directory, automatic startup path repair, resilient Registry fallback, and system tray retry on shell boot.

### V 0.0.4
- **Built-in GitHub Auto-Updater**: Checks GitHub Releases automatically and on demand, notifies the user inside the app when a new version is published, and downloads & installs the update upon user confirmation.
- **Automatic Data Migration & Preservation**: Preserves all previous usage history, app rules, Watchlist pins, and settings when upgrading from older versions.
- **IP Visibility Eye Icon**: Replaced the IP toggle in the status header with a direct Eye icon next to the IP address for instant masking/unmasking.
- **Updated About Section**: Added software overview, copyright notice, and direct clickable **GitHub** and **Telegram Channel** (`t.me/pouyaabsalandev`) icons.

### V 0.0.3
- **UI Spacing & Privacy**: Added vertical divider & clean spacing (`↓ DL | ↑ UL`) inside summary cards and added **Hide IP** privacy mode.
- **Collapsible Hamburger Menu (`☰`)**: Slide-over navigation menu covering Dashboard, Watchlist, Limits & Quotas, History & Export, Settings, and About.
- **Watchlist Monitor**: Dedicated monitoring view and floating mini-widget toggle (`All | Watchlist`) for user-pinned applications.
- **Per-App Speed Caps & Blocking**: Individual download/upload KB/s caps, instant firewall blocking, and 1-click **Metered / Hotspot Mode**.
- **Quotas, Resets & Export**: Daily/Weekly/Monthly/Custom quotas, per-card reset confirmations, configurable reset hotkey, and CSV/JSON export.
- **Ping Monitor & Taskbar Readout**: Custom Ping target/interval with health status and customizable taskbar readout beside the clock.

### V 0.0.2
- **Since Install Counter & Reset**: Added total data tracking since installation with a 1-click Reset to 0 button.
- **Quota Limit & Temporary System Cutoff**: Custom MB/GB limit with temporary system-wide internet cutoff, alert notification, and 1-click Restore Internet.
- **Limit Status Indicators**: White readout in normal mode, green glow when a limit is active, and red glow when the limit is reached.
- **Taskbar Widget & Manual Mode**: Added Windows taskbar widget, manual switching between Full System and Apps & Windows Update Only, and an About tab.

### V 0.0.1
- **Core Bandwidth Monitor**: Real-time download/upload speed tracking, 60-second sparkline, and per-app / Windows service attribution.
- **Desktop Mini-Widget & System Tray**: Movable desktop mini-widget with Always-on-Top support and System Tray controls.
- **Bilingual Support & Auto-Start**: English & Persian UI, automatic Windows startup, and single-file GUI installer.

---

## معرفی فارسی (Persian Overview)

**NetView** یک نرم‌افزار سبک و سریع برای پایش و مدیریت مصرف اینترنت در ویندوز است که با هدف مشاهده سرعت لحظه‌ای، شناسایی دقیق برنامه‌ها و سرویس‌های مصرف‌کننده ترافیک (مانند آپدیت ویندوز و دانلود منیجرها)، مدیریت برنامه‌های منتخب، کنترل سرعت یا مسدودسازی دسترسی شبکه، پایش پینگ و جلوگیری از اتمام ناگهانی حجم اینترنت طراحی شده است.

### تغییرات نسخه‌ها (تیتر‌وار)
- **نسخه V 0.0.5**:
  - **پایش پینگ اختیاری و چندآدرسی**: امکان روشن/خاموش کردن پینگ و افزودن تعداد دلخواه IP یا دامنه، مشاهده پینگ لحظه‌ای هر آدرس و انتخاب آدرس اصلی (`★`).
  - **رفع مشکل قفل و مسدودسازی برنامه‌ها**: تضمین فعال بودن فایروال، ذخیره دائمی مسیر فایل اجرایی، قطع فوری اتصال‌های TCP فعال و امکان انتخاب مستقیم هر فایل `.exe` برای بلاک.
  - **رفع مشکل اجرای خودکار پس از خاموش و روشن شدن سیستم**: بازطراحی تسک زمان‌بندی ویندوز بدون محدودیت باتری، تنظیم مسیر پوشه اجرا و SID کاربر، پشتیبان رجیستری و تلاش مجدد برای ثبت آیکون کنار ساعت.
- **نسخه V 0.0.4**:
  - بخش **بروزرسانی** متصل به GitHub Releases با بررسی خودکار نسخه جدید، نمایش پیغام اطلاع‌رسانی در برنامه و دانلود و نصب سریع در صورت تمایل کاربر.
  - **انتقال و حفظ کامل دیتای نسخه‌های قبلی** (تاریخچه مصرف، قوانین و تنظیمات) هنگام ارتقا به نسخه جدید.
  - **آیکون چشم کنار آدرس IP** برای مخفی‌سازی یا نمایش آنی IP.
  - تکمیل بخش **درباره** شامل معرفی نرم‌افزار، کپی‌رایت و آیکون‌های متصل به **گیت‌هاب** و **کانال تلگرام (`t.me/pouyaabsalandev`)**.
- **نسخه V 0.0.3**:
  - منوی کشویی همبرگری (`☰`)، بخش اختصاصی **Watchlist** و سوییچ ویجت (`همه | منتخب`).
  - محدودسازی سرعت دانلود/آپلود و مسدودسازی فوری هر برنامه یا سرویس + حالت **هات‌اسپات**.
  - سهمیه‌بندی روزانه/هفتگی/ماهانه/دلخواه، دکمه ریست مجزا با تاییدیه، کلید میانبر ریست و خروجی **CSV** و **JSON**.
  - پایش وضعیت اتصال و **پینگ** با آدرس دلخواه + **نمایشگر سفارشی کنار ساعت ویندوز**.
- **نسخه V 0.0.2**:
  - شمارنده مصرف **از زمان نصب** با دکمه ریست صفر، تعریف سقف مصرف با **قطع موقت اینترنت سیستم**، هاله سبز/قرمز وضعیت، ویجت نوار وظیفه و تفکیک دستی مصرف.
- **نسخه V 0.0.1**:
  - پایش لحظه‌ای سرعت و تفکیک مصرف برنامه‌ها و سرویس‌های ویندوز، ویجت شناور دسکتاپ، اجرای خودکار هنگام روشن شدن ویندوز، رابط دوزبانه فارسی/انگلیسی و نصاب تک‌فایل.

---

## Copyright & License

© 2026 **PouyaDev** (Pouya Absalan). Licensed under the [MIT License](LICENSE).
