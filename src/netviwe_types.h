#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <algorithm>

namespace nv {

inline constexpr const wchar_t* kAppVersion = L"V 0.0.2";
inline constexpr const wchar_t* kDeveloperName = L"Pouya Absalan";

struct Color {
    float r, g, b, a;
    constexpr Color(uint32_t hex, float alpha = 1.0f)
        : r(((hex >> 16) & 0xFF) / 255.0f),
          g(((hex >> 8) & 0xFF) / 255.0f),
          b((hex & 0xFF) / 255.0f),
          a(alpha) {}
    constexpr Color(float r_, float g_, float b_, float a_ = 1.0f)
        : r(r_), g(g_), b(b_), a(a_) {}
};

namespace Palette {
    inline constexpr Color BgMain        {0x0D1524};
    inline constexpr Color BgHeader      {0x09101C};
    inline constexpr Color BgCard        {0x152033};
    inline constexpr Color BgCardHover   {0x1C2B45};
    inline constexpr Color BgElevated    {0x19273E};
    inline constexpr Color Border        {0x233452};
    inline constexpr Color BorderActive  {0x2EE58C, 0.55f};
    inline constexpr Color Green         {0x2EE58C};
    inline constexpr Color GreenDim      {0x198F56};
    inline constexpr Color Blue          {0x38BDF8};
    inline constexpr Color Amber         {0xFBBF24};
    inline constexpr Color Red           {0xEF4444};
    inline constexpr Color RedBright     {0xF87171};
    inline constexpr Color White         {0xFFFFFF};
    inline constexpr Color TextPrimary   {0xFFFFFF};
    inline constexpr Color TextSecondary {0x94A3B8};
    inline constexpr Color TextMuted     {0x64748B};
    inline constexpr Color Divider       {0x1D2C44};
}

enum class Lang : int {
    FA = 0,
    EN = 1
};

enum class Tab : int {
    Apps = 0,
    History = 1,
    Settings = 2,
    About = 3
};

enum class AppFilter : int {
    All = 0,
    AppsAndWinUpdate = 1,
    AppsOnly = 2,
    Services = 3
};

enum class LimitState : int {
    None = 0,     // Normal: crisp white text, no halo
    Active = 1,   // Limit defined & under limit: green halo under text
    Reached = 2   // Limit reached: red halo under text
};

struct AppConfig {
    Lang lang = Lang::FA;
    bool autoStart = true;
    bool showWidget = true;
    bool showTaskbarWidget = true;  // Windows 11 Taskbar / Start Bar widget
    bool widgetTopMost = true;
    bool speedInBits = false;
    bool monitoring = true;
    bool appsAndWuOnlyMode = false; // Manual toggle: full vs apps+Windows Update only
    int  widgetX = -1;
    int  widgetY = -1;
    int  widgetOpacity = 240;

