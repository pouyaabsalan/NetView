#pragma once
#include "netview_types.h"
#include <mutex>
#include <thread>
#include <atomic>

namespace nv {

inline constexpr UINT WM_UPDATE_STATUS = WM_APP + 105;

enum class UpdateState : int {
    Idle = 0,
    Checking,
    UpToDate,
    Available,
    Downloading,
    ReadyToRestart,
    Error
};

struct UpdateInfo {
    UpdateState state = UpdateState::Idle;
    std::wstring latestVersion;   // e.g. "0.0.5"
    std::wstring releaseNotes;
    std::wstring releasePageUrl;
    std::wstring setupDownloadUrl;
    std::wstring portableDownloadUrl;
    int downloadProgress = 0;     // 0..100
    std::wstring errorMsg;
};

class AppUpdater {
public:
    AppUpdater();
    ~AppUpdater();

    void SetNotifyWindow(HWND hwnd) { m_notifyHwnd = hwnd; }
    void CheckForUpdatesAsync();
    void DownloadAndApplyAsync(bool preferPortable);
    UpdateInfo GetInfo();

    static int CompareVersions(const std::wstring& a, const std::wstring& b);

private:
    void CheckWorker();
    void DownloadWorker(bool preferPortable);
    void NotifyUi();

    HWND m_notifyHwnd = nullptr;
    std::mutex m_mutex;
    UpdateInfo m_info;
    std::atomic<bool> m_busy{false};
    std::thread m_worker;
};

} // namespace nv
