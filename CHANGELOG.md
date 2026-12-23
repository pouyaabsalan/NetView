# Changelog / تاریخچه تغییرات

## V 0.0.6
### English
- **Linux & macOS Editions**: Added native **Linux** (`.deb` & `.tar.gz`) and **macOS Universal (`arm64 + x86_64` `.dmg` & `.zip`)** builds.
- **Taskbar Ping Slider**: Added a numbered slider mode (`1: 42ms`, `2: 165ms`) to the taskbar readout to cycle through all configured ping targets.
- **Local IP vs. Public IP Display**: Added a Settings selector to display either Local Network IP (`LAN`) or Public IP (`WAN`) in the status header.
- **Floating Widget Ping List**: Added a live numbered Ping List mode to the floating desktop widget alongside All and Watchlist.
- **6 Languages & Header Cleanup**: Moved language selection exclusively to Settings and added full **Arabic**, **Russian**, **Simplified Chinese**, and **Hindi** UI support.
- **Stable Usage Sorting**: Replaced fluctuating speed sorting with stable cumulative usage sorting (**High → Low** or **Low → High**) selectable by the user.
- **Categorized Settings**: Grouped Settings into 5 collapsible categories with dedicated sub-options.

### فارسی
- **نسخه‌های لینوکس و مک**: انتشار رسمی نسخه بومی برای **لینوکس** (`.deb` و `.tar.gz`) و **مک Universal (`arm64 + x86_64` `.dmg` و `.zip`)**.
- **اسلایدر پینگ کنار ساعت**: نمایش دوره‌ای تمام پینگ‌ها با تفکیک عددی (`1: 42ms`، `2: 165ms`) در نمایشگر کنار ساعت.
- **انتخاب نمایش IP داخلی یا پابلیک**: امکان انتخاب نوع IP نمایشی بالای صفحه اصلی از بخش تنظیمات.
- **لیست پینگ‌ها در ویجت شناور**: افزوده شدن حالت نمایش لیست کامل پینگ‌ها به ویجت شناور دسکتاپ.
- **پشتیبانی از ۶ زبان و انتقال تغییر زبان به تنظیمات**: حذف دکمه زبان از بالای صفحه اصلی و افزودن زبان‌های **عربی، روسی، چینی و هندی**.
- **مرتب‌سازی پایدار و انتخابی لیست برنامه‌ها**: مرتب‌سازی ثابت از پرمصرف به کم‌مصرف یا برعکس به انتخاب کاربر.
- **دسته‌بندی تنظیمات**: تفکیک تنظیمات به ۵ دسته بازشونده با زیرمجموعه‌های منظم.

---

## V 0.0.5
### English
- **Optional Multi-IP Ping Monitor**: Made Ping monitoring optional and added support for unlimited custom IP addresses/domains with per-target live latency, primary target selection (`★`), and quick removal.
- **Improved App Locking & `.exe` Browser**: Fixed app blocking reliability by ensuring Windows Firewall profiles are active, resolving and persisting executable paths, terminating active TCP sockets (`SetTcpEntry`), and adding `+ Add App (.exe)`.
- **Reliable Reboot Auto-Start**: Fixed startup failures on other systems after reboot/shutdown via battery-safe Task Scheduler XML (`DisallowStartIfOnBatteries=false`), explicit SID/working directory, path auto-repair, and fallback launch handling.

### فارسی
- **پایش پینگ اختیاری و چندآدرسی**: اختیاری شدن پینگ و امکان افزودن تعداد دلخواه IP یا دامنه همراه با نمایش پینگ لحظه‌ای هر آدرس، انتخاب هدف اصلی (`★`) و حذف سریع.
- **بهبود قفل برنامه‌ها و انتخاب مستقیم `.exe`**: رفع مشکل قفل نشدن کامل برنامه‌ها با فعال‌سازی پروفایل‌های فایروال، ذخیره مسیر کامل اجرایی، قطع فوری اتصال‌های TCP فعال و افزودن دکمه `+ Add App (.exe)`.
- **اجرای مطمئن پس از خاموش و روشن شدن سیستم**: رفع مشکل اجرا نشدن روی سیستم‌های دیگر با تسک زمان‌بندی مقاوم در حالت باتری، مسیر و SID دقیق کاربر و مکانیزم پشتیبان بوت.

---

## V 0.0.4
### English
- **Built-in GitHub Releases Updater**: Automatically checks GitHub for new releases, notifies the user inside the app when an update is published, and downloads & installs the update upon user approval.
- **Data Preservation & Migration**: Automatically keeps and migrates previous usage history, rules, Watchlist pins, and settings when upgrading from earlier versions.
- **IP Privacy Eye Icon**: Added an interactive Eye icon directly next to the IP address to toggle IP visibility.
- **Updated About Section**: Added software overview, copyright notice, and direct clickable GitHub and Telegram (`t.me/pouyaabsalandev`) icons.

