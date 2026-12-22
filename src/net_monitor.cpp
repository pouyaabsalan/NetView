#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <evntrace.h>
#include <evntcons.h>
#include <tdh.h>
#include <shlobj.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <winver.h>
#include <winhttp.h>

#include "net_monitor.h"
#include "firewall_mgr.h"

#include <fstream>
#include <sstream>
#include <cstring>

namespace nv {

static const GUID kKernelNetworkProviderGuid = {
    0x7dd42a49, 0x5329, 0x4832, { 0x8d, 0xfd, 0x43, 0xd9, 0x79, 0x15, 0x3a, 0x88 }
};
static const wchar_t* kEtwSessionName = L"NetViewKernelNetTrace";

NetworkMonitor* NetworkMonitor::s_instance = nullptr;

namespace {

struct EtwEventSchema {
    bool resolved = false;
    bool isSend = false;
    bool isRecv = false;
    bool fastOffsets = false;
    ULONG pidOffset = 0;
    ULONG sizeOffset = 0;
};

static std::unordered_map<uint32_t, EtwEventSchema> g_etwSchemas;

bool ContainsInsensitive(const wchar_t* hay, const wchar_t* needle) {
    if (!hay || !needle) return false;
    return ToLower(hay).find(ToLower(needle)) != std::wstring::npos;
}

uint32_t FixedInTypeSize(USHORT inType) {
    switch (inType) {
        case 3: case 4: case 13: return 1;
        case 5: case 6: return 2;
        case 7: case 8: case 20: case 11: return 4;
        case 9: case 10: case 21: case 12: case 17: return 8;
        case 15: return 16;
        default: return 0;
    }
}

EtwEventSchema ResolveEtwSchema(PEVENT_RECORD ev) {
    EtwEventSchema s;
    s.resolved = true;
    USHORT id = ev->EventHeader.EventDescriptor.Id;
    if (id == 10 || id == 26 || id == 42 || id == 58) s.isSend = true;
    else if (id == 11 || id == 27 || id == 43 || id == 59) s.isRecv = true;

    DWORD bufSize = 0;
    if (TdhGetEventInformation(ev, 0, nullptr, nullptr, &bufSize) == ERROR_INSUFFICIENT_BUFFER && bufSize > 0) {
        std::vector<BYTE> buf(bufSize);
        auto* info = reinterpret_cast<PTRACE_EVENT_INFO>(buf.data());
        if (TdhGetEventInformation(ev, 0, nullptr, info, &bufSize) == ERROR_SUCCESS) {
            if (!s.isSend && !s.isRecv && info->OpcodeNameOffset > 0) {
                const wchar_t* opName = reinterpret_cast<const wchar_t*>(buf.data() + info->OpcodeNameOffset);
                if (ContainsInsensitive(opName, L"Retransmit") || ContainsInsensitive(opName, L"Copy")) return s;
                if (ContainsInsensitive(opName, L"Send")) s.isSend = true;
                else if (ContainsInsensitive(opName, L"Recv") || ContainsInsensitive(opName, L"Receive")) s.isRecv = true;
            }
            if (!s.isSend && !s.isRecv) return s;

            ULONG runningOffset = 0;
            bool gotPid = false, gotSize = false;
            for (ULONG i = 0; i < info->TopLevelPropertyCount; ++i) {
                const auto& prop = info->EventPropertyInfoArray[i];
                const wchar_t* pname = reinterpret_cast<const wchar_t*>(buf.data() + prop.NameOffset);
                if (prop.Flags & (PropertyStruct | PropertyParamCount | PropertyParamLength)) break;
                ULONG sz = FixedInTypeSize(prop.nonStructType.InType);
                if (sz == 0) break;
                if (wcscmp(pname, L"PID") == 0 && sz == 4) { s.pidOffset = runningOffset; gotPid = true; }
                else if (wcscmp(pname, L"size") == 0 && sz == 4) { s.sizeOffset = runningOffset; gotSize = true; }
                runningOffset += sz;
                if (gotPid && gotSize) { s.fastOffsets = true; break; }
            }
        }
    }
    return s;
}

bool ReadTdhUint32(PEVENT_RECORD ev, const wchar_t* propName, uint32_t& outVal) {
    PROPERTY_DATA_DESCRIPTOR desc{};
    desc.PropertyName = reinterpret_cast<ULONGLONG>(propName);
    desc.ArrayIndex = ULONG_MAX;
    uint32_t val = 0;
    if (TdhGetProperty(ev, 0, nullptr, 1, &desc, sizeof(uint32_t), reinterpret_cast<PBYTE>(&val)) == ERROR_SUCCESS) {
        outVal = val;
        return true;
    }
    return false;
}

bool QueryVersionString(const std::wstring& exePath, std::wstring& outDesc) {
    DWORD handle = 0;
    DWORD sz = GetFileVersionInfoSizeW(exePath.c_str(), &handle);
    if (sz == 0) return false;
    std::vector<BYTE> data(sz);
    if (!GetFileVersionInfoW(exePath.c_str(), handle, sz, data.data())) return false;

    struct LANGANDCODEPAGE { WORD wLanguage; WORD wCodePage; } *lpTranslate = nullptr;
    UINT cbTranslate = 0;
    if (VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation",
                       reinterpret_cast<LPVOID*>(&lpTranslate), &cbTranslate) &&
        cbTranslate >= sizeof(LANGANDCODEPAGE)) {
        for (UINT i = 0; i < cbTranslate / sizeof(LANGANDCODEPAGE); ++i) {
            wchar_t sub[64];
            swprintf_s(sub, L"\\StringFileInfo\\%04x%04x\\FileDescription",
                       lpTranslate[i].wLanguage, lpTranslate[i].wCodePage);
            wchar_t* val = nullptr;
            UINT len = 0;
            if (VerQueryValueW(data.data(), sub, reinterpret_cast<LPVOID*>(&val), &len) && val && len > 1) {
                std::wstring desc(val);
                while (!desc.empty() && iswspace(desc.back())) desc.pop_back();
                if (!desc.empty()) { outDesc = desc; return true; }
            }
        }
    }
    wchar_t* val = nullptr;
    UINT len = 0;
    if (VerQueryValueW(data.data(), L"\\StringFileInfo\\040904B0\\FileDescription",
                       reinterpret_cast<LPVOID*>(&val), &len) && val && len > 1) {
        outDesc = val;
        return !outDesc.empty();
    }
    return false;
}

bool IsCheckAdmin() {
    BOOL admin = FALSE;
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    PSID adminGroup = nullptr;
    if (AllocateAndInitializeSid(&ntAuth, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &adminGroup)) {
        CheckTokenMembership(nullptr, adminGroup, &admin);
        FreeSid(adminGroup);
    }
    return admin == TRUE;
}

bool IsWindowsUpdateExe(const std::wstring& lowerExe) {
    return lowerExe == L"tiworker.exe" || lowerExe == L"trustedinstaller.exe" ||
           lowerExe == L"wuauclt.exe" || lowerExe == L"usoclient.exe" ||
           lowerExe == L"musnotification.exe" || lowerExe == L"musnotificationux.exe" ||
           lowerExe == L"waasmedicagent.exe";
}

bool IsWindowsUpdateService(const std::wstring& svcLower) {
    return svcLower == L"wuauserv" || svcLower == L"usosvc" ||
           svcLower == L"dosvc" || svcLower == L"bits" || svcLower == L"waasmedicsvc";
}

std::wstring FriendlyWellKnownName(const std::wstring& lowerExe, Lang lang) {
    if (lowerExe == L"idman.exe") return (lang == Lang::FA) ? L"دانلود منیجر (IDM)" : L"Internet Download Manager";
    if (lowerExe == L"chrome.exe") return L"Google Chrome";
    if (lowerExe == L"msedge.exe") return L"Microsoft Edge";
    if (lowerExe == L"firefox.exe") return L"Mozilla Firefox";
    if (lowerExe == L"telegram.exe") return L"Telegram";
    if (lowerExe == L"windscribe.exe" || lowerExe == L"windscribeservice.exe") return L"Windscribe VPN";
    if (lowerExe == L"steam.exe" || lowerExe == L"steamwebhelper.exe") return L"Steam";
    if (lowerExe == L"qbittorrent.exe") return L"qBittorrent";
    if (lowerExe == L"fdm.exe") return L"Free Download Manager";
    if (lowerExe == L"discord.exe") return L"Discord";
    if (lowerExe == L"spotify.exe") return L"Spotify";
    if (lowerExe == L"onedrive.exe") return L"Microsoft OneDrive";
    if (IsWindowsUpdateExe(lowerExe))
        return (lang == Lang::FA) ? L"آپدیت ویندوز (نصب‌کننده)" : L"Windows Update Installer";
    return L"";
}

std::wstring FriendlyServiceName(const std::wstring& svcName, const std::wstring& rawDisplay, Lang lang) {
    std::wstring low = ToLower(svcName);
    if (low == L"wuauserv" || low == L"usosvc")
        return (lang == Lang::FA) ? L"آپدیت ویندوز (Windows Update)" : L"Windows Update";
    if (low == L"dosvc")
        return (lang == Lang::FA) ? L"بهینه‌سازی تحویل ویندوز (DoSvc)" : L"Delivery Optimization";
    if (low == L"bits")
        return (lang == Lang::FA) ? L"انتقال پس‌زمینه ویندوز (BITS)" : L"Background Intelligent Transfer";
    if (low == L"dnscache")
        return (lang == Lang::FA) ? L"سرویس DNS ویندوز" : L"DNS Client";
    if (low == L"installservice")
        return (lang == Lang::FA) ? L"مایکروسافت استور (Store)" : L"Microsoft Store Install";
    if (low == L"windefend" || low == L"msmpeng.exe")
        return (lang == Lang::FA) ? L"آنتی‌ویروس ویندوز (Defender)" : L"Windows Defender";
    return rawDisplay.empty() ? svcName : rawDisplay;
}

std::string JsonEscape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 8);
    for (unsigned char c : in) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20) continue;
        else out.push_back(static_cast<char>(c));
    }
    return out;
}

