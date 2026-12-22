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

inline constexpr const wchar_t* kAppName       = L"NetView";
inline constexpr const wchar_t* kAppVersion    = L"V 0.0.5";
inline constexpr const wchar_t* kDeveloperName = L"PouyaDev (Pouya Absalan)";
inline constexpr const wchar_t* kGitHubUrl     = L"https://github.com/pouyaabsalan/NetView";
inline constexpr const wchar_t* kTelegramUrl   = L"https://t.me/pouyaabsalandev";
inline constexpr const wchar_t* kCopyrightEn   = L"© 2026 PouyaDev (Pouya Absalan). All rights reserved.";
inline constexpr const wchar_t* kCopyrightFa   = L"© ۲۰۲۶ PouyaDev (پویا آبسالان). تمامی حقوق محفوظ است.";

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
    inline constexpr Color BgDrawer      {0x0E182A, 0.97f};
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

enum class Lang : int { FA = 0, EN = 1 };

enum class Page : int {
    Dashboard = 0,
    Watchlist = 1,
    Limits    = 2,
    History   = 3,
    Settings  = 4,
    Updates   = 5,
    About     = 6
};

enum class AppFilter : int {
    All = 0,
    AppsAndWinUpdate = 1,
    AppsOnly = 2,
    Services = 3
};

enum class QuotaPeriod : int {
    Daily   = 0,
    Weekly  = 1,
    Monthly = 2,
    Custom  = 3
};

enum class QuotaAction : int {
    NotifyOnly         = 0,
    Throttle           = 1,
    BlockNonWhitelist  = 2,
    BlockSystem        = 3
};

enum class HistoryPeriod : int {
    Daily   = 0,
    Weekly  = 1,
    Monthly = 2
};

enum class TaskbarDataSource : int {
    Session   = 0,
    Today     = 1,
    Watchlist = 2
};

enum class PingHealth : int {
    Disabled    = 0,
    Online      = 1,
    HighLatency = 2,
    Offline     = 3
};

enum class LimitState : int {
    None    = 0,
    Active  = 1,
    Reached = 2
};

enum class HotkeyMode : int {
    None       = 0,
    CtrlShiftR = 1,
    CtrlAltR   = 2
};

enum class ConfirmTarget : int {
    None = 0,
    Session,
    Today,
    Month,
    Watchlist,
    AllStats
};

struct AppRule {
    bool pinned = false;       // Watchlist star/pin
    bool blocked = false;      // Instant Firewall Block
    uint64_t dlLimitKbps = 0;  // 0 = unlimited (KB/s)
    uint64_t ulLimitKbps = 0;  // 0 = unlimited (KB/s)
    bool throttledNow = false; // Runtime token-bucket indicator
    std::wstring exePath;      // Persisted full path for reliable boot-time re-blocking
};

struct PingTargetResult {
    std::wstring host;
    PingHealth health = PingHealth::Disabled;
    int latencyMs = -1;
    bool isPrimary = false;
};

struct PingStatus {
    PingHealth health = PingHealth::Disabled;
    int latencyMs = -1;
    std::wstring primaryHost;
    std::wstring lastError;
    std::vector<PingTargetResult> targets;
};

struct AppConfig {
    Lang lang = Lang::FA;
    bool autoStart = true;
    bool portableMode = true;
    bool hideIp = false;
    bool showWidget = true;
    bool widgetWatchlistOnly = false;
    bool showTaskbarWidget = true;
    bool widgetTopMost = true;
    bool speedInBits = false;
    bool monitoring = true;
    bool hotspotMode = false;
    bool appsAndWuOnlyMode = false;
    int  widgetX = -1;
    int  widgetY = -1;
    int  widgetOpacity = 240;

    // Quota & Limit
    bool limitEnabled = false;
    QuotaPeriod quotaPeriod = QuotaPeriod::Daily;
    QuotaAction quotaAction = QuotaAction::NotifyOnly;
    QuotaPeriod quotaResetSchedule = QuotaPeriod::Daily;
    uint64_t limitBytes = 5ULL * 1024ULL * 1024ULL * 1024ULL;
    bool limitUnitGb = true;
    bool cutoffActive = false;
    std::wstring lastQuotaResetKey; // YYYY-MM-DD or YYYY-Www or YYYY-MM

