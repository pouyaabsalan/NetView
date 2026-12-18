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

// ============================================================
// Windscribe-Inspired Palette
// ============================================================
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
    inline constexpr Color Green         {0x2EE58C}; // Windscribe Mint/Emerald
    inline constexpr Color GreenDim      {0x198F56};
    inline constexpr Color GreenGlow     {0x2EE58C, 0.16f};
    inline constexpr Color Blue          {0x38BDF8}; // Upload Cyan/Blue
    inline constexpr Color BlueGlow      {0x38BDF8, 0.16f};
    inline constexpr Color Amber         {0xFBBF24};
    inline constexpr Color Red           {0xF87171};
    inline constexpr Color TextPrimary   {0xF1F5F9};
    inline constexpr Color TextSecondary {0x8A9BB8};
    inline constexpr Color TextMuted     {0x5A6D8C};
    inline constexpr Color PillBg        {0x111B2D};
    inline constexpr Color Divider       {0x1D2C44};
}

enum class Lang : int {
    FA = 0,
    EN = 1
};

enum class Tab : int {
    Apps = 0,
    History = 1,
    Settings = 2
};

enum class AppFilter : int {
    All = 0,
    Active = 1,
    Services = 2
};

struct AppConfig {
    Lang lang = Lang::FA;
    bool autoStart = true;       // Default ON per user request
    bool showWidget = true;      // Desktop widget enabled by default
    bool widgetTopMost = true;
    bool speedInBits = false;    // false = MB/s (KB/s), true = Mbps
    bool monitoring = true;
    bool startMinimized = false;
    int  widgetX = -1;           // -1 = auto bottom-right
    int  widgetY = -1;
    int  widgetOpacity = 238;    // 180..255
};

struct ProcessUsage {
    uint32_t pid = 0;
    std::wstring exeKey;         // lower-case filename or service key
    std::wstring displayName;    // Friendly name (e.g. "Windows Update", "IDMan")
    std::wstring subtitle;       // e.g. "svchost.exe • wuauserv" or "IDMan.exe"
    std::wstring exePath;
    bool isService = false;
    bool isActiveNow = false;
    int  activeConns = 0;
    uint64_t rxSpeed = 0;        // bytes/sec
    uint64_t txSpeed = 0;        // bytes/sec
    uint64_t sessionRx = 0;
    uint64_t sessionTx = 0;
    uint64_t todayRx = 0;
    uint64_t todayTx = 0;
    uint64_t monthRx = 0;
    uint64_t monthTx = 0;
};

struct DailyRecord {
    std::wstring date;           // YYYY-MM-DD
    uint64_t rxBytes = 0;
    uint64_t txBytes = 0;
};