std::string CsvEscape(const std::string& in) {
    std::string out = "\"";
    for (char c : in) {
        if (c == '"') out += "\"\"";
        else out.push_back(c);
    }
    out += "\"";
    return out;
}

} // namespace

NetworkMonitor::NetworkMonitor() {
    m_rxHistory.assign(60, 0);
    m_txHistory.assign(60, 0);
    m_watchlistRxHistory.assign(60, 0);
    m_watchlistTxHistory.assign(60, 0);
    s_instance = this;
}

NetworkMonitor::~NetworkMonitor() {
    Shutdown();
    if (s_instance == this) s_instance = nullptr;
}

bool NetworkMonitor::Initialize(const std::wstring& dataDir) {
    m_dataDir = dataDir;
    CreateDirectoryW(m_dataDir.c_str(), nullptr);

    m_isAdmin = IsCheckAdmin();
    m_currentDate = TodayDateString();
    m_currentWeek = CurrentWeekKey();
    m_currentMonth = CurrentMonthPrefix();
    m_installDate = m_currentDate;

    LoadRules();
    LoadHistory();

    m_running = true;
    RefreshServicesMap();
    if (m_isAdmin) ReapplyBlockedRules();
    m_ping.Start();

    if (m_isAdmin) {
        m_etwThread = std::thread(&NetworkMonitor::EtwLoop, this);
    }
    m_pollThread = std::thread(&NetworkMonitor::PollLoop, this);
    m_pubIpThread = std::thread(&NetworkMonitor::PublicIpLoop, this);
    return true;
}

void NetworkMonitor::Shutdown() {
    if (!m_running.exchange(false)) return;

    m_ping.Stop();
    {
        std::lock_guard<std::mutex> lk(m_pubIpMutex);
        m_pubIpForceRefresh = true;
    }
    m_pubIpCv.notify_all();
    StopEtwSession();
    if (m_etwThread.joinable()) m_etwThread.join();
    if (m_pollThread.joinable()) m_pollThread.join();
    if (m_pubIpThread.joinable()) m_pubIpThread.join();

    if (m_isAdmin) {
        FirewallManager::CleanupAllTemporaryRules();
    }
    SaveState();
}

void NetworkMonitor::SetMonitoring(bool enabled) {
    m_monitoring.store(enabled);
    if (!enabled) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_rxSpeed = m_txSpeed = 0;
        m_watchlistRxSpeed = m_watchlistTxSpeed = 0;
        for (auto& kv : m_apps) {
            kv.second.rxSpeed = 0;
            kv.second.txSpeed = 0;
        }
    }
}

void NetworkMonitor::ConfigurePing(bool enabled, const std::vector<std::wstring>& targets, int primaryIdx, int intervalSec) {
    m_ping.Configure(enabled, targets, primaryIdx, intervalSec);
}

void NetworkMonitor::SetPublicIpEnabled(bool enabled) {
    bool prev = m_pubIpEnabled.exchange(enabled);
    if (enabled && !prev) {
        {
            std::lock_guard<std::mutex> lk(m_pubIpMutex);
            m_pubIpForceRefresh = true;
        }
        m_pubIpCv.notify_all();
    }
}

void NetworkMonitor::SaveState() {
    std::lock_guard<std::mutex> lock(m_mutex);
    SaveHistoryLocked();
    SaveRulesLocked();
}

void NetworkMonitor::ResetSessionCounter() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_sessionRx = m_sessionTx = 0;
    m_watchlistSessionRx = m_watchlistSessionTx = 0;
    for (auto& kv : m_apps) {
        kv.second.sessionRx = 0;
        kv.second.sessionTx = 0;
    }
    SaveHistoryLocked();
}

void NetworkMonitor::ResetTodayCounter() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_todayRx = m_todayTx = 0;
    m_watchlistTodayRx = m_watchlistTodayTx = 0;
    m_dailyMap[m_currentDate] = {m_currentDate, 0, 0};
    for (auto& kv : m_apps) {
        kv.second.todayRx = 0;
        kv.second.todayTx = 0;
    }
    SaveHistoryLocked();
}

void NetworkMonitor::ResetMonthCounter() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_monthRx = m_monthTx = 0;
    m_watchlistMonthRx = m_watchlistMonthTx = 0;
    m_todayRx = m_todayTx = 0;
    for (auto it = m_dailyMap.begin(); it != m_dailyMap.end();) {
        if (it->first.rfind(m_currentMonth, 0) == 0) it = m_dailyMap.erase(it);
        else ++it;
    }
    for (auto& kv : m_apps) {
        kv.second.todayRx = kv.second.todayTx = 0;
        kv.second.monthRx = kv.second.monthTx = 0;
    }
    SaveHistoryLocked();
}

void NetworkMonitor::ResetWatchlistCounters() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_watchlistRxSpeed = m_watchlistTxSpeed = 0;
    m_watchlistSessionRx = m_watchlistSessionTx = 0;
    m_watchlistTodayRx = m_watchlistTodayTx = 0;
    m_watchlistMonthRx = m_watchlistMonthTx = 0;
    m_watchlistRxHistory.assign(60, 0);
    m_watchlistTxHistory.assign(60, 0);
    for (auto& kv : m_apps) {
        auto rIt = m_rules.find(kv.first);
        if (rIt != m_rules.end() && rIt->second.pinned) {
            kv.second.sessionRx = kv.second.sessionTx = 0;
            kv.second.todayRx = kv.second.todayTx = 0;
            kv.second.weekRx = kv.second.weekTx = 0;
            kv.second.monthRx = kv.second.monthTx = 0;
            kv.second.sinceInstallRx = kv.second.sinceInstallTx = 0;
        }
    }
    SaveHistoryLocked();
}

void NetworkMonitor::ResetAllCounters() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_sessionRx = m_sessionTx = 0;
    m_todayRx = m_todayTx = 0;
    m_weekRx = m_weekTx = 0;
    m_monthRx = m_monthTx = 0;
    m_sinceInstallRx = m_sinceInstallTx = 0;
    m_watchlistSessionRx = m_watchlistSessionTx = 0;
    m_watchlistTodayRx = m_watchlistTodayTx = 0;
    m_watchlistMonthRx = m_watchlistMonthTx = 0;
    m_installDate = TodayDateString();
    m_dailyMap.clear();
    m_apps.clear();
    m_rxHistory.assign(60, 0);
    m_txHistory.assign(60, 0);
    m_watchlistRxHistory.assign(60, 0);
    m_watchlistTxHistory.assign(60, 0);
    SaveHistoryLocked();
}

void NetworkMonitor::SetAppPinned(const std::wstring& exeKey, bool pinned) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_rules[exeKey].pinned = pinned;
    SaveRulesLocked();
}

void NetworkMonitor::FindExePathAndPids(const std::wstring& exeKey, std::wstring& outPath, std::vector<uint32_t>& outPids) {
    outPids.clear();
    bool isSvc = (exeKey.rfind(L"svc:", 0) == 0);
    std::wstring targetSvc = isSvc ? exeKey.substr(4) : L"";

    {
        auto rIt = m_rules.find(exeKey);
        if (rIt != m_rules.end() && !rIt->second.exePath.empty() && outPath.empty()) outPath = rIt->second.exePath;
        auto aIt = m_apps.find(exeKey);
        if (aIt != m_apps.end() && !aIt->second.exePath.empty() && outPath.empty()) outPath = aIt->second.exePath;
    }

    if (isSvc) {
        for (const auto& kv : m_serviceMap) {
            if (ToLower(kv.second.first) == targetSvc) {
                outPids.push_back(kv.first);
            }
        }
        return;
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (ToLower(pe.szExeFile) == exeKey) {
                outPids.push_back(pe.th32ProcessID);
                if (outPath.empty()) {
                    HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                    if (hp) {
                        wchar_t buf[MAX_PATH * 2]{};
                        DWORD len = MAX_PATH * 2;
                        if (QueryFullProcessImageNameW(hp, 0, buf, &len)) outPath.assign(buf, len);
                        CloseHandle(hp);
                    }
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

bool NetworkMonitor::SetAppBlocked(const std::wstring& exeKey, bool blocked) {
    std::wstring path;
    std::vector<uint32_t> pids;
    bool isSvc = (exeKey.rfind(L"svc:", 0) == 0);
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_apps.find(exeKey);
        if (it != m_apps.end()) {
            path = it->second.exePath;
            isSvc = it->second.isService;
        }
        FindExePathAndPids(exeKey, path, pids);
    }
    bool ok = FirewallManager::SetAppBlocked(exeKey, path, isSvc, blocked);
    if (ok) {
        if (blocked && !pids.empty()) {
            FirewallManager::KillConnectionsForPids(pids);
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        m_rules[exeKey].blocked = blocked;
        if (!path.empty()) m_rules[exeKey].exePath = path;
        SaveRulesLocked();
    }
    return ok;
}

bool NetworkMonitor::AddCustomExeRule(const std::wstring& fullExePath, bool blocked) {
    if (fullExePath.empty()) return false;
    auto slash = fullExePath.find_last_of(L"\\/");
    std::wstring fileName = (slash == std::wstring::npos) ? fullExePath : fullExePath.substr(slash + 1);
    std::wstring exeKey = ToLower(fileName);

    std::wstring verDesc;
    QueryVersionString(fullExePath, verDesc);
    std::wstring baseName = fileName;
    auto dot = baseName.find_last_of(L'.');
    if (dot != std::wstring::npos) baseName = baseName.substr(0, dot);
    std::wstring knownEn = FriendlyWellKnownName(exeKey, Lang::EN);
    std::wstring knownFa = FriendlyWellKnownName(exeKey, Lang::FA);

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto& app = m_apps[exeKey];
        app.exeKey = exeKey;
        app.exePath = fullExePath;
        app.subtitle = fileName;
        app.displayNameEn = !knownEn.empty() ? knownEn : (!verDesc.empty() ? verDesc : baseName);
        app.displayNameFa = !knownFa.empty() ? knownFa : app.displayNameEn;
        m_rules[exeKey].exePath = fullExePath;
        SaveRulesLocked();
    }
    if (blocked) {
        return SetAppBlocked(exeKey, true);
    }
    return true;
}

void NetworkMonitor::SetAppSpeedLimit(const std::wstring& exeKey, uint64_t dlKbps, uint64_t ulKbps) {
    std::wstring path;
    bool isSvc = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto& rule = m_rules[exeKey];
        rule.dlLimitKbps = dlKbps;
        rule.ulLimitKbps = ulKbps;
        rule.throttledNow = false;
        auto it = m_apps.find(exeKey);
        if (it != m_apps.end()) {
            path = it->second.exePath;
            isSvc = it->second.isService;
            it->second.dlBucketBytes = 0;
            it->second.ulBucketBytes = 0;
            it->second.thrInActive = false;
            it->second.thrOutActive = false;
        } else {
            isSvc = (exeKey.rfind(L"svc:", 0) == 0);
        }
        SaveRulesLocked();
    }
    if (dlKbps == 0 && ulKbps == 0 && m_isAdmin) {
        FirewallManager::SetAppThrottleBlocked(exeKey, path, isSvc, false, false);
    }
}

void NetworkMonitor::ClearAllAppRules() {
    std::vector<std::tuple<std::wstring, std::wstring, bool>> toUnblock;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& kv : m_rules) {
            if (kv.second.blocked || kv.second.dlLimitKbps > 0 || kv.second.ulLimitKbps > 0) {
                std::wstring path;
                bool isSvc = (kv.first.rfind(L"svc:", 0) == 0);
                auto aIt = m_apps.find(kv.first);
                if (aIt != m_apps.end()) {
                    path = aIt->second.exePath;
                    isSvc = aIt->second.isService;
                }
                toUnblock.emplace_back(kv.first, path, isSvc);
                kv.second.blocked = false;
                kv.second.dlLimitKbps = 0;
                kv.second.ulLimitKbps = 0;
                kv.second.throttledNow = false;
            }
        }
        SaveRulesLocked();
    }
    if (m_isAdmin) {
        for (const auto& t : toUnblock) {
            FirewallManager::SetAppBlocked(std::get<0>(t), std::get<1>(t), std::get<2>(t), false);
            FirewallManager::SetAppThrottleBlocked(std::get<0>(t), std::get<1>(t), std::get<2>(t), false, false);
        }
    }
}

