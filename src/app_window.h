#pragma once
#include "netview_types.h"
#include "net_monitor.h"
#include "ui_renderer.h"
#include "startup_mgr.h"
#include "firewall_mgr.h"
#include "updater.h"
#include <shellapi.h>

namespace nv {

class AppWindow {
public:
    AppWindow();
    ~AppWindow();

    bool Initialize(HINSTANCE hInst, bool isStartupLaunch, bool startMinimized);
    int RunMessageLoop();

private:
    static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK WidgetWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK TaskbarWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    LRESULT HandleMainMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleWidgetMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleTaskbarMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    void CreateMainHwnd();
    void CreateWidgetHwnd();
    void CreateTaskbarHwnd();
    void ApplyWindowRounding(HWND hwnd, int radiusPx);
    void PositionWidgetDefault();
    void PositionTaskbarWidget();
    void ShowMainWindow();
    void HideMainWindow();
    void UpdateWidgetVisibility();
    void RegisterConfiguredHotkey();
    void AddTrayIcon();
    void RemoveTrayIcon();
    void UpdateTrayTooltip();
    void ShowBalloon(const wchar_t* title, const wchar_t* body, DWORD infoFlag);
    void ShowContextMenu(HWND owner);

    void RefreshSnapshot();
    void CheckScheduledQuotaReset();
    void CheckDataQuota();
    void SyncInputsFromConfig();
    void ApplyQuotaFromInput();
    void AddPingTargetFromInput();
    void BrowseAndBlockAppExe();
    void RestoreInternetAndClearEnforcement();
    void DoExport(bool isJson);
    void ExecuteAction(HitAction action, int payload, const std::wstring& extraKey);
    D2D1_POINT_2F ClientToDip(HWND hwnd, int px, int py);
    void HitTestMain(float dipX, float dipY, HitAction& outAct, int& outPay, std::wstring& outKey);

    HINSTANCE m_hInst = nullptr;
    HICON m_icon = nullptr;
    HWND m_mainHwnd = nullptr;
    HWND m_widgetHwnd = nullptr;
    HWND m_taskbarHwnd = nullptr;
    UINT m_taskbarCreatedMsg = 0;

    NetworkMonitor m_monitor;
    UiRenderer m_ui;
    AppUpdater m_updater;
    UpdateInfo m_updInfo;
    AppConfig m_cfg;
    TrafficSnapshot m_snap;
    UiRenderState m_uiState;

    bool m_widgetHovered = false;
    bool m_taskbarHovered = false;
    bool m_trayAdded = false;
    bool m_exiting = false;
    bool m_limitNotified = false;
    bool m_updateNotified = false;
    bool m_quotaNonWlBlocked = false;
    bool m_quotaThrottled = false;
    uint32_t m_pingSliderTick = 0;
    int m_lastWidgetDipH = 80;
};

} // namespace nv
