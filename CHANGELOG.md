# Changelog / تاریخچه تغییرات

## V 0.0.3 — NetView
### English
- **Brand Rename & UI Fixes**: Renamed from *NetViwe* to **NetView**, added vertical divider & clean spacing (`↓ DL | ↑ UL`) in summary cards, and added **Hide IP** privacy toggle (`•••.•••.•••.•••`).
- **Collapsible Hamburger Drawer (`☰`)**: Slide-over navigation menu (Dashboard, Watchlist, Limits & Quotas, History & Export, Settings, About / GitHub) with quick privacy & Hotspot controls.
- **Watchlist (Selected Apps Monitor)**: Pin (`★`) apps/services for dedicated live speed, sparkline, and totals, plus an `All | Watchlist` toggle on the floating mini-widget.
- **Per-App Speed Limits & Instant Block**: Download/Upload KB/s token-bucket caps (`⚡`) and instant firewall block/unblock (`🔒`), plus 1-click **Metered / Hotspot Mode**.
- **Data Usage Quotas & Reset Controls**: Daily / Weekly / Monthly / Custom quotas with Notify / Throttle / Block actions, per-card `↺` reset confirmations, and configurable hotkey.
- **History & Export**: Daily / Weekly / Monthly per-app breakdowns with UTF-8 BOM CSV and JSON export.
- **Connection & Ping Monitor + Customizable Taskbar Readout**: Native ICMP Ping monitor + customizable taskbar readout beside the clock (`Ping ms`, `Download`, `Upload`, `Data Used`).

### فارسی
- **تغییر نام و بهبود ظاهر**: تغییر نام به **NetView**، فاصله‌گذاری استاندارد با جداکننده عمودی بین دانلود و آپلود و گزینه **مخفی‌سازی IP**.
- **منوی همبرگری (`☰`)**: منوی کشویی شامل داشبورد، لیست منتخب، محدودیت و سهمیه، تاریخچه و خروجی، تنظیمات و درباره/گیت‌هاب.
- **بخش Watchlist**: پایش اختصاصی برنامه‌های ستاره‌دار با نمودار مجزا و دکمه سوییچ روی ویجت شناور.
- **لیمیت سرعت و بلاک فوری**: محدودسازی سرعت دانلود/آپلود و مسدودسازی فوری هر برنامه یا سرویس + حالت **هات‌اسپات**.
- **سهمیه‌بندی و ریست شمارنده‌ها**: سهمیه روزانه/هفتگی/ماهانه/دلخواه، دکمه‌های ریست مجزا با پنجره تایید و کلید میانبر.
- **تاریخچه و خروجی**: گزارش روزانه، هفتگی و ماهانه با خروجی CSV و JSON.
- **پینگ و نمایشگر کنار ساعت**: پایش پینگ با دامنه/IP دلخواه و نمایشگر سفارشی کنار ساعت ویندوز.

---

## V 0.0.2 — NetViwe
### English
- **Since Install Counter & Reset**: Track total data used since installation with 1-click Reset to 0.
- **System-Wide Data Limit & Cutoff**: Set custom MB/GB data limits with temporary automatic internet cutoff and Restore Internet button.
- **Visual Limit Halos**: White text normally, green halo when limit is active, red halo when limit is reached.
- **Windows 11 Taskbar Widget**: Docked live readout on the Windows 11 taskbar.
- **Manual Usage Mode & About Tab**: Switch manually between Full System and Apps & Windows Update Only; added About section.

### فارسی
- **شمارنده از زمان نصب و ریست صفر**: نمایش مجموع مصرف از زمان نصب و قابلیت ریست از صفر.
- **لیمیت و قطع موقت اینترنت سیستم**: قطع خودکار اینترنت کل سیستم در سقف لیمیت به همراه پیغام هشدار و دکمه وصل مجدد.
- **هاله سبز و قرمز وضعیت**: نوشته سفید در حالت عادی، هاله سبز در زمان تعریف لیمیت و هاله قرمز هنگام رسیدن به سقف.
- **ویجت نوار استارت ویندوز ۱۱**: نمایش زنده سرعت و حجم روی نوار وظیفه ویندوز ۱۱.
- **تفکیک دستی مصرف و بخش درباره**: انتخاب حالت کامل یا فقط برنامه‌ها و آپدیت ویندوز + بخش درباره نرم‌افزار.

---

## V 0.0.1 — NetViwe
### English
- **Initial Release**: Ultra-lightweight C++20 / Direct2D Windows network monitor (~1.25 MB) with Windscribe-inspired UI.
- **Per-App & Service Breakdown**: Real-time interface monitoring (`GetIfTable2`) and Kernel ETW per-process/service attribution (Windows Update, IDM, browsers).
- **Floating Desktop Widget & Tray**: Draggable translucent mini-widget, System Tray integration, default Windows auto-start, EN/FA bilingual `Peyda` font UI, and single-file GUI installer.

### فارسی
- **انتشار اولیه**: پایشگر فوق‌سبک مصرف اینترنت (~۱.۲۵ مگابایت) با ظاهر الهام‌گرفته از Windscribe.
- **تشخیص مصرف برنامه‌ها و سرویس‌ها**: تفکیک مصرف دانلود منیجر، مرورگرها و سرویس‌های ویندوز مانند آپدیت ویندوز.
- **ویجت شناور، استارت‌آپ و فونت پیدا**: ویجت دسکتاپ، اجرای خودکار هنگام روشن شدن ویندوز، پشتیبانی کامل فارسی/انگلیسی با فونت `Peyda` و نصاب تک‌فایل.
