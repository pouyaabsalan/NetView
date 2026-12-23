#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace nv::cross {

inline constexpr const char* kAppName       = "NetView";
inline constexpr const char* kAppVersion    = "V 0.0.6";
inline constexpr const char* kDeveloperName = "PouyaDev (Pouya Absalan)";
inline constexpr const char* kGitHubUrl     = "https://github.com/pouyaabsalan/NetView";
inline constexpr const char* kTelegramUrl   = "https://t.me/pouyaabsalandev";
inline constexpr const char* kCopyrightEn   = "© 2026 PouyaDev (Pouya Absalan). All rights reserved.";
inline constexpr const char* kCopyrightFa   = "© ۲۰۲۶ PouyaDev (پویا آبسالان). تمامی حقوق محفوظ است.";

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

enum class Lang : int { FA = 0, EN = 1, AR = 2, RU = 3, ZH = 4, HI = 5 };
inline constexpr int kLangCount = 6;

inline bool IsRtlLang(Lang l) { return l == Lang::FA || l == Lang::AR; }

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

inline const char* LangNativeName(Lang l) {
    switch (l) {
        case Lang::FA: return "فارسی";
        case Lang::EN: return "English";
        case Lang::AR: return "العربية";
        case Lang::RU: return "Русский";
        case Lang::ZH: return "中文";
        case Lang::HI: return "हिन्दी";
    }
    return "English";
}

enum class Page : int { Dashboard = 0, Watchlist = 1, Limits = 2, History = 3, Settings = 4, Updates = 5, About = 6 };
enum class AppFilter : int { All = 0, AppsAndWinUpdate = 1, AppsOnly = 2, Services = 3 };
enum class WidgetMode : int { All = 0, Watchlist = 1, Pings = 2 };
enum class QuotaPeriod : int { Daily = 0, Weekly = 1, Monthly = 2, Custom = 3 };
enum class QuotaAction : int { NotifyOnly = 0, Throttle = 1, BlockNonWhitelist = 2, BlockSystem = 3 };
enum class HistoryPeriod : int { Daily = 0, Weekly = 1, Monthly = 2 };
enum class TaskbarDataSource : int { Session = 0, Today = 1, Watchlist = 2 };
enum class PingHealth : int { Disabled = 0, Online = 1, HighLatency = 2, Offline = 3 };
enum class LimitState : int { None = 0, Active = 1, Reached = 2 };
enum class HotkeyMode : int { None = 0, CtrlShiftR = 1, CtrlAltR = 2 };
enum class ConfirmTarget : int { None = 0, Session, Today, Month, Watchlist, AllStats };

struct AppRule {
    bool pinned = false;
    bool blocked = false;
    uint64_t dlLimitKbps = 0;
    uint64_t ulLimitKbps = 0;
    bool throttledNow = false;
    std::string exePath;
};

struct PingTargetResult {
    std::string host;
    PingHealth health = PingHealth::Disabled;
    int latencyMs = -1;
    bool isPrimary = false;
};

struct PingStatus {
    PingHealth health = PingHealth::Disabled;
    int latencyMs = -1;
    std::string primaryHost;
    std::string lastError;
    std::vector<PingTargetResult> targets;
};

struct AppConfig {
    Lang lang = Lang::EN;
    bool autoStart = true;
    bool portableMode = false;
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
    bool appSortAsc = false;
    int  widgetX = -1;
    int  widgetY = -1;
    int  widgetOpacity = 240;

    bool limitEnabled = false;
    QuotaPeriod quotaPeriod = QuotaPeriod::Daily;
    QuotaAction quotaAction = QuotaAction::NotifyOnly;
    QuotaPeriod quotaResetSchedule = QuotaPeriod::Daily;
    uint64_t limitBytes = 5ULL * 1024ULL * 1024ULL * 1024ULL;
    bool limitUnitGb = true;
    bool cutoffActive = false;
    std::string lastQuotaResetKey;

    HotkeyMode resetHotkey = HotkeyMode::CtrlShiftR;

    bool pingEnabled = true;
    std::vector<std::string> pingTargets = {"8.8.8.8", "1.1.1.1"};
    int primaryPingIdx = 0;
    int pingIntervalSec = 2;

    bool tbShowPing = true;
    bool tbPingSlider = true;
    bool tbShowDl   = true;
    bool tbShowUl   = true;
    bool tbShowData = true;
    TaskbarDataSource tbDataSource = TaskbarDataSource::Session;
};

struct ProcessUsage {
    uint32_t pid = 0;
    std::string exeKey;
    std::string displayName;
    std::string subtitle;
    std::string exePath;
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
    std::string date;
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

