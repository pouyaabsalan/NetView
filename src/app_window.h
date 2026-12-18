#pragma once
#include "netviwe_types.h"
#include "net_monitor.h"
#include "ui_renderer.h"
#include "startup_mgr.h"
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

    LRESULT HandleMainMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleWidgetMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    void CreateMainHwnd();
    void CreateWidgetHwnd();
    void ApplyWindowRounding(HWND hwnd, int radiusPx);
    void PositionWidgetDefault();
    void ShowMainWindow();
    void HideMainWindow();
    void UpdateWidgetVisibility();
    void AddTrayIcon();
    void RemoveTrayIcon();
    void UpdateTrayTooltip();
    void ShowContextMenu(HWND owner);

    void RefreshSnapshot();
    void ExecuteAction(HitAction action, int payload, const std::wstring& extraPath);
    D2D1_POINT_2F ClientToDip(HWND hwnd, int px, int py, ID2D1HwndRenderTarget* rtHint = nullptr);
    void HitTestMain(float dipX, float dipY, HitAction& outAct, int& outPay, std::wstring& outPath);

    HINSTANCE m_hInst = nullptr;
    HICON m_icon = nullptr;
    HWND m_mainHwnd = nullptr;
    HWND m_widgetHwnd = nullptr;
    UINT m_taskbarCreatedMsg = 0;

    NetworkMonitor m_monitor;
    UiRenderer m_ui;
    AppConfig m_cfg;
    TrafficSnapshot m_snap;

    Tab m_activeTab = Tab::Apps;
    AppFilter m_filter = AppFilter::All;
    float m_scrollOffset = 0.0f;
    float m_maxScroll = 0.0f;
    HitAction m_hoverAction = HitAction::None;
    int m_hoverPayload = 0;
    bool m_widgetHovered = false;
    bool m_adminTaskActive = false;
    bool m_trayAdded = false;
    bool m_exiting = false;
};

} // namespace nv