void NetworkMonitor::SetQuotaThrottleActive(bool active) {
    m_quotaThrottle.store(active);
    if (!active && m_isAdmin) {
        FirewallManager::CleanupAllTemporaryRules();
    }
}

void NetworkMonitor::BlockNonWhitelistedActiveApps(bool block) {
    if (!m_isAdmin) return;
    std::vector<std::tuple<std::wstring, std::wstring, bool>> targets;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (const auto& kv : m_apps) {
            auto rIt = m_rules.find(kv.first);
            bool pinned = (rIt != m_rules.end() && rIt->second.pinned);
            if (!pinned && kv.first != L"system" && (!kv.second.exePath.empty() || kv.second.isService)) {
                targets.emplace_back(kv.first, kv.second.exePath, kv.second.isService);
            }
        }
    }
    for (const auto& t : targets) {
        FirewallManager::SetAppBlocked(std::get<0>(t), std::get<1>(t), std::get<2>(t), block);
    }
}

bool NetworkMonitor::ExportReportCsv(const std::wstring& filePath, HistoryPeriod period, Lang lang) {
    TrafficSnapshot snap = GetSnapshot(lang);
    std::ofstream out(WideToUtf8(filePath).c_str(), std::ios::binary);
    if (!out.is_open()) return false;
    // UTF-8 BOM for clean Excel rendering of Persian names
    out << "\xEF\xBB\xBF";
    out << "AppKey,DisplayName,Subtitle,IsService,Pinned,Blocked,DlLimitKBps,UlLimitKBps,RxBytes,TxBytes,TotalBytes\n";
    for (const auto& a : snap.apps) {
        uint64_t rx = a.todayRx, tx = a.todayTx;
        if (period == HistoryPeriod::Weekly) { rx = a.weekRx; tx = a.weekTx; }
        else if (period == HistoryPeriod::Monthly) { rx = a.monthRx; tx = a.monthTx; }
        out << CsvEscape(WideToUtf8(a.exeKey)) << ","
            << CsvEscape(WideToUtf8(a.displayName)) << ","
            << CsvEscape(WideToUtf8(a.subtitle)) << ","
            << (a.isService ? "1" : "0") << ","
            << (a.rule.pinned ? "1" : "0") << ","
            << (a.rule.blocked ? "1" : "0") << ","
            << a.rule.dlLimitKbps << ","
            << a.rule.ulLimitKbps << ","
            << rx << "," << tx << "," << (rx + tx) << "\n";
    }
    return true;
}

bool NetworkMonitor::ExportReportJson(const std::wstring& filePath, HistoryPeriod period, Lang lang) {
    TrafficSnapshot snap = GetSnapshot(lang);
    std::ofstream out(WideToUtf8(filePath).c_str(), std::ios::binary);
    if (!out.is_open()) return false;

    const char* pName = (period == HistoryPeriod::Daily) ? "daily"
                      : (period == HistoryPeriod::Weekly ? "weekly" : "monthly");

    out << "{\n";
    out << "  \"app\": \"NetView\",\n";
    out << "  \"version\": \"" << WideToUtf8(kAppVersion) << "\",\n";
    out << "  \"period\": \"" << pName << "\",\n";
    out << "  \"install_date\": \"" << JsonEscape(WideToUtf8(snap.installDate)) << "\",\n";
    out << "  \"summary\": {\n";
    out << "    \"session_rx\": " << snap.sessionRx << ", \"session_tx\": " << snap.sessionTx << ",\n";
    out << "    \"today_rx\": " << snap.todayRx << ", \"today_tx\": " << snap.todayTx << ",\n";
    out << "    \"week_rx\": " << snap.weekRx << ", \"week_tx\": " << snap.weekTx << ",\n";
    out << "    \"month_rx\": " << snap.monthRx << ", \"month_tx\": " << snap.monthTx << ",\n";
    out << "    \"since_install_rx\": " << snap.sinceInstallRx << ", \"since_install_tx\": " << snap.sinceInstallTx << "\n";
    out << "  },\n";
    out << "  \"daily_history\": [\n";
    for (size_t i = 0; i < snap.daily.size(); ++i) {
        const auto& d = snap.daily[i];
        out << "    {\"date\": \"" << JsonEscape(WideToUtf8(d.date)) << "\", \"rx\": " << d.rxBytes
            << ", \"tx\": " << d.txBytes << "}" << (i + 1 < snap.daily.size() ? "," : "") << "\n";
    }
    out << "  ],\n";
    out << "  \"apps\": [\n";
    for (size_t i = 0; i < snap.apps.size(); ++i) {
        const auto& a = snap.apps[i];
        uint64_t rx = a.todayRx, tx = a.todayTx;
        if (period == HistoryPeriod::Weekly) { rx = a.weekRx; tx = a.weekTx; }
        else if (period == HistoryPeriod::Monthly) { rx = a.monthRx; tx = a.monthTx; }
        out << "    {\"key\": \"" << JsonEscape(WideToUtf8(a.exeKey)) << "\", "
            << "\"name\": \"" << JsonEscape(WideToUtf8(a.displayName)) << "\", "
            << "\"pinned\": " << (a.rule.pinned ? "true" : "false") << ", "
            << "\"blocked\": " << (a.rule.blocked ? "true" : "false") << ", "
            << "\"rx_bytes\": " << rx << ", \"tx_bytes\": " << tx << "}"
            << (i + 1 < snap.apps.size() ? "," : "") << "\n";
    }
    out << "  ]\n";
    out << "}\n";
    return true;
}

