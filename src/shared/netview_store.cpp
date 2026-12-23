#include "netview_store.h"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace nv::cross {

static std::string TrimStr(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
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

static std::string EscapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else out.push_back(c);
    }
    return out;
}

static bool IsSafeHostToken(const std::string& host) {
    if (host.empty() || host.size() > 128) return false;
    for (char c : host) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '-' || c == ':';
        if (!ok) return false;
    }
    return true;
}

static int MeasurePingMs(const std::string& host) {
    if (!IsSafeHostToken(host)) return -1;
#ifdef __APPLE__
    std::string cmd = "/sbin/ping -n -c 1 -t 1 " + host + " 2>/dev/null";
#else
    std::string cmd = "ping -n -c 1 -W 1 " + host + " 2>/dev/null";
#endif
    FILE* fp = popen(cmd.c_str(), "r");
    if (!fp) return -1;
    char buf[512];
    int latency = -1;
    while (fgets(buf, sizeof(buf), fp)) {
        std::string line(buf);
        auto pos = line.find("time=");
        if (pos != std::string::npos) {
            double v = std::atof(line.c_str() + pos + 5);
            latency = std::max(1, static_cast<int>(std::round(v)));
            break;
        }
        pos = line.find("time<");
        if (pos != std::string::npos) {
            latency = 1;
            break;
        }
    }
    pclose(fp);
    return latency;
}

NetStore::NetStore()
    : m_rxHist(60, 0), m_txHist(60, 0), m_wlRxHist(60, 0), m_wlTxHist(60, 0) {}

NetStore::~NetStore() { Shutdown(); }

bool NetStore::Initialize(const std::string& dataDir, HttpGetFn httpGet) {
    m_dataDir = dataDir;
    m_httpGet = std::move(httpGet);
    std::error_code ec;
    std::filesystem::create_directories(m_dataDir, ec);

    m_currentDate = TodayDateString();
    m_currentWeek = CurrentWeekKey();
    m_currentMonth = CurrentMonthPrefix();
    m_installDate = m_currentDate;

    LoadRules();
    LoadHistory();

    m_running = true;
    m_pingThread = std::thread(&NetStore::PingLoop, this);
    m_pubIpThread = std::thread(&NetStore::PublicIpLoop, this);
    return true;
}

void NetStore::Shutdown() {
    if (!m_running.exchange(false)) return;
    {
        std::lock_guard<std::mutex> lk(m_pingMutex);
        m_pingDirty = true;
    }
    m_pingCv.notify_all();
    {
        std::lock_guard<std::mutex> lk(m_pubIpMutex);
        m_pubIpForce = true;
    }
    m_pubIpCv.notify_all();
    if (m_pingThread.joinable()) m_pingThread.join();
    if (m_pubIpThread.joinable()) m_pubIpThread.join();

    std::lock_guard<std::mutex> lk(m_mutex);
    SaveHistoryLocked();
    SaveRulesLocked();
}

