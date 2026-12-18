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
#include <winver.h>

#include "net_monitor.h"

#include <fstream>
#include <sstream>
#include <cstring>

namespace nv {

static const GUID kKernelNetworkProviderGuid = {
    0x7dd42a49, 0x5329, 0x4832, { 0x8d, 0xfd, 0x43, 0xd9, 0x79, 0x15, 0x3a, 0x88 }
};
static const wchar_t* kEtwSessionName = L"NetViweKernelNetTrace";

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
    std::wstring h = ToLower(hay);
    std::wstring n = ToLower(needle);
    return h.find(n) != std::wstring::npos;
}

uint32_t FixedInTypeSize(USHORT inType) {
    switch (inType) {
        case 3:  case 4:  case 13: return 1;
        case 5:  case 6:  return 2;
        case 7:  case 8:  case 20: case 11: return 4;
        case 9:  case 10: case 21: case 12: case 17: return 8;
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
    ULONG status = TdhGetEventInformation(ev, 0, nullptr, nullptr, &bufSize);
    if (status == ERROR_INSUFFICIENT_BUFFER && bufSize > 0) {
        std::vector<BYTE> buf(bufSize);
        auto* info = reinterpret_cast<PTRACE_EVENT_INFO>(buf.data());
        if (TdhGetEventInformation(ev, 0, nullptr, info, &bufSize) == ERROR_SUCCESS) {
            if (!s.isSend && !s.isRecv && info->OpcodeNameOffset > 0) {
                const wchar_t* opName = reinterpret_cast<const wchar_t*>(buf.data() + info->OpcodeNameOffset);
                if (ContainsInsensitive(opName, L"Retransmit") || ContainsInsensitive(opName, L"Copy")) {
                    return s;
                }
                if (ContainsInsensitive(opName, L"Send")) s.isSend = true;
                else if (ContainsInsensitive(opName, L"Recv") || ContainsInsensitive(opName, L"Receive")) s.isRecv = true;
            }
            if (!s.isSend && !s.isRecv) return s;

            ULONG runningOffset = 0;
            bool offsetValid = true;
            bool gotPid = false, gotSize = false;
            for (ULONG i = 0; i < info->TopLevelPropertyCount; ++i) {
                const auto& prop = info->EventPropertyInfoArray[i];
                const wchar_t* pname = reinterpret_cast<const wchar_t*>(buf.data() + prop.NameOffset);
                if (prop.Flags & (PropertyStruct | PropertyParamCount | PropertyParamLength)) {
                    offsetValid = false;
                    break;
                }
                ULONG sz = FixedInTypeSize(prop.nonStructType.InType);
                if (sz == 0) {
                    offsetValid = false;
                    break;
                }
                if (wcscmp(pname, L"PID") == 0 && sz == 4 && offsetValid) {
                    s.pidOffset = runningOffset;
                    gotPid = true;
                } else if (wcscmp(pname, L"size") == 0 && sz == 4 && offsetValid) {
                    s.sizeOffset = runningOffset;
                    gotSize = true;
                }
                runningOffset += sz;
                if (gotPid && gotSize) {
                    s.fastOffsets = true;
                    break;
                }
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
                if (!desc.empty()) {
                    outDesc = desc;
                    return true;
                }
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

} // namespace

NetworkMonitor::NetworkMonitor() {
    m_rxHistory.assign(60, 0);
    m_txHistory.assign(60, 0);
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
    m_currentMonth = CurrentMonthPrefix();
    m_installDate = m_currentDate;
    LoadHistory();

    m_running = true;
    RefreshServicesMap();

    if (m_isAdmin) {
        m_etwThread = std::thread(&NetworkMonitor::EtwLoop, this);
    }
    m_pollThread = std::thread(&NetworkMonitor::PollLoop, this);
    return true;
}

void NetworkMonitor::Shutdown() {
    if (!m_running.exchange(false)) return;

    StopEtwSession();
    if (m_etwThread.joinable()) m_etwThread.join();
    if (m_pollThread.joinable()) m_pollThread.join();

    SaveState();
}

void NetworkMonitor::SetMonitoring(bool enabled) {
    m_monitoring.store(enabled);
    if (!enabled) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_rxSpeed = 0;
        m_txSpeed = 0;
        for (auto& kv : m_apps) {
            kv.second.rxSpeed = 0;
            kv.second.txSpeed = 0;
        }
    }
}

void NetworkMonitor::SaveState() {
    std::lock_guard<std::mutex> lock(m_mutex);
    SaveHistoryLocked();
}

void NetworkMonitor::ResetSinceInstallCounter() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_sinceInstallRx = 0;
    m_sinceInstallTx = 0;
    m_sessionRx = 0;
    m_sessionTx = 0;
    m_installDate = TodayDateString();
    for (auto& kv : m_apps) {
        kv.second.sinceInstallRx = 0;
        kv.second.sinceInstallTx = 0;
        kv.second.sessionRx = 0;
        kv.second.sessionTx = 0;
    }
    SaveHistoryLocked();
}

void NetworkMonitor::ResetHistory() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_sessionRx = 0;
    m_sessionTx = 0;
    m_todayRx = 0;
    m_todayTx = 0;
    m_monthRx = 0;
    m_monthTx = 0;
    m_sinceInstallRx = 0;
    m_sinceInstallTx = 0;
    m_installDate = TodayDateString();
    m_dailyMap.clear();
    m_apps.clear();
    m_rxHistory.assign(60, 0);
    m_txHistory.assign(60, 0);
    SaveHistoryLocked();
}

AppConfig NetworkMonitor::LoadConfig() {
    AppConfig cfg;
    std::wstring path = m_dataDir + L"\\settings.ini";
    std::ifstream in(WideToUtf8(path).c_str());
    if (!in.is_open()) return cfg;
    std::string line;
    while (std::getline(in, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        std::string v = line.substr(eq + 1);
        while (!v.empty() && (v.back() == '\r' || v.back() == '\n')) v.pop_back();
        if (k == "lang") cfg.lang = (v == "en") ? Lang::EN : Lang::FA;
        else if (k == "autostart") cfg.autoStart = (v != "0");
        else if (k == "show_widget") cfg.showWidget = (v != "0");
        else if (k == "show_taskbar_widget") cfg.showTaskbarWidget = (v != "0");
        else if (k == "widget_topmost") cfg.widgetTopMost = (v != "0");
        else if (k == "speed_bits") cfg.speedInBits = (v == "1");
        else if (k == "monitoring") cfg.monitoring = (v != "0");
        else if (k == "apps_wu_mode") cfg.appsAndWuOnlyMode = (v == "1");
        else if (k == "widget_x") cfg.widgetX = atoi(v.c_str());
        else if (k == "widget_y") cfg.widgetY = atoi(v.c_str());
        else if (k == "limit_enabled") cfg.limitEnabled = (v == "1");
        else if (k == "limit_bytes") {
            uint64_t lb = _strtoui64(v.c_str(), nullptr, 10);
            if (lb > 0) cfg.limitBytes = lb;
        }
        else if (k == "limit_unit_gb") cfg.limitUnitGb = (v != "0");
        else if (k == "auto_cutoff") cfg.autoCutoff = (v != "0");
        else if (k == "cutoff_active") cfg.cutoffActive = (v == "1");
    }
    return cfg;
}

void NetworkMonitor::SaveConfig(const AppConfig& cfg) {
    std::wstring tmp = m_dataDir + L"\\settings.ini.tmp";
    std::wstring dst = m_dataDir + L"\\settings.ini";
    {
        std::ofstream out(WideToUtf8(tmp).c_str(), std::ios::binary);
        if (!out.is_open()) return;
        out << "lang=" << (cfg.lang == Lang::EN ? "en" : "fa") << "\n";
        out << "autostart=" << (cfg.autoStart ? "1" : "0") << "\n";
        out << "show_widget=" << (cfg.showWidget ? "1" : "0") << "\n";
        out << "show_taskbar_widget=" << (cfg.showTaskbarWidget ? "1" : "0") << "\n";
        out << "widget_topmost=" << (cfg.widgetTopMost ? "1" : "0") << "\n";
        out << "speed_bits=" << (cfg.speedInBits ? "1" : "0") << "\n";
        out << "monitoring=" << (cfg.monitoring ? "1" : "0") << "\n";
        out << "apps_wu_mode=" << (cfg.appsAndWuOnlyMode ? "1" : "0") << "\n";
        out << "widget_x=" << cfg.widgetX << "\n";
        out << "widget_y=" << cfg.widgetY << "\n";
        out << "limit_enabled=" << (cfg.limitEnabled ? "1" : "0") << "\n";
        out << "limit_bytes=" << cfg.limitBytes << "\n";
        out << "limit_unit_gb=" << (cfg.limitUnitGb ? "1" : "0") << "\n";
        out << "auto_cutoff=" << (cfg.autoCutoff ? "1" : "0") << "\n";
        out << "cutoff_active=" << (cfg.cutoffActive ? "1" : "0") << "\n";
    }
    MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING);
}

void NetworkMonitor::LoadHistory() {
    m_dailyMap.clear();
    m_todayRx = m_todayTx = 0;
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
            if (lowKey.rfind(L"svc:", 0) == 0) {
                app.isWindowsUpdate = IsWindowsUpdateService(lowKey.substr(4));
            } else {
                app.isWindowsUpdate = IsWindowsUpdateExe(lowKey);
            }
            if (app.displayNameEn.empty()) app.displayNameEn = wname;
            if (app.displayNameFa.empty()) app.displayNameFa = wname;
            if (app.subtitle.empty()) app.subtitle = wkey;
            app.sinceInstallRx += rx;
            app.sinceInstallTx += tx;
            if (wdate.rfind(m_currentMonth, 0) == 0) {
                app.monthRx += rx;
                app.monthTx += tx;
            }
            if (wdate == m_currentDate) {
                app.todayRx += rx;
                app.todayTx += tx;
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
    m_todayRx = 0;
    m_todayTx = 0;
    std::wstring newMonth = CurrentMonthPrefix();
    bool monthChanged = (newMonth != m_currentMonth);
    m_currentMonth = newMonth;
    if (monthChanged) {
        m_monthRx = 0;
        m_monthTx = 0;
    }
    for (auto& kv : m_apps) {
        kv.second.todayRx = 0;
        kv.second.todayTx = 0;
        if (monthChanged) {
            kv.second.monthRx = 0;
            kv.second.monthTx = 0;
        }
    }
}

void NetworkMonitor::PollInterfaces(uint64_t& outRxDelta, uint64_t& outTxDelta,
                                    std::wstring& outAdapter, std::wstring& outIp, bool& outOnline) {
    outRxDelta = 0;
    outTxDelta = 0;
    outOnline = false;

    PMIB_IF_TABLE2 table = nullptr;
    if (GetIfTable2(&table) != NO_ERROR || !table) return;

    std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> cur;
    uint64_t bestLuid = 0;
    uint64_t bestTraffic = 0;
    std::wstring bestName;

    for (ULONG i = 0; i < table->NumEntries; ++i) {
        const MIB_IF_ROW2& row = table->Table[i];
        if (row.Type == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        if (row.Type == IF_TYPE_TUNNEL) continue;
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
                if (it == nextMap.end()) {
                    nextMap[pid] = {svcName, dispName};
                } else {
                    std::wstring lowNew = ToLower(svcName);
                    if (IsWindowsUpdateService(lowNew)) {
                        it->second = {svcName, dispName};
                    }
                }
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
                    if (r.dwRemoteAddr != htonl(INADDR_LOOPBACK) && r.dwRemoteAddr != 0) {
                        outPidConns[r.dwOwningPid]++;
                    }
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
                if (r.dwState == MIB_TCP_STATE_ESTAB || r.dwState == MIB_TCP_STATE_SYN_SENT) {
                    outPidConns[r.dwOwningPid]++;
                }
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
                if (tbl->table[i].dwOwningPid > 4) {
                    outPidConns[tbl->table[i].dwOwningPid]++;
                }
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
        if (QueryFullProcessImageNameW(hProc, 0, pathBuf, &len)) {
            exePath.assign(pathBuf, len);
        }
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
        if (knownEn.empty() && !exePath.empty()) {
            QueryVersionString(exePath, verDesc);
        }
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
            m_rxSpeed = 0;
            m_txSpeed = 0;
            m_rxHistory.erase(m_rxHistory.begin());
            m_rxHistory.push_back(0);
            m_txHistory.erase(m_txHistory.begin());
            m_txHistory.push_back(0);
            continue;
        }

        m_rxSpeed = ifRx;
        m_txSpeed = ifTx;
        m_sessionRx += ifRx;
        m_sessionTx += ifTx;
        m_todayRx += ifRx;
        m_todayTx += ifTx;
        m_monthRx += ifRx;
        m_monthTx += ifTx;
        m_sinceInstallRx += ifRx;
        m_sinceInstallTx += ifTx;

        m_rxHistory.erase(m_rxHistory.begin());
        m_rxHistory.push_back(ifRx);
        m_txHistory.erase(m_txHistory.begin());
        m_txHistory.push_back(ifTx);

        for (auto& kv : m_apps) {
            kv.second.tickRx = 0;
            kv.second.tickTx = 0;
            kv.second.rxSpeed = 0;
            kv.second.txSpeed = 0;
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
            app.monthRx += rx;
            app.monthTx += tx;
            app.sinceInstallRx += rx;
            app.sinceInstallTx += tx;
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
    if (it == g_etwSchemas.end()) {
        it = g_etwSchemas.emplace(key, ResolveEtwSchema(ev)).first;
    }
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

void NetworkMonitor::EtwLoop() {
    StartEtwSession();
}

TrafficSnapshot NetworkMonitor::GetSnapshot(Lang lang) {
    std::lock_guard<std::mutex> lock(m_mutex);
    TrafficSnapshot snap;
    snap.rxSpeed = m_rxSpeed;
    snap.txSpeed = m_txSpeed;
    snap.sessionRx = m_sessionRx;
    snap.sessionTx = m_sessionTx;
    snap.todayRx = m_todayRx;
    snap.todayTx = m_todayTx;
    snap.monthRx = m_monthRx;
    snap.monthTx = m_monthTx;
    snap.sinceInstallRx = m_sinceInstallRx;
    snap.sinceInstallTx = m_sinceInstallTx;
    snap.installDate = m_installDate;
    snap.adapterName = m_adapterName;
    snap.localIp = m_localIp;
    snap.hasInternet = m_hasInternet;
    snap.etwActive = m_etwActive.load();
    snap.isAdmin = m_isAdmin;
    snap.rxHistory = m_rxHistory;
    snap.txHistory = m_txHistory;

    snap.apps.reserve(m_apps.size());
    for (const auto& kv : m_apps) {
        const auto& a = kv.second;
        if (a.rxSpeed == 0 && a.txSpeed == 0 && a.todayRx == 0 && a.todayTx == 0 &&
            a.sinceInstallRx == 0 && a.sinceInstallTx == 0 && a.activeConns == 0) {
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
        p.monthRx = a.monthRx;
        p.monthTx = a.monthTx;
        p.sinceInstallRx = a.sinceInstallRx;
        p.sinceInstallTx = a.sinceInstallTx;

        if (!a.isService || a.isWindowsUpdate) {
            snap.filteredRxSpeed += a.rxSpeed;
            snap.filteredTxSpeed += a.txSpeed;
            snap.filteredToday += (a.todayRx + a.todayTx);
            snap.filteredSinceInstall += (a.sinceInstallRx + a.sinceInstallTx);
        }
        snap.apps.push_back(std::move(p));
    }

    std::sort(snap.apps.begin(), snap.apps.end(), [](const ProcessUsage& a, const ProcessUsage& b) {
        uint64_t spdA = a.rxSpeed + a.txSpeed;
        uint64_t spdB = b.rxSpeed + b.txSpeed;
        if (spdA != spdB) return spdA > spdB;
        uint64_t totA = a.sinceInstallRx + a.sinceInstallTx;
        uint64_t totB = b.sinceInstallRx + b.sinceInstallTx;
        if (totA != totB) return totA > totB;
        if (a.activeConns != b.activeConns) return a.activeConns > b.activeConns;
        return a.displayName < b.displayName;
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