AppConfig NetworkMonitor::LoadConfig() {
    AppConfig cfg;
    std::wstring path = m_dataDir + L"\\settings.ini";
    std::ifstream in(WideToUtf8(path).c_str());
    if (!in.is_open()) return cfg;
    std::string line;
    bool hasWidgetMode = false;
    while (std::getline(in, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        std::string v = line.substr(eq + 1);
        while (!v.empty() && (v.back() == '\r' || v.back() == '\n')) v.pop_back();
        if (k == "lang") cfg.lang = LangFromCode(v);
        else if (k == "autostart") cfg.autoStart = (v != "0");
        else if (k == "portable_mode") cfg.portableMode = (v != "0");
        else if (k == "hide_ip") cfg.hideIp = (v == "1");
        else if (k == "show_public_ip") cfg.showPublicIp = (v == "1");
        else if (k == "show_widget") cfg.showWidget = (v != "0");
        else if (k == "widget_mode") { cfg.widgetMode = static_cast<WidgetMode>(std::clamp(atoi(v.c_str()), 0, 2)); hasWidgetMode = true; }
        else if (k == "widget_watchlist" && !hasWidgetMode) cfg.widgetMode = (v == "1") ? WidgetMode::Watchlist : WidgetMode::All;
        else if (k == "show_taskbar_widget") cfg.showTaskbarWidget = (v != "0");
        else if (k == "widget_topmost") cfg.widgetTopMost = (v != "0");
        else if (k == "speed_bits") cfg.speedInBits = (v == "1");
        else if (k == "monitoring") cfg.monitoring = (v != "0");
        else if (k == "hotspot_mode") cfg.hotspotMode = (v == "1");
        else if (k == "apps_wu_mode") cfg.appsAndWuOnlyMode = (v == "1");
        else if (k == "app_sort_asc") cfg.appSortAsc = (v == "1");
        else if (k == "widget_x") cfg.widgetX = atoi(v.c_str());
        else if (k == "widget_y") cfg.widgetY = atoi(v.c_str());
        else if (k == "limit_enabled") cfg.limitEnabled = (v == "1");
        else if (k == "quota_period") cfg.quotaPeriod = static_cast<QuotaPeriod>(std::clamp(atoi(v.c_str()), 0, 3));
        else if (k == "quota_action") cfg.quotaAction = static_cast<QuotaAction>(std::clamp(atoi(v.c_str()), 0, 3));
        else if (k == "quota_sched") cfg.quotaResetSchedule = static_cast<QuotaPeriod>(std::clamp(atoi(v.c_str()), 0, 3));
        else if (k == "limit_bytes") {
            uint64_t lb = _strtoui64(v.c_str(), nullptr, 10);
            if (lb > 0) cfg.limitBytes = lb;
        }
        else if (k == "limit_unit_gb") cfg.limitUnitGb = (v != "0");
        else if (k == "cutoff_active") cfg.cutoffActive = (v == "1");
        else if (k == "last_quota_reset") cfg.lastQuotaResetKey = Utf8ToWide(v);
        else if (k == "reset_hotkey") cfg.resetHotkey = static_cast<HotkeyMode>(std::clamp(atoi(v.c_str()), 0, 2));
        else if (k == "ping_enabled") cfg.pingEnabled = (v != "0");
        else if (k == "ping_target" && !v.empty()) {
            cfg.pingTarget = Utf8ToWide(v);
            if (cfg.pingTargets.empty()) cfg.pingTargets.push_back(cfg.pingTarget);
        }
        else if (k == "ping_targets") {
            cfg.pingTargets.clear();
            std::stringstream ss(v);
            std::string item;
            while (std::getline(ss, item, '|')) {
                if (!item.empty()) cfg.pingTargets.push_back(Utf8ToWide(item));
            }
        }
        else if (k == "ping_primary") cfg.primaryPingIdx = std::max(0, atoi(v.c_str()));
        else if (k == "ping_interval") cfg.pingIntervalSec = std::clamp(atoi(v.c_str()), 1, 10);
        else if (k == "tb_ping") cfg.tbShowPing = (v != "0");
        else if (k == "tb_ping_slider") cfg.tbPingSlider = (v != "0");
        else if (k == "tb_dl") cfg.tbShowDl = (v != "0");
        else if (k == "tb_ul") cfg.tbShowUl = (v != "0");
        else if (k == "tb_data") cfg.tbShowData = (v != "0");
        else if (k == "tb_source") cfg.tbDataSource = static_cast<TaskbarDataSource>(std::clamp(atoi(v.c_str()), 0, 2));
    }
    return cfg;
}

void NetworkMonitor::SaveConfig(const AppConfig& cfg) {
    std::wstring tmp = m_dataDir + L"\\settings.ini.tmp";
    std::wstring dst = m_dataDir + L"\\settings.ini";
    {
        std::ofstream out(WideToUtf8(tmp).c_str(), std::ios::binary);
        if (!out.is_open()) return;
        out << "lang=" << LangToCode(cfg.lang) << "\n";
        out << "autostart=" << (cfg.autoStart ? "1" : "0") << "\n";
        out << "portable_mode=" << (cfg.portableMode ? "1" : "0") << "\n";
        out << "hide_ip=" << (cfg.hideIp ? "1" : "0") << "\n";
        out << "show_public_ip=" << (cfg.showPublicIp ? "1" : "0") << "\n";
        out << "show_widget=" << (cfg.showWidget ? "1" : "0") << "\n";
        out << "widget_mode=" << static_cast<int>(cfg.widgetMode) << "\n";
        out << "widget_watchlist=" << (cfg.widgetMode == WidgetMode::Watchlist ? "1" : "0") << "\n";
        out << "show_taskbar_widget=" << (cfg.showTaskbarWidget ? "1" : "0") << "\n";
        out << "widget_topmost=" << (cfg.widgetTopMost ? "1" : "0") << "\n";
        out << "speed_bits=" << (cfg.speedInBits ? "1" : "0") << "\n";
        out << "monitoring=" << (cfg.monitoring ? "1" : "0") << "\n";
        out << "hotspot_mode=" << (cfg.hotspotMode ? "1" : "0") << "\n";
        out << "apps_wu_mode=" << (cfg.appsAndWuOnlyMode ? "1" : "0") << "\n";
        out << "app_sort_asc=" << (cfg.appSortAsc ? "1" : "0") << "\n";
        out << "widget_x=" << cfg.widgetX << "\n";
        out << "widget_y=" << cfg.widgetY << "\n";
        out << "limit_enabled=" << (cfg.limitEnabled ? "1" : "0") << "\n";
        out << "quota_period=" << static_cast<int>(cfg.quotaPeriod) << "\n";
        out << "quota_action=" << static_cast<int>(cfg.quotaAction) << "\n";
        out << "quota_sched=" << static_cast<int>(cfg.quotaResetSchedule) << "\n";
        out << "limit_bytes=" << cfg.limitBytes << "\n";
        out << "limit_unit_gb=" << (cfg.limitUnitGb ? "1" : "0") << "\n";
        out << "cutoff_active=" << (cfg.cutoffActive ? "1" : "0") << "\n";
        out << "last_quota_reset=" << WideToUtf8(cfg.lastQuotaResetKey) << "\n";
        out << "reset_hotkey=" << static_cast<int>(cfg.resetHotkey) << "\n";
        out << "ping_enabled=" << (cfg.pingEnabled ? "1" : "0") << "\n";
        out << "ping_target=" << WideToUtf8(cfg.pingTarget) << "\n";
        out << "ping_targets=";
        for (size_t i = 0; i < cfg.pingTargets.size(); ++i) {
            if (i > 0) out << "|";
            out << WideToUtf8(cfg.pingTargets[i]);
        }
        out << "\n";
        out << "ping_primary=" << cfg.primaryPingIdx << "\n";
        out << "ping_interval=" << cfg.pingIntervalSec << "\n";
        out << "tb_ping=" << (cfg.tbShowPing ? "1" : "0") << "\n";
        out << "tb_ping_slider=" << (cfg.tbPingSlider ? "1" : "0") << "\n";
        out << "tb_dl=" << (cfg.tbShowDl ? "1" : "0") << "\n";
        out << "tb_ul=" << (cfg.tbShowUl ? "1" : "0") << "\n";
        out << "tb_data=" << (cfg.tbShowData ? "1" : "0") << "\n";
        out << "tb_source=" << static_cast<int>(cfg.tbDataSource) << "\n";
    }
    MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING);
}

void NetworkMonitor::LoadRules() {
    m_rules.clear();
    std::wstring path = m_dataDir + L"\\rules.tsv";
    std::ifstream in(WideToUtf8(path).c_str());
    if (!in.is_open()) return;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string key, pinS, blkS, dlS, ulS, pathEnc;
        if (!std::getline(iss, key, '\t')) continue;
        if (!std::getline(iss, pinS, '\t')) continue;
        if (!std::getline(iss, blkS, '\t')) continue;
        if (!std::getline(iss, dlS, '\t')) continue;
        if (!std::getline(iss, ulS, '\t')) {
            // Backward compatibility with 5-column rules.tsv
            ulS = "";
        } else {
            std::getline(iss, pathEnc);
        }
        AppRule r;
        r.pinned = (pinS == "1");
        r.blocked = (blkS == "1");
        r.dlLimitKbps = _strtoui64(dlS.c_str(), nullptr, 10);
        r.ulLimitKbps = _strtoui64(ulS.c_str(), nullptr, 10);
        r.exePath = Utf8ToWide(pathEnc);
        std::wstring wkey = Utf8ToWide(key);
        m_rules[wkey] = r;
        if (!r.exePath.empty()) {
            auto& app = m_apps[wkey];
            if (app.exeKey.empty()) {
                app.exeKey = wkey;
                app.exePath = r.exePath;
                app.subtitle = wkey;
                auto slash = r.exePath.find_last_of(L"\\/");
                std::wstring fn = (slash == std::wstring::npos) ? r.exePath : r.exePath.substr(slash + 1);
                auto dot = fn.find_last_of(L'.');
                std::wstring bn = (dot == std::wstring::npos) ? fn : fn.substr(0, dot);
                app.displayNameEn = app.displayNameFa = bn;
            }
        }
    }
}

void NetworkMonitor::ReapplyBlockedRules() {
    std::vector<std::tuple<std::wstring, std::wstring, bool, std::vector<uint32_t>>> toBlock;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& kv : m_rules) {
            if (!kv.second.blocked) continue;
            bool isSvc = (kv.first.rfind(L"svc:", 0) == 0);
            std::wstring p = kv.second.exePath;
            std::vector<uint32_t> pids;
            FindExePathAndPids(kv.first, p, pids);
            if (!p.empty()) kv.second.exePath = p;
            toBlock.emplace_back(kv.first, p, isSvc, std::move(pids));
        }
    }
    for (const auto& t : toBlock) {
        FirewallManager::SetAppBlocked(std::get<0>(t), std::get<1>(t), std::get<2>(t), true);
        if (!std::get<3>(t).empty()) FirewallManager::KillConnectionsForPids(std::get<3>(t));
    }
}

void NetworkMonitor::SaveRulesLocked() {
    std::wstring tmp = m_dataDir + L"\\rules.tsv.tmp";
    std::wstring dst = m_dataDir + L"\\rules.tsv";
    {
        std::ofstream out(WideToUtf8(tmp).c_str(), std::ios::binary);
        if (!out.is_open()) return;
        out << "# exe_key\tpinned\tblocked\tdl_kbps\tul_kbps\texe_path\n";
        for (const auto& kv : m_rules) {
            const auto& r = kv.second;
            if (!r.pinned && !r.blocked && r.dlLimitKbps == 0 && r.ulLimitKbps == 0) continue;
            out << WideToUtf8(kv.first) << "\t"
                << (r.pinned ? "1" : "0") << "\t"
                << (r.blocked ? "1" : "0") << "\t"
                << r.dlLimitKbps << "\t"
                << r.ulLimitKbps << "\t"
                << WideToUtf8(r.exePath) << "\n";
        }
    }
    MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING);
}