    // Limit settings
    bool     limitEnabled = false;
    uint64_t limitBytes = 5ULL * 1024ULL * 1024ULL * 1024ULL; // 5 GB default
    bool     limitUnitGb = true;   // true=GB, false=MB
    bool     autoCutoff = true;    // Temporary system-wide cutoff when limit reached
    bool     cutoffActive = false; // Currently blocked due to limit
};

struct ProcessUsage {
    uint32_t pid = 0;
    std::wstring exeKey;
    std::wstring displayName;
    std::wstring subtitle;
    std::wstring exePath;
    bool isService = false;
    bool isWindowsUpdate = false;
    bool isActiveNow = false;
    int  activeConns = 0;
    uint64_t rxSpeed = 0;
    uint64_t txSpeed = 0;
    uint64_t sessionRx = 0;
    uint64_t sessionTx = 0;
    uint64_t todayRx = 0;
    uint64_t todayTx = 0;
    uint64_t monthRx = 0;
    uint64_t monthTx = 0;
    uint64_t sinceInstallRx = 0;
    uint64_t sinceInstallTx = 0;
};

struct DailyRecord {
    std::wstring date;
    uint64_t rxBytes = 0;
    uint64_t txBytes = 0;
};

struct TrafficSnapshot {
    uint64_t rxSpeed = 0;
    uint64_t txSpeed = 0;
    uint64_t sessionRx = 0;
    uint64_t sessionTx = 0;
    uint64_t todayRx = 0;
    uint64_t todayTx = 0;
    uint64_t monthRx = 0;
    uint64_t monthTx = 0;
    uint64_t sinceInstallRx = 0;
    uint64_t sinceInstallTx = 0;
    // Filtered (Apps + Windows Update only) totals
    uint64_t filteredRxSpeed = 0;
    uint64_t filteredTxSpeed = 0;
    uint64_t filteredSinceInstall = 0;
    uint64_t filteredToday = 0;
    std::wstring installDate;
    std::wstring adapterName;
    std::wstring localIp;
    bool hasInternet = false;
    bool etwActive = false;
    bool isAdmin = false;
    std::vector<uint64_t> rxHistory;
    std::vector<uint64_t> txHistory;
    std::vector<ProcessUsage> apps;
    std::vector<DailyRecord> daily;
};

// ============================================================
// String & Formatting Helpers
// ============================================================
inline std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

inline std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

inline std::wstring ToLower(std::wstring s) {
    for (auto& ch : s) ch = (wchar_t)towlower(ch);
    return s;
}

inline std::wstring FormatBytes(uint64_t bytes, Lang /*lang*/) {
    wchar_t buf[64];
    const double d = (double)bytes;
    if (bytes < 1024ULL) {
        swprintf_s(buf, L"%llu B", (unsigned long long)bytes);
    } else if (bytes < 1024ULL * 1024ULL) {
        swprintf_s(buf, L"%.1f KB", d / 1024.0);
    } else if (bytes < 1024ULL * 1024ULL * 1024ULL) {
        swprintf_s(buf, L"%.2f MB", d / (1024.0 * 1024.0));
    } else if (bytes < 1024ULL * 1024ULL * 1024ULL * 1024ULL) {
        swprintf_s(buf, L"%.2f GB", d / (1024.0 * 1024.0 * 1024.0));
    } else {
        swprintf_s(buf, L"%.2f TB", d / (1024.0 * 1024.0 * 1024.0 * 1024.0));
    }
    return buf;
}

inline std::wstring FormatSpeed(uint64_t bytesPerSec, bool bitsMode) {
    wchar_t buf[64];
    if (bitsMode) {
        double bps = (double)bytesPerSec * 8.0;
        if (bps < 1000.0) swprintf_s(buf, L"%.0f bps", bps);
        else if (bps < 1000000.0) swprintf_s(buf, L"%.1f Kbps", bps / 1000.0);
        else if (bps < 1000000000.0) swprintf_s(buf, L"%.2f Mbps", bps / 1000000.0);
        else swprintf_s(buf, L"%.2f Gbps", bps / 1000000000.0);
    } else {
        double b = (double)bytesPerSec;
        if (bytesPerSec < 1024ULL) swprintf_s(buf, L"%llu B/s", (unsigned long long)bytesPerSec);
        else if (bytesPerSec < 1024ULL * 1024ULL) swprintf_s(buf, L"%.1f KB/s", b / 1024.0);
        else if (bytesPerSec < 1024ULL * 1024ULL * 1024ULL) swprintf_s(buf, L"%.2f MB/s", b / (1024.0 * 1024.0));
        else swprintf_s(buf, L"%.2f GB/s", b / (1024.0 * 1024.0 * 1024.0));
    }
    return buf;
}

inline std::wstring TodayDateString() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[16];
    swprintf_s(buf, L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
    return buf;
}

inline std::wstring CurrentMonthPrefix() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[16];
    swprintf_s(buf, L"%04d-%02d-", st.wYear, st.wMonth);
    return buf;
}

