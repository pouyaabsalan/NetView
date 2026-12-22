#pragma once
#include "netview_types.h"
#include "ping_monitor.h"
#include <mutex>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <unordered_map>

namespace nv {

class NetworkMonitor {
public:
    NetworkMonitor();
    ~NetworkMonitor();

    bool Initialize(const std::wstring& dataDir);
    void Shutdown();

    void SetMonitoring(bool enabled);
    bool IsMonitoring() const { return m_monitoring.load(); }

    void ConfigurePing(bool enabled, const std::vector<std::wstring>& targets, int primaryIdx, int intervalSec);
    void SetPublicIpEnabled(bool enabled);

    void SaveState();
    void ResetSessionCounter();
    void ResetTodayCounter();
    void ResetMonthCounter();
    void ResetWatchlistCounters();
    void ResetAllCounters();

    void SetAppPinned(const std::wstring& exeKey, bool pinned);
    bool SetAppBlocked(const std::wstring& exeKey, bool blocked);
    bool AddCustomExeRule(const std::wstring& fullExePath, bool blocked);
    void SetAppSpeedLimit(const std::wstring& exeKey, uint64_t dlKbps, uint64_t ulKbps);
    void ClearAllAppRules();
    void SetQuotaThrottleActive(bool active);
    void BlockNonWhitelistedActiveApps(bool block);

    bool ExportReportCsv(const std::wstring& filePath, HistoryPeriod period, Lang lang);
    bool ExportReportJson(const std::wstring& filePath, HistoryPeriod period, Lang lang);

    TrafficSnapshot GetSnapshot(Lang lang, bool sortAsc = false);
    AppConfig LoadConfig();
    void SaveConfig(const AppConfig& cfg);

    std::wstring GetDataDir() const { return m_dataDir; }

private:
    struct ProcessMeta {
        std::wstring exeKey;
        std::wstring displayNameEn;
        std::wstring displayNameFa;
        std::wstring subtitle;
        std::wstring exePath;
        bool isService = false;
        bool isWindowsUpdate = false;
        ULONGLONG createTime = 0;
    };

    struct AppAccum {
        std::wstring exeKey;
        std::wstring displayNameEn;
        std::wstring displayNameFa;
        std::wstring subtitle;
        std::wstring exePath;
        bool isService = false;
        bool isWindowsUpdate = false;
        uint32_t lastPid = 0;
        int activeConns = 0;
        uint64_t tickRx = 0;
        uint64_t tickTx = 0;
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

        // Throttle token bucket state
        double dlBucketBytes = 0.0;
        double ulBucketBytes = 0.0;
        bool thrInActive = false;
        bool thrOutActive = false;
    };

    void PollLoop();
    void PublicIpLoop();
    void EtwLoop();
    void StartEtwSession();
    void StopEtwSession();

    void PollInterfaces(uint64_t& outRxDelta, uint64_t& outTxDelta,
                        std::wstring& outAdapter, std::wstring& outIp, bool& outOnline);
    void RefreshServicesMap();
    void PollActiveSockets(std::unordered_map<uint32_t, int>& outPidConns);
    ProcessMeta ResolveProcess(uint32_t pid);
    void RollDayIfNeeded(const std::wstring& today);
    void LoadHistory();
    void LoadRules();
    void ReapplyBlockedRules();
    void SaveHistoryLocked();
    void SaveRulesLocked();
    void ApplyPerAppThrottlesLocked();
    void FindExePathAndPids(const std::wstring& exeKey, std::wstring& outPath, std::vector<uint32_t>& outPids);

    static void WINAPI EtwEventCallback(void* eventRecord);
    void HandleEtwEvent(void* eventRecord);

    std::wstring m_dataDir;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_monitoring{true};
    std::atomic<bool> m_etwActive{false};
    std::atomic<bool> m_quotaThrottle{false};
    bool m_isAdmin = false;

    PingMonitor m_ping;
    std::thread m_pollThread;
    std::thread m_etwThread;
    std::thread m_pubIpThread;
    std::mutex m_pubIpMutex;
    std::condition_variable m_pubIpCv;
    std::atomic<bool> m_pubIpEnabled{false};
    bool m_pubIpForceRefresh = false;
    std::wstring m_publicIp;
    uint64_t m_etwTraceHandle = 0;
    uint64_t m_etwSessionHandle = 0;

    std::mutex m_mutex;
    std::mutex m_etwDeltaMutex;
    std::unordered_map<uint32_t, std::pair<uint64_t, uint64_t>> m_etwPending;

    bool m_havePrevIf = false;
    std::unordered_map<uint64_t, std::pair<uint64_t, uint64_t>> m_prevIfBytes;

    std::unordered_map<uint32_t, std::pair<std::wstring, std::wstring>> m_serviceMap;
    ULONGLONG m_lastSvcRefreshTick = 0;
    std::unordered_map<uint32_t, ProcessMeta> m_procCache;

    std::wstring m_installDate;
    std::wstring m_currentDate;
    std::wstring m_currentWeek;
    std::wstring m_currentMonth;
    uint64_t m_rxSpeed = 0;
    uint64_t m_txSpeed = 0;
    uint64_t m_sessionRx = 0;
    uint64_t m_sessionTx = 0;
    uint64_t m_todayRx = 0;
    uint64_t m_todayTx = 0;
    uint64_t m_weekRx = 0;
    uint64_t m_weekTx = 0;
    uint64_t m_monthRx = 0;
    uint64_t m_monthTx = 0;
    uint64_t m_sinceInstallRx = 0;
    uint64_t m_sinceInstallTx = 0;

    uint64_t m_watchlistRxSpeed = 0;
    uint64_t m_watchlistTxSpeed = 0;
    uint64_t m_watchlistSessionRx = 0;
    uint64_t m_watchlistSessionTx = 0;
    uint64_t m_watchlistTodayRx = 0;
    uint64_t m_watchlistTodayTx = 0;
    uint64_t m_watchlistMonthRx = 0;
    uint64_t m_watchlistMonthTx = 0;

    std::wstring m_adapterName;
    std::wstring m_localIp;
    bool m_hasInternet = false;

    std::vector<uint64_t> m_rxHistory;
    std::vector<uint64_t> m_txHistory;
    std::vector<uint64_t> m_watchlistRxHistory;
    std::vector<uint64_t> m_watchlistTxHistory;

    std::unordered_map<std::wstring, AppAccum> m_apps;
    std::unordered_map<std::wstring, AppRule> m_rules;
    std::unordered_map<std::wstring, DailyRecord> m_dailyMap;
    int m_saveTickCounter = 0;

    static NetworkMonitor* s_instance;
};

} // namespace nv