void NetworkMonitor::LoadHistory() {
    m_dailyMap.clear();
    m_todayRx = m_todayTx = 0;
    m_weekRx = m_weekTx = 0;
    m_monthRx = m_monthTx = 0;
    m_sinceInstallRx = m_sinceInstallTx = 0;
    bool sawSinceInstallMeta = false;

    std::wstring dailyPath = m_dataDir + L"\\usage_history.tsv";
    {
        std::ifstream in(WideToUtf8(dailyPath).c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            if (line[0] == '#') {
                if (line.rfind("# install_date=", 0) == 0) {
                    std::string v = line.substr(15);
                    while (!v.empty() && (v.back() == '\r' || v.back() == '\n')) v.pop_back();
                    if (!v.empty()) m_installDate = Utf8ToWide(v);
                } else if (line.rfind("# since_install_rx=", 0) == 0) {
                    m_sinceInstallRx = _strtoui64(line.substr(19).c_str(), nullptr, 10);
                    sawSinceInstallMeta = true;
                } else if (line.rfind("# since_install_tx=", 0) == 0) {
                    m_sinceInstallTx = _strtoui64(line.substr(19).c_str(), nullptr, 10);
                    sawSinceInstallMeta = true;
                }
                continue;
            }
            std::istringstream iss(line);
            std::string date;
            uint64_t rx = 0, tx = 0;
            if (iss >> date >> rx >> tx) {
                std::wstring wdate = Utf8ToWide(date);
                m_dailyMap[wdate] = {wdate, rx, tx};
                if (wdate == m_currentDate) {
                    m_todayRx = rx;
                    m_todayTx = tx;
                }
                if (wdate.rfind(m_currentMonth, 0) == 0) {
                    m_monthRx += rx;
                    m_monthTx += tx;
                }
            }
        }
    }
    if (!sawSinceInstallMeta) {
        for (const auto& kv : m_dailyMap) {
            m_sinceInstallRx += kv.second.rxBytes;
            m_sinceInstallTx += kv.second.txBytes;
        }
    }
    // Sum last 7 records for weekly baseline
    std::vector<DailyRecord> rec;
    for (const auto& kv : m_dailyMap) rec.push_back(kv.second);
    std::sort(rec.begin(), rec.end(), [](const DailyRecord& a, const DailyRecord& b) { return a.date > b.date; });
    for (size_t i = 0; i < std::min<size_t>(7, rec.size()); ++i) {
        m_weekRx += rec[i].rxBytes;
        m_weekTx += rec[i].txBytes;
    }

    std::wstring appsPath = m_dataDir + L"\\app_history.tsv";
    {
        std::ifstream in(WideToUtf8(appsPath).c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream iss(line);
            std::string date, key, isSvcStr, rxStr, txStr, nameEnc;
            if (!std::getline(iss, date, '\t')) continue;
            if (!std::getline(iss, key, '\t')) continue;
            if (!std::getline(iss, isSvcStr, '\t')) continue;
            if (!std::getline(iss, rxStr, '\t')) continue;
            if (!std::getline(iss, txStr, '\t')) continue;
            std::getline(iss, nameEnc);

            std::wstring wdate = Utf8ToWide(date);
            uint64_t rx = _strtoui64(rxStr.c_str(), nullptr, 10);
            uint64_t tx = _strtoui64(txStr.c_str(), nullptr, 10);
            std::wstring wkey = Utf8ToWide(key);
            std::wstring wname = Utf8ToWide(nameEnc);

            auto& app = m_apps[wkey];
            app.exeKey = wkey;
            app.isService = (isSvcStr == "1");
            std::wstring lowKey = ToLower(wkey);
            app.isWindowsUpdate = (lowKey.rfind(L"svc:", 0) == 0)
                ? IsWindowsUpdateService(lowKey.substr(4))
                : IsWindowsUpdateExe(lowKey);
            if (app.displayNameEn.empty()) app.displayNameEn = wname;
            if (app.displayNameFa.empty()) app.displayNameFa = wname;
            if (app.subtitle.empty()) app.subtitle = wkey;
            app.sinceInstallRx += rx;
            app.sinceInstallTx += tx;
            app.weekRx += rx;
            app.weekTx += tx;
            if (wdate.rfind(m_currentMonth, 0) == 0) {
                app.monthRx += rx;
                app.monthTx += tx;
            }
            if (wdate == m_currentDate) {
                app.todayRx += rx;
                app.todayTx += tx;
            }
            auto rIt = m_rules.find(wkey);
            if (rIt != m_rules.end() && rIt->second.pinned) {
                if (wdate == m_currentDate) { m_watchlistTodayRx += rx; m_watchlistTodayTx += tx; }
                if (wdate.rfind(m_currentMonth, 0) == 0) { m_watchlistMonthRx += rx; m_watchlistMonthTx += tx; }
            }
        }
    }
}

void NetworkMonitor::SaveHistoryLocked() {
    m_dailyMap[m_currentDate] = {m_currentDate, m_todayRx, m_todayTx};

    std::wstring dailyTmp = m_dataDir + L"\\usage_history.tsv.tmp";
    std::wstring dailyDst = m_dataDir + L"\\usage_history.tsv";
    {
        std::ofstream out(WideToUtf8(dailyTmp).c_str(), std::ios::binary);
        if (out.is_open()) {
            out << "# install_date=" << WideToUtf8(m_installDate) << "\n";
            out << "# since_install_rx=" << m_sinceInstallRx << "\n";
            out << "# since_install_tx=" << m_sinceInstallTx << "\n";
            out << "# date\trx_bytes\ttx_bytes\n";
            std::vector<DailyRecord> sorted;
            sorted.reserve(m_dailyMap.size());
            for (const auto& kv : m_dailyMap) sorted.push_back(kv.second);
            std::sort(sorted.begin(), sorted.end(),
                      [](const DailyRecord& a, const DailyRecord& b) { return a.date < b.date; });
            for (const auto& r : sorted) {
                out << WideToUtf8(r.date) << "\t" << r.rxBytes << "\t" << r.txBytes << "\n";
            }
        }
    }
    MoveFileExW(dailyTmp.c_str(), dailyDst.c_str(), MOVEFILE_REPLACE_EXISTING);

    std::wstring appsTmp = m_dataDir + L"\\app_history.tsv.tmp";
    std::wstring appsDst = m_dataDir + L"\\app_history.tsv";
    {
        std::ofstream out(WideToUtf8(appsTmp).c_str(), std::ios::binary);
        if (out.is_open()) {
            out << "# date\texe_key\tis_svc\trx_bytes\ttx_bytes\tname\n";
            for (const auto& kv : m_apps) {
                const auto& a = kv.second;
                if (a.todayRx == 0 && a.todayTx == 0 && a.sinceInstallRx == 0 && a.sinceInstallTx == 0) continue;
                std::wstring safeName = a.displayNameEn;
                for (auto& ch : safeName) if (ch == L'\t' || ch == L'\n' || ch == L'\r') ch = L' ';
                out << WideToUtf8(m_currentDate) << "\t"
                    << WideToUtf8(a.exeKey) << "\t"
                    << (a.isService ? "1" : "0") << "\t"
                    << a.todayRx << "\t"
                    << a.todayTx << "\t"
                    << WideToUtf8(safeName) << "\n";
            }
        }
    }
    MoveFileExW(appsTmp.c_str(), appsDst.c_str(), MOVEFILE_REPLACE_EXISTING);
}

void NetworkMonitor::RollDayIfNeeded(const std::wstring& today) {
    if (today == m_currentDate) return;
    SaveHistoryLocked();
    m_currentDate = today;
    m_todayRx = m_todayTx = 0;
    m_watchlistTodayRx = m_watchlistTodayTx = 0;
    std::wstring wk = CurrentWeekKey();
    if (wk != m_currentWeek) {
        m_currentWeek = wk;
        m_weekRx = m_weekTx = 0;
    }
    std::wstring newMonth = CurrentMonthPrefix();
    bool monthChanged = (newMonth != m_currentMonth);
    m_currentMonth = newMonth;
    if (monthChanged) {
        m_monthRx = m_monthTx = 0;
        m_watchlistMonthRx = m_watchlistMonthTx = 0;
    }
    for (auto& kv : m_apps) {
        kv.second.todayRx = kv.second.todayTx = 0;
        if (monthChanged) { kv.second.monthRx = kv.second.monthTx = 0; }
    }
}

void NetworkMonitor::PollInterfaces(uint64_t& outRxDelta, uint64_t& outTxDelta,
                                    std::wstring& outAdapter, std::wstring& outIp, bool& outOnline) {
    outRxDelta = outTxDelta = 0;
    outOnline = false;

    PMIB_IF_TABLE2 table = nullptr;
    if (GetIfTable2(&table) != NO_ERROR || !table) return;

    std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> cur;
    uint64_t bestLuid = 0, bestTraffic = 0;
    std::wstring bestName;

    for (ULONG i = 0; i < table->NumEntries; ++i) {
        const MIB_IF_ROW2& row = table->Table[i];
        if (row.Type == IF_TYPE_SOFTWARE_LOOPBACK || row.Type == IF_TYPE_TUNNEL) continue;
        if (row.InterfaceAndOperStatusFlags.FilterInterface) continue;
        if (row.OperStatus != IfOperStatusUp) continue;

        outOnline = true;
        uint64_t luid = row.InterfaceLuid.Value;
        uint64_t inB = row.InOctets;
        uint64_t outB = row.OutOctets;
        cur[luid] = {inB, outB};

        uint64_t deltaSum = 0;
        if (m_havePrevIf) {
            auto it = m_prevIfBytes.find(luid);
            if (it != m_prevIfBytes.end()) {
                uint64_t dIn = (inB >= it->second.first) ? (inB - it->second.first) : 0;
                uint64_t dOut = (outB >= it->second.second) ? (outB - it->second.second) : 0;
                if (dIn < 20ULL * 1024 * 1024 * 1024) outRxDelta += dIn;
                if (dOut < 20ULL * 1024 * 1024 * 1024) outTxDelta += dOut;
                deltaSum = dIn + dOut;
            }
        }
        if (deltaSum > bestTraffic || (bestLuid == 0 && (inB + outB) > 0)) {
            bestTraffic = (deltaSum > 0) ? deltaSum : (inB + outB);
            bestLuid = luid;
            bestName = row.Description[0] ? row.Description : row.Alias;
        }
    }
    FreeMibTable(table);

    m_prevIfBytes = std::move(cur);
    m_havePrevIf = true;
    outAdapter = bestName;

    if (bestLuid != 0) {
        ULONG bufLen = 16384;
        std::vector<BYTE> buf(bufLen);
        auto* addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
        if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
                                 nullptr, addrs, &bufLen) == NO_ERROR) {
            for (auto* a = addrs; a; a = a->Next) {
                if (a->Luid.Value == bestLuid || (outIp.empty() && a->OperStatus == IfOperStatusUp && a->IfType != IF_TYPE_SOFTWARE_LOOPBACK)) {
                    for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
                        if (u->Address.lpSockaddr && u->Address.lpSockaddr->sa_family == AF_INET) {
                            auto* sin = reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr);
                            wchar_t ipBuf[64]{};
                            InetNtopW(AF_INET, &sin->sin_addr, ipBuf, 64);
                            outIp = ipBuf;
                            if (a->Luid.Value == bestLuid) {
                                if (a->FriendlyName && a->FriendlyName[0]) {
                                    outAdapter = std::wstring(a->FriendlyName) + L" • " + bestName;
                                }
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
}

void NetworkMonitor::RefreshServicesMap() {
    ULONGLONG now = GetTickCount64();
    if (now - m_lastSvcRefreshTick < 3000 && !m_serviceMap.empty()) return;
    m_lastSvcRefreshTick = now;

    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE);
    if (!scm) return;

    DWORD needed = 0, count = 0, resume = 0;
    EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE,
                          nullptr, 0, &needed, &count, &resume, nullptr);
    if (needed > 0) {
        std::vector<BYTE> buf(needed);
        resume = 0;
        if (EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE,
                                  buf.data(), needed, &needed, &count, &resume, nullptr)) {
            auto* svcs = reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
            std::unordered_map<uint32_t, std::pair<std::wstring, std::wstring>> nextMap;
            for (DWORD i = 0; i < count; ++i) {
                DWORD pid = svcs[i].ServiceStatusProcess.dwProcessId;
                if (pid == 0) continue;
                std::wstring svcName = svcs[i].lpServiceName ? svcs[i].lpServiceName : L"";
                std::wstring dispName = svcs[i].lpDisplayName ? svcs[i].lpDisplayName : svcName;
                auto it = nextMap.find(pid);
                if (it == nextMap.end()) nextMap[pid] = {svcName, dispName};
                else if (IsWindowsUpdateService(ToLower(svcName))) it->second = {svcName, dispName};
            }
            m_serviceMap = std::move(nextMap);
        }
    }
    CloseServiceHandle(scm);
}