    // Hotkey
    HotkeyMode resetHotkey = HotkeyMode::CtrlShiftR;

    // Connection & Ping (Optional, Multi-IP)
    bool pingEnabled = true;
    std::wstring pingTarget = L"8.8.8.8";
    std::vector<std::wstring> pingTargets = {L"8.8.8.8", L"1.1.1.1"};
    int primaryPingIdx = 0;
    int pingIntervalSec = 2; // 1, 2, or 5

    // Customizable Taskbar Readout
    bool tbShowPing = true;
    bool tbShowDl   = true;
    bool tbShowUl   = true;
    bool tbShowData = true;
    TaskbarDataSource tbDataSource = TaskbarDataSource::Session;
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
    uint64_t weekRx = 0;
    uint64_t weekTx = 0;
    uint64_t monthRx = 0;
    uint64_t monthTx = 0;
    uint64_t sinceInstallRx = 0;
    uint64_t sinceInstallTx = 0;
    AppRule rule;
};

struct DailyRecord {
    std::wstring date; // YYYY-MM-DD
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
    uint64_t weekRx = 0;
    uint64_t weekTx = 0;
    uint64_t monthRx = 0;
    uint64_t monthTx = 0;
    uint64_t sinceInstallRx = 0;
    uint64_t sinceInstallTx = 0;

    // Watchlist totals
    uint64_t watchlistRxSpeed = 0;
    uint64_t watchlistTxSpeed = 0;
    uint64_t watchlistSessionRx = 0;
    uint64_t watchlistSessionTx = 0;
    uint64_t watchlistTodayRx = 0;
    uint64_t watchlistTodayTx = 0;
    uint64_t watchlistMonthRx = 0;
    uint64_t watchlistMonthTx = 0;
    int watchlistCount = 0;

    // Filtered (Apps + WinUpdate) totals
    uint64_t filteredRxSpeed = 0;
    uint64_t filteredTxSpeed = 0;

