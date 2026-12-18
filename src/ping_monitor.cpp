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

PingMonitor::~PingMonitor() {
    Stop();
}

void PingMonitor::Start() {
    if (m_running.exchange(true)) return;
    m_thread = std::thread(&PingMonitor::Loop, this);
}

void PingMonitor::Stop() {
    if (!m_running.exchange(false)) return;
    m_cv.notify_all();
    if (m_thread.joinable()) m_thread.join();
}

void PingMonitor::Configure(bool enabled, const std::wstring& target, int intervalSec) {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::wstring cleanTarget = target.empty() ? L"8.8.8.8" : target;
    if (cleanTarget != m_target) {
        m_cachedIp = 0;
        m_lastResolveTick = 0;
    }
    m_enabled = enabled;
    m_target = cleanTarget;
    m_intervalSec = std::clamp(intervalSec, 1, 30);
    m_dirty = true;
    if (!m_enabled) {
        m_status.health = PingHealth::Disabled;
        m_status.latencyMs = -1;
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
        std::wstring target;
        int intervalSec = 2;
        uint32_t ip = 0;
        ULONGLONG now = GetTickCount64();

        {
            std::unique_lock<std::mutex> lock(m_mutex);
            enabled = m_enabled;
            target = m_target;
            intervalSec = m_intervalSec;
            if (target == m_resolvedTarget && m_cachedIp != 0 && (now - m_lastResolveTick) < 60000) {
                ip = m_cachedIp;
            }
            m_dirty = false;
        }

        if (!enabled) {
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_status.health = PingHealth::Disabled;
                m_status.latencyMs = -1;
            }
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait_for(lock, std::chrono::seconds(2), [&] { return !m_running.load() || m_dirty; });
            continue;
        }

        // Resolve IP if needed
        if (ip == 0) {
            IN_ADDR addr{};
            if (InetPtonW(AF_INET, target.c_str(), &addr) == 1) {
                ip = addr.S_un.S_addr;
            } else if (wsaOk) {
                ADDRINFOW hints{};
                hints.ai_family = AF_INET;
                hints.ai_socktype = SOCK_STREAM;
                PADDRINFOW res = nullptr;
                if (GetAddrInfoW(target.c_str(), nullptr, &hints, &res) == 0 && res) {
                    auto* sin = reinterpret_cast<sockaddr_in*>(res->ai_addr);
                    ip = sin->sin_addr.S_un.S_addr;
                    FreeAddrInfoW(res);
                }
            }
            std::lock_guard<std::mutex> lock(m_mutex);
            m_cachedIp = ip;
            m_resolvedTarget = target;
            m_lastResolveTick = GetTickCount64();
        }

        PingStatus nextStatus;
        if (ip == 0 || hIcmp == INVALID_HANDLE_VALUE) {
            nextStatus.health = PingHealth::Offline;
            nextStatus.latencyMs = -1;
        } else {
            DWORD ret = IcmpSendEcho(hIcmp, ip, sendData, sizeof(sendData), nullptr,
                                     replyBuf, sizeof(replyBuf), 1400);
            if (ret > 0) {
                auto* reply = reinterpret_cast<PICMP_ECHO_REPLY>(replyBuf);
                if (reply->Status == IP_SUCCESS) {
                    int ms = static_cast<int>(reply->RoundTripTime);
                    nextStatus.latencyMs = ms;
                    nextStatus.health = (ms >= 120) ? PingHealth::HighLatency : PingHealth::Online;
                } else {
                    nextStatus.health = PingHealth::Offline;
                    nextStatus.latencyMs = -1;
                }
            } else {
                nextStatus.health = PingHealth::Offline;
                nextStatus.latencyMs = -1;
            }
        }

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_enabled && m_target == target) {
                m_status = nextStatus;
            }
        }

        std::unique_lock<std::mutex> lock(m_mutex);
        m_cv.wait_for(lock, std::chrono::seconds(intervalSec), [&] { return !m_running.load() || m_dirty; });
    }

    if (hIcmp != INVALID_HANDLE_VALUE) IcmpCloseHandle(hIcmp);
    if (wsaOk) WSACleanup();
}

} // namespace nv