    std::string installDate;
    std::string adapterName;
    std::string localIp;
    std::string publicIp;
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

inline std::string ToLowerAscii(std::string s) {
    for (char& ch : s) if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return s;
}

inline std::string FormatBytes(uint64_t bytes) {
    char buf[64];
    const double d = static_cast<double>(bytes);
    if (bytes < 1024ULL) std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    else if (bytes < 1024ULL * 1024ULL) std::snprintf(buf, sizeof(buf), "%.1f KB", d / 1024.0);
    else if (bytes < 1024ULL * 1024ULL * 1024ULL) std::snprintf(buf, sizeof(buf), "%.2f MB", d / (1024.0 * 1024.0));
    else if (bytes < 1024ULL * 1024ULL * 1024ULL * 1024ULL) std::snprintf(buf, sizeof(buf), "%.2f GB", d / (1024.0 * 1024.0 * 1024.0));
    else std::snprintf(buf, sizeof(buf), "%.2f TB", d / (1024.0 * 1024.0 * 1024.0 * 1024.0));
    return buf;
}

inline std::string FormatSpeed(uint64_t bytesPerSec, bool bitsMode) {
    char buf[64];
    if (bitsMode) {
        double bps = static_cast<double>(bytesPerSec) * 8.0;
        if (bps < 1000.0) std::snprintf(buf, sizeof(buf), "%.0f bps", bps);
        else if (bps < 1000000.0) std::snprintf(buf, sizeof(buf), "%.1f Kbps", bps / 1000.0);
        else if (bps < 1000000000.0) std::snprintf(buf, sizeof(buf), "%.2f Mbps", bps / 1000000.0);
        else std::snprintf(buf, sizeof(buf), "%.2f Gbps", bps / 1000000000.0);
    } else {
        double b = static_cast<double>(bytesPerSec);
        if (bytesPerSec < 1024ULL) std::snprintf(buf, sizeof(buf), "%llu B/s", static_cast<unsigned long long>(bytesPerSec));
        else if (bytesPerSec < 1024ULL * 1024ULL) std::snprintf(buf, sizeof(buf), "%.1f KB/s", b / 1024.0);
        else if (bytesPerSec < 1024ULL * 1024ULL * 1024ULL) std::snprintf(buf, sizeof(buf), "%.2f MB/s", b / (1024.0 * 1024.0));
        else std::snprintf(buf, sizeof(buf), "%.2f GB/s", b / (1024.0 * 1024.0 * 1024.0));
    }
    return buf;
}

inline std::string TodayDateString() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    return buf;
}

inline std::string CurrentMonthPrefix() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-", tm.tm_year + 1900, tm.tm_mon + 1);
    return buf;
}

inline std::string CurrentWeekKey() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char buf[16];
    std::strftime(buf, sizeof(buf), "W%Y%V", &tm);
    return buf;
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

struct Strings {
    const char* statusMonitoring;
    const char* statusPaused;
    const char* statusCutoff;
    const char* statusHotspot;
    const char* download;
    const char* upload;
    const char* session;
    const char* today;
    const char* thisMonth;
    const char* sinceInstall;
    const char* navDashboard;
    const char* navWatchlist;
    const char* navLimits;
    const char* navHistory;
    const char* navSettings;
    const char* navUpdates;
    const char* navAbout;
    const char* hideIp;
    const char* hotspotMode;
    const char* hotspotDesc;
    const char* filterAll;
    const char* filterAppsWu;
    const char* filterApps;
    const char* filterServices;
    const char* adminBannerTitle;
    const char* adminBannerBtn;
    const char* noAppsYet;
    const char* noWatchlistYet;
    const char* activeConnLabel;
    const char* blockedBadge;
    const char* limitedBadge;
    const char* throttledBadge;
    const char* watchlistTitle;
    const char* resetWatchlist;
    const char* widgetAll;
    const char* widgetWatch;
    const char* widgetPings;
    const char* sortOrderLbl;
    const char* sortHighLow;
    const char* sortLowHigh;
    const char* ipModeLbl;
    const char* ipLocal;
    const char* ipPublic;
    const char* quotaTitle;
    const char* quotaOff;
    const char* quotaPeriodLbl;
    const char* quotaActionLbl;
    const char* quotaSchedLbl;
    const char* quotaEnable;
    const char* quotaAmountLbl;
    const char* apply;
    const char* clear;
    const char* restoreInternet;
    const char* quotaReachedTitle;
    const char* quotaReachedBody;
    const char* periodDaily;
    const char* periodWeekly;
    const char* periodMonthly;
    const char* periodCustom;
    const char* actNotify;
    const char* actThrottle;
    const char* actBlockNonWl;
    const char* actBlockAll;
    const char* schedManual;
    const char* activeRulesTitle;
    const char* noActiveRules;
    const char* addAppRuleBtn;
    const char* histDaily;
    const char* histWeekly;
    const char* histMonthly;
    const char* exportCsv;
    const char* exportJson;
    const char* exportDoneTitle;
    const char* exportDoneBody;
    const char* resetAllStats;
    const char* openDataFolder;
    const char* openFolder;
    const char* setAutostart;
    const char* setPortable;
    const char* setWidget;
    const char* setWidgetMode;
    const char* setTopMost;
    const char* setUnitBits;
    const char* setLang;
    const char* setHotkey;
    const char* setAdminTask;
    const char* catGeneral;
    const char* catPrivacy;
    const char* catPing;
    const char* catTaskbarWidget;
    const char* catDataMaint;
    const char* secGeneral;
    const char* secPing;
    const char* pingEnable;
    const char* pingTargetLbl;
    const char* pingAddBtn;
    const char* pingNoTargets;
    const char* pingIntervalLbl;
    const char* pingOnline;
    const char* pingHigh;
    const char* pingOffline;
    const char* pingDisabled;
    const char* secTaskbar;
    const char* tbEnable;
    const char* tbPing;
    const char* tbPingSlider;
    const char* tbDl;
    const char* tbUl;
    const char* tbData;
    const char* tbSourceLbl;
    const char* confirmTitle;
    const char* confirmMsgSession;
    const char* confirmMsgToday;
    const char* confirmMsgMonth;
    const char* confirmMsgWatchlist;
    const char* confirmMsgAll;
    const char* confirmYes;
    const char* confirmCancel;
    const char* speedCapTitle;
    const char* speedCapDlLbl;
    const char* speedCapUlLbl;
    const char* speedCapHint;
    const char* aboutDesc;
    const char* aboutDev;
    const char* aboutVer;
    const char* aboutGithub;
    const char* aboutTelegram;
    const char* updTitle;
    const char* updCurrent;
    const char* updLatest;
    const char* updChecking;
    const char* updUpToDate;
    const char* updAvailable;
    const char* updDownloading;
    const char* updReady;
    const char* updError;
    const char* updCheckBtn;
    const char* updInstallBtn;
    const char* updBanner;
    const char* updDataKeepNote;
    const char* trayOpen;
    const char* trayWidget;
    const char* trayTaskbar;
    const char* trayRestoreNet;
    const char* trayPause;
    const char* trayResume;
    const char* trayExit;
    const char* disconnected;
};