inline std::wstring GetExeDirectory() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring s(path);
    auto pos = s.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : s.substr(0, pos);
}

inline std::wstring GetExePath() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return path;
}

inline std::wstring ResolveDataDirectory() {
    std::wstring localData = GetExeDirectory() + L"\\data";
    CreateDirectoryW(localData.c_str(), nullptr);
    std::wstring probe = localData + L"\\.write_test";
    HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
        return localData;
    }
    wchar_t appData[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", appData, MAX_PATH) > 0) {
        std::wstring base = std::wstring(appData) + L"\\NetViwe";
        CreateDirectoryW(base.c_str(), nullptr);
        std::wstring d = base + L"\\data";
        CreateDirectoryW(d.c_str(), nullptr);
        return d;
    }
    return localData;
}

inline LimitState ComputeLimitState(const AppConfig& cfg, uint64_t usedBytes) {
    if (!cfg.limitEnabled || cfg.limitBytes == 0) return LimitState::None;
    return (usedBytes >= cfg.limitBytes) ? LimitState::Reached : LimitState::Active;
}

// ============================================================
// Bilingual Strings (Persian & English)
// ============================================================
struct Strings {
    const wchar_t* appName;
    const wchar_t* statusMonitoring;
    const wchar_t* statusPaused;
    const wchar_t* statusCutoff;
    const wchar_t* download;
    const wchar_t* upload;
    const wchar_t* sinceInstall;
    const wchar_t* today;
    const wchar_t* thisMonth;
    const wchar_t* resetCounter;
    const wchar_t* tabApps;
    const wchar_t* tabHistory;
    const wchar_t* tabSettings;
    const wchar_t* tabAbout;
    const wchar_t* filterAll;
    const wchar_t* filterAppsWu;
    const wchar_t* filterApps;
    const wchar_t* filterServices;
    const wchar_t* modeFullLabel;
    const wchar_t* modeAppsWuLabel;
    const wchar_t* adminBannerTitle;
    const wchar_t* adminBannerBtn;
    const wchar_t* etwActiveBadge;
    const wchar_t* noAppsYet;
    const wchar_t* activeConnLabel;
    const wchar_t* openFolder;
    const wchar_t* limitTitle;
    const wchar_t* limitOff;
    const wchar_t* limitReachedMsg;
    const wchar_t* limitReachedBalloonTitle;
    const wchar_t* limitReachedBalloonBody;
    const wchar_t* restoreInternet;
    const wchar_t* editLimit;
    const wchar_t* limitEnable;
    const wchar_t* limitAutoCutoff;
    const wchar_t* limitAmountLabel;
    const wchar_t* limitApply;
    const wchar_t* totalTracked;
    const wchar_t* resetHistory;
    const wchar_t* setAutostart;
    const wchar_t* setAutostartDesc;
    const wchar_t* setWidget;
    const wchar_t* setWidgetDesc;
    const wchar_t* setTaskbarWidget;
    const wchar_t* setTaskbarWidgetDesc;
    const wchar_t* setUsageMode;
    const wchar_t* setUsageModeDesc;
    const wchar_t* setTopMost;
    const wchar_t* setTopMostDesc;
    const wchar_t* setUnitBits;
    const wchar_t* setUnitBitsDesc;
    const wchar_t* setLang;
    const wchar_t* setLangDesc;
    const wchar_t* setAdminTask;
    const wchar_t* setAdminTaskDesc;
    const wchar_t* openDataFolder;
    const wchar_t* trayOpen;
    const wchar_t* trayWidget;
    const wchar_t* trayTaskbarWidget;
    const wchar_t* trayRestoreNet;
    const wchar_t* trayPause;
    const wchar_t* trayResume;
    const wchar_t* trayStartup;
    const wchar_t* trayLang;
    const wchar_t* trayExit;
    const wchar_t* disconnected;
    const wchar_t* aboutTitle;
    const wchar_t* aboutDevLabel;
    const wchar_t* aboutVerLabel;
    const wchar_t* aboutDesc;
    const wchar_t* aboutGoalsTitle;
    const wchar_t* aboutGoals;
};

