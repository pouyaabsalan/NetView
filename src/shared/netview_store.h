#pragma once
#include "netview_i18n.h"
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace nv::cross {

enum class UpdateState : int {
    Idle = 0,
    Checking = 1,
    UpToDate = 2,
    Available = 3,
    Downloading = 4,
    ReadyToRestart = 5,
    Error = 6
};

struct UpdateInfo {
    UpdateState state = UpdateState::Idle;
    std::string latestVersion;
    std::string downloadUrl;
    int progressPct = 0;
};

struct AppRecord {
    std::string exeKey;
    std::string displayName;
    std::string subtitle;
    std::string exePath;
    bool isService = false;
    bool isWindowsUpdate = false;
    uint32_t lastPid = 0;
    int activeConns = 0;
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
};

struct SystemSample {
    uint64_t rxSpeed = 0;
    uint64_t txSpeed = 0;
    std::string adapterName;
    std::string localIp;
    bool hasInternet = false;
    bool exactPerApp = false;
    bool isAdmin = false;
    struct AppSample {
        uint32_t pid = 0;
        std::string exeKey;
        std::string displayName;
        std::string exePath;
        bool isService = false;
        int activeConns = 0;
        uint64_t rxDelta = 0;
        uint64_t txDelta = 0;
        uint64_t rxSpeed = 0;
        uint64_t txSpeed = 0;
    };
    std::vector<AppSample> apps;
};

class NetStore {
public:
    using HttpGetFn = std::function<std::string(const std::string& url)>;

    NetStore();
    ~NetStore();

    bool Initialize(const std::string& dataDir, HttpGetFn httpGet);
    void Shutdown();

    AppConfig LoadConfig();
    void SaveConfig(const AppConfig& cfg);

    void ConfigurePing(bool enabled, const std::vector<std::string>& targets, int primaryIdx, int intervalSec);
    void SetPublicIpEnabled(bool enabled);
    void SetMonitoring(bool enabled);

    void IngestSample(const SystemSample& sample);
    TrafficSnapshot GetSnapshot(bool sortAsc, uint32_t pingSliderStep);

    void SetAppPinned(const std::string& exeKey, bool pinned);
    void SetAppBlocked(const std::string& exeKey, bool blocked, const std::string& exePath = "");
    void SetAppSpeedLimit(const std::string& exeKey, uint64_t dlKbps, uint64_t ulKbps);
    void ClearAllAppRules();

    void ResetSessionCounter();
    void ResetTodayCounter();
    void ResetMonthCounter();
    void ResetWatchlistCounters();
    void ResetAllCounters();

    bool ExportReportCsv(const std::string& filePath, HistoryPeriod period) const;
    bool ExportReportJson(const std::string& filePath, HistoryPeriod period) const;

    void CheckUpdatesAsync(const std::string& preferredAssetSuffix);
    UpdateInfo GetUpdateInfo() const;

    std::string GetDataDir() const { return m_dataDir; }
    std::unordered_map<std::string, AppRule> GetRulesCopy() const;

private:
    void LoadHistory();
    void LoadRules();
    void SaveHistoryLocked() const;
    void SaveRulesLocked() const;
    void RollDayIfNeededLocked(const std::string& today);

    void PingLoop();
    void PublicIpLoop();

    std::string m_dataDir;
    HttpGetFn m_httpGet;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_monitoring{true};

    mutable std::mutex m_mutex;
    std::string m_installDate;
    std::string m_currentDate;
    std::string m_currentWeek;
    std::string m_currentMonth;

    uint64_t m_rxSpeed = 0, m_txSpeed = 0;
    uint64_t m_sessionRx = 0, m_sessionTx = 0;
    uint64_t m_todayRx = 0, m_todayTx = 0;
    uint64_t m_weekRx = 0, m_weekTx = 0;
    uint64_t m_monthRx = 0, m_monthTx = 0;
    uint64_t m_sinceInstallRx = 0, m_sinceInstallTx = 0;

    uint64_t m_wlRxSpeed = 0, m_wlTxSpeed = 0;
    uint64_t m_wlSessionRx = 0, m_wlSessionTx = 0;
    uint64_t m_wlTodayRx = 0, m_wlTodayTx = 0;
    uint64_t m_wlMonthRx = 0, m_wlMonthTx = 0;

    std::string m_adapterName;
    std::string m_localIp;
    bool m_hasInternet = false;
    bool m_exactPerApp = false;
    bool m_isAdmin = false;

    std::vector<uint64_t> m_rxHist;
    std::vector<uint64_t> m_txHist;
    std::vector<uint64_t> m_wlRxHist;
    std::vector<uint64_t> m_wlTxHist;

    std::unordered_map<std::string, AppRecord> m_apps;
    std::unordered_map<std::string, AppRule> m_rules;
    std::unordered_map<std::string, DailyRecord> m_dailyMap;
    int m_saveTick = 0;

    // Ping worker
    std::mutex m_pingMutex;
    std::condition_variable m_pingCv;
    std::thread m_pingThread;
    bool m_pingEnabled = true;
    bool m_pingDirty = true;
    std::vector<std::string> m_pingTargets = {"8.8.8.8", "1.1.1.1"};
    int m_primaryPingIdx = 0;
    int m_pingInterval = 2;
    PingStatus m_pingStatus;

    // Public IP worker
    std::mutex m_pubIpMutex;
    std::condition_variable m_pubIpCv;
    std::thread m_pubIpThread;
    std::atomic<bool> m_pubIpEnabled{false};
    bool m_pubIpForce = false;
    std::string m_publicIp;

    // Updater
    mutable std::mutex m_updMutex;
    UpdateInfo m_updInfo;
};

} // namespace nv::cross
