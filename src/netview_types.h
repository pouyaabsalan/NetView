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
inline constexpr const wchar_t* kAppVersion    = L"V 0.0.6";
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

enum class Lang : int {
    FA = 0,
    EN = 1,
    AR = 2,
    RU = 3,
    ZH = 4,
    HI = 5
};

inline constexpr int kLangCount = 6;

inline bool IsRtlLang(Lang l) {
    return l == Lang::FA || l == Lang::AR;
}

inline const char* LangToCode(Lang l) {
    switch (l) {
        case Lang::FA: return "fa";
        case Lang::EN: return "en";
        case Lang::AR: return "ar";
        case Lang::RU: return "ru";
        case Lang::ZH: return "zh";
        case Lang::HI: return "hi";
    }
    return "en";
}

inline Lang LangFromCode(const std::string& code) {
    if (code == "fa") return Lang::FA;
    if (code == "ar") return Lang::AR;
    if (code == "ru") return Lang::RU;
    if (code == "zh") return Lang::ZH;
    if (code == "hi") return Lang::HI;
    return Lang::EN;
}

inline const wchar_t* LangNativeName(Lang l) {
    switch (l) {
        case Lang::FA: return L"فارسی";
        case Lang::EN: return L"English";
        case Lang::AR: return L"العربية";
        case Lang::RU: return L"Русский";
        case Lang::ZH: return L"中文";
        case Lang::HI: return L"हिन्दी";
    }
    return L"English";
}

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

enum class WidgetMode : int {
    All       = 0,
    Watchlist = 1,
    Pings     = 2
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
    bool pinned = false;
    bool blocked = false;
    uint64_t dlLimitKbps = 0;
    uint64_t ulLimitKbps = 0;
    bool throttledNow = false;
    std::wstring exePath;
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
    bool showPublicIp = false;
    bool showWidget = true;
    WidgetMode widgetMode = WidgetMode::All;
    bool showTaskbarWidget = true;
    bool widgetTopMost = true;
    bool speedInBits = false;
    bool monitoring = true;
    bool hotspotMode = false;
    bool appsAndWuOnlyMode = false;
    bool appSortAsc = false; // false = High -> Low, true = Low -> High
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
    std::wstring lastQuotaResetKey;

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
    bool tbPingSlider = true;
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
    uint64_t weekRx = 0;
    uint64_t weekTx = 0;
    uint64_t monthRx = 0;
    uint64_t monthTx = 0;
    uint64_t sinceInstallRx = 0;
    uint64_t sinceInstallTx = 0;

    uint64_t watchlistRxSpeed = 0;
    uint64_t watchlistTxSpeed = 0;
    uint64_t watchlistSessionRx = 0;
    uint64_t watchlistSessionTx = 0;
    uint64_t watchlistTodayRx = 0;
    uint64_t watchlistTodayTx = 0;
    uint64_t watchlistMonthRx = 0;
    uint64_t watchlistMonthTx = 0;
    int watchlistCount = 0;

    uint64_t filteredRxSpeed = 0;
    uint64_t filteredTxSpeed = 0;

