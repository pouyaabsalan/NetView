#pragma once
#include "../shared/netview_store.h"
#include <atomic>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

namespace nv::linux_os {

std::string ResolveDataDir(bool portableMode);
std::string GetExePath();
bool IsRootNow();
bool SetAutoStart(bool enabled);
bool IsAutoStartEnabled();
std::string HttpGetHttps(const std::string& url);
void OpenUrl(const std::string& url);
void OpenFolder(const std::string& path);

class LinuxMonitor {
public:
    LinuxMonitor();
    ~LinuxMonitor();

    void Start(nv::cross::NetStore* store);
    void Stop();
    void ApplyFirewallRules(const std::unordered_map<std::string, nv::cross::AppRule>& rules,
                            bool hotspotMode, bool systemCutoff);

private:
    void PollLoop();
    void CaptureLoop();

    nv::cross::NetStore* m_store = nullptr;
    std::atomic<bool> m_running{false};
    std::thread m_pollThread;
    std::thread m_capThread;

    std::mutex m_pktMutex;
    std::unordered_map<uint32_t, std::pair<uint64_t, uint64_t>> m_pktDelta;
    std::unordered_map<uint16_t, uint32_t> m_portToPid;
    std::mutex m_portMutex;

    bool m_havePrevIf = false;
    uint64_t m_prevIfRx = 0;
    uint64_t m_prevIfTx = 0;
};

} // namespace nv::linux_os