void NetworkMonitor::PollActiveSockets(std::unordered_map<uint32_t, int>& outPidConns) {
    DWORD sz = 0;
    GetExtendedTcpTable(nullptr, &sz, FALSE, AF_INET, TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
    if (sz > 0) {
        std::vector<BYTE> buf(sz);
        if (GetExtendedTcpTable(buf.data(), &sz, FALSE, AF_INET, TCP_TABLE_OWNER_PID_CONNECTIONS, 0) == NO_ERROR) {
            auto* tbl = reinterpret_cast<PMIB_TCPTABLE_OWNER_PID>(buf.data());
            for (DWORD i = 0; i < tbl->dwNumEntries; ++i) {
                const auto& r = tbl->table[i];
                if (r.dwState == MIB_TCP_STATE_ESTAB || r.dwState == MIB_TCP_STATE_SYN_SENT || r.dwState == MIB_TCP_STATE_SYN_RCVD) {
                    if (r.dwRemoteAddr != htonl(INADDR_LOOPBACK) && r.dwRemoteAddr != 0) outPidConns[r.dwOwningPid]++;
                }
            }
        }
    }
    sz = 0;
    GetExtendedTcpTable(nullptr, &sz, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
    if (sz > 0) {
        std::vector<BYTE> buf(sz);
        if (GetExtendedTcpTable(buf.data(), &sz, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_CONNECTIONS, 0) == NO_ERROR) {
            auto* tbl = reinterpret_cast<PMIB_TCP6TABLE_OWNER_PID>(buf.data());
            for (DWORD i = 0; i < tbl->dwNumEntries; ++i) {
                const auto& r = tbl->table[i];
                if (r.dwState == MIB_TCP_STATE_ESTAB || r.dwState == MIB_TCP_STATE_SYN_SENT) outPidConns[r.dwOwningPid]++;
            }
        }
    }
    sz = 0;
    GetExtendedUdpTable(nullptr, &sz, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0);
    if (sz > 0) {
        std::vector<BYTE> buf(sz);
        if (GetExtendedUdpTable(buf.data(), &sz, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0) == NO_ERROR) {
            auto* tbl = reinterpret_cast<PMIB_UDPTABLE_OWNER_PID>(buf.data());
            for (DWORD i = 0; i < tbl->dwNumEntries; ++i) {
                if (tbl->table[i].dwOwningPid > 4) outPidConns[tbl->table[i].dwOwningPid]++;
            }
        }
    }
}

NetworkMonitor::ProcessMeta NetworkMonitor::ResolveProcess(uint32_t pid) {
    if (pid == 0 || pid == 4) {
        ProcessMeta m;
        m.exeKey = L"system";
        m.displayNameEn = L"Windows System";
        m.displayNameFa = L"سیستم ویندوز (Kernel)";
        m.subtitle = L"System / Kernel";
        m.isService = true;
        return m;
    }

    auto svcIt = m_serviceMap.find(pid);
    ULONGLONG createTime = 0;
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    std::wstring exePath;
    if (hProc) {
        FILETIME ftC{}, ftE{}, ftK{}, ftU{};
        if (GetProcessTimes(hProc, &ftC, &ftE, &ftK, &ftU)) {
            createTime = (static_cast<ULONGLONG>(ftC.dwHighDateTime) << 32) | ftC.dwLowDateTime;
        }
        auto cached = m_procCache.find(pid);
        if (cached != m_procCache.end() && cached->second.createTime == createTime && svcIt == m_serviceMap.end()) {
            CloseHandle(hProc);
            return cached->second;
        }
        wchar_t pathBuf[MAX_PATH * 2]{};
        DWORD len = MAX_PATH * 2;
        if (QueryFullProcessImageNameW(hProc, 0, pathBuf, &len)) exePath.assign(pathBuf, len);
        CloseHandle(hProc);
    } else {
        auto cached = m_procCache.find(pid);
        if (cached != m_procCache.end()) return cached->second;
    }

    ProcessMeta meta;
    meta.createTime = createTime;
    meta.exePath = exePath;

    std::wstring fileName;
    if (!exePath.empty()) {
        auto slash = exePath.find_last_of(L"\\/");
        fileName = (slash == std::wstring::npos) ? exePath : exePath.substr(slash + 1);
    } else {
        wchar_t buf[32];
        swprintf_s(buf, L"pid_%u", pid);
        fileName = buf;
    }
    std::wstring lowerExe = ToLower(fileName);

    if (svcIt != m_serviceMap.end()) {
        std::wstring svcLow = ToLower(svcIt->second.first);
        meta.isService = true;
        meta.isWindowsUpdate = IsWindowsUpdateService(svcLow);
        meta.exeKey = L"svc:" + svcLow;
        meta.displayNameEn = FriendlyServiceName(svcIt->second.first, svcIt->second.second, Lang::EN);
        meta.displayNameFa = FriendlyServiceName(svcIt->second.first, svcIt->second.second, Lang::FA);
        meta.subtitle = fileName + L" • " + svcIt->second.first;
    } else {
        meta.isWindowsUpdate = IsWindowsUpdateExe(lowerExe);
        meta.isService = (lowerExe == L"svchost.exe" || meta.isWindowsUpdate || lowerExe == L"msmpeng.exe");
        meta.exeKey = lowerExe;
        std::wstring knownEn = FriendlyWellKnownName(lowerExe, Lang::EN);
        std::wstring knownFa = FriendlyWellKnownName(lowerExe, Lang::FA);
        std::wstring verDesc;
        if (knownEn.empty() && !exePath.empty()) QueryVersionString(exePath, verDesc);
        std::wstring baseName = fileName;
        auto dot = baseName.find_last_of(L'.');
        if (dot != std::wstring::npos) baseName = baseName.substr(0, dot);

        meta.displayNameEn = !knownEn.empty() ? knownEn : (!verDesc.empty() ? verDesc : baseName);
        meta.displayNameFa = !knownFa.empty() ? knownFa : meta.displayNameEn;
        meta.subtitle = fileName;
    }

    if (m_procCache.size() > 1024) m_procCache.clear();
    m_procCache[pid] = meta;
    return meta;
}

void NetworkMonitor::ApplyPerAppThrottlesLocked() {
    if (!m_isAdmin) return;
    bool globalThrottle = m_quotaThrottle.load();

    struct PendingFw {
        std::wstring key;
        std::wstring path;
        bool isSvc;
        bool outBlk;
        bool inBlk;
    };
    std::vector<PendingFw> updates;

    for (auto& kv : m_apps) {
        auto& a = kv.second;
        auto rIt = m_rules.find(kv.first);
        uint64_t dlCapBps = 0;
        uint64_t ulCapBps = 0;
        bool pinned = false;
        bool explicitBlk = false;

        if (rIt != m_rules.end()) {
            pinned = rIt->second.pinned;
            explicitBlk = rIt->second.blocked;
            dlCapBps = rIt->second.dlLimitKbps * 1024ULL;
            ulCapBps = rIt->second.ulLimitKbps * 1024ULL;
        }
        if (globalThrottle && !pinned && kv.first != L"system") {
            if (dlCapBps == 0 || dlCapBps > 128ULL * 1024ULL) dlCapBps = 128ULL * 1024ULL;
            if (ulCapBps == 0 || ulCapBps > 64ULL * 1024ULL) ulCapBps = 64ULL * 1024ULL;
        }

        if (explicitBlk || (dlCapBps == 0 && ulCapBps == 0)) {
            if (a.thrInActive || a.thrOutActive) {
                a.thrInActive = a.thrOutActive = false;
                if (rIt != m_rules.end()) rIt->second.throttledNow = false;
                updates.push_back({kv.first, a.exePath, a.isService, false, false});
            }
            continue;
        }

        bool wantInBlk = false;
        bool wantOutBlk = false;
        if (dlCapBps > 0) {
            a.dlBucketBytes = std::min<double>(a.dlBucketBytes + static_cast<double>(dlCapBps),
                                               static_cast<double>(dlCapBps) * 2.0);
            a.dlBucketBytes -= static_cast<double>(a.tickRx);
            if (a.dlBucketBytes < 0.0) {
                wantInBlk = true;
                wantOutBlk = true; // Pause TCP ACKs briefly so download slows smoothly
                if (a.dlBucketBytes < -static_cast<double>(dlCapBps) * 3.0) {
                    a.dlBucketBytes = -static_cast<double>(dlCapBps) * 3.0;
                }
            }
        }
        if (ulCapBps > 0) {
            a.ulBucketBytes = std::min<double>(a.ulBucketBytes + static_cast<double>(ulCapBps),
                                               static_cast<double>(ulCapBps) * 2.0);
            a.ulBucketBytes -= static_cast<double>(a.tickTx);
            if (a.ulBucketBytes < 0.0) {
                wantOutBlk = true;
                if (a.ulBucketBytes < -static_cast<double>(ulCapBps) * 3.0) {
                    a.ulBucketBytes = -static_cast<double>(ulCapBps) * 3.0;
                }
            }
        }

        if (rIt != m_rules.end()) rIt->second.throttledNow = (wantInBlk || wantOutBlk);
        if (wantInBlk != a.thrInActive || wantOutBlk != a.thrOutActive) {
            a.thrInActive = wantInBlk;
            a.thrOutActive = wantOutBlk;
            updates.push_back({kv.first, a.exePath, a.isService, wantOutBlk, wantInBlk});
        }
    }

    for (const auto& u : updates) {
        FirewallManager::SetAppThrottleBlocked(u.key, u.path, u.isSvc, u.outBlk, u.inBlk);
    }
}

void NetworkMonitor::PollLoop() {
    while (m_running.load()) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        if (!m_running.load()) break;

        uint64_t ifRx = 0, ifTx = 0;
        std::wstring adapter, ip;
        bool online = false;
        PollInterfaces(ifRx, ifTx, adapter, ip, online);

        std::unordered_map<uint32_t, int> pidConns;
        PollActiveSockets(pidConns);

        std::unordered_map<uint32_t, std::pair<uint64_t, uint64_t>> etwBatch;
        {
            std::lock_guard<std::mutex> lock(m_etwDeltaMutex);
            etwBatch.swap(m_etwPending);
        }

        std::lock_guard<std::mutex> lock(m_mutex);
        RefreshServicesMap();
        RollDayIfNeeded(TodayDateString());

        m_adapterName = adapter;
        m_localIp = ip;
        m_hasInternet = online;

        if (!m_monitoring.load()) {
            m_rxSpeed = m_txSpeed = 0;
            m_watchlistRxSpeed = m_watchlistTxSpeed = 0;
            m_rxHistory.erase(m_rxHistory.begin()); m_rxHistory.push_back(0);
            m_txHistory.erase(m_txHistory.begin()); m_txHistory.push_back(0);
            m_watchlistRxHistory.erase(m_watchlistRxHistory.begin()); m_watchlistRxHistory.push_back(0);
            m_watchlistTxHistory.erase(m_watchlistTxHistory.begin()); m_watchlistTxHistory.push_back(0);
            continue;
        }

        m_rxSpeed = ifRx;
        m_txSpeed = ifTx;
        m_sessionRx += ifRx;
        m_sessionTx += ifTx;
        m_todayRx += ifRx;
        m_todayTx += ifTx;
        m_weekRx += ifRx;
        m_weekTx += ifTx;
        m_monthRx += ifRx;
        m_monthTx += ifTx;
        m_sinceInstallRx += ifRx;
        m_sinceInstallTx += ifTx;

        m_rxHistory.erase(m_rxHistory.begin()); m_rxHistory.push_back(ifRx);
        m_txHistory.erase(m_txHistory.begin()); m_txHistory.push_back(ifTx);

        for (auto& kv : m_apps) {
            kv.second.tickRx = kv.second.tickTx = 0;
            kv.second.rxSpeed = kv.second.txSpeed = 0;
            kv.second.activeConns = 0;
        }

        for (const auto& kv : pidConns) {
            ProcessMeta meta = ResolveProcess(kv.first);
            auto& app = m_apps[meta.exeKey];
            if (app.exeKey.empty()) {
                app.exeKey = meta.exeKey;
                app.isService = meta.isService;
                app.isWindowsUpdate = meta.isWindowsUpdate;
            }
            app.displayNameEn = meta.displayNameEn;
            app.displayNameFa = meta.displayNameFa;
            app.subtitle = meta.subtitle;
            if (!meta.exePath.empty()) app.exePath = meta.exePath;
            app.lastPid = kv.first;
            app.activeConns += kv.second;
        }

        uint64_t wlRxTick = 0, wlTxTick = 0;
        for (const auto& kv : etwBatch) {
            uint64_t rx = kv.second.first;
            uint64_t tx = kv.second.second;
            if (rx == 0 && tx == 0) continue;
            ProcessMeta meta = ResolveProcess(kv.first);
            auto& app = m_apps[meta.exeKey];
            if (app.exeKey.empty()) {
                app.exeKey = meta.exeKey;
                app.isService = meta.isService;
                app.isWindowsUpdate = meta.isWindowsUpdate;
            }
            app.displayNameEn = meta.displayNameEn;
            app.displayNameFa = meta.displayNameFa;
            app.subtitle = meta.subtitle;
            if (!meta.exePath.empty()) app.exePath = meta.exePath;
            app.lastPid = kv.first;
            app.tickRx += rx;
            app.tickTx += tx;
            app.rxSpeed += rx;
            app.txSpeed += tx;
            app.sessionRx += rx;
            app.sessionTx += tx;
            app.todayRx += rx;
            app.todayTx += tx;
            app.weekRx += rx;
            app.weekTx += tx;
            app.monthRx += rx;
            app.monthTx += tx;
            app.sinceInstallRx += rx;
            app.sinceInstallTx += tx;

            auto rIt = m_rules.find(meta.exeKey);
            if (rIt != m_rules.end() && rIt->second.pinned) {
                wlRxTick += rx;
                wlTxTick += tx;
            }
        }

        m_watchlistRxSpeed = wlRxTick;
        m_watchlistTxSpeed = wlTxTick;
        m_watchlistSessionRx += wlRxTick;
        m_watchlistSessionTx += wlTxTick;
        m_watchlistTodayRx += wlRxTick;
        m_watchlistTodayTx += wlTxTick;
        m_watchlistMonthRx += wlRxTick;
        m_watchlistMonthTx += wlTxTick;
        m_watchlistRxHistory.erase(m_watchlistRxHistory.begin()); m_watchlistRxHistory.push_back(wlRxTick);
        m_watchlistTxHistory.erase(m_watchlistTxHistory.begin()); m_watchlistTxHistory.push_back(wlTxTick);

        ApplyPerAppThrottlesLocked();

        // Enforce socket termination for any blocked app that still holds residual active connections
        if (m_isAdmin) {
            std::vector<std::wstring> blockedWithConns;
            for (const auto& kv : m_apps) {
                auto rIt = m_rules.find(kv.first);
                if (rIt != m_rules.end() && rIt->second.blocked && (kv.second.activeConns > 0 || kv.second.tickRx > 0 || kv.second.tickTx > 0)) {
                    blockedWithConns.push_back(kv.first);
                }
            }
            for (const auto& bKey : blockedWithConns) {
                std::wstring p;
                std::vector<uint32_t> pids;
                FindExePathAndPids(bKey, p, pids);
                if (!pids.empty()) FirewallManager::KillConnectionsForPids(pids);
            }
        }

        if (++m_saveTickCounter >= 15 || (m_saveTickCounter == 3 && m_dailyMap.find(m_currentDate) == m_dailyMap.end())) {
            if (m_saveTickCounter >= 15) m_saveTickCounter = 0;
            SaveHistoryLocked();
        }
    }
}

void WINAPI NetworkMonitor::EtwEventCallback(void* eventRecord) {
    if (s_instance) s_instance->HandleEtwEvent(eventRecord);
}

void NetworkMonitor::HandleEtwEvent(void* rawRecord) {
    if (!m_monitoring.load()) return;
    auto* ev = reinterpret_cast<PEVENT_RECORD>(rawRecord);
    if (!ev) return;

    uint32_t key = (static_cast<uint32_t>(ev->EventHeader.EventDescriptor.Id) << 8) |
                   ev->EventHeader.EventDescriptor.Version;
    auto it = g_etwSchemas.find(key);
    if (it == g_etwSchemas.end()) it = g_etwSchemas.emplace(key, ResolveEtwSchema(ev)).first;
    const EtwEventSchema& schema = it->second;
    if (!schema.isSend && !schema.isRecv) return;

    uint32_t pid = 0, size = 0;
    if (schema.fastOffsets && ev->UserData &&
        ev->UserDataLength >= schema.pidOffset + 4 &&
        ev->UserDataLength >= schema.sizeOffset + 4) {
        const auto* data = reinterpret_cast<const BYTE*>(ev->UserData);
        std::memcpy(&pid, data + schema.pidOffset, 4);
        std::memcpy(&size, data + schema.sizeOffset, 4);
    } else {
        if (!ReadTdhUint32(ev, L"PID", pid) || !ReadTdhUint32(ev, L"size", size)) return;
    }
    if (size == 0) return;

    std::lock_guard<std::mutex> lock(m_etwDeltaMutex);
    auto& entry = m_etwPending[pid];
    if (schema.isRecv) entry.first += size;
    else entry.second += size;
}

void NetworkMonitor::StartEtwSession() {
    size_t propsSize = sizeof(EVENT_TRACE_PROPERTIES) + (wcslen(kEtwSessionName) + 1) * sizeof(wchar_t);
    std::vector<BYTE> buf(propsSize, 0);
    auto* props = reinterpret_cast<PEVENT_TRACE_PROPERTIES>(buf.data());
    props->Wnode.BufferSize = static_cast<ULONG>(propsSize);
    props->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    props->Wnode.ClientContext = 1;
    props->LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    props->BufferSize = 64;
    props->MinimumBuffers = 8;
    props->MaximumBuffers = 64;
    props->FlushTimer = 1;
    props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);

    ControlTraceW(0, kEtwSessionName, props, EVENT_TRACE_CONTROL_STOP);
    std::fill(buf.begin(), buf.end(), 0);
    props->Wnode.BufferSize = static_cast<ULONG>(propsSize);
    props->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    props->Wnode.ClientContext = 1;
    props->LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    props->BufferSize = 64;
    props->MinimumBuffers = 8;
    props->MaximumBuffers = 64;
    props->FlushTimer = 1;
    props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);

    TRACEHANDLE sessionHandle = 0;
    if (StartTraceW(&sessionHandle, kEtwSessionName, props) != ERROR_SUCCESS) {
        m_etwActive.store(false);
        return;
    }
    if (EnableTraceEx2(sessionHandle, &kKernelNetworkProviderGuid, EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                       TRACE_LEVEL_INFORMATION, 0x30, 0, 0, nullptr) != ERROR_SUCCESS) {
        ControlTraceW(sessionHandle, nullptr, props, EVENT_TRACE_CONTROL_STOP);
        m_etwActive.store(false);
        return;
    }
    m_etwSessionHandle = static_cast<uint64_t>(sessionHandle);

    EVENT_TRACE_LOGFILEW logfile{};
    logfile.LoggerName = const_cast<LPWSTR>(kEtwSessionName);
    logfile.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    logfile.EventRecordCallback = reinterpret_cast<PEVENT_RECORD_CALLBACK>(&NetworkMonitor::EtwEventCallback);

    TRACEHANDLE traceHandle = OpenTraceW(&logfile);
    if (traceHandle == INVALID_PROCESSTRACE_HANDLE) {
        StopEtwSession();
        return;
    }
    m_etwTraceHandle = static_cast<uint64_t>(traceHandle);
    m_etwActive.store(true);
    ProcessTrace(&traceHandle, 1, nullptr, nullptr);
    m_etwActive.store(false);
    CloseTrace(traceHandle);
    m_etwTraceHandle = 0;
}