    std::wstring installDate;
    std::wstring adapterName;
    std::wstring localIp;
    std::wstring publicIp;
    bool hasInternet = false;
    bool etwActive = false;
    bool isAdmin = false;
    PingStatus ping;
    uint32_t pingSliderStep = 0;
    std::vector<uint64_t> rxHistory;
    std::vector<uint64_t> txHistory;
    std::vector<uint64_t> watchlistRxHistory;
    std::vector<uint64_t> watchlistTxHistory;
    std::vector<ProcessUsage> apps;
    std::vector<DailyRecord> daily;
};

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
        return;
    }
    std::vector<std::wstring> candidates;
    std::wstring exeDir = GetExeDirectory();
    auto parentPos = exeDir.find_last_of(L"\\/");
    if (parentPos != std::wstring::npos) {
        std::wstring parent = exeDir.substr(0, parentPos);
        candidates.push_back(parent + L"\\V 0.0.5\\data");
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
// Localized UI Strings (FA / EN / AR / RU / ZH / HI)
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
    const wchar_t* widgetPings;
    const wchar_t* sortOrderLbl;
    const wchar_t* sortHighLow;
    const wchar_t* sortLowHigh;
    const wchar_t* ipModeLbl;
    const wchar_t* ipLocal;
    const wchar_t* ipPublic;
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
    const wchar_t* setWidgetMode;
    const wchar_t* setTopMost;
    const wchar_t* setUnitBits;
    const wchar_t* setLang;
    const wchar_t* setHotkey;
    const wchar_t* setAdminTask;
    const wchar_t* catGeneral;
    const wchar_t* catPrivacy;
    const wchar_t* catPing;
    const wchar_t* catTaskbarWidget;
    const wchar_t* catDataMaint;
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
    const wchar_t* tbPingSlider;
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
        L"در حال پایش", L"متوقف شده", L"اینترنت قطع شد", L"حالت هات‌اسپات",
        L"دانلود", L"آپلود", L"این نشست", L"امروز", L"این ماه", L"از زمان نصب",
        L"داشبورد (برنامه‌ها)", L"لیست منتخب (Watchlist)", L"محدودیت و سهمیه مصرف",
        L"تاریخچه و خروجی", L"تنظیمات", L"بروزرسانی", L"درباره / ارتباط",
        L"مخفی‌سازی IP", L"حالت هات‌اسپات / اینترنت محدود",
        L"مسدودسازی سرویس‌های پس‌زمینه ویندوز (آپدیت، DoSvc، BITS) بدون دست زدن به برنامه‌های منتخب",
        L"همه", L"برنامه+آپدیت", L"برنامه‌ها", L"سرویس‌ها",
        L"برای سرعت دقیق، محدودسازی سرعت و بلاک برنامه‌ها، دسترسی ادمین بدهید", L"فعال‌سازی",
        L"در حال شناسایی مصرف برنامه‌ها و سرویس‌ها...",
        L"هنوز برنامه‌ای ستاره‌دار نشده است. از داشبورد آیکون ★ را بزنید.",
        L"اتصال فعال", L"مسدود", L"محدودشده", L"در حال کنترل سرعت",
        L"پایش اختصاصی برنامه‌های منتخب", L"ریست منتخب‌ها",
        L"همه", L"منتخب", L"پینگ",
        L"ترتیب لیست برنامه‌ها", L"پرمصرف ↓", L"کم‌مصرف ↑",
        L"نوع IP نمایشی در هدر", L"IP داخلی", L"IP پابلیک",
        L"سهمیه مصرف اینترنت (Quota)", L"غیرفعال", L"دوره:", L"اقدام در سقف:", L"ریست خودکار:",
        L"فعال‌سازی سهمیه مصرف", L"سقف حجم (تایپ کنید):", L"اعمال", L"حذف محدودیت", L"وصل مجدد اینترنت",
        L"هشدار سهمیه NetView", L"سقف سهمیه مصرف اینترنت تکمیل شد.",
        L"روزانه", L"هفتگی", L"ماهانه", L"دلخواه",
        L"فقط اعلان", L"کاهش سرعت", L"بلاک غیرمنتخب‌ها", L"قطع کل سیستم", L"دستی",
        L"قوانین فعال برنامه‌ها", L"هیچ قانون سرعت یا مسدودسازی فعالی وجود ندارد.", L"+ افزودن برنامه (.exe)",
        L"روزانه", L"هفتگی", L"ماهانه", L"خروجی CSV", L"خروجی JSON",
        L"خروجی ذخیره شد", L"گزارش مصرف اینترنت با موفقیت ذخیره شد.",
        L"ریست کل آمار به صفر", L"باز کردن پوشه دیتا", L"باز کردن پوشه",
        L"اجرای خودکار با ویندوز", L"حالت پرتابل (ذخیره دیتا کنار فایل اجرایی)",
        L"ویجت شناور دسکتاپ", L"حالت ویجت شناور", L"ویجت همیشه در بالا",
        L"نمایش سرعت به مگابیت (Mbps)", L"زبان برنامه", L"کلید میانبر ریست نشست", L"دسترسی کامل ادمین در استارت‌آپ",
        L"عمومی، زبان و اجرا", L"حریم خصوصی، IP و مرتب‌سازی", L"وضعیت اتصال و پینگ چندآدرسی",
        L"نمایشگر کنار ساعت و ویجت شناور", L"دیتا، کلید میانبر و نگهداری",
        L"تنظیمات عمومی", L"وضعیت اتصال و پینگ",
        L"فعال‌سازی پایش پینگ (اختیاری)", L"افزودن IP یا دامنه:", L"+ افزودن", L"هیچ آدرسی اضافه نشده است.", L"بازه پینگ:",
        L"آنلاین", L"تاخیر بالا", L"آفلاین / تایم‌اوت", L"غیرفعال",
        L"نمایشگر کنار ساعت (Taskbar)", L"فعال‌سازی نمایشگر کنار ساعت",
        L"پینگ (ms)", L"اسلایدر پینگ (#1..#N)", L"سرعت دانلود", L"سرعت آپلود", L"حجم مصرفی", L"منبع حجم:",
        L"تایید ریست شمارنده",
        L"آیا مطمئن هستید که می‌خواهید شمارنده «این نشست» به صفر ریست شود؟",
        L"آیا مطمئن هستید که می‌خواهید شمارنده «امروز» به صفر ریست شود؟",
        L"آیا مطمئن هستید که می‌خواهید شمارنده «این ماه» به صفر ریست شود؟",
        L"آیا مطمئن هستید که می‌خواهید آمار برنامه‌های منتخب (Watchlist) به صفر ریست شود؟",
        L"آیا مطمئن هستید که می‌خواهید کل تاریخچه و آمارها به صفر ریست شود؟",
        L"بله، ریست کن", L"انصراف",
        L"محدودسازی سرعت برنامه", L"سقف دانلود (KB/s - صفر = آزاد):", L"سقف آپلود (KB/s - صفر = آزاد):",
        L"نکته: برای اعمال محدودیت سرعت یا بلاک فوری، دسترسی ادمین لازم است.",
        L"NetView یک نرم‌افزار سبک و بومی برای ویندوز جهت پایش لحظه‌ای سرعت اینترنت، شناسایی برنامه‌ها و سرویس‌های پرمصرف، مدیریت لیست منتخب (Watchlist)، اعمال محدودیت سرعت یا مسدودسازی فوری برنامه‌ها، سهمیه‌بندی مصرف، پایش وضعیت پینگ و نمایشگر سفارشی کنار ساعت است.",
        L"توسعه‌دهنده:", L"نسخه:", L"گیت‌هاب (GitHub)", L"کانال تلگرام",
        L"بروزرسانی نرم‌افزار NetView", L"نسخه فعلی نصب‌شده:", L"آخرین نسخه در گیت‌هاب:",
        L"در حال بررسی نسخه جدید از گیت‌هاب...", L"شما از آخرین نسخه استفاده می‌کنید.",
        L"نسخه جدید آماده دانلود و نصب است!", L"در حال دانلود نسخه جدید:",
        L"دانلود کامل شد؛ در حال جایگزینی و اجرای نسخه جدید...", L"خطا در برقراری ارتباط با گیت‌هاب. اتصال اینترنت را بررسی کنید.",
        L"بررسی بروزرسانی", L"دانلود و بروزرسانی", L"نسخه جدید منتشر شد! برای بروزرسانی کلیک کنید",
        L"تمام تنظیمات و آمار مصرفی قبلی شما در نسخه جدید حفظ و منتقل می‌شود.",
        L"باز کردن NetView", L"نمایش / مخفی ویجت دسکتاپ", L"نمایش / مخفی نمایشگر کنار ساعت",
        L"وصل مجدد اینترنت", L"توقف پایش", L"ادامه پایش", L"خروج", L"بدون اتصال شبکه"
    };

    static const Strings en = {
        L"MONITORING", L"PAUSED", L"INTERNET CUTOFF", L"HOTSPOT MODE",
        L"DOWNLOAD", L"UPLOAD", L"SESSION", L"TODAY", L"THIS MONTH", L"SINCE INSTALL",
        L"Dashboard", L"Watchlist", L"Limits & Quotas", L"History & Export", L"Settings", L"Updates", L"About",
        L"Hide IP", L"Metered / Hotspot Mode",
        L"Automatically blocks heavy Windows background services (Update, DoSvc, BITS) while keeping Watchlist apps untouched",
        L"All", L"Apps+Update", L"Apps", L"Services",
        L"Grant Admin access for exact per-app speeds, throttling & blocking", L"Enable",
        L"Detecting active apps & Windows services...",
        L"No pinned apps yet. Click ★ on any app in Dashboard to monitor it here.",
        L"Active conns", L"BLOCKED", L"CAPPED", L"THROTTLED",
        L"Selected Apps Monitor (Watchlist)", L"Reset Watchlist",
        L"All", L"Watch", L"Ping",
        L"App List Sort Order", L"High → Low ↓", L"Low → High ↑",
        L"Header IP Display", L"Local IP", L"Public IP",
        L"Data Usage Quota", L"Disabled", L"Period:", L"On Limit:", L"Auto Reset:",
        L"Enable Data Quota", L"Quota Cap (click & type):", L"Apply", L"Clear Cap", L"Restore Internet",
        L"NetView Quota Reached", L"Your configured data usage quota has been reached.",
        L"Daily", L"Weekly", L"Monthly", L"Custom",
        L"Notify Only", L"Throttle", L"Block Non-Watchlist", L"Block System", L"Manual",
        L"Active Per-App Rules", L"No active speed limits or block rules.", L"+ Add App (.exe)",
        L"Daily", L"Weekly", L"Monthly", L"Export CSV", L"Export JSON",
        L"Export Complete", L"Usage report exported successfully.",
        L"Reset All Stats to 0", L"Open Data Folder", L"Open Folder",
        L"Start with Windows", L"Portable Mode (store data beside .exe)",
        L"Floating Desktop Widget", L"Floating Widget Mode", L"Widget Always on Top",
        L"Speed in Mbps", L"Interface Language", L"Quick Session Reset Hotkey", L"UAC-Free Admin Startup",
        L"General, Language & Startup", L"Privacy, IP Display & Sorting", L"Connection & Multi-IP Ping",
        L"Taskbar Readout & Floating Widget", L"Data, Hotkey & Maintenance",
        L"General Settings", L"Connection & Ping",
        L"Enable Ping Monitor (Optional)", L"Add IP or Domain:", L"+ Add", L"No ping targets configured.", L"Ping Interval:",
        L"Online", L"High Latency", L"Offline / Timeout", L"Disabled",
        L"Taskbar Readout (Next to Clock)", L"Show Taskbar Readout",
        L"Ping (ms)", L"Ping Slider (#1..#N)", L"Download speed", L"Upload speed", L"Data used", L"Data Source:",
        L"Confirm Reset",
        L"Reset the SESSION counter back to zero?",
        L"Reset the TODAY counter back to zero?",
        L"Reset THIS MONTH counter back to zero?",
        L"Reset WATCHLIST usage counters back to zero?",
        L"Reset ALL recorded history and counters back to zero?",
        L"Yes, Reset", L"Cancel",
        L"Per-App Speed Limit", L"Download Cap (KB/s, 0 = unlimited):", L"Upload Cap (KB/s, 0 = unlimited):",
        L"Note: Admin privileges are required for active throttling and blocking.",
        L"NetView is a lightweight native Windows network monitor for tracking real-time bandwidth, identifying heavy apps and services, managing a Watchlist, enforcing per-app speed caps or firewall blocks, tracking data quotas, monitoring Ping health, and customizing a taskbar readout.",
        L"Developer:", L"Version:", L"GitHub", L"Telegram Channel",
        L"NetView Software Updates", L"Current Version:", L"Latest on GitHub:",
        L"Checking GitHub Releases for updates...", L"You are running the latest version.",
        L"A new version is available for download!", L"Downloading update:",
        L"Download complete; applying update and restarting...", L"Could not reach GitHub Releases. Check your connection.",
        L"Check for Updates", L"Download & Update", L"New version available! Click to update",
        L"All your previous usage history and settings are preserved automatically.",
        L"Open NetView", L"Toggle Desktop Widget", L"Toggle Taskbar Readout",
        L"Restore Internet", L"Pause Monitoring", L"Resume Monitoring", L"Exit NetView", L"No active adapter"
    };

    static const Strings ar = {
        L"قيد المراقبة", L"متوقف مؤقتاً", L"تم قطع الإنترنت", L"وضع نقطة الاتصال",
        L"تنزيل", L"رفع", L"الجلسة", L"اليوم", L"هذا الشهر", L"منذ التثبيت",
        L"لوحة التحكم", L"قائمة المراقبة", L"الحدود والحصص", L"السجل والتصدير", L"الإعدادات", L"التحديثات", L"حول البرنامج",
        L"إخفاء عنوان IP", L"وضع نقطة الاتصال / بيانات محدودة",
        L"حظر خدمات ويندوز الخلفية (التحديثات، DoSvc، BITS) مع إبقاء التطبيقات المفضلة دون تغيير",
        L"الكل", L"تطبيقات+تحديث", L"التطبيقات", L"الخدمات",
        L"امنح صلاحية المسؤول لعرض السرعة الدقيقة والتحكم بالسرعة والحظر", L"تفعيل",
        L"جارٍ اكتشاف التطبيقات والخدمات النشطة...",
        L"لا توجد تطبيقات مثبتة بعد. اضغط ★ على أي تطبيق في لوحة التحكم لمراقبته هنا.",
        L"اتصالات نشطة", L"محظور", L"مقيد", L"يتم تحديد السرعة",
        L"مراقبة التطبيقات المختارة", L"تصفير القائمة",
        L"الكل", L"المراقبة", L"Ping",
        L"ترتيب قائمة التطبيقات", L"الأعلى ↓", L"الأقل ↑",
        L"عرض IP في الشريط العلوي", L"IP محلي", L"IP عام",
        L"حصة استهلاك البيانات", L"معطل", L"الفترة:", L"عند الوصول للحد:", L"إعادة تعيين تلقائي:",
        L"تفعيل حصة البيانات", L"الحد الأقصى (اكتب القيمة):", L"تطبيق", L"مسح الحد", L"إعادة الإنترنت",
        L"تنبيه حصة NetView", L"تم استهلاك كامل حصة الإنترنت المحددة.",
        L"يومي", L"أسبوعي", L"شهري", L"مخصص",
        L"إشعار فقط", L"تخفيض السرعة", L"حظر غير المفضلة", L"قطع النظام بالكامل", L"يدوي",
        L"القواعد النشطة للتطبيقات", L"لا توجد قواعد سرعة أو حظر نشطة.", L"+ إضافة تطبيق (.exe)",
        L"يومي", L"أسبوعي", L"شهري", L"تصدير CSV", L"تصدير JSON",
        L"اكتمل التصدير", L"تم حفظ تقرير استخدام البيانات بنجاح.",
        L"تصفير كل الإحصائيات", L"فتح مجلد البيانات", L"فتح المجلد",
        L"التشغيل التلقائي مع ويندوز", L"الوضع المحمول (حفظ البيانات بجانب البرنامج)",
        L"الويدجت العائم لسطح المكتب", L"وضع الويدجت العائم", L"إبقاء الويدجت في المقدمة",
        L"عرض السرعة بـ Mbps", L"لغة الواجهة", L"اختصار تصفير الجلسة", L"تشغيل بصلاحية المسؤول عند البدء",
        L"عام، اللغة والتشغيل", L"الخصوصية، IP والترتيب", L"حالة الاتصال و Ping متعدد",
        L"شريط الساعة والويدجت العائم", L"البيانات، الاختصار والصيانة",
        L"الإعدادات العامة", L"الاتصال و Ping",
        L"تفعيل مراقبة Ping (اختياري)", L"إضافة IP أو نطاق:", L"+ إضافة", L"لم تتم إضافة عناوين بعد.", L"فترة Ping:",
        L"متصل", L"تأخير مرتفع", L"غير متصل / مهلة", L"معطل",
        L"مؤشر شريط المهام (بجانب الساعة)", L"إظهار مؤشر شريط المهام",
        L"Ping (ms)", L"سلايدر Ping (#1..#N)", L"سرعة التنزيل", L"سرعة الرفع", L"البيانات المستهلكة", L"مصدر البيانات:",
        L"تأكيد التصفير",
        L"هل أنت متأكد من تصفير عداد الجلسة؟",
        L"هل أنت متأكد من تصفير عداد اليوم؟",
        L"هل أنت متأكد من تصفير عداد هذا الشهر؟",
        L"هل أنت متأكد من تصفير إحصائيات قائمة المراقبة؟",
        L"هل أنت متأكد من تصفير جميع السجلات والإحصائيات؟",
        L"نعم، تصفير", L"إلغاء",
        L"تحديد سرعة التطبيق", L"حد التنزيل (KB/s، 0 = غير محدود):", L"حد الرفع (KB/s، 0 = غير محدود):",
        L"ملاحظة: يلزم تشغيل البرنامج كمسؤول لتقييد السرعة أو الحظر الفوري.",
        L"NetView أداة خفيفة ومخصصة لويندوز لمراقبة سرعة الإنترنت لحظياً، تحديد التطبيقات والخدمات المستهلكة للبيانات، إدارة قائمة المراقبة، تقييد السرعة أو حظر التطبيقات، تتبع حصص البيانات، فحص Ping وعرض القراءات بجانب الساعة.",
        L"المطور:", L"الإصدار:", L"GitHub", L"قناة تيليجرام",
        L"تحديثات NetView", L"الإصدار الحالي:", L"أحدث إصدار على GitHub:",
        L"جارٍ التحقق من وجود تحديثات...", L"أنت تستخدم أحدث إصدار.",
        L"يتوفر إصدار جديد للتنزيل!", L"جارٍ تنزيل التحديث:",
        L"اكتمل التنزيل؛ جارٍ التثبيت وإعادة التشغيل...", L"تعذر الاتصال بـ GitHub. تحقق من الاتصال.",
        L"التحقق من التحديثات", L"تنزيل وتحديث", L"يتوفر إصدار جديد! اضغط للتحديث",
        L"يتم حفظ ونقل جميع السجلات والإعدادات السابقة تلقائياً.",
        L"فتح NetView", L"إظهار / إخفاء الويدجت", L"إظهار / إخفاء مؤشر الساعة",
        L"إعادة الإنترنت", L"إيقاف المراقبة", L"استئناف المراقبة", L"خروج", L"لا يوجد اتصال شبكة"
    };

    static const Strings ru = {
        L"МОНИТОРИНГ", L"ПАУЗА", L"ИНТЕРНЕТ ОТКЛЮЧЕН", L"РЕЖИМ ТОЧКИ ДОСТУПА",
        L"ЗАГРУЗКА", L"ОТДАЧА", L"СЕССИЯ", L"СЕГОДНЯ", L"ЭТОТ МЕСЯЦ", L"С УСТАНОВКИ",
        L"Главная", L"Избранное", L"Лимиты и квоты", L"История и экспорт", L"Настройки", L"Обновления", L"О программе",
        L"Скрыть IP", L"Режим модема / Хот-спот",
        L"Блокирует фоновые службы Windows (Update, DoSvc, BITS), не затрагивая избранные приложения",
        L"Все", L"Прог+Обн", L"Программы", L"Службы",
        L"Предоставьте права администратора для точной скорости, лимитов и блокировки", L"Включить",
        L"Определение активных программ и служб...",
        L"Нет закрепленных программ. Нажмите ★ на главной для отслеживания.",
        L"Соединений", L"БЛОК", L"ЛИМИТ", L"ОГРАНИЧЕН",
        L"Мониторинг избранных программ", L"Сброс избранного",
        L"Все", L"Избр.", L"Пинг",
        L"Сортировка списка программ", L"Больше ↓", L"Меньше ↑",
        L"Отображение IP в шапке", L"Локальный IP", L"Публичный IP",
        L"Квота трафика", L"Откл.", L"Период:", L"Действие:", L"Автосброс:",
        L"Включить квоту трафика", L"Лимит (введите число):", L"Применить", L"Сбросить", L"Вернуть сеть",
        L"Лимит NetView достигнут", L"Настроенная квота интернет-трафика исчерпана.",
        L"День", L"Неделя", L"Месяц", L"Свой",
        L"Уведомление", L"Ограничить", L"Блок. прочих", L"Блок. систему", L"Вручную",
        L"Активные правила программ", L"Нет активных ограничений скорости или блокировок.", L"+ Добавить (.exe)",
        L"День", L"Неделя", L"Месяц", L"Экспорт CSV", L"Экспорт JSON",
        L"Экспорт завершен", L"Отчет о трафике успешно сохранен.",
        L"Сбросить всю статистику", L"Открыть папку данных", L"Открыть",
        L"Запуск вместе с Windows", L"Портативный режим (данные рядом с .exe)",
        L"Плавающий виджет рабочего стола", L"Режим плавающего виджета", L"Виджет поверх всех окон",
        L"Скорость в Мбит/с (Mbps)", L"Язык интерфейса", L"Горячая клавиша сброса", L"Автозапуск с правами админа",
        L"Общие, язык и автозапуск", L"Приватность, IP и сортировка", L"Подключение и мульти-пинг",
        L"Панель у часов и виджет", L"Данные, клавиши и сброс",
        L"Общие настройки", L"Подключение и Ping",
        L"Включить мониторинг Ping (опционально)", L"Добавить IP или домен:", L"+ Добавить", L"Нет добавленных адресов.", L"Интервал:",
        L"Онлайн", L"Высокий пинг", L"Офлайн / Таймаут", L"Откл.",
        L"Индикатор у часов (Панель задач)", L"Показывать на панели задач",
        L"Пинг (мс)", L"Слайдер Ping (#1..#N)", L"Скорость загрузки", L"Скорость отдачи", L"Трафик", L"Источник:",
        L"Подтвердите сброс",
        L"Сбросить счетчик СЕССИИ на ноль?",
        L"Сбросить счетчик за СЕГОДНЯ на ноль?",
        L"Сбросить счетчик за ЭТОТ МЕСЯЦ на ноль?",
        L"Сбросить статистику ИЗБРАННОГО на ноль?",
        L"Сбросить ВСЮ историю и счетчики на ноль?",
        L"Да, сбросить", L"Отмена",
        L"Лимит скорости программы", L"Лимит загрузки (KB/s, 0 = без лимита):", L"Лимит отдачи (KB/s, 0 = без лимита):",
        L"Примечание: для ограничения скорости и блокировки нужны права администратора.",
        L"NetView — легкий нативный монитор сети для Windows: отслеживание скорости в реальном времени, учет трафика по программам и службам, избранное, лимиты скорости и блокировка, квоты, пинг-монитор и виджет у часов.",
        L"Разработчик:", L"Версия:", L"GitHub", L"Telegram-канал",
        L"Обновления NetView", L"Текущая версия:", L"Последняя на GitHub:",
        L"Проверка обновлений на GitHub...", L"У вас установлена последняя версия.",
        L"Доступна новая версия для скачивания!", L"Скачивание обновления:",
        L"Скачивание завершено; установка и перезапуск...", L"Не удалось подключиться к GitHub.",
        L"Проверить обновления", L"Скачать и обновить", L"Доступна новая версия! Нажмите для обновления",
        L"Все ваши предыдущие данные и настройки сохраняются автоматически.",
        L"Открыть NetView", L"Показать / скрыть виджет", L"Показать / скрыть у часов",
        L"Восстановить сеть", L"Пауза мониторинга", L"Возобновить мониторинг", L"Выход", L"Нет сети"
    };

    static const Strings zh = {
        L"正在监控", L"已暂停", L"网络已切断", L"热点省流模式",
        L"下载", L"上传", L"本次会话", L"今日", L"本月", L"安装以来",
        L"仪表盘", L"关注列表", L"限速与配额", L"历史与导出", L"设置", L"更新", L"关于",
        L"隐藏 IP", L"按流量计费 / 热点模式",
        L"自动拦截后台高耗流系统服务 (Windows Update, DoSvc, BITS)，保持关注应用不受影响",
        L"全部", L"应用+更新", L"仅应用", L"系统服务",
        L"授予管理员权限以启用精确流量统计、限速与拦截功能", L"立即启用",
        L"正在识别活跃程序与系统服务...",
        L"暂无关注应用。请在仪表盘点击任意程序旁的 ★ 添加到此处。",
        L"活跃连接", L"已拦截", L"已限速", L"限速中",
        L"已选应用监控 (关注列表)", L"重置关注统计",
        L"全部", L"关注", L"延迟",
        L"应用列表排序", L"从高到低 ↓", L"从低到高 ↑",
        L"顶部显示 IP 类型", L"内网 IP", L"公网 IP",
        L"流量使用配额", L"已关闭", L"周期:", L"达限动作:", L"自动重置:",
        L"启用流量配额", L"配额上限 (点击输入):", L"应用", L"清除上限", L"恢复联网",
        L"NetView 配额提醒", L"您设置的网络流量配额已用尽。",
        L"每日", L"每周", L"每月", L"自定义",
        L"仅通知", L"限制网速", L"拦截非关注应用", L"断开系统网络", L"手动",
        L"已启用的应用规则", L"当前没有活跃的限速或拦截规则。", L"+ 添加程序 (.exe)",
        L"每日", L"每周", L"每月", L"导出 CSV", L"导出 JSON",
        L"导出成功", L"流量使用报告已成功保存。",
        L"重置所有统计为 0", L"打开数据目录", L"打开目录",
        L"随 Windows 开机自启", L"便携模式 (数据保存在程序旁)",
        L"桌面悬浮小组件", L"悬浮窗显示模式", L"悬浮窗始终置顶",
        L"速度单位使用 Mbps", L"界面语言", L"快速重置会话快捷键", L"开机无感管理员权限启动",
        L"常规、语言与启动", L"隐私、IP 显示与排序", L"连接状态与多 IP Ping",
        L"任务栏与桌面悬浮窗", L"数据、快捷键与维护",
        L"常规设置", L"连接与 Ping 监控",
        L"启用 Ping 监控 (可选)", L"添加 IP 或域名:", L"+ 添加", L"尚未添加任何地址。", L"检测间隔:",
        L"在线", L"高延迟", L"离线 / 超时", L"已禁用",
        L"任务栏监控条 (时钟旁)", L"显示任务栏监控条",
        L"Ping (ms)", L"Ping 轮播 (#1..#N)", L"下载速度", L"上传速度", L"已用流量", L"统计来源:",
        L"确认重置",
        L"确定要将「本次会话」计数器清零吗？",
        L"确定要将「今日」流量计数器清零吗？",
        L"确定要将「本月」流量计数器清零吗？",
        L"确定要将「关注列表」流量统计清零吗？",
        L"确定要清除所有历史记录和统计数据吗？",
        L"确认重置", L"取消",
        L"应用速度限制", L"下载上限 (KB/s，0 = 不限):", L"上传上限 (KB/s，0 = 不限):",
        L"提示: 限速与防火墙拦截需要管理员权限。",
        L"NetView 是一款轻量级 Windows 原生网络监控工具，可实时监测网速、识别高耗流程序与系统服务、管理关注列表、设置单应用限速或断网拦截、配置流量配额、监控多节点 Ping 并自定义任务栏显示。",
        L"开发者:", L"版本:", L"GitHub", L"Telegram 频道",
        L"NetView 软件更新", L"当前版本:", L"GitHub 最新版:",
        L"正在检查 GitHub 更新...", L"当前已是最新版本。",
        L"发现新版本可供下载！", L"正在下载更新:",
        L"下载完成，正在替换并重启...", L"无法连接 GitHub，请检查网络。",
        L"检查更新", L"下载并更新", L"发现新版本！点击立即更新",
        L"升级时将自动保留并迁移您之前的全部统计数据与设置。",
        L"打开 NetView", L"显示 / 隐藏桌面悬浮窗", L"显示 / 隐藏任务栏监控条",
        L"恢复联网", L"暂停监控", L"恢复监控", L"退出 NetView", L"无网络连接"
    };

    static const Strings hi = {
        L"निगरानी जारी", L"रुका हुआ", L"इंटरनेट बंद", L"हॉटस्पॉट मोड",
        L"डाउनलोड", L"अपलोड", L"सत्र", L"आज", L"इस माह", L"इंस्टॉल से",
        L"डैशबोर्ड", L"वॉचलिस्ट", L"सीमाएं व कोटा", L"इतिहास व एक्सपोर्ट", L"सेटिंग्स", L"अपडेट", L"परिचय",
        L"IP छिपाएं", L"मीटर्ड / हॉटस्पॉट मोड",
        L"Windows की भारी बैकग्राउंड सेवाओं (Update, DoSvc, BITS) को ब्लॉक करें, पसंदीदा ऐप्स को छोड़कर",
        L"सभी", L"ऐप्स+अपडेट", L"ऐप्स", L"सेवाएं",
        L"सटीक स्पीड, लिमिट और ऐप ब्लॉक के लिए एडमिन अनुमति दें", L"सक्रिय करें",
        L"सक्रिय ऐप्स और सेवाएं पहचानी जा रही हैं...",
        L"अभी कोई ऐप पिन नहीं है। डैशबोर्ड में किसी ऐप पर ★ दबाएं।",
        L"सक्रिय कनेक्शन", L"ब्लॉक", L"सीमित", L"धीमा किया गया",
        L"चयनित ऐप्स मॉनिटर (Watchlist)", L"वॉचलिस्ट रीसेट",
        L"सभी", L"पसंदीदा", L"पिंग",
        L"ऐप सूची क्रम", L"ज़्यादा → कम ↓", L"कम → ज़्यादा ↑",
        L"हेडर IP प्रदर्शन", L"लोकल IP", L"पब्लिक IP",
        L"डेटा उपयोग कोटा", L"बंद", L"अवधि:", L"सीमा पर:", L"ऑटो रीसेट:",
        L"डेटा कोटा सक्षम करें", L"कोटा सीमा (टाइप करें):", L"लागू करें", L"हटाएं", L"इंटरनेट बहाल करें",
        L"NetView कोटा पूर्ण", L"आपका निर्धारित इंटरनेट डेटा कोटा पूरा हो गया है।",
        L"दैनिक", L"साप्ताहिक", L"मासिक", L"कस्टम",
        L"केवल सूचना", L"गति सीमित करें", L"गैर-वॉचलिस्ट ब्लॉक", L"पूरा सिस्टम बंद", L"मैनुअल",
        L"सक्रिय ऐप नियम", L"कोई सक्रिय स्पीड लिमिट या ब्लॉक नियम नहीं है।", L"+ ऐप जोड़ें (.exe)",
        L"दैनिक", L"साप्ताहिक", L"मासिक", L"CSV एक्सपोर्ट", L"JSON एक्सपोर्ट",
        L"एक्सपोर्ट पूर्ण", L"डेटा उपयोग रिपोर्ट सफलतापूर्वक सहेजी गई।",
        L"सभी आँकड़े शून्य करें", L"डेटा फ़ोल्डर खोलें", L"खोलें",
        L"Windows के साथ ऑटो-स्टार्ट", L"पोर्टेबल मोड (.exe के पास डेटा)",
        L"फ़्लोटिंग डेस्कटॉप विजेट", L"फ़्लोटिंग विजेट मोड", L"विजेट हमेशा ऊपर",
        L"स्पीड Mbps में दिखाएं", L"इंटरफ़ेस भाषा", L"त्वरित सत्र रीसेट हॉटकी", L"UAC-मुक्त एडमिन स्टार्टअप",
        L"सामान्य, भाषा और स्टार्टअप", L"गोपनीयता, IP और क्रम", L"कनेक्शन और मल्टी-IP पिंग",
        L"टास्कबार रीडआउट व विजेट", L"डेटा, हॉटकी व रखरखाव",
        L"सामान्य सेटिंग्स", L"कनेक्शन व पिंग",
        L"पिंग मॉनिटर सक्षम करें (वैकल्पिक)", L"IP या डोमेन जोड़ें:", L"+ जोड़ें", L"कोई पिंग लक्ष्य नहीं जोड़ा गया।", L"पिंग अंतराल:",
        L"ऑनलाइन", L"उच्च विलंबता", L"ऑफ़लाइन / टाइमआउट", L"बंद",
        L"टास्कबार रीडआउट (घड़ी के पास)", L"टास्कबार रीडआउट दिखाएं",
        L"पिंग (ms)", L"पिंग स्लाइडर (#1..#N)", L"डाउनलोड गति", L"अपलोड गति", L"उपयोग डेटा", L"डेटा स्रोत:",
        L"रीसेट की पुष्टि करें",
        L"क्या आप वाकई इस सत्र का काउंटर शून्य करना चाहते हैं?",
        L"क्या आप वाकई आज का काउंटर शून्य करना चाहते हैं?",
        L"क्या आप वाकई इस महीने का काउंटर शून्य करना चाहते हैं?",
        L"क्या आप वाकई वॉचलिस्ट के आँकड़े शून्य करना चाहते हैं?",
        L"क्या आप वाकई सारा इतिहास और आँकड़े शून्य करना चाहते हैं?",
        L"हाँ, रीसेट करें", L"रद्द करें",
        L"ऐप स्पीड लिमिट", L"डाउनलोड सीमा (KB/s, 0 = असीमित):", L"अपलोड सीमा (KB/s, 0 = असीमित):",
        L"नोट: स्पीड लिमिट और ब्लॉक के लिए एडमिन अधिकार आवश्यक हैं।",
        L"NetView एक हल्का और तेज़ Windows नेटवर्क मॉनिटर है जो रियल-टाइम इंटरनेट स्पीड, भारी ऐप्स व सेवाओं की पहचान, वॉचलिस्ट, ऐप स्पीड लिमिट व ब्लॉक, डेटा कोटा, मल्टी-IP पिंग और टास्कबार रीडआउट की सुविधा देता है।",
        L"डेवलपर:", L"संस्करण:", L"GitHub", L"टेलीग्राम चैनल",
        L"NetView सॉफ़्टवेयर अपडेट", L"वर्तमान संस्करण:", L"GitHub पर नवीनतम:",
        L"GitHub पर अपडेट जाँचे जा रहे हैं...", L"आप नवीनतम संस्करण उपयोग कर रहे हैं।",
        L"नया संस्करण डाउनलोड के लिए उपलब्ध है!", L"अपडेट डाउनलोड हो रहा है:",
        L"डाउनलोड पूर्ण; अपडेट लागू कर पुनः प्रारंभ हो रहा है...", L"GitHub से कनेक्ट नहीं हो सका।",
        L"अपडेट जाँचें", L"डाउनलोड व अपडेट करें", L"नया संस्करण उपलब्ध है! अपडेट करने के लिए क्लिक करें",
        L"आपका सारा पिछला डेटा और सेटिंग्स स्वचालित रूप से सुरक्षित रहती हैं।",
        L"NetView खोलें", L"डेस्कटॉप विजेट दिखाएं / छिपाएं", L"टास्कबार रीडआउट दिखाएं / छिपाएं",
        L"इंटरनेट बहाल करें", L"निगरानी रोकें", L"निगरानी जारी रखें", L"बाहर निकलें", L"कोई नेटवर्क नहीं"
    };

    switch (lang) {
        case Lang::FA: return fa;
        case Lang::EN: return en;
        case Lang::AR: return ar;
        case Lang::RU: return ru;
        case Lang::ZH: return zh;
        case Lang::HI: return hi;
    }
    return en;
}

} // namespace nv
