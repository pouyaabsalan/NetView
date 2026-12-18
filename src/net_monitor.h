#pragma once
#include "netviwe_types.h"
#include <mutex>
#include <thread>
#include <atomic>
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

    void SaveState();
    void ResetSinceInstallCounter();
    void ResetHistory();

    TrafficSnapshot GetSnapshot(Lang lang);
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
        uint64_t monthRx = 0;
        uint64_t monthTx = 0;
        uint64_t sinceInstallRx = 0;
        uint64_t sinceInstallTx = 0;
    };

    void PollLoop();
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
    void SaveHistoryLocked();

    static void WINAPI EtwEventCallback(void* eventRecord);
    void HandleEtwEvent(void* eventRecord);

    std::wstring m_dataDir;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_monitoring{true};
    std::atomic<bool> m_etwActive{false};
    bool m_isAdmin = false;

    std::thread m_pollThread;
    std::thread m_etwThread;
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
    std::wstring m_currentMonth;
    uint64_t m_rxSpeed = 0;
    uint64_t m_txSpeed = 0;
    uint64_t m_sessionRx = 0;
    uint64_t m_sessionTx = 0;
    uint64_t m_todayRx = 0;
    uint64_t m_todayTx = 0;
    uint64_t m_monthRx = 0;
    uint64_t m_monthTx = 0;
    uint64_t m_sinceInstallRx = 0;
    uint64_t m_sinceInstallTx = 0;
    std::wstring m_adapterName;
    std::wstring m_localIp;
    bool m_hasInternet = false;

    std::vector<uint64_t> m_rxHistory;
    std::vector<uint64_t> m_txHistory;
    std::unordered_map<std::wstring, AppAccum> m_apps;
    std::unordered_map<std::wstring, DailyRecord> m_dailyMap;
    int m_saveTickCounter = 0;

    static NetworkMonitor* s_instance;
};

} // namespace nv