    std::wstring installDate;
    std::wstring adapterName;
    std::wstring localIp;
    bool hasInternet = false;
    bool etwActive = false;
    bool isAdmin = false;
    PingStatus ping;
    std::vector<uint64_t> rxHistory;
    std::vector<uint64_t> txHistory;
    std::vector<uint64_t> watchlistRxHistory;
    std::vector<uint64_t> watchlistTxHistory;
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

inline std::wstring FormatBytes(uint64_t bytes) {
    wchar_t buf[64];
    const double d = (double)bytes;
    if (bytes < 1024ULL) swprintf_s(buf, L"%llu B", (unsigned long long)bytes);
    else if (bytes < 1024ULL * 1024ULL) swprintf_s(buf, L"%.1f KB", d / 1024.0);
    else if (bytes < 1024ULL * 1024ULL * 1024ULL) swprintf_s(buf, L"%.2f MB", d / (1024.0 * 1024.0));
    else if (bytes < 1024ULL * 1024ULL * 1024ULL * 1024ULL) swprintf_s(buf, L"%.2f GB", d / (1024.0 * 1024.0 * 1024.0));
    else swprintf_s(buf, L"%.2f TB", d / (1024.0 * 1024.0 * 1024.0 * 1024.0));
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

inline std::wstring CurrentWeekKey() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    FILETIME ft{};
    SystemTimeToFileTime(&st, &ft);
    ULARGE_INTEGER ui{};
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    // Days since 1601; Monday-aligned week index
    uint64_t days = ui.QuadPart / 864000000000ULL;
    uint64_t weekIdx = days / 7ULL;
    wchar_t buf[24];
    swprintf_s(buf, L"W%llu", (unsigned long long)weekIdx);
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

inline std::wstring ResolveDataDirectory(bool preferPortable = true) {
    if (preferPortable) {
        std::wstring localData = GetExeDirectory() + L"\\data";
        CreateDirectoryW(localData.c_str(), nullptr);
        std::wstring probe = localData + L"\\.write_test";
        HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            return localData;
        }
    }
    wchar_t appData[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", appData, MAX_PATH) > 0) {
        std::wstring base = std::wstring(appData) + L"\\NetView";
        CreateDirectoryW(base.c_str(), nullptr);
        std::wstring d = base + L"\\data";
        CreateDirectoryW(d.c_str(), nullptr);
        return d;
    }
    std::wstring fallback = GetExeDirectory() + L"\\data";
    CreateDirectoryW(fallback.c_str(), nullptr);
    return fallback;
}

inline void MigratePreviousDataIfNeeded(const std::wstring& targetDataDir) {
    if (GetFileAttributesW((targetDataDir + L"\\usage_history.tsv").c_str()) != INVALID_FILE_ATTRIBUTES) {
        return; // Already has data
    }
    std::vector<std::wstring> candidates;
    std::wstring exeDir = GetExeDirectory();
    auto parentPos = exeDir.find_last_of(L"\\/");
    if (parentPos != std::wstring::npos) {
        std::wstring parent = exeDir.substr(0, parentPos);
        candidates.push_back(parent + L"\\V 0.0.4\\data");
        candidates.push_back(parent + L"\\V 0.0.3\\data");
        candidates.push_back(parent + L"\\V 0.0.2\\data");
        candidates.push_back(parent + L"\\V 0.0.1\\data");
    }
    wchar_t appData[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", appData, MAX_PATH) > 0) {
        candidates.push_back(std::wstring(appData) + L"\\NetView\\data");
        candidates.push_back(std::wstring(appData) + L"\\NetViwe\\data");
    }
    const wchar_t* files[4] = {L"usage_history.tsv", L"app_history.tsv", L"rules.tsv", L"settings.ini"};
    for (const auto& srcDir : candidates) {
        if (srcDir == targetDataDir) continue;
        if (GetFileAttributesW((srcDir + L"\\usage_history.tsv").c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        for (const wchar_t* f : files) {
            std::wstring src = srcDir + L"\\" + f;
            std::wstring dst = targetDataDir + L"\\" + f;
            if (GetFileAttributesW(src.c_str()) != INVALID_FILE_ATTRIBUTES &&
                GetFileAttributesW(dst.c_str()) == INVALID_FILE_ATTRIBUTES) {
                CopyFileW(src.c_str(), dst.c_str(), TRUE);
            }
        }
        break;
    }
}

inline uint64_t GetQuotaUsedBytes(const AppConfig& cfg, const TrafficSnapshot& snap) {
    switch (cfg.quotaPeriod) {
        case QuotaPeriod::Daily:   return snap.todayRx + snap.todayTx;
        case QuotaPeriod::Weekly:  return snap.weekRx + snap.weekTx;
        case QuotaPeriod::Monthly: return snap.monthRx + snap.monthTx;
        case QuotaPeriod::Custom:  return snap.sinceInstallRx + snap.sinceInstallTx;
    }
    return snap.todayRx + snap.todayTx;
}

inline LimitState ComputeLimitState(const AppConfig& cfg, const TrafficSnapshot& snap) {
    if (!cfg.limitEnabled || cfg.limitBytes == 0) return LimitState::None;
    return (GetQuotaUsedBytes(cfg, snap) >= cfg.limitBytes) ? LimitState::Reached : LimitState::Active;
}

// ============================================================
// Bilingual Strings (Persian & English)
// ============================================================
struct Strings {
    const wchar_t* statusMonitoring;
    const wchar_t* statusPaused;
    const wchar_t* statusCutoff;
    const wchar_t* statusHotspot;
    const wchar_t* download;
    const wchar_t* upload;
    const wchar_t* session;
    const wchar_t* today;
    const wchar_t* thisMonth;
    const wchar_t* sinceInstall;
    const wchar_t* navDashboard;
    const wchar_t* navWatchlist;
    const wchar_t* navLimits;
    const wchar_t* navHistory;
    const wchar_t* navSettings;
    const wchar_t* navUpdates;
    const wchar_t* navAbout;
    const wchar_t* hideIp;
    const wchar_t* hotspotMode;
    const wchar_t* hotspotDesc;
    const wchar_t* filterAll;
    const wchar_t* filterAppsWu;
    const wchar_t* filterApps;
    const wchar_t* filterServices;
    const wchar_t* adminBannerTitle;
    const wchar_t* adminBannerBtn;
    const wchar_t* noAppsYet;
    const wchar_t* noWatchlistYet;
    const wchar_t* activeConnLabel;
    const wchar_t* blockedBadge;
    const wchar_t* limitedBadge;
    const wchar_t* throttledBadge;
    const wchar_t* watchlistTitle;
    const wchar_t* resetWatchlist;
    const wchar_t* widgetAll;
    const wchar_t* widgetWatch;
    const wchar_t* quotaTitle;
    const wchar_t* quotaOff;
    const wchar_t* quotaPeriodLbl;
    const wchar_t* quotaActionLbl;
    const wchar_t* quotaSchedLbl;
    const wchar_t* quotaEnable;
    const wchar_t* quotaAmountLbl;
    const wchar_t* apply;
    const wchar_t* clear;
    const wchar_t* restoreInternet;
    const wchar_t* quotaReachedTitle;
    const wchar_t* quotaReachedBody;
    const wchar_t* periodDaily;
    const wchar_t* periodWeekly;
    const wchar_t* periodMonthly;
    const wchar_t* periodCustom;
    const wchar_t* actNotify;
    const wchar_t* actThrottle;
    const wchar_t* actBlockNonWl;
    const wchar_t* actBlockAll;
    const wchar_t* schedManual;
    const wchar_t* activeRulesTitle;
    const wchar_t* noActiveRules;
    const wchar_t* addAppRuleBtn;
    const wchar_t* histDaily;
    const wchar_t* histWeekly;
    const wchar_t* histMonthly;
    const wchar_t* exportCsv;
    const wchar_t* exportJson;
    const wchar_t* exportDoneTitle;
    const wchar_t* exportDoneBody;
    const wchar_t* resetAllStats;
    const wchar_t* openDataFolder;
    const wchar_t* openFolder;
    const wchar_t* setAutostart;
    const wchar_t* setPortable;
    const wchar_t* setWidget;
    const wchar_t* setTopMost;
    const wchar_t* setUnitBits;
    const wchar_t* setLang;
    const wchar_t* setHotkey;
    const wchar_t* setAdminTask;
    const wchar_t* secGeneral;
    const wchar_t* secPing;
    const wchar_t* pingEnable;
    const wchar_t* pingTargetLbl;
    const wchar_t* pingAddBtn;
    const wchar_t* pingNoTargets;
    const wchar_t* pingIntervalLbl;
    const wchar_t* pingOnline;
    const wchar_t* pingHigh;
    const wchar_t* pingOffline;
    const wchar_t* pingDisabled;
    const wchar_t* secTaskbar;
    const wchar_t* tbEnable;
    const wchar_t* tbPing;
    const wchar_t* tbDl;
    const wchar_t* tbUl;
    const wchar_t* tbData;
    const wchar_t* tbSourceLbl;
    const wchar_t* confirmTitle;
    const wchar_t* confirmMsgSession;
    const wchar_t* confirmMsgToday;
    const wchar_t* confirmMsgMonth;
    const wchar_t* confirmMsgWatchlist;
    const wchar_t* confirmMsgAll;
    const wchar_t* confirmYes;
    const wchar_t* confirmCancel;
    const wchar_t* speedCapTitle;
    const wchar_t* speedCapDlLbl;
    const wchar_t* speedCapUlLbl;
    const wchar_t* speedCapHint;
    const wchar_t* aboutDesc;
    const wchar_t* aboutDev;
    const wchar_t* aboutVer;
    const wchar_t* aboutGithub;
    const wchar_t* aboutTelegram;
    const wchar_t* updTitle;
    const wchar_t* updCurrent;
    const wchar_t* updLatest;
    const wchar_t* updChecking;
    const wchar_t* updUpToDate;
    const wchar_t* updAvailable;
    const wchar_t* updDownloading;
    const wchar_t* updReady;
    const wchar_t* updError;
    const wchar_t* updCheckBtn;
    const wchar_t* updInstallBtn;
    const wchar_t* updBanner;
    const wchar_t* updDataKeepNote;
    const wchar_t* trayOpen;
    const wchar_t* trayWidget;
    const wchar_t* trayTaskbar;
    const wchar_t* trayRestoreNet;
    const wchar_t* trayPause;
    const wchar_t* trayResume;
    const wchar_t* trayExit;
    const wchar_t* disconnected;
};

inline const Strings& GetStrings(Lang lang) {
    static const Strings fa = {
        L"در حال پایش",
        L"متوقف شده",
        L"اینترنت قطع شد",
        L"حالت هات‌اسپات",
        L"دانلود",
        L"آپلود",
        L"این نشست",
        L"امروز",
        L"این ماه",
        L"از زمان نصب",
        L"داشبورد (برنامه‌ها)",
        L"لیست منتخب (Watchlist)",
        L"محدودیت و سهمیه مصرف",
        L"تاریخچه و خروجی",
        L"تنظیمات",
        L"بروزرسانی",
        L"درباره / ارتباط",
        L"مخفی‌سازی IP",
        L"حالت هات‌اسپات / اینترنت محدود",
        L"مسدودسازی سرویس‌های پس‌زمینه ویندوز (آپدیت، DoSvc، BITS) بدون دست زدن به برنامه‌های منتخب",
        L"همه",
        L"برنامه‌ها + آپدیت",
        L"فقط برنامه‌ها",
        L"سرویس‌ها",
        L"برای سرعت دقیق، محدودسازی سرعت و بلاک برنامه‌ها، دسترسی ادمین بدهید",
        L"فعال‌سازی",
        L"در حال شناسایی مصرف برنامه‌ها و سرویس‌ها...",
        L"هنوز برنامه‌ای ستاره‌دار نشده است. از داشبورد آیکون ★ را بزنید.",
        L"اتصال فعال",
        L"مسدود",
        L"محدودشده",
        L"در حال کنترل سرعت",
        L"پایش اختصاصی برنامه‌های منتخب",
        L"ریست منتخب‌ها",
        L"همه",
        L"منتخب",
        L"سهمیه مصرف اینترنت (Quota)",
        L"غیرفعال",
        L"دوره:",
        L"اقدام در سقف:",
        L"ریست خودکار:",
        L"فعال‌سازی سهمیه مصرف",
        L"سقف حجم (تایپ کنید):",
        L"اعمال",
        L"حذف محدودیت",
        L"وصل مجدد اینترنت",
        L"هشدار سهمیه NetView",
        L"سقف سهمیه مصرف اینترنت تکمیل شد.",
        L"روزانه",
        L"هفتگی",
        L"ماهانه",
        L"دلخواه",
        L"فقط اعلان",
        L"کاهش سرعت",
        L"بلاک غیرمنتخب‌ها",
        L"قطع کل سیستم",
        L"دستی",
        L"قوانین فعال برنامه‌ها",
        L"هیچ قانون سرعت یا مسدودسازی فعالی وجود ندارد.",
        L"+ افزودن برنامه (.exe)",
        L"روزانه",
        L"هفتگی",
        L"ماهانه",
        L"خروجی CSV",
        L"خروجی JSON",
        L"خروجی ذخیره شد",
        L"گزارش مصرف اینترنت با موفقیت ذخیره شد.",
        L"ریست کل آمار به صفر",
        L"باز کردن پوشه دیتا",
        L"باز کردن پوشه",
        L"اجرای خودکار با ویندوز",
        L"حالت پرتابل (ذخیره دیتا کنار فایل اجرایی)",
        L"ویجت شناور دسکتاپ",
        L"ویجت همیشه در بالا",
        L"نمایش سرعت به مگابیت (Mbps)",
        L"زبان برنامه (فارسی / English)",
        L"کلید میانبر ریست نشست",
        L"دسترسی کامل ادمین در استارت‌آپ",
        L"تنظیمات عمومی",
        L"وضعیت اتصال و پینگ (Connection & Ping)",
        L"فعال‌سازی پایش پینگ (اختیاری)",
        L"افزودن IP یا دامنه جدید:",
        L"+ افزودن",
        L"هیچ آدرسی اضافه نشده است.",
        L"بازه پینگ:",
        L"آنلاین",
        L"تاخیر بالا",
        L"آفلاین / تایم‌اوت",
        L"غیرفعال",
        L"نمایشگر نوار وظیفه (کنار ساعت)",
        L"فعال‌سازی نمایشگر کنار ساعت",
        L"پینگ (فقط عدد ms)",
        L"سرعت دانلود",
        L"سرعت آپلود",
        L"حجم مصرفی",
        L"منبع حجم:",
        L"تایید ریست شمارنده",
        L"آیا مطمئن هستید که می‌خواهید شمارنده «این نشست» به صفر ریست شود؟",
        L"آیا مطمئن هستید که می‌خواهید شمارنده «امروز» به صفر ریست شود؟",
        L"آیا مطمئن هستید که می‌خواهید شمارنده «این ماه» به صفر ریست شود؟",
        L"آیا مطمئن هستید که می‌خواهید آمار برنامه‌های منتخب (Watchlist) به صفر ریست شود؟",
        L"آیا مطمئن هستید که می‌خواهید کل تاریخچه و آمارها به صفر ریست شود؟",
        L"بله، ریست کن",
        L"انصراف",
        L"محدودسازی سرعت برنامه",
        L"سقف دانلود (KB/s - صفر = آزاد):",
        L"سقف آپلود (KB/s - صفر = آزاد):",
        L"نکته: برای اعمال محدودیت سرعت یا بلاک فوری، دسترسی ادمین لازم است.",
        L"NetView یک نرم‌افزار سبک و بومی برای ویندوز جهت پایش لحظه‌ای سرعت اینترنت، شناسایی برنامه‌ها و سرویس‌های پرمصرف، مدیریت لیست منتخب (Watchlist)، اعمال محدودیت سرعت یا مسدودسازی فوری برنامه‌ها، سهمیه‌بندی مصرف، پایش وضعیت پینگ و نمایشگر سفارشی کنار ساعت است.",
        L"توسعه‌دهنده:",
        L"نسخه:",
        L"گیت‌هاب (GitHub)",
        L"کانال تلگرام",
        L"بروزرسانی نرم‌افزار NetView",
        L"نسخه فعلی نصب‌شده:",
        L"آخرین نسخه در گیت‌هاب:",
        L"در حال بررسی نسخه جدید از گیت‌هاب...",
        L"شما از آخرین نسخه استفاده می‌کنید.",
        L"نسخه جدید آماده دانلود و نصب است!",
        L"در حال دانلود نسخه جدید:",
        L"دانلود کامل شد؛ در حال جایگزینی و اجرای نسخه جدید...",
        L"خطا در برقراری ارتباط با گیت‌هاب. اتصال اینترنت را بررسی کنید.",
        L"بررسی بروزرسانی",
        L"دانلود و بروزرسانی",
        L"نسخه جدید منتشر شد! برای بروزرسانی کلیک کنید",
        L"تمام تنظیمات و آمار مصرفی قبلی شما در نسخه جدید حفظ و منتقل می‌شود.",
        L"باز کردن NetView",
        L"نمایش / مخفی ویجت دسکتاپ",
        L"نمایش / مخفی نمایشگر کنار ساعت",
        L"وصل مجدد اینترنت",
        L"توقف پایش",
        L"ادامه پایش",
        L"خروج",
        L"بدون اتصال شبکه"
    };
    static const Strings en = {
        L"MONITORING",
        L"PAUSED",
        L"INTERNET CUTOFF",
        L"HOTSPOT MODE",
        L"DOWNLOAD",
        L"UPLOAD",
        L"SESSION",
        L"TODAY",
        L"THIS MONTH",
        L"SINCE INSTALL",
        L"Dashboard",
        L"Watchlist",
        L"Limits & Quotas",
        L"History & Export",
        L"Settings",
        L"Updates",
        L"About",
        L"Hide IP",
        L"Metered / Hotspot Mode",
        L"Automatically blocks heavy Windows background services (Update, DoSvc, BITS) while keeping Watchlist apps untouched",
        L"All",
        L"Apps + WinUpdate",
        L"Apps Only",
        L"Services",
        L"Grant Admin access for exact per-app speeds, throttling & blocking",
        L"Enable",
        L"Detecting active apps & Windows services...",
        L"No pinned apps yet. Click ★ on any app in Dashboard to monitor it here.",
        L"Active conns",
        L"BLOCKED",
        L"CAPPED",
        L"THROTTLED",
        L"Selected Apps Monitor (Watchlist)",
        L"Reset Watchlist",
        L"All",
        L"Watchlist",
        L"Data Usage Quota",
        L"Disabled",
        L"Period:",
        L"On Limit:",
        L"Auto Reset:",
        L"Enable Data Quota",
        L"Quota Cap (click & type):",
        L"Apply",
        L"Clear Cap",
        L"Restore Internet",
        L"NetView Quota Reached",
        L"Your configured data usage quota has been reached.",
        L"Daily",
        L"Weekly",
        L"Monthly",
        L"Custom",
        L"Notify Only",
        L"Throttle",
        L"Block Non-Watchlist",
        L"Block System",
        L"Manual",
        L"Active Per-App Rules",
        L"No active speed limits or block rules.",
        L"+ Add App (.exe)",
        L"Daily",
        L"Weekly",
        L"Monthly",
        L"Export CSV",
        L"Export JSON",
        L"Export Complete",
        L"Usage report exported successfully.",
        L"Reset All Stats to 0",
        L"Open Data Folder",
        L"Open Folder",
        L"Start with Windows",
        L"Portable Mode (store data beside .exe)",
        L"Floating Desktop Widget",
        L"Widget Always on Top",
        L"Speed in Mbps",
        L"Language (EN / فارسی)",
        L"Quick Session Reset Hotkey",
        L"UAC-Free Admin Startup",
        L"General Settings",
        L"Connection & Ping",
        L"Enable Ping Monitor (Optional)",
        L"Add IP or Domain:",
        L"+ Add",
        L"No ping targets configured.",
        L"Ping Interval:",
        L"Online",
        L"High Latency",
        L"Offline / Timeout",
        L"Disabled",
        L"Taskbar / Tray Readout (Next to Clock)",
        L"Show Taskbar Readout",
        L"Ping (numeric ms only)",
        L"Download speed",
        L"Upload speed",
        L"Data used",
        L"Data Source:",
        L"Confirm Reset",
        L"Reset the SESSION counter back to zero?",
        L"Reset the TODAY counter back to zero?",
        L"Reset THIS MONTH counter back to zero?",
        L"Reset WATCHLIST usage counters back to zero?",
        L"Reset ALL recorded history and counters back to zero?",
        L"Yes, Reset",
        L"Cancel",
        L"Per-App Speed Limit",
        L"Download Cap (KB/s, 0 = unlimited):",
        L"Upload Cap (KB/s, 0 = unlimited):",
        L"Note: Admin privileges are required for active throttling and blocking.",
        L"NetView is a lightweight native Windows network monitor for tracking real-time bandwidth, identifying heavy apps and services, managing a Watchlist, enforcing per-app speed caps or firewall blocks, tracking data quotas, monitoring Ping health, and customizing a taskbar readout.",
        L"Developer:",
        L"Version:",
        L"GitHub",
        L"Telegram Channel",
        L"NetView Software Updates",
        L"Current Version:",
        L"Latest on GitHub:",
        L"Checking GitHub Releases for updates...",
        L"You are running the latest version.",
        L"A new version is available for download!",
        L"Downloading update:",
        L"Download complete; applying update and restarting...",
        L"Could not reach GitHub Releases. Check your connection.",
        L"Check for Updates",
        L"Download & Update",
        L"New version available! Click to update",
        L"All your previous usage history and settings are preserved automatically.",
        L"Open NetView",
        L"Toggle Desktop Widget",
        L"Toggle Taskbar Readout",
        L"Restore Internet",
        L"Pause Monitoring",
        L"Resume Monitoring",
        L"Exit NetView",
        L"No active adapter"
    };
    return (lang == Lang::FA) ? fa : en;
}

} // namespace nv
