#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <icmpapi.h>

#include "ping_monitor.h"

namespace nv {

PingMonitor::PingMonitor() = default;
PingMonitor::~PingMonitor() { Stop(); }

void PingMonitor::Start() {
    if (m_running.exchange(true)) return;
    m_thread = std::thread(&PingMonitor::Loop, this);
}

void PingMonitor::Stop() {
    if (!m_running.exchange(false)) return;
    m_cv.notify_all();
    if (m_thread.joinable()) m_thread.join();
}

void PingMonitor::Configure(bool enabled, const std::vector<std::wstring>& targets, int primaryIdx, int intervalSec) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_enabled = enabled;
    m_targets = targets;
    m_primaryIdx = (m_targets.empty()) ? 0 : std::clamp(primaryIdx, 0, static_cast<int>(m_targets.size()) - 1);
    m_intervalSec = std::clamp(intervalSec, 1, 30);
    m_dirty = true;
    if (!m_enabled || m_targets.empty()) {
        m_status.health = PingHealth::Disabled;
        m_status.latencyMs = -1;
        m_status.targets.clear();
        for (size_t i = 0; i < m_targets.size(); ++i) {
            m_status.targets.push_back({m_targets[i], PingHealth::Disabled, -1, static_cast<int>(i) == m_primaryIdx});
        }
    }
    m_cv.notify_all();
}

PingStatus PingMonitor::GetStatus() {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status;
}

void PingMonitor::Loop() {
    WSADATA wsa{};
    bool wsaOk = (WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
    HANDLE hIcmp = IcmpCreateFile();

    char sendData[32] = "NetViewPing";
    BYTE replyBuf[sizeof(ICMP_ECHO_REPLY) + 64]{};

    while (m_running.load()) {
        bool enabled = false;
        std::vector<std::wstring> targets;
        int primaryIdx = 0;
        int intervalSec = 2;

        {
            std::unique_lock<std::mutex> lock(m_mutex);
            enabled = m_enabled;
            targets = m_targets;
            primaryIdx = m_primaryIdx;
            intervalSec = m_intervalSec;
            m_dirty = false;
        }

        if (!enabled || targets.empty()) {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait_for(lock, std::chrono::seconds(2), [&] { return !m_running.load() || m_dirty; });
            continue;
        }

        PingStatus nextStatus;
        nextStatus.targets.reserve(targets.size());
        ULONGLONG now = GetTickCount64();

        for (size_t i = 0; i < targets.size(); ++i) {
            if (!m_running.load()) break;
            const std::wstring& host = targets[i];
            uint32_t ip = 0;

            auto cIt = m_dnsCache.find(host);
            if (cIt != m_dnsCache.end() && cIt->second.first != 0 && (now - cIt->second.second) < 60000) {
                ip = cIt->second.first;
            } else {
                IN_ADDR addr{};
                if (InetPtonW(AF_INET, host.c_str(), &addr) == 1) {
                    ip = addr.S_un.S_addr;
                } else if (wsaOk) {
                    ADDRINFOW hints{};
                    hints.ai_family = AF_INET;
                    hints.ai_socktype = SOCK_STREAM;
                    PADDRINFOW res = nullptr;
                    if (GetAddrInfoW(host.c_str(), nullptr, &hints, &res) == 0 && res) {
                        auto* sin = reinterpret_cast<sockaddr_in*>(res->ai_addr);
                        ip = sin->sin_addr.S_un.S_addr;
                        FreeAddrInfoW(res);
                    }
                }
                m_dnsCache[host] = {ip, now};
            }

            PingTargetResult tr;
            tr.host = host;
            tr.isPrimary = (static_cast<int>(i) == primaryIdx);
            if (ip == 0 || hIcmp == INVALID_HANDLE_VALUE) {
                tr.health = PingHealth::Offline;
                tr.latencyMs = -1;
            } else {
                DWORD ret = IcmpSendEcho(hIcmp, ip, sendData, sizeof(sendData), nullptr,
                                         replyBuf, sizeof(replyBuf), 1000);
                if (ret > 0) {
                    auto* reply = reinterpret_cast<PICMP_ECHO_REPLY>(replyBuf);
                    if (reply->Status == IP_SUCCESS) {
                        int ms = static_cast<int>(reply->RoundTripTime);
                        tr.latencyMs = ms;
                        tr.health = (ms >= 120) ? PingHealth::HighLatency : PingHealth::Online;
                    } else {
                        tr.health = PingHealth::Offline;
                        tr.latencyMs = -1;
                    }
                } else {
                    tr.health = PingHealth::Offline;
                    tr.latencyMs = -1;
                }
            }
            nextStatus.targets.push_back(tr);
            if (tr.isPrimary) {
                nextStatus.health = tr.health;
                nextStatus.latencyMs = tr.latencyMs;
                nextStatus.primaryHost = tr.host;
            }
        }

        if (nextStatus.primaryHost.empty() && !nextStatus.targets.empty()) {
            nextStatus.health = nextStatus.targets[0].health;
            nextStatus.latencyMs = nextStatus.targets[0].latencyMs;
            nextStatus.primaryHost = nextStatus.targets[0].host;
        }

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_enabled && m_targets == targets) {
                m_status = std::move(nextStatus);
            }
        }

        std::unique_lock<std::mutex> lock(m_mutex);
        m_cv.wait_for(lock, std::chrono::seconds(intervalSec), [&] { return !m_running.load() || m_dirty; });
    }

    if (hIcmp != INVALID_HANDLE_VALUE) IcmpCloseHandle(hIcmp);
    if (wsaOk) WSACleanup();
}

} // namespace nv
