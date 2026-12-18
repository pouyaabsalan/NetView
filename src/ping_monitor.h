#pragma once
#include "netview_types.h"
#include <mutex>
#include <thread>
#include <atomic>
#include <condition_variable>

namespace nv {

class PingMonitor {
public:
    PingMonitor();
    ~PingMonitor();

    void Start();
    void Stop();
    void Configure(bool enabled, const std::wstring& target, int intervalSec);
    PingStatus GetStatus();

private:
    void Loop();

    std::atomic<bool> m_running{false};
    std::thread m_thread;
    std::mutex m_mutex;
    std::condition_variable m_cv;

    bool m_enabled = true;
    std::wstring m_target = L"8.8.8.8";
    int m_intervalSec = 2;
    bool m_dirty = true;

    PingStatus m_status;
    uint32_t m_cachedIp = 0;
    ULONGLONG m_lastResolveTick = 0;
    std::wstring m_resolvedTarget;
};

} // namespace nv
