#pragma once
#include "netview_types.h"
#include <mutex>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <unordered_map>

namespace nv {

class PingMonitor {
public:
    PingMonitor();
    ~PingMonitor();

    void Start();
    void Stop();
    void Configure(bool enabled, const std::vector<std::wstring>& targets, int primaryIdx, int intervalSec);
    PingStatus GetStatus();

private:
    void Loop();

    std::atomic<bool> m_running{false};
    std::thread m_thread;
    std::mutex m_mutex;
    std::condition_variable m_cv;

    bool m_enabled = true;
    std::vector<std::wstring> m_targets = {L"8.8.8.8", L"1.1.1.1"};
    int m_primaryIdx = 0;
    int m_intervalSec = 2;
    bool m_dirty = true;

    PingStatus m_status;
    std::unordered_map<std::wstring, std::pair<uint32_t, ULONGLONG>> m_dnsCache;
};

} // namespace nv