AppConfig NetStore::LoadConfig() {
    AppConfig cfg;
    std::ifstream in(m_dataDir + "/settings.ini");
    if (!in.is_open()) return cfg;
    std::string line;
    bool hasWidgetMode = false;
    while (std::getline(in, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = TrimStr(line.substr(0, eq));
        std::string v = TrimStr(line.substr(eq + 1));
        if (k == "lang") cfg.lang = LangFromCode(v);
        else if (k == "autostart") cfg.autoStart = (v != "0");
        else if (k == "portable_mode") cfg.portableMode = (v == "1");
        else if (k == "hide_ip") cfg.hideIp = (v == "1");
        else if (k == "show_public_ip") cfg.showPublicIp = (v == "1");
        else if (k == "show_widget") cfg.showWidget = (v != "0");
        else if (k == "widget_mode") { cfg.widgetMode = static_cast<WidgetMode>(std::clamp(std::atoi(v.c_str()), 0, 2)); hasWidgetMode = true; }
        else if (k == "widget_watchlist" && !hasWidgetMode) cfg.widgetMode = (v == "1") ? WidgetMode::Watchlist : WidgetMode::All;
        else if (k == "show_taskbar_widget") cfg.showTaskbarWidget = (v != "0");
        else if (k == "widget_topmost") cfg.widgetTopMost = (v != "0");
        else if (k == "speed_bits") cfg.speedInBits = (v == "1");
        else if (k == "monitoring") cfg.monitoring = (v != "0");
        else if (k == "hotspot_mode") cfg.hotspotMode = (v == "1");
        else if (k == "apps_wu_mode") cfg.appsAndWuOnlyMode = (v == "1");
        else if (k == "app_sort_asc") cfg.appSortAsc = (v == "1");
        else if (k == "widget_x") cfg.widgetX = std::atoi(v.c_str());
        else if (k == "widget_y") cfg.widgetY = std::atoi(v.c_str());
        else if (k == "limit_enabled") cfg.limitEnabled = (v == "1");
        else if (k == "quota_period") cfg.quotaPeriod = static_cast<QuotaPeriod>(std::clamp(std::atoi(v.c_str()), 0, 3));
        else if (k == "quota_action") cfg.quotaAction = static_cast<QuotaAction>(std::clamp(std::atoi(v.c_str()), 0, 3));
        else if (k == "quota_sched") cfg.quotaResetSchedule = static_cast<QuotaPeriod>(std::clamp(std::atoi(v.c_str()), 0, 3));
        else if (k == "limit_bytes") {
            uint64_t lb = std::strtoull(v.c_str(), nullptr, 10);
            if (lb > 0) cfg.limitBytes = lb;
        }
        else if (k == "limit_unit_gb") cfg.limitUnitGb = (v != "0");
        else if (k == "cutoff_active") cfg.cutoffActive = (v == "1");
        else if (k == "last_quota_reset") cfg.lastQuotaResetKey = v;
        else if (k == "reset_hotkey") cfg.resetHotkey = static_cast<HotkeyMode>(std::clamp(std::atoi(v.c_str()), 0, 2));
        else if (k == "ping_enabled") cfg.pingEnabled = (v != "0");
        else if (k == "ping_targets") {
            cfg.pingTargets.clear();
            std::stringstream ss(v);
            std::string item;
            while (std::getline(ss, item, '|')) {
                if (!item.empty()) cfg.pingTargets.push_back(item);
            }
        }
        else if (k == "ping_primary") cfg.primaryPingIdx = std::max(0, std::atoi(v.c_str()));
        else if (k == "ping_interval") cfg.pingIntervalSec = std::clamp(std::atoi(v.c_str()), 1, 10);
        else if (k == "tb_ping") cfg.tbShowPing = (v != "0");
        else if (k == "tb_ping_slider") cfg.tbPingSlider = (v != "0");
        else if (k == "tb_dl") cfg.tbShowDl = (v != "0");
        else if (k == "tb_ul") cfg.tbShowUl = (v != "0");
        else if (k == "tb_data") cfg.tbShowData = (v != "0");
        else if (k == "tb_source") cfg.tbDataSource = static_cast<TaskbarDataSource>(std::clamp(std::atoi(v.c_str()), 0, 2));
    }
    return cfg;
}

void NetStore::SaveConfig(const AppConfig& cfg) {
    std::string tmp = m_dataDir + "/settings.ini.tmp";
    std::string dst = m_dataDir + "/settings.ini";
    {
        std::ofstream out(tmp, std::ios::binary);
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
        out << "last_quota_reset=" << cfg.lastQuotaResetKey << "\n";
        out << "reset_hotkey=" << static_cast<int>(cfg.resetHotkey) << "\n";
        out << "ping_enabled=" << (cfg.pingEnabled ? "1" : "0") << "\n";
        out << "ping_targets=";
        for (size_t i = 0; i < cfg.pingTargets.size(); ++i) {
            if (i > 0) out << "|";
            out << cfg.pingTargets[i];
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
    std::error_code ec;
    std::filesystem::rename(tmp, dst, ec);
}

void NetStore::ConfigurePing(bool enabled, const std::vector<std::string>& targets, int primaryIdx, int intervalSec) {
    std::lock_guard<std::mutex> lk(m_pingMutex);
    m_pingEnabled = enabled;
    m_pingTargets = targets;
    m_primaryPingIdx = m_pingTargets.empty() ? 0 : std::clamp(primaryIdx, 0, static_cast<int>(m_pingTargets.size()) - 1);
    m_pingInterval = std::clamp(intervalSec, 1, 30);
    m_pingDirty = true;
    if (!m_pingEnabled || m_pingTargets.empty()) {
        m_pingStatus.health = PingHealth::Disabled;
        m_pingStatus.latencyMs = -1;
        m_pingStatus.targets.clear();
        for (size_t i = 0; i < m_pingTargets.size(); ++i) {
            m_pingStatus.targets.push_back({m_pingTargets[i], PingHealth::Disabled, -1, static_cast<int>(i) == m_primaryPingIdx});
        }
    }
    m_pingCv.notify_all();
}

void NetStore::SetPublicIpEnabled(bool enabled) {
    bool prev = m_pubIpEnabled.exchange(enabled);
    if (enabled && !prev) {
        {
            std::lock_guard<std::mutex> lk(m_pubIpMutex);
            m_pubIpForce = true;
        }
        m_pubIpCv.notify_all();
    }
}

void NetStore::SetMonitoring(bool enabled) {
    m_monitoring.store(enabled);
    if (!enabled) {
        std::lock_guard<std::mutex> lk(m_mutex);
        m_rxSpeed = m_txSpeed = 0;
        m_wlRxSpeed = m_wlTxSpeed = 0;
        for (auto& kv : m_apps) { kv.second.rxSpeed = 0; kv.second.txSpeed = 0; }
    }
}

void NetStore::PingLoop() {
    while (m_running.load()) {
        bool enabled = false;
        std::vector<std::string> targets;
        int primaryIdx = 0;
        int interval = 2;
        {
            std::lock_guard<std::mutex> lk(m_pingMutex);
            enabled = m_pingEnabled;
            targets = m_pingTargets;
            primaryIdx = m_primaryPingIdx;
            interval = m_pingInterval;
            m_pingDirty = false;
        }
        if (!enabled || targets.empty()) {
            std::unique_lock<std::mutex> lk(m_pingMutex);
            m_pingCv.wait_for(lk, std::chrono::seconds(2), [&] { return !m_running.load() || m_pingDirty; });
            continue;
        }
        PingStatus next;
        for (size_t i = 0; i < targets.size() && m_running.load(); ++i) {
            int ms = MeasurePingMs(targets[i]);
            PingHealth h = (ms < 0) ? PingHealth::Offline : (ms >= 150 ? PingHealth::HighLatency : PingHealth::Online);
            next.targets.push_back({targets[i], h, ms, static_cast<int>(i) == primaryIdx});
        }
        if (!next.targets.empty()) {
            int p = std::clamp(primaryIdx, 0, static_cast<int>(next.targets.size()) - 1);
            next.health = next.targets[p].health;
            next.latencyMs = next.targets[p].latencyMs;
            next.primaryHost = next.targets[p].host;
        }
        {
            std::lock_guard<std::mutex> lk(m_pingMutex);
            m_pingStatus = std::move(next);
        }
        std::unique_lock<std::mutex> lk(m_pingMutex);
        m_pingCv.wait_for(lk, std::chrono::seconds(interval), [&] { return !m_running.load() || m_pingDirty; });
    }
}

void NetStore::PublicIpLoop() {
    while (m_running.load()) {
        if (m_pubIpEnabled.load() && m_httpGet) {
            std::string ip = TrimStr(m_httpGet("https://api.ipify.org"));
            if (!IsCleanIpv4(ip) && m_running.load()) {
                ip = TrimStr(m_httpGet("https://ipv4.icanhazip.com"));
            }
            if (IsCleanIpv4(ip)) {
                std::lock_guard<std::mutex> lk(m_pubIpMutex);
                m_publicIp = ip;
            }
        }
        std::unique_lock<std::mutex> lk(m_pubIpMutex);
        m_pubIpForce = false;
        m_pubIpCv.wait_for(lk, std::chrono::seconds(180), [&] { return !m_running.load() || m_pubIpForce; });
    }
}

void NetStore::LoadRules() {
    std::ifstream in(m_dataDir + "/rules.tsv");
    if (!in.is_open()) return;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string key, pinS, blkS, dlS, ulS, pathS;
        if (!std::getline(iss, key, '\t')) continue;
        std::getline(iss, pinS, '\t');
        std::getline(iss, blkS, '\t');
        std::getline(iss, dlS, '\t');
        std::getline(iss, ulS, '\t');
        std::getline(iss, pathS, '\t');
        AppRule r;
        r.pinned = (pinS == "1");
        r.blocked = (blkS == "1");
        r.dlLimitKbps = std::strtoull(dlS.c_str(), nullptr, 10);
        r.ulLimitKbps = std::strtoull(ulS.c_str(), nullptr, 10);
        r.exePath = TrimStr(pathS);
        m_rules[key] = r;
    }
}

void NetStore::SaveRulesLocked() const {
    std::string tmp = m_dataDir + "/rules.tsv.tmp";
    std::string dst = m_dataDir + "/rules.tsv";
    {
        std::ofstream out(tmp, std::ios::binary);
        if (!out.is_open()) return;
        out << "# exe_key\tpinned\tblocked\tdl_kbps\tul_kbps\texe_path\n";
        for (const auto& kv : m_rules) {
            const auto& r = kv.second;
            if (!r.pinned && !r.blocked && r.dlLimitKbps == 0 && r.ulLimitKbps == 0) continue;
            out << kv.first << "\t" << (r.pinned ? "1" : "0") << "\t" << (r.blocked ? "1" : "0")
                << "\t" << r.dlLimitKbps << "\t" << r.ulLimitKbps << "\t" << r.exePath << "\n";
        }
    }
    std::error_code ec;
    std::filesystem::rename(tmp, dst, ec);
}

void NetStore::LoadHistory() {
    std::ifstream in(m_dataDir + "/usage_history.tsv");
    if (in.is_open()) {
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream iss(line);
            std::string tag, a, b;
            if (!(iss >> tag >> a >> b)) continue;
            if (tag == "INSTALL_DATE") m_installDate = a;
            else if (tag == "SINCE_INSTALL") {
                m_sinceInstallRx = std::strtoull(a.c_str(), nullptr, 10);
                m_sinceInstallTx = std::strtoull(b.c_str(), nullptr, 10);
            } else {
                uint64_t rx = std::strtoull(a.c_str(), nullptr, 10);
                uint64_t tx = std::strtoull(b.c_str(), nullptr, 10);
                m_dailyMap[tag] = {tag, rx, tx};
                if (tag == m_currentDate) { m_todayRx = rx; m_todayTx = tx; }
                if (tag.rfind(m_currentMonth, 0) == 0) { m_monthRx += rx; m_monthTx += tx; }
            }
        }
        m_weekRx = m_todayRx;
        m_weekTx = m_todayTx;
    }

    std::ifstream ain(m_dataDir + "/app_history.tsv");
    if (ain.is_open()) {
        std::string line;
        while (std::getline(ain, line)) {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream iss(line);
            std::string key, disp, todayDate, sRx, sTx, tRx, tTx, mRx, mTx;
            if (!std::getline(iss, key, '\t')) continue;
            std::getline(iss, disp, '\t');
            std::getline(iss, todayDate, '\t');
            std::getline(iss, sRx, '\t');
            std::getline(iss, sTx, '\t');
            std::getline(iss, tRx, '\t');
            std::getline(iss, tTx, '\t');
            std::getline(iss, mRx, '\t');
            std::getline(iss, mTx, '\t');
            auto& rec = m_apps[key];
            rec.exeKey = key;
            rec.displayName = disp.empty() ? key : disp;
            rec.sinceInstallRx = std::strtoull(sRx.c_str(), nullptr, 10);
            rec.sinceInstallTx = std::strtoull(sTx.c_str(), nullptr, 10);
            if (todayDate == m_currentDate) {
                rec.todayRx = std::strtoull(tRx.c_str(), nullptr, 10);
                rec.todayTx = std::strtoull(tTx.c_str(), nullptr, 10);
            }
            if (todayDate.rfind(m_currentMonth, 0) == 0) {
                rec.monthRx = std::strtoull(mRx.c_str(), nullptr, 10);
                rec.monthTx = std::strtoull(mTx.c_str(), nullptr, 10);
            }
            rec.weekRx = rec.todayRx;
            rec.weekTx = rec.todayTx;
        }
    }
}

void NetStore::SaveHistoryLocked() const {
    {
        std::string tmp = m_dataDir + "/usage_history.tsv.tmp";
        std::string dst = m_dataDir + "/usage_history.tsv";
        std::ofstream out(tmp, std::ios::binary);
        if (out.is_open()) {
            out << "# NetView Usage History\n";
            out << "INSTALL_DATE " << m_installDate << " 0\n";
            out << "SINCE_INSTALL " << m_sinceInstallRx << " " << m_sinceInstallTx << "\n";
            for (const auto& kv : m_dailyMap) {
                if (kv.first == m_currentDate) continue;
                out << kv.first << " " << kv.second.rxBytes << " " << kv.second.txBytes << "\n";
            }
            out << m_currentDate << " " << m_todayRx << " " << m_todayTx << "\n";
        }
        out.close();
        std::error_code ec;
        std::filesystem::rename(tmp, dst, ec);
    }
    {
        std::string tmp = m_dataDir + "/app_history.tsv.tmp";
        std::string dst = m_dataDir + "/app_history.tsv";
        std::ofstream out(tmp, std::ios::binary);
        if (out.is_open()) {
            out << "# key\tname\tdate\tsince_rx\tsince_tx\ttoday_rx\ttoday_tx\tmonth_rx\tmonth_tx\n";
            for (const auto& kv : m_apps) {
                const auto& a = kv.second;
                if (a.sinceInstallRx == 0 && a.sinceInstallTx == 0 && a.todayRx == 0 && a.todayTx == 0) continue;
                out << a.exeKey << "\t" << a.displayName << "\t" << m_currentDate << "\t"
                    << a.sinceInstallRx << "\t" << a.sinceInstallTx << "\t"
                    << a.todayRx << "\t" << a.todayTx << "\t"
                    << a.monthRx << "\t" << a.monthTx << "\n";
            }
        }
        out.close();
        std::error_code ec;
        std::filesystem::rename(tmp, dst, ec);
    }
}

void NetStore::RollDayIfNeededLocked(const std::string& today) {
    if (today == m_currentDate) return;
    m_dailyMap[m_currentDate] = {m_currentDate, m_todayRx, m_todayTx};
    m_currentDate = today;
    m_todayRx = m_todayTx = 0;
    m_wlTodayRx = m_wlTodayTx = 0;
    std::string mp = CurrentMonthPrefix();
    if (mp != m_currentMonth) {
        m_currentMonth = mp;
        m_monthRx = m_monthTx = 0;
        m_wlMonthRx = m_wlMonthTx = 0;
        for (auto& kv : m_apps) { kv.second.monthRx = 0; kv.second.monthTx = 0; }
    }
    std::string wk = CurrentWeekKey();
    if (wk != m_currentWeek) {
        m_currentWeek = wk;
        m_weekRx = m_weekTx = 0;
        for (auto& kv : m_apps) { kv.second.weekRx = 0; kv.second.weekTx = 0; }
    }
    for (auto& kv : m_apps) { kv.second.todayRx = 0; kv.second.todayTx = 0; }
}

void NetStore::IngestSample(const SystemSample& sample) {
    std::lock_guard<std::mutex> lk(m_mutex);
    RollDayIfNeededLocked(TodayDateString());

    m_adapterName = sample.adapterName;
    m_localIp = sample.localIp;
    m_hasInternet = sample.hasInternet;
    m_exactPerApp = sample.exactPerApp;
    m_isAdmin = sample.isAdmin;

    for (auto& kv : m_apps) {
        kv.second.rxSpeed = 0;
        kv.second.txSpeed = 0;
        kv.second.activeConns = 0;
    }

    if (!m_monitoring.load()) {
        m_rxSpeed = m_txSpeed = 0;
        m_wlRxSpeed = m_wlTxSpeed = 0;
        m_rxHist.erase(m_rxHist.begin()); m_rxHist.push_back(0);
        m_txHist.erase(m_txHist.begin()); m_txHist.push_back(0);
        m_wlRxHist.erase(m_wlRxHist.begin()); m_wlRxHist.push_back(0);
        m_wlTxHist.erase(m_wlTxHist.begin()); m_wlTxHist.push_back(0);
        return;
    }

    m_rxSpeed = sample.rxSpeed;
    m_txSpeed = sample.txSpeed;
    m_sessionRx += sample.rxSpeed;
    m_sessionTx += sample.txSpeed;
    m_todayRx += sample.rxSpeed;
    m_todayTx += sample.txSpeed;
    m_weekRx += sample.rxSpeed;
    m_weekTx += sample.txSpeed;
    m_monthRx += sample.rxSpeed;
    m_monthTx += sample.txSpeed;
    m_sinceInstallRx += sample.rxSpeed;
    m_sinceInstallTx += sample.txSpeed;

    uint64_t wlRx = 0, wlTx = 0;
    for (const auto& a : sample.apps) {
        auto& rec = m_apps[a.exeKey];
        rec.exeKey = a.exeKey;
        rec.displayName = a.displayName.empty() ? a.exeKey : a.displayName;
        rec.subtitle = a.exeKey;
        if (!a.exePath.empty()) rec.exePath = a.exePath;
        rec.isService = a.isService;
        rec.lastPid = a.pid;
        rec.activeConns = a.activeConns;
        rec.rxSpeed = a.rxSpeed;
        rec.txSpeed = a.txSpeed;
        rec.sessionRx += a.rxDelta;
        rec.sessionTx += a.txDelta;
        rec.todayRx += a.rxDelta;
        rec.todayTx += a.txDelta;
        rec.weekRx += a.rxDelta;
        rec.weekTx += a.txDelta;
        rec.monthRx += a.rxDelta;
        rec.monthTx += a.txDelta;
        rec.sinceInstallRx += a.rxDelta;
        rec.sinceInstallTx += a.txDelta;

        auto rIt = m_rules.find(a.exeKey);
        if (rIt != m_rules.end() && rIt->second.pinned) {
            wlRx += a.rxSpeed;
            wlTx += a.txSpeed;
            m_wlSessionRx += a.rxDelta;
            m_wlSessionTx += a.txDelta;
            m_wlTodayRx += a.rxDelta;
            m_wlTodayTx += a.txDelta;
            m_wlMonthRx += a.rxDelta;
            m_wlMonthTx += a.txDelta;
        }
    }
    m_wlRxSpeed = wlRx;
    m_wlTxSpeed = wlTx;

    m_rxHist.erase(m_rxHist.begin()); m_rxHist.push_back(m_rxSpeed);
    m_txHist.erase(m_txHist.begin()); m_txHist.push_back(m_txSpeed);
    m_wlRxHist.erase(m_wlRxHist.begin()); m_wlRxHist.push_back(wlRx);
    m_wlTxHist.erase(m_wlTxHist.begin()); m_wlTxHist.push_back(wlTx);

    if (++m_saveTick >= 10) {
        m_saveTick = 0;
        SaveHistoryLocked();
    }
}

TrafficSnapshot NetStore::GetSnapshot(bool sortAsc, uint32_t pingSliderStep) {
    std::lock_guard<std::mutex> lk(m_mutex);
    TrafficSnapshot snap;
    snap.rxSpeed = m_rxSpeed; snap.txSpeed = m_txSpeed;
    snap.sessionRx = m_sessionRx; snap.sessionTx = m_sessionTx;
    snap.todayRx = m_todayRx; snap.todayTx = m_todayTx;
    snap.weekRx = m_weekRx; snap.weekTx = m_weekTx;
    snap.monthRx = m_monthRx; snap.monthTx = m_monthTx;
    snap.sinceInstallRx = m_sinceInstallRx; snap.sinceInstallTx = m_sinceInstallTx;

    snap.watchlistRxSpeed = m_wlRxSpeed; snap.watchlistTxSpeed = m_wlTxSpeed;
    snap.watchlistSessionRx = m_wlSessionRx; snap.watchlistSessionTx = m_wlSessionTx;
    snap.watchlistTodayRx = m_wlTodayRx; snap.watchlistTodayTx = m_wlTodayTx;
    snap.watchlistMonthRx = m_wlMonthRx; snap.watchlistMonthTx = m_wlMonthTx;

    snap.installDate = m_installDate;
    snap.adapterName = m_adapterName;
    snap.localIp = m_localIp;
    {
        std::lock_guard<std::mutex> plk(m_pubIpMutex);
        snap.publicIp = m_publicIp;
    }
    snap.hasInternet = m_hasInternet;
    snap.etwActive = m_exactPerApp;
    snap.isAdmin = m_isAdmin;
    snap.pingSliderStep = pingSliderStep;
    {
        std::lock_guard<std::mutex> pik(m_pingMutex);
        snap.ping = m_pingStatus;
    }
    snap.rxHistory = m_rxHist;
    snap.txHistory = m_txHist;
    snap.watchlistRxHistory = m_wlRxHist;
    snap.watchlistTxHistory = m_wlTxHist;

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
        p.displayName = a.displayName;
        p.subtitle = a.subtitle;
        p.exePath = !a.exePath.empty() ? a.exePath : rule.exePath;
        p.isService = a.isService;
        p.isWindowsUpdate = a.isWindowsUpdate;
        p.isActiveNow = (a.rxSpeed > 0 || a.txSpeed > 0 || a.activeConns > 0);
        p.activeConns = a.activeConns;
        p.rxSpeed = a.rxSpeed; p.txSpeed = a.txSpeed;
        p.sessionRx = a.sessionRx; p.sessionTx = a.sessionTx;
        p.todayRx = a.todayRx; p.todayTx = a.todayTx;
        p.weekRx = a.weekRx; p.weekTx = a.weekTx;
        p.monthRx = a.monthRx; p.monthTx = a.monthTx;
        p.sinceInstallRx = a.sinceInstallRx; p.sinceInstallTx = a.sinceInstallTx;
        p.rule = rule;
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

    for (const auto& kv : m_dailyMap) {
        if (kv.first != m_currentDate) snap.daily.push_back(kv.second);
    }
    snap.daily.push_back({m_currentDate, m_todayRx, m_todayTx});
    std::sort(snap.daily.begin(), snap.daily.end(), [](const DailyRecord& a, const DailyRecord& b) { return a.date > b.date; });
    return snap;
}

void NetStore::SetAppPinned(const std::string& exeKey, bool pinned) {
    std::lock_guard<std::mutex> lk(m_mutex);
    m_rules[exeKey].pinned = pinned;
    SaveRulesLocked();
}

void NetStore::SetAppBlocked(const std::string& exeKey, bool blocked, const std::string& exePath) {
    std::lock_guard<std::mutex> lk(m_mutex);
    m_rules[exeKey].blocked = blocked;
    if (!exePath.empty()) m_rules[exeKey].exePath = exePath;
    if (blocked && m_apps.find(exeKey) == m_apps.end()) {
        auto& rec = m_apps[exeKey];
        rec.exeKey = exeKey;
        rec.displayName = exeKey;
        rec.exePath = exePath;
    }
    SaveRulesLocked();
}

void NetStore::SetAppSpeedLimit(const std::string& exeKey, uint64_t dlKbps, uint64_t ulKbps) {
    std::lock_guard<std::mutex> lk(m_mutex);
    m_rules[exeKey].dlLimitKbps = dlKbps;
    m_rules[exeKey].ulLimitKbps = ulKbps;
    SaveRulesLocked();
}

void NetStore::ClearAllAppRules() {
    std::lock_guard<std::mutex> lk(m_mutex);
    for (auto& kv : m_rules) { kv.second.blocked = false; kv.second.dlLimitKbps = 0; kv.second.ulLimitKbps = 0; }
    SaveRulesLocked();
}

void NetStore::ResetSessionCounter() {
    std::lock_guard<std::mutex> lk(m_mutex);
    m_sessionRx = m_sessionTx = 0;
    for (auto& kv : m_apps) { kv.second.sessionRx = 0; kv.second.sessionTx = 0; }
}

void NetStore::ResetTodayCounter() {
    std::lock_guard<std::mutex> lk(m_mutex);
    m_todayRx = m_todayTx = 0;
    for (auto& kv : m_apps) { kv.second.todayRx = 0; kv.second.todayTx = 0; }
    SaveHistoryLocked();
}

void NetStore::ResetMonthCounter() {
    std::lock_guard<std::mutex> lk(m_mutex);
    m_monthRx = m_monthTx = 0;
    for (auto& kv : m_apps) { kv.second.monthRx = 0; kv.second.monthTx = 0; }
    SaveHistoryLocked();
}

void NetStore::ResetWatchlistCounters() {
    std::lock_guard<std::mutex> lk(m_mutex);
    m_wlSessionRx = m_wlSessionTx = 0;
    m_wlTodayRx = m_wlTodayTx = 0;
    m_wlMonthRx = m_wlMonthTx = 0;
}

void NetStore::ResetAllCounters() {
    std::lock_guard<std::mutex> lk(m_mutex);
    m_sessionRx = m_sessionTx = m_todayRx = m_todayTx = m_weekRx = m_weekTx = m_monthRx = m_monthTx = 0;
    m_sinceInstallRx = m_sinceInstallTx = 0;
    m_wlSessionRx = m_wlSessionTx = m_wlTodayRx = m_wlTodayTx = m_wlMonthRx = m_wlMonthTx = 0;
    m_dailyMap.clear();
    m_apps.clear();
    SaveHistoryLocked();
}

bool NetStore::ExportReportCsv(const std::string& filePath, HistoryPeriod period) const {
    std::lock_guard<std::mutex> lk(m_mutex);
    std::ofstream out(filePath, std::ios::binary);
    if (!out.is_open()) return false;
    out << "App,Key,Period,DownloadBytes,UploadBytes,TotalBytes\n";
    const char* pName = (period == HistoryPeriod::Daily) ? "Daily" : (period == HistoryPeriod::Weekly ? "Weekly" : "Monthly");
    for (const auto& kv : m_apps) {
        const auto& a = kv.second;
        uint64_t rx = a.todayRx, tx = a.todayTx;
        if (period == HistoryPeriod::Weekly) { rx = a.weekRx; tx = a.weekTx; }
        else if (period == HistoryPeriod::Monthly) { rx = a.monthRx; tx = a.monthTx; }
        if (rx == 0 && tx == 0) continue;
        out << "\"" << a.displayName << "\",\"" << a.exeKey << "\"," << pName << "," << rx << "," << tx << "," << (rx + tx) << "\n";
    }
    return true;
}

bool NetStore::ExportReportJson(const std::string& filePath, HistoryPeriod period) const {
    std::lock_guard<std::mutex> lk(m_mutex);
    std::ofstream out(filePath, std::ios::binary);
    if (!out.is_open()) return false;
    const char* pName = (period == HistoryPeriod::Daily) ? "Daily" : (period == HistoryPeriod::Weekly ? "Weekly" : "Monthly");
    out << "{\n  \"app\": \"NetView\",\n  \"version\": \"" << kAppVersion << "\",\n  \"period\": \"" << pName << "\",\n  \"apps\": [\n";
    bool first = true;
    for (const auto& kv : m_apps) {
        const auto& a = kv.second;
        uint64_t rx = a.todayRx, tx = a.todayTx;
        if (period == HistoryPeriod::Weekly) { rx = a.weekRx; tx = a.weekTx; }
        else if (period == HistoryPeriod::Monthly) { rx = a.monthRx; tx = a.monthTx; }
        if (rx == 0 && tx == 0) continue;
        if (!first) out << ",\n";
        first = false;
        out << "    {\"name\": \"" << EscapeJson(a.displayName) << "\", \"key\": \"" << EscapeJson(a.exeKey)
            << "\", \"downloadBytes\": " << rx << ", \"uploadBytes\": " << tx << ", \"totalBytes\": " << (rx + tx) << "}";
    }
    out << "\n  ]\n}\n";
    return true;
}

void NetStore::CheckUpdatesAsync(const std::string& preferredAssetSuffix) {
    {
        std::lock_guard<std::mutex> lk(m_updMutex);
        if (m_updInfo.state == UpdateState::Checking) return;
        m_updInfo.state = UpdateState::Checking;
    }
    std::thread([this, preferredAssetSuffix]() {
        std::string body = m_httpGet ? m_httpGet("https://api.github.com/repos/pouyaabsalan/NetView/releases/latest") : "";
        std::lock_guard<std::mutex> lk(m_updMutex);
        if (body.empty()) { m_updInfo.state = UpdateState::Error; return; }
        auto tagPos = body.find("\"tag_name\"");
        if (tagPos == std::string::npos) { m_updInfo.state = UpdateState::Error; return; }
        auto q1 = body.find('"', body.find(':', tagPos) + 1);
        auto q2 = (q1 != std::string::npos) ? body.find('"', q1 + 1) : std::string::npos;
        if (q1 == std::string::npos || q2 == std::string::npos) { m_updInfo.state = UpdateState::Error; return; }
        std::string tag = body.substr(q1 + 1, q2 - q1 - 1);
        if (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V')) tag = tag.substr(1);
        m_updInfo.latestVersion = tag;
        m_updInfo.downloadUrl = "https://github.com/pouyaabsalan/NetView/releases/latest";

        // Look for matching platform download URL
        size_t pos = 0;
        while ((pos = body.find("\"browser_download_url\"", pos)) != std::string::npos) {
            auto u1 = body.find('"', body.find(':', pos) + 1);
            auto u2 = (u1 != std::string::npos) ? body.find('"', u1 + 1) : std::string::npos;
            if (u1 != std::string::npos && u2 != std::string::npos) {
                std::string u = body.substr(u1 + 1, u2 - u1 - 1);
                if (!preferredAssetSuffix.empty() && u.find(preferredAssetSuffix) != std::string::npos) {
                    m_updInfo.downloadUrl = u;
                    break;
                }
            }
            pos += 10;
        }
        m_updInfo.state = (tag == "0.0.6") ? UpdateState::UpToDate : UpdateState::Available;
    }).detach();
}

UpdateInfo NetStore::GetUpdateInfo() const {
    std::lock_guard<std::mutex> lk(m_updMutex);
    return m_updInfo;
}

std::unordered_map<std::string, AppRule> NetStore::GetRulesCopy() const {
    std::lock_guard<std::mutex> lk(m_mutex);
    return m_rules;
}

} // namespace nv::cross
