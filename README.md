# NetView

**English** | [**فارسی**](README.fa.md) | [**العربية**](README.ar.md) | [**Русский**](README.ru.md) | [**中文**](README.zh.md) | [**हिन्दी**](README.hi.md) | [**Changelog**](CHANGELOG.md)

[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20%7C%20macOS-0078D6?style=flat-square)](https://github.com/pouyaabsalan/NetView/releases)
[![Size](https://img.shields.io/badge/Portable%20Size-~1.58%20MB-38BDF8?style=flat-square)](https://github.com/pouyaabsalan/NetView/releases)
[![Telegram](https://img.shields.io/badge/Telegram-@pouyaabsalandev-26A5E4?style=flat-square)](https://t.me/pouyaabsalandev)

**NetView** is a lightweight, standalone cross-platform network monitor and bandwidth manager for **Windows 10/11**, **Linux**, and **macOS** built to track real-time internet speeds, identify which applications or system services are consuming data, enforce speed limits or firewall blocks, monitor connection latency, and prevent unexpected quota overages.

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
- **Per-App Attribution & Stable Sorting**: Identifies active applications and Windows background services (such as Windows Update, Delivery Optimization, and BITS) with live speeds and total usage, with user-selectable stable sorting (**High → Low** or **Low → High**) so rows never jump unexpectedly.
- **Watchlist & Multi-Mode Floating Widget**: Pin (`★`) specific apps or services to track their combined speed, dedicated graph, and totals independently, and switch the floating desktop mini-widget between **All**, **Watchlist**, and a numbered live **Ping List**.
- **Per-App Speed Limits & Instant Blocking**: Apply individual download/upload speed caps (`⚡`) or instantly block/unblock (`🔒`) network access for any app or service, plus a 1-click **Metered / Hotspot Mode** that blocks heavy Windows background services while leaving your Watchlist untouched.
- **Data Usage Quotas & Cutoff Protection**: Configure Daily, Weekly, Monthly, or Custom usage quotas with selectable actions (**Notify Only**, **Throttle**, **Block Non-Watchlist**, or **Block System**), automatic reset schedules, and visual status indicators.
- **Connection & Multi-IP Ping Monitor + Taskbar Ping Slider**: Optional ICMP ping monitor supporting unlimited custom IPs and domains, alongside a customizable taskbar readout next to the clock (`Ping ms`, numbered **Ping Slider** `1: 42ms`, `Download`, `Upload`, `Data Used`).
- **Privacy, IP Source & Multilingual UI**: 1-click Eye icon next to the IP with selectable **Local IP** or **Public IP** display, categorized collapsible **Settings** supporting **6 languages** (**English, Persian, Arabic, Russian, Chinese, Hindi**), CSV/JSON export, and built-in GitHub Releases auto-updater with automatic data migration across versions.

---

## Downloads

| Version | Release | Portable `.exe` | Easy Installer `.exe` |
|---|---|---|---|
| **V 0.0.6 (Latest)** | [v0.0.6](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.6) | Windows: `NetView.exe` (~1.58 MB) • Linux: `.tar.gz` (~185 KB) • macOS: `.zip` (~322 KB) | Windows: `NetView-Setup.exe` (~2.00 MB) • Linux: `.deb` (~165 KB) • macOS: `.dmg` (~655 KB, Universal `arm64 + x86_64`) |

#### Install Notes for Linux & macOS
- **Linux (Ubuntu / Debian / `.deb`)**: `sudo apt install ./NetView-V0.0.6-linux-amd64.deb` (or extract `NetView-V0.0.6-linux-x64.tar.gz` and run `./install.sh`).
- **macOS (Apple Silicon & Intel Universal)**: Open `NetView-V0.0.6-macOS-universal.dmg` and drag **NetView** to **Applications** (on first launch, right-click → **Open** or run `xattr -cr /Applications/NetView.app` if Gatekeeper prompts for unsigned builds).
| **V 0.0.5** | [v0.0.5](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.5) | `NetView.exe` (~1.51 MB) | `NetView-Setup.exe` (~1.96 MB) |
| **V 0.0.4** | [v0.0.4](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.4) | `NetView.exe` (~1.45 MB) | `NetView-Setup.exe` (~1.91 MB) |
| **V 0.0.3** | [v0.0.3](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.3) | `NetView.exe` (~1.39 MB) | `NetView-Setup.exe` (~1.88 MB) |
| **V 0.0.2** | [v0.0.2](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.2) | `NetView-v0.0.2.exe` (~1.29 MB) | `NetView-Setup-v0.0.2.exe` (~1.81 MB) |
| **V 0.0.1** | [v0.0.1](https://github.com/pouyaabsalan/NetView/releases/tag/v0.0.1) | `NetView-v0.0.1.exe` (~1.25 MB) | `NetView-Setup-v0.0.1.exe` (~1.79 MB) |

---

## Version History / تاریخچه تغییرات نسخه‌ها

### V 0.0.6
- **Cross-Platform Editions (Linux & macOS)**: Added native lightweight editions for **Linux** (`.deb` and portable `.tar.gz`) and **macOS Universal (`arm64` + `x86_64` `.dmg` and `.zip`)** with native system network tracking, floating mini-widget, taskbar/menu-bar Ping Slider, 6-language UI, and auto-start.
- **Taskbar Ping Slider Mode**: Added an optional slider mode to the taskbar readout that cycles through all configured ping targets and separates each target cleanly by index (`1: 42ms`, `2: 165ms`).
- **Local vs. Public IP Header Selector**: Added a Settings option to choose whether the main status header displays your **Local Network IP (`LAN`)** or **Public IP (`WAN`)**, with the same 1-click Eye masking toggle.
- **Floating Widget Ping List**: Added a **Ping** mode to the floating desktop widget alongside **All** and **Watchlist** to display all numbered ping targets with live latencies.
- **6 Languages & Settings-Only Language Control**: Removed the language button from the top window bar (now configured in Settings) and added full **Arabic**, **Russian**, **Chinese**, and **Hindi** translations alongside Persian and English.
- **Stable Cumulative App Sorting**: Replaced fluctuating speed-based reordering with stable usage sorting (**High → Low** or **Low → High**), toggleable from the Dashboard or Settings.
- **Categorized Collapsible Settings**: Organized Settings into 5 clean expandable categories (`General & Language`, `Privacy, IP & Sorting`, `Connection & Multi-IP Ping`, `Taskbar & Floating Widget`, `Data & Maintenance`).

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
- **نسخه V 0.0.6**:
  - **انتشار نسخه بومی لینوکس و مک**: عرضه رسمی برای **لینوکس** (پکیج `.deb` و نسخه پرتابل `.tar.gz`) و **مک Universal (`arm64 + x86_64` فایل `.dmg` و `.zip`)** با تمام قابلیت‌ها و نمایشگر نوار منو.
  - **حالت اسلایدر پینگ کنار ساعت**: چرخش تمام پینگ‌های تعریف‌شده در نوار وظیفه و تفکیک عددی آن‌ها (`1: 42ms`، `2: 165ms`).
  - **انتخاب نوع IP هدر (داخلی یا پابلیک)**: امکان نمایش IP شبکه داخلی یا IP عمومی اینترنت در بالای صفحه اصلی از طریق تنظیمات.
  - **نمایش لیست پینگ‌ها در ویجت شناور**: افزوده شدن حالت **پینگ** به ویجت شناور دسکتاپ کنار حالت‌های **همه** و **منتخب**.
  - **حذف دکمه زبان از هدر و افزودن ۴ زبان جدید**: انتقال تغییر زبان به بخش تنظیمات و پشتیبانی کامل از **عربی، روسی، چینی و هندی** در کنار فارسی و انگلیسی.
  - **پایداری و مرتب‌سازی دلخواه لیست برنامه‌ها**: توقف جابه‌جایی مداوم ردیف‌ها و مرتب‌سازی از **پرمصرف به کم‌مصرف** یا برعکس به انتخاب کاربر.
  - **دسته‌بندی تنظیمات**: سازمان‌دهی تنظیمات در ۵ بخش بازشونده مجزا با زیرمجموعه‌های اختصاصی.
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