inline const Strings& GetStrings(Lang lang) {
    static const Strings fa = {
        L"NetViwe",
        L"در حال پایش",
        L"متوقف شده",
        L"اینترنت قطع شد (لیمیت)",
        L"دانلود",
        L"آپلود",
        L"از زمان نصب",
        L"امروز",
        L"این ماه",
        L"ریست صفر",
        L"برنامه‌ها",
        L"تاریخچه",
        L"تنظیمات",
        L"درباره",
        L"کامل (همه)",
        L"برنامه‌ها + آپدیت",
        L"فقط برنامه‌ها",
        L"سرویس‌ها",
        L"حالت: کامل (کل سیستم)",
        L"حالت: برنامه‌ها و آپدیت ویندوز",
        L"برای سرعت دقیق هر برنامه و قطع خودکار، دسترسی ادمین بدهید",
        L"فعال‌سازی",
        L"پایش هسته فعال",
        L"در حال شناسایی مصرف برنامه‌ها و سرویس‌ها...",
        L"اتصال فعال",
        L"باز کردن پوشه",
        L"محدودیت مصرف (لیمیت)",
        L"غیرفعال",
        L"به حد مجاز مصرف رسیدید! اینترنت سیستم موقتاً قطع شد.",
        L"هشدار لیمیت مصرف NetViwe",
        L"حجم مصرفی به سقف تعیین‌شده رسید و اینترنت موقتاً قطع گردید.",
        L"وصل مجدد اینترنت",
        L"تنظیم",
        L"فعال‌سازی لیمیت مصرف",
        L"قطع موقت اینترنت سیستم هنگام رسیدن به لیمیت",
        L"مقدار لیمیت (کلیک و تایپ کنید):",
        L"اعمال",
        L"مجموع کل از نصب",
        L"ریست کل آمار به صفر",
        L"اجرای خودکار با ویندوز",
        L"باز شدن پیش‌فرض هنگام بالا آمدن ویندوز",
        L"ویجت شناور دسکتاپ",
        L"نمایش ویجت روی صفحه دسکتاپ",
        L"ویجت نوار استارت ویندوز ۱۱",
        L"نمایش مستقیم سرعت و حجم در نوار استارت پایین ویندوز ۱۱",
        L"نحوه محاسبه و نمایش مصرف",
        L"تغییر دستی بین کل سیستم یا فقط برنامه‌ها و آپدیت ویندوز",
        L"ویجت همیشه در بالا",
        L"قرارگیری ویجت روی سایر پنجره‌ها",
        L"نمایش سرعت به مگابیت (Mbps)",
        L"تغییر واحد بین MB/s و Mbps",
        L"زبان برنامه (Language)",
        L"تغییر بین فارسی و انگلیسی با فونت پیدا",
        L"دسترسی کامل ادمین و استارت‌آپ بدون UAC",
        L"لازم برای پایش دقیق ETW و قطع موقت اینترنت",
        L"باز کردن پوشه دیتا",
        L"باز کردن NetViwe",
        L"نمایش / مخفی ویجت دسکتاپ",
        L"نمایش / مخفی ویجت نوار استارت",
        L"وصل مجدد اینترنت سیستم",
        L"توقف پایش",
        L"ادامه پایش",
        L"اجرا در استارت‌آپ ویندوز",
        L"تغییر زبان (فارسی / EN)",
        L"خروج کامل",
        L"بدون اتصال شبکه",
        L"درباره نرم‌افزار NetViwe",
        L"توسعه‌دهنده:",
        L"نسخه فعلی:",
        L"نرم‌افزار سبک و سریع NetViwe برای پایش لحظه‌ای مصرف اینترنت، شناسایی برنامه‌ها و سرویس‌های پرمصرف (از جمله آپدیت ویندوز و دانلود منیجر)، ثبت حجم کل از زمان نصب و کنترل هوشمند محدودیت مصرف با قابلیت قطع موقت اینترنت طراحی شده است.",
        L"هدف و امکانات کلیدی",
        L"• پایش دقیق مصرف کل از لحظه نصب با قابلیت ریست صفر\n• لیمیت مصرف با هاله سبز/قرمز و قطع خودکار موقت اینترنت\n• ویجت دسکتاپ + ویجت نوار استارت ویندوز ۱۱\n• تفکیک دستی مصرف کامل یا فقط برنامه‌ها و آپدیت ویندوز"
    };
    static const Strings en = {
        L"NetViwe",
        L"MONITORING",
        L"PAUSED",
        L"INTERNET CUTOFF (LIMIT)",
        L"DOWNLOAD",
        L"UPLOAD",
        L"SINCE INSTALL",
        L"TODAY",
        L"THIS MONTH",
        L"Reset 0",
        L"Apps",
        L"History",
        L"Settings",
        L"About",
        L"Full (All)",
        L"Apps + WinUpdate",
        L"Apps Only",
        L"Services",
        L"Mode: Full System",
        L"Mode: Apps & Win Update",
        L"Grant Admin access for exact per-app speeds & auto-cutoff",
        L"Enable",
        L"Kernel ETW active",
        L"Detecting active apps & Windows services...",
        L"Active conns",
        L"Open Folder",
        L"Data Limit",
        L"Disabled",
        L"Data limit reached! System internet temporarily blocked.",
        L"NetViwe Data Limit Reached",
        L"Your configured data limit has been reached and system internet was temporarily paused.",
        L"Restore Internet",
        L"Set Limit",
        L"Enable Data Limit",
        L"Auto-cutoff system internet at limit",
        L"Limit value (click & type):",
        L"Apply",
        L"Total Since Install",
        L"Reset All Counters to 0",
        L"Start with Windows",
        L"Launch automatically when Windows starts",
        L"Desktop Floating Widget",
        L"Show movable mini speed widget on desktop",
        L"Windows 11 Start Bar Widget",
        L"Dock live speed & usage widget onto the Windows 11 Taskbar",
        L"Data Display Mode",
        L"Switch manually between Full System or Apps & Windows Update",
        L"Widget Always on Top",
        L"Keep floating widget above all windows",
        L"Speed in Mbps",
        L"Switch speed unit between MB/s and Mbps",
        L"Language",
        L"Switch between Persian and English (Peyda font)",
        L"Admin ETW & UAC-Free Startup",
        L"Required for exact per-app bytes & temporary internet cutoff",
        L"Open Data Folder",
        L"Open NetViwe",
        L"Toggle Desktop Widget",
        L"Toggle Win11 Taskbar Widget",
        L"Restore System Internet",
        L"Pause Monitoring",
        L"Resume Monitoring",
        L"Start with Windows",
        L"Language (EN / فارسی)",
        L"Exit NetViwe",
        L"No active adapter",
        L"About NetViwe",
        L"Developer:",
        L"Version:",
        L"NetViwe is a lightweight Windows internet monitor designed to track real-time bandwidth, pinpoint heavy consumers (such as Windows Update and download managers), measure cumulative usage since install, and enforce data limits with temporary internet cutoff.",
        L"Purpose & Key Features",
        L"• Cumulative usage tracking since install with 1-click Reset to 0\n• Smart data limit with green/red halo & temporary internet cutoff\n• Floating desktop widget + Windows 11 Taskbar Start-Bar widget\n• Manual mode: Full system or Apps & Windows Update only"
    };
    return (lang == Lang::FA) ? fa : en;
}

} // namespace nv