void NetworkMonitor::StopEtwSession() {
    if (m_etwTraceHandle != 0) {
        CloseTrace(static_cast<TRACEHANDLE>(m_etwTraceHandle));
        m_etwTraceHandle = 0;
    }
    if (m_etwSessionHandle != 0) {
        size_t propsSize = sizeof(EVENT_TRACE_PROPERTIES) + (wcslen(kEtwSessionName) + 1) * sizeof(wchar_t);
        std::vector<BYTE> buf(propsSize, 0);
        auto* props = reinterpret_cast<PEVENT_TRACE_PROPERTIES>(buf.data());
        props->Wnode.BufferSize = static_cast<ULONG>(propsSize);
        props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
        ControlTraceW(static_cast<TRACEHANDLE>(m_etwSessionHandle), nullptr, props, EVENT_TRACE_CONTROL_STOP);
        m_etwSessionHandle = 0;
    }
}

static bool IsCleanIpv4(const std::string& s) {
    if (s.size() < 7 || s.size() > 15) return false;
    int dots = 0;
    for (char c : s) {
        if (c == '.') ++dots;
        else if (c < '0' || c > '9') return false;
    }
    return dots == 3;
}

static std::wstring FetchPublicIpv4FromHost(const wchar_t* host, const wchar_t* path) {
    HINTERNET hSession = WinHttpOpen(L"NetView/0.0.6", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    if (!hSession) return L"";
    WinHttpSetTimeouts(hSession, 2000, 2000, 2000, 2000);
    HINTERNET hConnect = WinHttpConnect(hSession, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); return L""; }
    HINTERNET hReq = WinHttpOpenRequest(hConnect, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    std::wstring res;
    if (hReq) {
        if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) &&
            WinHttpReceiveResponse(hReq, nullptr)) {
            char buf[64]{};
            DWORD read = 0;
            if (WinHttpReadData(hReq, buf, sizeof(buf) - 1, &read) && read > 0) {
                std::string raw(buf, read);
                while (!raw.empty() && (raw.back() == '\r' || raw.back() == '\n' || raw.back() == ' ')) raw.pop_back();
                if (IsCleanIpv4(raw)) res = Utf8ToWide(raw);
            }
        }
        WinHttpCloseHandle(hReq);
    }
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return res;
}