### فارسی
- **بخش بروزرسانی از گیت‌هاب**: بررسی خودکار و دستی نسخه جدید از گیت‌هاب، اطلاع‌رسانی داخل برنامه و دانلود و بروزرسانی با تایید کاربر.
- **انتقال دیتای نسخه قبلی**: حفظ و انتقال خودکار تاریخچه مصرف، لیست منتخب و تنظیمات به نسخه جدید.
- **آیکون چشم کنار IP**: نمایش یا مخفی‌سازی سریع آدرس IP با آیکون چشم کنار IP.
- **تکمیل بخش درباره**: درج توضیحات نرم‌افزار، کپی‌رایت و آیکون‌های متصل به گیت‌هاب و کانال تلگرام (`t.me/pouyaabsalandev`).

---

## V 0.0.3
### English
- **Summary Spacing & Privacy**: Improved download/upload spacing with a vertical divider (`↓ DL | ↑ UL`) and added **Hide IP** privacy toggle.
- **Collapsible Hamburger Drawer (`☰`)**: Slide-over navigation menu covering Dashboard, Watchlist, Limits & Quotas, History & Export, Settings, and About.
- **Watchlist Monitor**: Star/pin apps or services for combined live speed, dedicated sparkline, and totals, plus an `All | Watchlist` toggle on the floating mini-widget.
- **Per-App Speed Limits & Instant Block**: Individual download/upload KB/s speed caps, instant firewall blocking, and 1-click **Metered / Hotspot Mode**.
- **Data Quotas & Resets**: Daily / Weekly / Monthly / Custom quotas, per-card reset confirmations, and configurable quick reset hotkey.
- **History & Export**: Daily / Weekly / Monthly per-app breakdowns with CSV and JSON export.
- **Ping Monitor & Taskbar Readout**: Custom ICMP Ping monitor + customizable taskbar readout next to the clock (`Ping ms`, `Download`, `Upload`, `Data Used`).

### فارسی
- اصلاح فاصله‌گذاری کارت‌های خلاصه با جداکننده عمودی و افزودن گزینه **مخفی‌سازی IP**.
- منوی کشویی همبرگری (`☰`)، بخش اختصاصی **Watchlist** و سوییچ ویجت (`همه | منتخب`).
- محدودسازی سرعت دانلود/آپلود، مسدودسازی فوری هر برنامه یا سرویس و حالت تک‌کلیکی **هات‌اسپات**.
- سهمیه‌بندی روزانه/هفتگی/ماهانه/دلخواه، دکمه ریست مجزا با تاییدیه، کلید میانبر و خروجی **CSV** و **JSON**.
- پایش پینگ با دامنه/IP دلخواه و نمایشگر سفارشی کنار ساعت ویندوز.

---

## V 0.0.2
### English
- **Since Install Counter & Reset**: Cumulative data usage tracking since installation with 1-click Reset to 0.
- **System-Wide Limit & Cutoff**: Custom MB/GB limit with automatic temporary internet cutoff and Restore Internet control.
- **Visual Limit Status Indicators**: White readout in normal mode, green glow when a limit is active, and red glow when reached.
- **Taskbar Widget & Manual Usage Mode**: Taskbar widget, manual switch between Full System and Apps & Windows Update Only, and About tab.

### فارسی
- شمارنده مجموع مصرف از زمان نصب با دکمه ریست صفر.
- لیمیت مصرف با قطع موقت اینترنت کل سیستم، پیغام هشدار و دکمه وصل مجدد.
- تغییر هاله وضعیت (سفید عادی، سبز در محدودیت فعال، قرمز در سقف مصرف).
- ویجت نوار وظیفه، تفکیک دستی مصرف و بخش درباره نرم‌افزار.

---

## V 0.0.1
### English
- **Core Bandwidth Monitor**: Real-time download/upload speed tracking, 60-second traffic graph, and per-app / Windows service attribution.
- **Floating Widget & System Tray**: Movable desktop mini-widget with Always-on-Top support and System Tray controls.
- **Bilingual Support & Auto-Start**: English & Persian UI, automatic Windows startup, and single-file GUI installer.

### فارسی
- پایشگر سبک سرعت اینترنت با نمودار زنده و تفکیک مصرف برنامه‌ها و سرویس‌های ویندوز.
- ویجت شناور دسکتاپ، اجرای خودکار با ویندوز، رابط دوزبانه فارسی و انگلیسی و نصاب تک‌فایل.