inline const Strings& GetStrings(Lang lang) {
    static const Strings fa = {
        "در حال پایش", "متوقف شده", "اینترنت قطع شد", "حالت هات‌اسپات",
        "دانلود", "آپلود", "این نشست", "امروز", "این ماه", "از زمان نصب",
        "داشبورد (برنامه‌ها)", "لیست منتخب (Watchlist)", "محدودیت و سهمیه مصرف",
        "تاریخچه و خروجی", "تنظیمات", "بروزرسانی", "درباره / ارتباط",
        "مخفی‌سازی IP", "حالت هات‌اسپات / اینترنت محدود",
        "مسدودسازی سرویس‌های پس‌زمینه ویندوز (آپدیت، DoSvc، BITS) بدون دست زدن به برنامه‌های منتخب",
        "همه", "برنامه+آپدیت", "برنامه‌ها", "سرویس‌ها",
        "برای سرعت دقیق، محدودسازی سرعت و بلاک برنامه‌ها، دسترسی ادمین بدهید", "فعال‌سازی",
        "در حال شناسایی مصرف برنامه‌ها و سرویس‌ها...",
        "هنوز برنامه‌ای ستاره‌دار نشده است. از داشبورد آیکون ★ را بزنید.",
        "اتصال فعال", "مسدود", "محدودشده", "در حال کنترل سرعت",
        "پایش اختصاصی برنامه‌های منتخب", "ریست منتخب‌ها",
        "همه", "منتخب", "پینگ",
        "ترتیب لیست برنامه‌ها", "پرمصرف ↓", "کم‌مصرف ↑",
        "نوع IP نمایشی در هدر", "IP داخلی", "IP پابلیک",
        "سهمیه مصرف اینترنت (Quota)", "غیرفعال", "دوره:", "اقدام در سقف:", "ریست خودکار:",
        "فعال‌سازی سهمیه مصرف", "سقف حجم (تایپ کنید):", "اعمال", "حذف محدودیت", "وصل مجدد اینترنت",
        "هشدار سهمیه NetView", "سقف سهمیه مصرف اینترنت تکمیل شد.",
        "روزانه", "هفتگی", "ماهانه", "دلخواه",
        "فقط اعلان", "کاهش سرعت", "بلاک غیرمنتخب‌ها", "قطع کل سیستم", "دستی",
        "قوانین فعال برنامه‌ها", "هیچ قانون سرعت یا مسدودسازی فعالی وجود ندارد.", "+ افزودن برنامه (.exe)",
        "روزانه", "هفتگی", "ماهانه", "خروجی CSV", "خروجی JSON",
        "خروجی ذخیره شد", "گزارش مصرف اینترنت با موفقیت ذخیره شد.",
        "ریست کل آمار به صفر", "باز کردن پوشه دیتا", "باز کردن پوشه",
        "اجرای خودکار با ویندوز", "حالت پرتابل (ذخیره دیتا کنار فایل اجرایی)",
        "ویجت شناور دسکتاپ", "حالت ویجت شناور", "ویجت همیشه در بالا",
        "نمایش سرعت به مگابیت (Mbps)", "زبان برنامه", "کلید میانبر ریست نشست", "دسترسی کامل ادمین در استارت‌آپ",
        "عمومی، زبان و اجرا", "حریم خصوصی، IP و مرتب‌سازی", "وضعیت اتصال و پینگ چندآدرسی",
        "نمایشگر کنار ساعت و ویجت شناور", "دیتا، کلید میانبر و نگهداری",
        "تنظیمات عمومی", "وضعیت اتصال و پینگ",
        "فعال‌سازی پایش پینگ (اختیاری)", "افزودن IP یا دامنه:", "+ افزودن", "هیچ آدرسی اضافه نشده است.", "بازه پینگ:",
        "آنلاین", "تاخیر بالا", "آفلاین / تایم‌اوت", "غیرفعال",
        "نمایشگر کنار ساعت (Taskbar)", "فعال‌سازی نمایشگر کنار ساعت",
        "پینگ (ms)", "اسلایدر پینگ (#1..#N)", "سرعت دانلود", "سرعت آپلود", "حجم مصرفی", "منبع حجم:",
        "تایید ریست شمارنده",
        "آیا مطمئن هستید که می‌خواهید شمارنده «این نشست» به صفر ریست شود؟",
        "آیا مطمئن هستید که می‌خواهید شمارنده «امروز» به صفر ریست شود؟",
        "آیا مطمئن هستید که می‌خواهید شمارنده «این ماه» به صفر ریست شود؟",
        "آیا مطمئن هستید که می‌خواهید آمار برنامه‌های منتخب (Watchlist) به صفر ریست شود؟",
        "آیا مطمئن هستید که می‌خواهید کل تاریخچه و آمارها به صفر ریست شود؟",
        "بله، ریست کن", "انصراف",
        "محدودسازی سرعت برنامه", "سقف دانلود (KB/s - صفر = آزاد):", "سقف آپلود (KB/s - صفر = آزاد):",
        "نکته: برای اعمال محدودیت سرعت یا بلاک فوری، دسترسی ادمین لازم است.",
        "NetView یک نرم‌افزار سبک و بومی برای ویندوز جهت پایش لحظه‌ای سرعت اینترنت، شناسایی برنامه‌ها و سرویس‌های پرمصرف، مدیریت لیست منتخب (Watchlist)، اعمال محدودیت سرعت یا مسدودسازی فوری برنامه‌ها، سهمیه‌بندی مصرف، پایش وضعیت پینگ و نمایشگر سفارشی کنار ساعت است.",
        "توسعه‌دهنده:", "نسخه:", "گیت‌هاب (GitHub)", "کانال تلگرام",
        "بروزرسانی نرم‌افزار NetView", "نسخه فعلی نصب‌شده:", "آخرین نسخه در گیت‌هاب:",
        "در حال بررسی نسخه جدید از گیت‌هاب...", "شما از آخرین نسخه استفاده می‌کنید.",
        "نسخه جدید آماده دانلود و نصب است!", "در حال دانلود نسخه جدید:",
        "دانلود کامل شد؛ در حال جایگزینی و اجرای نسخه جدید...", "خطا در برقراری ارتباط با گیت‌هاب. اتصال اینترنت را بررسی کنید.",
        "بررسی بروزرسانی", "دانلود و بروزرسانی", "نسخه جدید منتشر شد! برای بروزرسانی کلیک کنید",
        "تمام تنظیمات و آمار مصرفی قبلی شما در نسخه جدید حفظ و منتقل می‌شود.",
        "باز کردن NetView", "نمایش / مخفی ویجت دسکتاپ", "نمایش / مخفی نمایشگر کنار ساعت",
        "وصل مجدد اینترنت", "توقف پایش", "ادامه پایش", "خروج", "بدون اتصال شبکه"
    };
    static const Strings en = {
        "MONITORING", "PAUSED", "INTERNET CUTOFF", "HOTSPOT MODE",
        "DOWNLOAD", "UPLOAD", "SESSION", "TODAY", "THIS MONTH", "SINCE INSTALL",
        "Dashboard", "Watchlist", "Limits & Quotas", "History & Export", "Settings", "Updates", "About",
        "Hide IP", "Metered / Hotspot Mode",
        "Automatically blocks heavy Windows background services (Update, DoSvc, BITS) while keeping Watchlist apps untouched",
        "All", "Apps+Update", "Apps", "Services",
        "Grant Admin access for exact per-app speeds, throttling & blocking", "Enable",
        "Detecting active apps & Windows services...",
        "No pinned apps yet. Click ★ on any app in Dashboard to monitor it here.",
        "Active conns", "BLOCKED", "CAPPED", "THROTTLED",
        "Selected Apps Monitor (Watchlist)", "Reset Watchlist",
        "All", "Watch", "Ping",
        "App List Sort Order", "High → Low ↓", "Low → High ↑",
        "Header IP Display", "Local IP", "Public IP",
        "Data Usage Quota", "Disabled", "Period:", "On Limit:", "Auto Reset:",
        "Enable Data Quota", "Quota Cap (click & type):", "Apply", "Clear Cap", "Restore Internet",
        "NetView Quota Reached", "Your configured data usage quota has been reached.",
        "Daily", "Weekly", "Monthly", "Custom",
        "Notify Only", "Throttle", "Block Non-Watchlist", "Block System", "Manual",
        "Active Per-App Rules", "No active speed limits or block rules.", "+ Add App (.exe)",
        "Daily", "Weekly", "Monthly", "Export CSV", "Export JSON",
        "Export Complete", "Usage report exported successfully.",
        "Reset All Stats to 0", "Open Data Folder", "Open Folder",
        "Start with Windows", "Portable Mode (store data beside .exe)",
        "Floating Desktop Widget", "Floating Widget Mode", "Widget Always on Top",
        "Speed in Mbps", "Interface Language", "Quick Session Reset Hotkey", "UAC-Free Admin Startup",
        "General, Language & Startup", "Privacy, IP Display & Sorting", "Connection & Multi-IP Ping",
        "Taskbar Readout & Floating Widget", "Data, Hotkey & Maintenance",
        "General Settings", "Connection & Ping",
        "Enable Ping Monitor (Optional)", "Add IP or Domain:", "+ Add", "No ping targets configured.", "Ping Interval:",
        "Online", "High Latency", "Offline / Timeout", "Disabled",
        "Taskbar Readout (Next to Clock)", "Show Taskbar Readout",
        "Ping (ms)", "Ping Slider (#1..#N)", "Download speed", "Upload speed", "Data used", "Data Source:",
        "Confirm Reset",
        "Reset the SESSION counter back to zero?",
        "Reset the TODAY counter back to zero?",
        "Reset THIS MONTH counter back to zero?",
        "Reset WATCHLIST usage counters back to zero?",
        "Reset ALL recorded history and counters back to zero?",
        "Yes, Reset", "Cancel",
        "Per-App Speed Limit", "Download Cap (KB/s, 0 = unlimited):", "Upload Cap (KB/s, 0 = unlimited):",
        "Note: Admin privileges are required for active throttling and blocking.",
        "NetView is a lightweight native Windows network monitor for tracking real-time bandwidth, identifying heavy apps and services, managing a Watchlist, enforcing per-app speed caps or firewall blocks, tracking data quotas, monitoring Ping health, and customizing a taskbar readout.",
        "Developer:", "Version:", "GitHub", "Telegram Channel",
        "NetView Software Updates", "Current Version:", "Latest on GitHub:",
        "Checking GitHub Releases for updates...", "You are running the latest version.",
        "A new version is available for download!", "Downloading update:",
        "Download complete; applying update and restarting...", "Could not reach GitHub Releases. Check your connection.",
        "Check for Updates", "Download & Update", "New version available! Click to update",
        "All your previous usage history and settings are preserved automatically.",
        "Open NetView", "Toggle Desktop Widget", "Toggle Taskbar Readout",
        "Restore Internet", "Pause Monitoring", "Resume Monitoring", "Exit NetView", "No active adapter"
    };
    static const Strings ar = {
        "قيد المراقبة", "متوقف مؤقتاً", "تم قطع الإنترنت", "وضع نقطة الاتصال",
        "تنزيل", "رفع", "الجلسة", "اليوم", "هذا الشهر", "منذ التثبيت",
        "لوحة التحكم", "قائمة المراقبة", "الحدود والحصص", "السجل والتصدير", "الإعدادات", "التحديثات", "حول البرنامج",
        "إخفاء عنوان IP", "وضع نقطة الاتصال / بيانات محدودة",
        "حظر خدمات ويندوز الخلفية (التحديثات، DoSvc، BITS) مع إبقاء التطبيقات المفضلة دون تغيير",
        "الكل", "تطبيقات+تحديث", "التطبيقات", "الخدمات",
        "امنح صلاحية المسؤول لعرض السرعة الدقيقة والتحكم بالسرعة والحظر", "تفعيل",
        "جارٍ اكتشاف التطبيقات والخدمات النشطة...",
        "لا توجد تطبيقات مثبتة بعد. اضغط ★ على أي تطبيق في لوحة التحكم لمراقبته هنا.",
        "اتصالات نشطة", "محظور", "مقيد", "يتم تحديد السرعة",
        "مراقبة التطبيقات المختارة", "تصفير القائمة",
        "الكل", "المراقبة", "Ping",
        "ترتيب قائمة التطبيقات", "الأعلى ↓", "الأقل ↑",
        "عرض IP في الشريط العلوي", "IP محلي", "IP عام",
        "حصة استهلاك البيانات", "معطل", "الفترة:", "عند الوصول للحد:", "إعادة تعيين تلقائي:",
        "تفعيل حصة البيانات", "الحد الأقصى (اكتب القيمة):", "تطبيق", "مسح الحد", "إعادة الإنترنت",
        "تنبيه حصة NetView", "تم استهلاك كامل حصة الإنترنت المحددة.",
        "يومي", "أسبوعي", "شهري", "مخصص",
        "إشعار فقط", "تخفيض السرعة", "حظر غير المفضلة", "قطع النظام بالكامل", "يدوي",
        "القواعد النشطة للتطبيقات", "لا توجد قواعد سرعة أو حظر نشطة.", "+ إضافة تطبيق (.exe)",
        "يومي", "أسبوعي", "شهري", "تصدير CSV", "تصدير JSON",
        "اكتمل التصدير", "تم حفظ تقرير استخدام البيانات بنجاح.",
        "تصفير كل الإحصائيات", "فتح مجلد البيانات", "فتح المجلد",
        "التشغيل التلقائي مع ويندوز", "الوضع المحمول (حفظ البيانات بجانب البرنامج)",
        "الويدجت العائم لسطح المكتب", "وضع الويدجت العائم", "إبقاء الويدجت في المقدمة",
        "عرض السرعة بـ Mbps", "لغة الواجهة", "اختصار تصفير الجلسة", "تشغيل بصلاحية المسؤول عند البدء",
        "عام، اللغة والتشغيل", "الخصوصية، IP والترتيب", "حالة الاتصال و Ping متعدد",
        "شريط الساعة والويدجت العائم", "البيانات، الاختصار والصيانة",
        "الإعدادات العامة", "الاتصال و Ping",
        "تفعيل مراقبة Ping (اختياري)", "إضافة IP أو نطاق:", "+ إضافة", "لم تتم إضافة عناوين بعد.", "فترة Ping:",
        "متصل", "تأخير مرتفع", "غير متصل / مهلة", "معطل",
        "مؤشر شريط المهام (بجانب الساعة)", "إظهار مؤشر شريط المهام",
        "Ping (ms)", "سلايدر Ping (#1..#N)", "سرعة التنزيل", "سرعة الرفع", "البيانات المستهلكة", "مصدر البيانات:",
        "تأكيد التصفير",
        "هل أنت متأكد من تصفير عداد الجلسة؟",
        "هل أنت متأكد من تصفير عداد اليوم؟",
        "هل أنت متأكد من تصفير عداد هذا الشهر؟",
        "هل أنت متأكد من تصفير إحصائيات قائمة المراقبة؟",
        "هل أنت متأكد من تصفير جميع السجلات والإحصائيات؟",
        "نعم، تصفير", "إلغاء",
        "تحديد سرعة التطبيق", "حد التنزيل (KB/s، 0 = غير محدود):", "حد الرفع (KB/s، 0 = غير محدود):",
        "ملاحظة: يلزم تشغيل البرنامج كمسؤول لتقييد السرعة أو الحظر الفوري.",
        "NetView أداة خفيفة ومخصصة لويندوز لمراقبة سرعة الإنترنت لحظياً، تحديد التطبيقات والخدمات المستهلكة للبيانات، إدارة قائمة المراقبة، تقييد السرعة أو حظر التطبيقات، تتبع حصص البيانات، فحص Ping وعرض القراءات بجانب الساعة.",
        "المطور:", "الإصدار:", "GitHub", "قناة تيليجرام",
        "تحديثات NetView", "الإصدار الحالي:", "أحدث إصدار على GitHub:",
        "جارٍ التحقق من وجود تحديثات...", "أنت تستخدم أحدث إصدار.",
        "يتوفر إصدار جديد للتنزيل!", "جارٍ تنزيل التحديث:",
        "اكتمل التنزيل؛ جارٍ التثبيت وإعادة التشغيل...", "تعذر الاتصال بـ GitHub. تحقق من الاتصال.",
        "التحقق من التحديثات", "تنزيل وتحديث", "يتوفر إصدار جديد! اضغط للتحديث",
        "يتم حفظ ونقل جميع السجلات والإعدادات السابقة تلقائياً.",
        "فتح NetView", "إظهار / إخفاء الويدجت", "إظهار / إخفاء مؤشر الساعة",
        "إعادة الإنترنت", "إيقاف المراقبة", "استئناف المراقبة", "خروج", "لا يوجد اتصال شبكة"
    };
    static const Strings ru = {
        "МОНИТОРИНГ", "ПАУЗА", "ИНТЕРНЕТ ОТКЛЮЧЕН", "РЕЖИМ ТОЧКИ ДОСТУПА",
        "ЗАГРУЗКА", "ОТДАЧА", "СЕССИЯ", "СЕГОДНЯ", "ЭТОТ МЕСЯЦ", "С УСТАНОВКИ",
        "Главная", "Избранное", "Лимиты и квоты", "История и экспорт", "Настройки", "Обновления", "О программе",
        "Скрыть IP", "Режим модема / Хот-спот",
        "Блокирует фоновые службы Windows (Update, DoSvc, BITS), не затрагивая избранные приложения",
        "Все", "Прог+Обн", "Программы", "Службы",
        "Предоставьте права администратора для точной скорости, лимитов и блокировки", "Включить",
        "Определение активных программ и служб...",
        "Нет закрепленных программ. Нажмите ★ на главной для отслеживания.",
        "Соединений", "БЛОК", "ЛИМИТ", "ОГРАНИЧЕН",
        "Мониторинг избранных программ", "Сброс избранного",
        "Все", "Избр.", "Пинг",
        "Сортировка списка программ", "Больше ↓", "Меньше ↑",
        "Отображение IP в шапке", "Локальный IP", "Публичный IP",
        "Квота трафика", "Откл.", "Период:", "Действие:", "Автосброс:",
        "Включить квоту трафика", "Лимит (введите число):", "Применить", "Сбросить", "Вернуть сеть",
        "Лимит NetView достигнут", "Настроенная квота интернет-трафика исчерпана.",
        "День", "Неделя", "Месяц", "Свой",
        "Уведомление", "Ограничить", "Блок. прочих", "Блок. систему", "Вручную",
        "Активные правила программ", "Нет активных ограничений скорости или блокировок.", "+ Добавить (.exe)",
        "День", "Неделя", "Месяц", "Экспорт CSV", "Экспорт JSON",
        "Экспорт завершен", "Отчет о трафике успешно сохранен.",
        "Сбросить всю статистику", "Открыть папку данных", "Открыть",
        "Запуск вместе с Windows", "Портативный режим (данные рядом с .exe)",
        "Плавающий виджет рабочего стола", "Режим плавающего виджета", "Виджет поверх всех окон",
        "Скорость в Мбит/с (Mbps)", "Язык интерфейса", "Горячая клавиша сброса", "Автозапуск с правами админа",
        "Общие, язык и автозапуск", "Приватность, IP и сортировка", "Подключение и мульти-пинг",
        "Панель у часов и виджет", "Данные, клавиши и сброс",
        "Общие настройки", "Подключение и Ping",
        "Включить мониторинг Ping (опционально)", "Добавить IP или домен:", "+ Добавить", "Нет добавленных адресов.", "Интервал:",
        "Онлайн", "Высокий пинг", "Офлайн / Таймаут", "Откл.",
        "Индикатор у часов (Панель задач)", "Показывать на панели задач",
        "Пинг (мс)", "Слайдер Ping (#1..#N)", "Скорость загрузки", "Скорость отдачи", "Трафик", "Источник:",
        "Подтвердите сброс",
        "Сбросить счетчик СЕССИИ на ноль?",
        "Сбросить счетчик за СЕГОДНЯ на ноль?",
        "Сбросить счетчик за ЭТОТ МЕСЯЦ на ноль?",
        "Сбросить статистику ИЗБРАННОГО на ноль?",
        "Сбросить ВСЮ историю и счетчики на ноль?",
        "Да, сбросить", "Отмена",
        "Лимит скорости программы", "Лимит загрузки (KB/s, 0 = без лимита):", "Лимит отдачи (KB/s, 0 = без лимита):",
        "Примечание: для ограничения скорости и блокировки нужны права администратора.",
        "NetView — легкий нативный монитор сети для Windows: отслеживание скорости в реальном времени, учет трафика по программам и службам, избранное, лимиты скорости и блокировка, квоты, пинг-монитор и виджет у часов.",
        "Разработчик:", "Версия:", "GitHub", "Telegram-канал",
        "Обновления NetView", "Текущая версия:", "Последняя на GitHub:",
        "Проверка обновлений на GitHub...", "У вас установлена последняя версия.",
        "Доступна новая версия для скачивания!", "Скачивание обновления:",
        "Скачивание завершено; установка и перезапуск...", "Не удалось подключиться к GitHub.",
        "Проверить обновления", "Скачать и обновить", "Доступна новая версия! Нажмите для обновления",
        "Все ваши предыдущие данные и настройки сохраняются автоматически.",
        "Открыть NetView", "Показать / скрыть виджет", "Показать / скрыть у часов",
        "Восстановить сеть", "Пауза мониторинга", "Возобновить мониторинг", "Выход", "Нет сети"
    };
    static const Strings zh = {
        "正在监控", "已暂停", "网络已切断", "热点省流模式",
        "下载", "上传", "本次会话", "今日", "本月", "安装以来",
        "仪表盘", "关注列表", "限速与配额", "历史与导出", "设置", "更新", "关于",
        "隐藏 IP", "按流量计费 / 热点模式",
        "自动拦截后台高耗流系统服务 (Windows Update, DoSvc, BITS)，保持关注应用不受影响",
        "全部", "应用+更新", "仅应用", "系统服务",
        "授予管理员权限以启用精确流量统计、限速与拦截功能", "立即启用",
        "正在识别活跃程序与系统服务...",
        "暂无关注应用。请在仪表盘点击任意程序旁的 ★ 添加到此处。",
        "活跃连接", "已拦截", "已限速", "限速中",
        "已选应用监控 (关注列表)", "重置关注统计",
        "全部", "关注", "延迟",
        "应用列表排序", "从高到低 ↓", "从低到高 ↑",
        "顶部显示 IP 类型", "内网 IP", "公网 IP",
        "流量使用配额", "已关闭", "周期:", "达限动作:", "自动重置:",
        "启用流量配额", "配额上限 (点击输入):", "应用", "清除上限", "恢复联网",
        "NetView 配额提醒", "您设置的网络流量配额已用尽。",
        "每日", "每周", "每月", "自定义",
        "仅通知", "限制网速", "拦截非关注应用", "断开系统网络", "手动",
        "已启用的应用规则", "当前没有活跃的限速或拦截规则。", "+ 添加程序 (.exe)",
        "每日", "每周", "每月", "导出 CSV", "导出 JSON",
        "导出成功", "流量使用报告已成功保存。",
        "重置所有统计为 0", "打开数据目录", "打开目录",
        "随 Windows 开机自启", "便携模式 (数据保存在程序旁)",
        "桌面悬浮小组件", "悬浮窗显示模式", "悬浮窗始终置顶",
        "速度单位使用 Mbps", "界面语言", "快速重置会话快捷键", "开机无感管理员权限启动",
        "常规、语言与启动", "隐私、IP 显示与排序", "连接状态与多 IP Ping",
        "任务栏与桌面悬浮窗", "数据、快捷键与维护",
        "常规设置", "连接与 Ping 监控",
        "启用 Ping 监控 (可选)", "添加 IP 或域名:", "+ 添加", "尚未添加任何地址。", "检测间隔:",
        "在线", "高延迟", "离线 / 超时", "已禁用",
        "任务栏监控条 (时钟旁)", "显示任务栏监控条",
        "Ping (ms)", "Ping 轮播 (#1..#N)", "下载速度", "上传速度", "已用流量", "统计来源:",
        "确认重置",
        "确定要将「本次会话」计数器清零吗？",
        "确定要将「今日」流量计数器清零吗？",
        "确定要将「本月」流量计数器清零吗？",
        "确定要将「关注列表」流量统计清零吗？",
        "确定要清除所有历史记录和统计数据吗？",
        "确认重置", "取消",
        "应用速度限制", "下载上限 (KB/s，0 = 不限):", "上传上限 (KB/s，0 = 不限):",
        "提示: 限速与防火墙拦截需要管理员权限。",
        "NetView 是一款轻量级 Windows 原生网络监控工具，可实时监测网速、识别高耗流程序与系统服务、管理关注列表、设置单应用限速或断网拦截、配置流量配额、监控多节点 Ping 并自定义任务栏显示。",
        "开发者:", "版本:", "GitHub", "Telegram 频道",
        "NetView 软件更新", "当前版本:", "GitHub 最新版:",
        "正在检查 GitHub 更新...", "当前已是最新版本。",
        "发现新版本可供下载！", "正在下载更新:",
        "下载完成，正在替换并重启...", "无法连接 GitHub，请检查网络。",
        "检查更新", "下载并更新", "发现新版本！点击立即更新",
        "升级时将自动保留并迁移您之前的全部统计数据与设置。",
        "打开 NetView", "显示 / 隐藏桌面悬浮窗", "显示 / 隐藏任务栏监控条",
        "恢复联网", "暂停监控", "恢复监控", "退出 NetView", "无网络连接"
    };
    static const Strings hi = {
        "निगरानी जारी", "रुका हुआ", "इंटरनेट बंद", "हॉटस्पॉट मोड",
        "डाउनलोड", "अपलोड", "सत्र", "आज", "इस माह", "इंस्टॉल से",
        "डैशबोर्ड", "वॉचलिस्ट", "सीमाएं व कोटा", "इतिहास व एक्सपोर्ट", "सेटिंग्स", "अपडेट", "परिचय",
        "IP छिपाएं", "मीटर्ड / हॉटस्पॉट मोड",
        "Windows की भारी बैकग्राउंड सेवाओं (Update, DoSvc, BITS) को ब्लॉक करें, पसंदीदा ऐप्स को छोड़कर",
        "सभी", "ऐप्स+अपडेट", "ऐप्स", "सेवाएं",
        "सटीक स्पीड, लिमिट और ऐप ब्लॉक के लिए एडमिन अनुमति दें", "सक्रिय करें",
        "सक्रिय ऐप्स और सेवाएं पहचानी जा रही हैं...",
        "अभी कोई ऐप पिन नहीं है। डैशबोर्ड में किसी ऐप पर ★ दबाएं।",
        "सक्रिय कनेक्शन", "ब्लॉक", "सीमित", "धीमा किया गया",
        "चयनित ऐप्स मॉनिटर (Watchlist)", "वॉचलिस्ट रीसेट",
        "सभी", "पसंदीदा", "पिंग",
        "ऐप सूची क्रम", "ज़्यादा → कम ↓", "कम → ज़्यादा ↑",
        "हेडर IP प्रदर्शन", "लोकल IP", "पब्लिक IP",
        "डेटा उपयोग कोटा", "बंद", "अवधि:", "सीमा पर:", "ऑटो रीसेट:",
        "डेटा कोटा सक्षम करें", "कोटा सीमा (टाइप करें):", "लागू करें", "हटाएं", "इंटरनेट बहाल करें",
        "NetView कोटा पूर्ण", "आपका निर्धारित इंटरनेट डेटा कोटा पूरा हो गया है।",
        "दैनिक", "साप्ताहिक", "मासिक", "कस्टम",
        "केवल सूचना", "गति सीमित करें", "गैर-वॉचलिस्ट ब्लॉक", "पूरा सिस्टम बंद", "मैनुअल",
        "सक्रिय ऐप नियम", "कोई सक्रिय स्पीड लिमिट या ब्लॉक नियम नहीं है।", "+ ऐप जोड़ें (.exe)",
        "दैनिक", "साप्ताहिक", "मासिक", "CSV एक्सपोर्ट", "JSON एक्सपोर्ट",
        "एक्सपोर्ट पूर्ण", "डेटा उपयोग रिपोर्ट सफलतापूर्वक सहेजी गई।",
        "सभी आँकड़े शून्य करें", "डेटा फ़ोल्डर खोलें", "खोलें",
        "Windows के साथ ऑटो-स्टार्ट", "पोर्टेबल मोड (.exe के पास डेटा)",
        "फ़्लोटिंग डेस्कटॉप विजेट", "फ़्लोटिंग विजेट मोड", "विजेट हमेशा ऊपर",
        "स्पीड Mbps में दिखाएं", "इंटरफ़ेस भाषा", "त्वरित सत्र रीसेट हॉटकी", "UAC-मुक्त एडमिन स्टार्टअप",
        "सामान्य, भाषा और स्टार्टअप", "गोपनीयता, IP और क्रम", "कनेक्शन और मल्टी-IP पिंग",
        "टास्कबार रीडआउट व विजेट", "डेटा, हॉटकी व रखरखाव",
        "सामान्य सेटिंग्स", "कनेक्शन व पिंग",
        "पिंग मॉनिटर सक्षम करें (वैकल्पिक)", "IP या डोमेन जोड़ें:", "+ जोड़ें", "कोई पिंग लक्ष्य नहीं जोड़ा गया।", "पिंग अंतराल:",
        "ऑनलाइन", "उच्च विलंबता", "ऑफ़लाइन / टाइमआउट", "बंद",
        "टास्कबार रीडआउट (घड़ी के पास)", "टास्कबार रीडआउट दिखाएं",
        "पिंग (ms)", "पिंग स्लाइडर (#1..#N)", "डाउनलोड गति", "अपलोड गति", "उपयोग डेटा", "डेटा स्रोत:",
        "रीसेट की पुष्टि करें",
        "क्या आप वाकई इस सत्र का काउंटर शून्य करना चाहते हैं?",
        "क्या आप वाकई आज का काउंटर शून्य करना चाहते हैं?",
        "क्या आप वाकई इस महीने का काउंटर शून्य करना चाहते हैं?",
        "क्या आप वाकई वॉचलिस्ट के आँकड़े शून्य करना चाहते हैं?",
        "क्या आप वाकई सारा इतिहास और आँकड़े शून्य करना चाहते हैं?",
        "हाँ, रीसेट करें", "रद्द करें",
        "ऐप स्पीड लिमिट", "डाउनलोड सीमा (KB/s, 0 = असीमित):", "अपलोड सीमा (KB/s, 0 = असीमित):",
        "नोट: स्पीड लिमिट और ब्लॉक के लिए एडमिन अधिकार आवश्यक हैं।",
        "NetView एक हल्का और तेज़ Windows नेटवर्क मॉनिटर है जो रियल-टाइम इंटरनेट स्पीड, भारी ऐप्स व सेवाओं की पहचान, वॉचलिस्ट, ऐप स्पीड लिमिट व ब्लॉक, डेटा कोटा, मल्टी-IP पिंग और टास्कबार रीडआउट की सुविधा देता है।",
        "डेवलपर:", "संस्करण:", "GitHub", "टेलीग्राम चैनल",
        "NetView सॉफ़्टवेयर अपडेट", "वर्तमान संस्करण:", "GitHub पर नवीनतम:",
        "GitHub पर अपडेट जाँचे जा रहे हैं...", "आप नवीनतम संस्करण उपयोग कर रहे हैं।",
        "नया संस्करण डाउनलोड के लिए उपलब्ध है!", "अपडेट डाउनलोड हो रहा है:",
        "डाउनलोड पूर्ण; अपडेट लागू कर पुनः प्रारंभ हो रहा है...", "GitHub से कनेक्ट नहीं हो सका।",
        "अपडेट जाँचें", "डाउनलोड व अपडेट करें", "नया संस्करण उपलब्ध है! अपडेट करने के लिए क्लिक करें",
        "आपका सारा पिछला डेटा और सेटिंग्स स्वचालित रूप से सुरक्षित रहती हैं।",
        "NetView खोलें", "डेस्कटॉप विजेट दिखाएं / छिपाएं", "टास्कबार रीडआउट दिखाएं / छिपाएं",
        "इंटरनेट बहाल करें", "निगरानी रोकें", "निगरानी जारी रखें", "बाहर निकलें", "कोई नेटवर्क नहीं"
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

} // namespace nv::cross