void NetworkMonitor::PublicIpLoop() {
    while (m_running.load()) {
        if (m_pubIpEnabled.load()) {
            std::wstring pub = FetchPublicIpv4FromHost(L"api.ipify.org", L"/");
            if (pub.empty() && m_running.load()) {
                pub = FetchPublicIpv4FromHost(L"ipv4.icanhazip.com", L"/");
            }
            if (!pub.empty()) {
                std::lock_guard<std::mutex> lk(m_pubIpMutex);
                m_publicIp = pub;
            }
        }
        std::unique_lock<std::mutex> lk(m_pubIpMutex);
        m_pubIpForceRefresh = false;
        m_pubIpCv.wait_for(lk, std::chrono::seconds(180), [&] {
            return !m_running.load() || m_pubIpForceRefresh;
        });
    }
}

void NetworkMonitor::EtwLoop() { StartEtwSession(); }

TrafficSnapshot NetworkMonitor::GetSnapshot(Lang lang, bool sortAsc) {
    std::lock_guard<std::mutex> lock(m_mutex);
    TrafficSnapshot snap;
    snap.rxSpeed = m_rxSpeed;
    snap.txSpeed = m_txSpeed;
    snap.sessionRx = m_sessionRx;
    snap.sessionTx = m_sessionTx;
    snap.todayRx = m_todayRx;
    snap.todayTx = m_todayTx;
    snap.weekRx = m_weekRx;
    snap.weekTx = m_weekTx;
    snap.monthRx = m_monthRx;
    snap.monthTx = m_monthTx;
    snap.sinceInstallRx = m_sinceInstallRx;
    snap.sinceInstallTx = m_sinceInstallTx;

    snap.watchlistRxSpeed = m_watchlistRxSpeed;
    snap.watchlistTxSpeed = m_watchlistTxSpeed;
    snap.watchlistSessionRx = m_watchlistSessionRx;
    snap.watchlistSessionTx = m_watchlistSessionTx;
    snap.watchlistTodayRx = m_watchlistTodayRx;
    snap.watchlistTodayTx = m_watchlistTodayTx;
    snap.watchlistMonthRx = m_watchlistMonthRx;
    snap.watchlistMonthTx = m_watchlistMonthTx;

    snap.installDate = m_installDate;
    snap.adapterName = m_adapterName;
    snap.localIp = m_localIp;
    {
        std::lock_guard<std::mutex> plk(m_pubIpMutex);
        snap.publicIp = m_publicIp;
    }
    snap.hasInternet = m_hasInternet;
    snap.etwActive = m_etwActive.load();
    snap.isAdmin = m_isAdmin;
    snap.ping = m_ping.GetStatus();
    snap.rxHistory = m_rxHistory;
    snap.txHistory = m_txHistory;
    snap.watchlistRxHistory = m_watchlistRxHistory;
    snap.watchlistTxHistory = m_watchlistTxHistory;

    snap.apps.reserve(m_apps.size());
    for (const auto& kv : m_apps) {
        const auto& a = kv.second;
        auto rIt = m_rules.find(kv.first);
        AppRule rule = (rIt != m_rules.end()) ? rIt->second : AppRule{};
        if (rule.pinned) snap.watchlistCount++;

        if (a.rxSpeed == 0 && a.txSpeed == 0 && a.todayRx == 0 && a.todayTx == 0 &&
            a.sinceInstallRx == 0 && a.sinceInstallTx == 0 && a.activeConns == 0 &&
            !rule.pinned && !rule.blocked && rule.dlLimitKbps == 0 && rule.ulLimitKbps == 0) {
            continue;
        }
        ProcessUsage p;
        p.pid = a.lastPid;
        p.exeKey = a.exeKey;
        p.displayName = (lang == Lang::FA) ? a.displayNameFa : a.displayNameEn;
        if (p.displayName.empty()) p.displayName = a.exeKey;
        p.subtitle = a.subtitle;
        p.exePath = a.exePath;
        p.isService = a.isService;
        p.isWindowsUpdate = a.isWindowsUpdate;
        p.isActiveNow = (a.rxSpeed > 0 || a.txSpeed > 0 || a.activeConns > 0);
        p.activeConns = a.activeConns;
        p.rxSpeed = a.rxSpeed;
        p.txSpeed = a.txSpeed;
        p.sessionRx = a.sessionRx;
        p.sessionTx = a.sessionTx;
        p.todayRx = a.todayRx;
        p.todayTx = a.todayTx;
        p.weekRx = a.weekRx;
        p.weekTx = a.weekTx;
        p.monthRx = a.monthRx;
        p.monthTx = a.monthTx;
        p.sinceInstallRx = a.sinceInstallRx;
        p.sinceInstallTx = a.sinceInstallTx;
        p.rule = rule;

        if (!a.isService || a.isWindowsUpdate) {
            snap.filteredRxSpeed += a.rxSpeed;
            snap.filteredTxSpeed += a.txSpeed;
        }
        snap.apps.push_back(std::move(p));
    }

    std::sort(snap.apps.begin(), snap.apps.end(), [sortAsc](const ProcessUsage& a, const ProcessUsage& b) {
        uint64_t totA = a.todayRx + a.todayTx;
        uint64_t totB = b.todayRx + b.todayTx;
        if (totA != totB) return sortAsc ? (totA < totB) : (totA > totB);
        uint64_t instA = a.sinceInstallRx + a.sinceInstallTx;
        uint64_t instB = b.sinceInstallRx + b.sinceInstallTx;
        if (instA != instB) return sortAsc ? (instA < instB) : (instA > instB);
        return a.exeKey < b.exeKey;
    });

    snap.daily.reserve(m_dailyMap.size() + 1);
    for (const auto& kv : m_dailyMap) {
        if (kv.first == m_currentDate) continue;
        snap.daily.push_back(kv.second);
    }
    snap.daily.push_back({m_currentDate, m_todayRx, m_todayTx});
    std::sort(snap.daily.begin(), snap.daily.end(),
              [](const DailyRecord& a, const DailyRecord& b) { return a.date > b.date; });

    return snap;
}

} // namespace nv