struct TrafficSnapshot {
    uint64_t rxSpeed = 0;        // bytes/sec total
    uint64_t txSpeed = 0;        // bytes/sec total
    uint64_t sessionRx = 0;
    uint64_t sessionTx = 0;
    uint64_t todayRx = 0;
    uint64_t todayTx = 0;
    uint64_t monthRx = 0;
    uint64_t monthTx = 0;
    std::wstring adapterName;
    std::wstring localIp;
    bool hasInternet = false;
    bool etwActive = false;
    bool isAdmin = false;
    std::vector<uint64_t> rxHistory; // last 60 samples (bytes/s)
    std::vector<uint64_t> txHistory; // last 60 samples (bytes/s)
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

// ============================================================
// Bilingual Strings (Persian & English)
// ============================================================
struct Strings {
    const wchar_t* appName;
    const wchar_t* statusMonitoring;
    const wchar_t* statusPaused;
    const wchar_t* download;
    const wchar_t* upload;
    const wchar_t* session;
    const wchar_t* today;
    const wchar_t* thisMonth;
    const wchar_t* tabApps;
    const wchar_t* tabHistory;
    const wchar_t* tabSettings;
    const wchar_t* filterAll;
    const wchar_t* filterActive;
    const wchar_t* filterServices;
    const wchar_t* adminBannerTitle;
    const wchar_t* adminBannerBtn;
    const wchar_t* etwActiveBadge;
    const wchar_t* noAppsYet;
    const wchar_t* activeConnLabel;
    const wchar_t* openFolder;
    const wchar_t* historyTitle;
    const wchar_t* last14Days;
    const wchar_t* totalTracked;
    const wchar_t* resetHistory;
    const wchar_t* setAutostart;
    const wchar_t* setAutostartDesc;
    const wchar_t* setWidget;
    const wchar_t* setWidgetDesc;
    const wchar_t* setTopMost;
    const wchar_t* setTopMostDesc;
    const wchar_t* setUnitBits;
    const wchar_t* setUnitBitsDesc;
    const wchar_t* setLang;
    const wchar_t* setLangDesc;
    const wchar_t* setAdminTask;
    const wchar_t* setAdminTaskDesc;
    const wchar_t* setAdminTaskActive;
    const wchar_t* openDataFolder;
    const wchar_t* widgetTooltip;
    const wchar_t* trayOpen;
    const wchar_t* trayWidget;
    const wchar_t* trayPause;
    const wchar_t* trayResume;
    const wchar_t* trayStartup;
    const wchar_t* trayLang;
    const wchar_t* trayExit;
    const wchar_t* disconnected;
};

inline const Strings& GetStrings(Lang lang) {
    static const Strings fa = {
        L"NetViwe",
        L"در حال پایش",
        L"متوقف شده",
        L"دانلود",
        L"آپلود",
        L"این نشست",
        L"امروز",
        L"این ماه",
        L"مصرف برنامه‌ها",
        L"تاریخچه مصرف",
        L"تنظیمات",
        L"همه",
        L"فعال الان",
        L"سرویس‌ها",
        L"برای نمایش دقیق سرعت و حجم هر برنامه، دسترسی ادمین بدهید",
        L"فعال‌سازی دقیق",
        L"پایش دقیق هسته فعال است",
        L"در حال شناسایی مصرف برنامه‌ها و سرویس‌ها...",
        L"اتصال فعال",
        L"باز کردن پوشه",
        L"گزارش مصرف روزانه اینترنت",
        L"۱۴ روز اخیر",
        L"مجموع کل ثبت‌شده",
        L"پاک‌سازی تاریخچه",
        L"اجرای خودکار با روشن شدن ویندوز",
        L"هنگام بالا آمدن ویندوز به صورت پیش‌فرض باز شود",
        L"نمایش ویجت دسکتاپ",
        L"ویجت شناور برای مشاهده سریع سرعت روی صفحه",
        L"ویجت همیشه در بالا (Always on Top)",
        L"نمایش ویجت روی سایر پنجره‌ها",
        L"نمایش سرعت به مگابیت (Mbps)",
        L"تغییر واحد بین MB/s و Mbps",
        L"زبان برنامه (Language)",
        L"تغییر بین فارسی و انگلیسی با فونت پیدا",
        L"استارت‌آپ بدون پیام UAC (دسترسی کامل)",
        L"اجرای خودکار با دسترسی کامل برای پایش دقیق همه برنامه‌ها",
        L"دسترسی کامل فعال است",
        L"باز کردن پوشه دیتا",
        L"برای باز کردن کلیک دوبار بزنید",
        L"باز کردن NetViwe",
        L"نمایش / مخفی کردن ویجت",
        L"توقف پایش",
        L"ادامه پایش",
        L"اجرا در استارت‌آپ ویندوز",
        L"تغییر زبان (فارسی / EN)",
        L"خروج کامل",
        L"بدون اتصال شبکه"
    };
    static const Strings en = {
        L"NetViwe",
        L"MONITORING",
        L"PAUSED",
        L"DOWNLOAD",
        L"UPLOAD",
        L"SESSION",
        L"TODAY",
        L"THIS MONTH",
        L"Apps Usage",
        L"History",
        L"Settings",
        L"All",
        L"Active",
        L"Services",
        L"Grant Admin access for exact per-app MB/s & GB tracking",
        L"Enable Exact",
        L"Kernel per-app tracking active",
        L"Detecting active apps & Windows services...",
        L"Active connections",
        L"Open Folder",
        L"Daily Internet Usage",
        L"Last 14 Days",
        L"Total Recorded",
        L"Reset History",
        L"Start with Windows",
        L"Launch automatically when Windows boots",
        L"Show Desktop Widget",
        L"Floating mini speed widget on screen",
        L"Widget Always on Top",
        L"Keep floating widget above other windows",
        L"Show Speed in Bits (Mbps)",
        L"Switch speed readout between MB/s and Mbps",
        L"Interface Language",
        L"Switch between Persian and English (Peyda font)",
        L"UAC-Free Admin Startup",
        L"Run with full kernel privileges on Windows boot",
        L"Full Kernel Mode Active",
        L"Open Data Folder",
        L"Double-click to open NetViwe",
        L"Open NetViwe",
        L"Toggle Desktop Widget",
        L"Pause Monitoring",
        L"Resume Monitoring",
        L"Start with Windows",
        L"Language (EN / فارسی)",
        L"Exit NetViwe",
        L"No active adapter"
    };
    return (lang == Lang::FA) ? fa : en;
}

} // namespace nv
