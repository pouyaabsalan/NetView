#include "app_window.h"
#include <windowsx.h>
#include <dwmapi.h>
#include <cwchar>

namespace nv {

static UINT GetDpiForWindowSafe(HWND hwnd) {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32 && hwnd) {
        using Fn = UINT(WINAPI*)(HWND);
        auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(u32, "GetDpiForWindow")));
        if (fn) {
            UINT d = fn(hwnd);
            if (d > 0) return d;
        }
    }
    HDC hdc = GetDC(hwnd);
    UINT dpi = hdc ? static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX)) : 96;
    if (hdc) ReleaseDC(hwnd, hdc);
    return dpi ? dpi : 96;
}

static UINT GetDpiForSystemSafe() {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        using Fn = UINT(WINAPI*)();
        auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(u32, "GetDpiForSystem")));
        if (fn) {
            UINT d = fn();
            if (d > 0) return d;
        }
    }
    HDC hdc = GetDC(nullptr);
    UINT dpi = hdc ? static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX)) : 96;
    if (hdc) ReleaseDC(nullptr, hdc);
    return dpi ? dpi : 96;
}

static const wchar_t* kMainClass    = L"NetViweMainWndClass";
static const wchar_t* kWidgetClass  = L"NetViweWidgetWndClass";
static const wchar_t* kTaskbarClass = L"NetViweTaskbarWndClass";
static const UINT WM_TRAYICON       = WM_APP + 101;
static const UINT WM_SHOW_MAIN      = WM_APP + 102;
static const UINT_PTR kTimerTick    = 1;

enum MenuCmd {
    CMD_OPEN = 1001,
    CMD_WIDGET,
    CMD_TASKBAR_WIDGET,
    CMD_RESTORE_NET,
    CMD_PAUSE,
    CMD_AUTOSTART,
    CMD_LANG,
    CMD_EXIT
};

AppWindow::AppWindow() = default;

AppWindow::~AppWindow() {
    RemoveTrayIcon();
    m_monitor.Shutdown();
    m_ui.Shutdown();
    if (m_icon) DestroyIcon(m_icon);
}

bool AppWindow::Initialize(HINSTANCE hInst, bool /*isStartupLaunch*/, bool startMinimized) {
    m_hInst = hInst;
    m_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    m_icon = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(101), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE));

    if (!m_ui.InitFactory()) return false;

    std::wstring dataDir = ResolveDataDirectory();
    bool firstRun = (GetFileAttributesW((dataDir + L"\\settings.ini").c_str()) == INVALID_FILE_ATTRIBUTES);

    m_monitor.Initialize(dataDir);
    m_cfg = m_monitor.LoadConfig();
    if (CutoffManager::IsCutoffFlagPresent(dataDir)) {
        m_cfg.cutoffActive = true;
    }
    m_monitor.SetMonitoring(m_cfg.monitoring);
    SyncLimitInputFromConfig();

    m_snap = m_monitor.GetSnapshot(m_cfg.lang);
    m_adminTaskActive = StartupManager::IsAdminTaskInstalled();

    if (firstRun) {
        m_cfg.autoStart = true;
        StartupManager::SetAutoStart(true, m_snap.isAdmin);
        m_adminTaskActive = StartupManager::IsAdminTaskInstalled();
        m_monitor.SaveConfig(m_cfg);
    } else if (m_cfg.autoStart && !StartupManager::IsAutoStartEnabled()) {
        StartupManager::SetAutoStart(true, m_snap.isAdmin);
        m_adminTaskActive = StartupManager::IsAdminTaskInstalled();
    }

    CreateMainHwnd();
    CreateWidgetHwnd();
    CreateTaskbarHwnd();
    AddTrayIcon();

    if (!startMinimized) ShowMainWindow();
    UpdateWidgetVisibility();

    SetTimer(m_mainHwnd, kTimerTick, 1000, nullptr);
    return true;
}

int AppWindow::RunMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void AppWindow::SyncLimitInputFromConfig() {
    m_limitInputGb = m_cfg.limitUnitGb;
    double val = m_limitInputGb
        ? (static_cast<double>(m_cfg.limitBytes) / (1024.0 * 1024.0 * 1024.0))
        : (static_cast<double>(m_cfg.limitBytes) / (1024.0 * 1024.0));
    wchar_t buf[32]{};
    if (std::abs(val - std::round(val)) < 0.01) {
        swprintf_s(buf, L"%.0f", std::round(val));
    } else {
        swprintf_s(buf, L"%.2f", val);
    }
    m_limitInputText = buf;
}

void AppWindow::ApplyLimitFromInput() {
    double val = wcstod(m_limitInputText.c_str(), nullptr);
    if (val <= 0.0) val = 1.0;
    uint64_t mult = m_limitInputGb ? (1024ULL * 1024ULL * 1024ULL) : (1024ULL * 1024ULL);
    m_cfg.limitBytes = static_cast<uint64_t>(val * static_cast<double>(mult));
    m_cfg.limitUnitGb = m_limitInputGb;
    m_cfg.limitEnabled = true;
    m_limitNotified = false;
    m_limitInputFocused = false;
    SyncLimitInputFromConfig();

    uint64_t used = m_snap.sinceInstallRx + m_snap.sinceInstallTx;
    if (m_cfg.cutoffActive && used < m_cfg.limitBytes) {
        RestoreSystemInternet(false);
    }
    m_monitor.SaveConfig(m_cfg);
}

void AppWindow::RestoreSystemInternet(bool disableAutoCutoffIfOverLimit) {
    CutoffManager::SetSystemInternetBlocked(false, m_monitor.GetDataDir());
    m_cfg.cutoffActive = false;
    if (disableAutoCutoffIfOverLimit) {
        uint64_t used = m_snap.sinceInstallRx + m_snap.sinceInstallTx;
        if (m_cfg.limitEnabled && used >= m_cfg.limitBytes) {
            m_cfg.autoCutoff = false;
        }
    }
    m_monitor.SaveConfig(m_cfg);
}

void AppWindow::ApplyWindowRounding(HWND hwnd, int radiusPx) {
    const DWORD DWMWA_WINDOW_CORNER_PREFERENCE_VAL = 33;
    const DWORD DWMWCP_ROUND_VAL = 2;
    DWORD pref = DWMWCP_ROUND_VAL;
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE_VAL, &pref, sizeof(pref)))) {
        RECT rc{};
        GetClientRect(hwnd, &rc);
        HRGN rgn = CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, radiusPx, radiusPx);
        SetWindowRgn(hwnd, rgn, TRUE);
    }
}

void AppWindow::CreateMainHwnd() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = m_hInst;
    wc.hIcon = m_icon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kMainClass;
    RegisterClassExW(&wc);

    UINT dpi = GetDpiForSystemSafe();
    int w = MulDiv(430, dpi, 96);
    int h = MulDiv(680, dpi, 96);

    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - h) / 2;

    m_mainHwnd = CreateWindowExW(
        WS_EX_APPWINDOW, kMainClass, L"NetViwe V 0.0.2",
        WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
        x, y, w, h, nullptr, nullptr, m_hInst, this);
    ApplyWindowRounding(m_mainHwnd, MulDiv(14, dpi, 96));
}

void AppWindow::CreateWidgetHwnd() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WidgetWndProc;
    wc.hInstance = m_hInst;
    wc.hIcon = m_icon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kWidgetClass;
    RegisterClassExW(&wc);

    UINT dpi = GetDpiForSystemSafe();
    int w = MulDiv(272, dpi, 96);
    int h = MulDiv(74, dpi, 96);

    DWORD exStyle = WS_EX_TOOLWINDOW | WS_EX_LAYERED | (m_cfg.widgetTopMost ? WS_EX_TOPMOST : 0);
    m_widgetHwnd = CreateWindowExW(exStyle, kWidgetClass, L"NetViwe Widget", WS_POPUP,
                                   0, 0, w, h, nullptr, nullptr, m_hInst, this);
    SetLayeredWindowAttributes(m_widgetHwnd, 0, static_cast<BYTE>(m_cfg.widgetOpacity), LWA_ALPHA);
    PositionWidgetDefault();
    ApplyWindowRounding(m_widgetHwnd, MulDiv(14, dpi, 96));
}

void AppWindow::CreateTaskbarHwnd() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = TaskbarWndProc;
    wc.hInstance = m_hInst;
    wc.hIcon = m_icon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kTaskbarClass;
    RegisterClassExW(&wc);

    UINT dpi = GetDpiForSystemSafe();
    int w = MulDiv(212, dpi, 96);
    int h = MulDiv(38, dpi, 96);

    m_taskbarHwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED,
        kTaskbarClass, L"NetViwe Taskbar", WS_POPUP,
        0, 0, w, h, nullptr, nullptr, m_hInst, this);
    SetLayeredWindowAttributes(m_taskbarHwnd, 0, 245, LWA_ALPHA);
    PositionTaskbarWidget();
    ApplyWindowRounding(m_taskbarHwnd, MulDiv(8, dpi, 96));
}

void AppWindow::PositionWidgetDefault() {
    RECT wr{};
    GetWindowRect(m_widgetHwnd, &wr);
    int w = wr.right - wr.left;
    int h = wr.bottom - wr.top;
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);

    int x = m_cfg.widgetX;
    int y = m_cfg.widgetY;
    if (x < wa.left - w / 2 || x > wa.right - 20 || y < wa.top - 10 || y > wa.bottom - 20) {
        x = wa.right - w - 18;
        y = wa.bottom - h - 18;
    }
    SetWindowPos(m_widgetHwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void AppWindow::PositionTaskbarWidget() {
    if (!m_taskbarHwnd) return;
    HWND hTray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!hTray || !IsWindowVisible(hTray)) {
        if (m_cfg.showTaskbarWidget) ShowWindow(m_taskbarHwnd, SW_HIDE);
        return;
    }
    RECT trayR{};
    GetWindowRect(hTray, &trayR);
    int trayH = trayR.bottom - trayR.top;
    if (trayH < 24) return;

    UINT dpi = GetDpiForWindowSafe(hTray);
    int w = MulDiv(212, dpi, 96);
    int h = std::max(MulDiv(30, dpi, 96), trayH - MulDiv(8, dpi, 96));

    // Place cleanly on the Windows 11 Start Bar / Taskbar next to TrayNotifyWnd
    int x = trayR.right - w - MulDiv(230, dpi, 96);
    HWND hNotify = FindWindowExW(hTray, nullptr, L"TrayNotifyWnd", nullptr);
    if (hNotify) {
        RECT nr{};
        if (GetWindowRect(hNotify, &nr) && nr.left > trayR.left + w + 20) {
            x = nr.left - w - MulDiv(8, dpi, 96);
        }
    }
    int y = trayR.top + (trayH - h) / 2;

    SetWindowPos(m_taskbarHwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
}

void AppWindow::ShowMainWindow() {
    if (!m_mainHwnd) return;
    if (IsIconic(m_mainHwnd)) ShowWindow(m_mainHwnd, SW_RESTORE);
    else ShowWindow(m_mainHwnd, SW_SHOW);
    SetForegroundWindow(m_mainHwnd);
    InvalidateRect(m_mainHwnd, nullptr, FALSE);
}

void AppWindow::HideMainWindow() {
    if (m_mainHwnd) ShowWindow(m_mainHwnd, SW_HIDE);
}

void AppWindow::UpdateWidgetVisibility() {
    if (m_widgetHwnd) {
        SetWindowPos(m_widgetHwnd, m_cfg.widgetTopMost ? HWND_TOPMOST : HWND_NOTOPMOST,
                     0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        ShowWindow(m_widgetHwnd, m_cfg.showWidget ? SW_SHOWNOACTIVATE : SW_HIDE);
        if (m_cfg.showWidget) InvalidateRect(m_widgetHwnd, nullptr, FALSE);
    }
    if (m_taskbarHwnd) {
        if (m_cfg.showTaskbarWidget) {
            PositionTaskbarWidget();
            ShowWindow(m_taskbarHwnd, SW_SHOWNOACTIVATE);
            InvalidateRect(m_taskbarHwnd, nullptr, FALSE);
        } else {
            ShowWindow(m_taskbarHwnd, SW_HIDE);
        }
    }
}

void AppWindow::AddTrayIcon() {
    if (m_trayAdded || !m_mainHwnd) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = m_mainHwnd;
    nid.uID = 1;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYICON;
    nid.hIcon = m_icon ? m_icon : LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(nid.szTip, L"NetViwe V 0.0.2");
    m_trayAdded = (Shell_NotifyIconW(NIM_ADD, &nid) == TRUE);
    UpdateTrayTooltip();
}

void AppWindow::RemoveTrayIcon() {
    if (!m_trayAdded || !m_mainHwnd) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = m_mainHwnd;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    m_trayAdded = false;
}

void AppWindow::UpdateTrayTooltip() {
    if (!m_trayAdded || !m_mainHwnd) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = m_mainHwnd;
    nid.uID = 1;
    nid.uFlags = NIF_TIP;
    const Strings& S = GetStrings(m_cfg.lang);
    std::wstring tip = L"NetViwe  ↓ " + FormatSpeed(m_snap.rxSpeed, m_cfg.speedInBits) +
                       L"  ↑ " + FormatSpeed(m_snap.txSpeed, m_cfg.speedInBits) +
                       L"\n" + S.sinceInstall + L": " +
                       FormatBytes(m_snap.sinceInstallRx + m_snap.sinceInstallTx, m_cfg.lang);
    wcsncpy_s(nid.szTip, tip.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void AppWindow::ShowLimitBalloon() {
    if (!m_trayAdded || !m_mainHwnd) return;
    const Strings& S = GetStrings(m_cfg.lang);
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = m_mainHwnd;
    nid.uID = 1;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_WARNING | NIIF_RESPECT_QUIET_TIME;
    wcsncpy_s(nid.szInfoTitle, S.limitReachedBalloonTitle, _TRUNCATE);
    wcsncpy_s(nid.szInfo, S.limitReachedBalloonBody, _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
    MessageBeep(MB_ICONWARNING);
}

void AppWindow::ShowContextMenu(HWND owner) {
    const Strings& S = GetStrings(m_cfg.lang);
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, CMD_OPEN, S.trayOpen);
    AppendMenuW(menu, MF_STRING | (m_cfg.showWidget ? MF_CHECKED : 0), CMD_WIDGET, S.trayWidget);
    AppendMenuW(menu, MF_STRING | (m_cfg.showTaskbarWidget ? MF_CHECKED : 0), CMD_TASKBAR_WIDGET, S.trayTaskbarWidget);
    if (m_cfg.cutoffActive) {
        AppendMenuW(menu, MF_STRING, CMD_RESTORE_NET, S.trayRestoreNet);
    }
    AppendMenuW(menu, MF_STRING, CMD_PAUSE, m_cfg.monitoring ? S.trayPause : S.trayResume);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (m_cfg.autoStart ? MF_CHECKED : 0), CMD_AUTOSTART, S.trayStartup);
    AppendMenuW(menu, MF_STRING, CMD_LANG, S.trayLang);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CMD_EXIT, S.trayExit);

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(owner);
    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, owner, nullptr);
    DestroyMenu(menu);

    switch (cmd) {
        case CMD_OPEN: ShowMainWindow(); break;
        case CMD_WIDGET: ExecuteAction(HitAction::ToggleWidget, 0, L""); break;
        case CMD_TASKBAR_WIDGET: ExecuteAction(HitAction::ToggleTaskbarWidget, 0, L""); break;
        case CMD_RESTORE_NET: ExecuteAction(HitAction::RestoreInternet, 0, L""); break;
        case CMD_PAUSE: ExecuteAction(HitAction::ToggleMonitor, 0, L""); break;
        case CMD_AUTOSTART: ExecuteAction(HitAction::ToggleAutoStart, 0, L""); break;
        case CMD_LANG: ExecuteAction(HitAction::ToggleLang, 0, L""); break;
        case CMD_EXIT:
            m_exiting = true;
            DestroyWindow(m_mainHwnd);
            break;
        default: break;
    }
}

void AppWindow::CheckDataLimit() {
    if (!m_cfg.limitEnabled || m_cfg.limitBytes == 0) return;
    uint64_t used = m_snap.sinceInstallRx + m_snap.sinceInstallTx;
    if (used >= m_cfg.limitBytes) {
        if (!m_limitNotified) {
            m_limitNotified = true;
            ShowLimitBalloon();
        }
        if (m_cfg.autoCutoff && !m_cfg.cutoffActive) {
            if (CutoffManager::SetSystemInternetBlocked(true, m_monitor.GetDataDir())) {
                m_cfg.cutoffActive = true;
                m_monitor.SaveConfig(m_cfg);
                ShowMainWindow();
            } else if (!m_snap.isAdmin) {
                // Avoid spamming; notify once via balloon and let user grant Admin
                m_cfg.autoCutoff = false;
                m_monitor.SaveConfig(m_cfg);
            }
        }
    }
}

void AppWindow::RefreshSnapshot() {
    m_snap = m_monitor.GetSnapshot(m_cfg.lang);
    CheckDataLimit();
    UpdateTrayTooltip();
    if (m_cfg.showTaskbarWidget && m_taskbarHwnd) {
        PositionTaskbarWidget();
        if (IsWindowVisible(m_taskbarHwnd)) InvalidateRect(m_taskbarHwnd, nullptr, FALSE);
    }
    if (IsWindowVisible(m_mainHwnd)) InvalidateRect(m_mainHwnd, nullptr, FALSE);
    if (IsWindowVisible(m_widgetHwnd)) InvalidateRect(m_widgetHwnd, nullptr, FALSE);
}

D2D1_POINT_2F AppWindow::ClientToDip(HWND hwnd, int px, int py) {
    UINT dpi = GetDpiForWindowSafe(hwnd);
    return D2D1::Point2F(px * 96.0f / dpi, py * 96.0f / dpi);
}

void AppWindow::HitTestMain(float dipX, float dipY, HitAction& outAct, int& outPay, std::wstring& outPath) {
    outAct = HitAction::None;
    outPay = 0;
    outPath.clear();
    const auto& hits = m_ui.GetMainHits();
    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        const auto& r = it->rect;
        if (dipX >= r.left && dipX <= r.right && dipY >= r.top && dipY <= r.bottom) {
            outAct = it->action;
            outPay = it->payload;
            outPath = it->extraPath;
            return;
        }
    }
}

void AppWindow::ExecuteAction(HitAction action, int payload, const std::wstring& extraPath) {
    if (action != HitAction::FocusLimitInput) {
        m_limitInputFocused = false;
    }

    switch (action) {
        case HitAction::CloseToTray:
            HideMainWindow();
            break;
        case HitAction::MinimizeWindow:
            ShowWindow(m_mainHwnd, SW_MINIMIZE);
            break;
        case HitAction::ToggleLang:
            m_cfg.lang = (m_cfg.lang == Lang::FA) ? Lang::EN : Lang::FA;
            m_monitor.SaveConfig(m_cfg);
            m_snap = m_monitor.GetSnapshot(m_cfg.lang);
            break;
        case HitAction::ToggleWidget:
            m_cfg.showWidget = !m_cfg.showWidget;
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::ToggleTaskbarWidget:
            m_cfg.showTaskbarWidget = !m_cfg.showTaskbarWidget;
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::ToggleTopMost:
            m_cfg.widgetTopMost = !m_cfg.widgetTopMost;
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::ToggleBitsUnit:
            m_cfg.speedInBits = !m_cfg.speedInBits;
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::ToggleUsageMode:
            m_cfg.appsAndWuOnlyMode = !m_cfg.appsAndWuOnlyMode;
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::ToggleMonitor:
            m_cfg.monitoring = !m_cfg.monitoring;
            m_monitor.SetMonitoring(m_cfg.monitoring);
            m_monitor.SaveConfig(m_cfg);
            m_snap = m_monitor.GetSnapshot(m_cfg.lang);
            break;
        case HitAction::SelectTab:
            m_activeTab = static_cast<Tab>(payload);
            m_scrollOffset = 0.0f;
            break;
        case HitAction::SelectFilter:
            m_filter = static_cast<AppFilter>(payload);
            m_scrollOffset = 0.0f;
            break;
        case HitAction::ResetSinceInstall:
            m_monitor.ResetSinceInstallCounter();
            m_snap = m_monitor.GetSnapshot(m_cfg.lang);
            m_limitNotified = false;
            if (m_cfg.cutoffActive) RestoreSystemInternet(false);
            break;
        case HitAction::RestoreInternet:
            RestoreSystemInternet(true);
            break;
        case HitAction::OpenLimitEditor:
            m_activeTab = Tab::Settings;
            m_scrollOffset = 0.0f;
            m_limitInputFocused = true;
            break;
        case HitAction::ToggleLimitEnabled:
            m_cfg.limitEnabled = !m_cfg.limitEnabled;
            m_limitNotified = false;
            if (!m_cfg.limitEnabled && m_cfg.cutoffActive) RestoreSystemInternet(false);
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::ToggleAutoCutoff:
            m_cfg.autoCutoff = !m_cfg.autoCutoff;
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::FocusLimitInput:
            m_limitInputFocused = true;
            break;
        case HitAction::ToggleLimitUnit:
            m_limitInputGb = !m_limitInputGb;
            break;
        case HitAction::ApplyLimitInput:
            ApplyLimitFromInput();
            break;
        case HitAction::ApplyLimitPreset: {
            uint64_t mb = static_cast<uint64_t>(payload);
            m_cfg.limitBytes = mb * 1024ULL * 1024ULL;
            m_cfg.limitUnitGb = (mb >= 1024);
            m_cfg.limitEnabled = true;
            m_limitNotified = false;
            SyncLimitInputFromConfig();
            uint64_t used = m_snap.sinceInstallRx + m_snap.sinceInstallTx;
            if (m_cfg.cutoffActive && used < m_cfg.limitBytes) RestoreSystemInternet(false);
            m_monitor.SaveConfig(m_cfg);
            break;
        }
        case HitAction::ToggleAutoStart:
            m_cfg.autoStart = !m_cfg.autoStart;
            StartupManager::SetAutoStart(m_cfg.autoStart, m_snap.isAdmin);
            m_adminTaskActive = StartupManager::IsAdminTaskInstalled();
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::EnableAdmin:
        case HitAction::InstallAdminTask:
            if (m_snap.isAdmin) {
                StartupManager::SetAutoStart(true, true);
                m_cfg.autoStart = true;
                m_adminTaskActive = StartupManager::IsAdminTaskInstalled();
                m_monitor.SaveConfig(m_cfg);
            } else {
                m_monitor.SaveState();
                m_monitor.SaveConfig(m_cfg);
                if (StartupManager::RelaunchElevated(L"--elevated-relaunch")) {
                    m_exiting = true;
                    DestroyWindow(m_mainHwnd);
                    return;
                }
            }
            break;
        case HitAction::OpenAppFolder:
            if (!extraPath.empty()) {
                std::wstring args = L"/select,\"" + extraPath + L"\"";
                ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
            }
            break;
        case HitAction::OpenDataDir:
            ShellExecuteW(nullptr, L"open", m_monitor.GetDataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case HitAction::ResetHistory:
            m_monitor.ResetHistory();
            m_snap = m_monitor.GetSnapshot(m_cfg.lang);
            m_limitNotified = false;
            if (m_cfg.cutoffActive) RestoreSystemInternet(false);
            m_scrollOffset = 0.0f;
            break;
        case HitAction::WidgetOpenMain:
            ShowMainWindow();
            break;
        default:
            break;
    }
    if (IsWindowVisible(m_mainHwnd)) InvalidateRect(m_mainHwnd, nullptr, FALSE);
    if (IsWindowVisible(m_widgetHwnd)) InvalidateRect(m_widgetHwnd, nullptr, FALSE);
    if (IsWindowVisible(m_taskbarHwnd)) InvalidateRect(m_taskbarHwnd, nullptr, FALSE);
}

LRESULT CALLBACK AppWindow::MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = static_cast<AppWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<AppWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMainMsg(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK AppWindow::WidgetWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = static_cast<AppWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<AppWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleWidgetMsg(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK AppWindow::TaskbarWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = static_cast<AppWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<AppWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleTaskbarMsg(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT AppWindow::HandleMainMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (m_taskbarCreatedMsg != 0 && msg == m_taskbarCreatedMsg) {
        m_trayAdded = false;
        AddTrayIcon();
        if (m_cfg.showTaskbarWidget) PositionTaskbarWidget();
        return 0;
    }

    switch (msg) {
        case WM_SHOW_MAIN:
            ShowMainWindow();
            return 0;

        case WM_TIMER:
            if (wp == kTimerTick) RefreshSnapshot();
            return 0;

        case WM_SIZE:
            m_ui.ResizeMain(LOWORD(lp), HIWORD(lp));
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            m_ui.RenderMain(hwnd, m_snap, m_cfg, m_activeTab, m_filter,
                            m_scrollOffset, m_maxScroll, m_hoverAction, m_hoverPayload,
                            m_adminTaskActive, m_limitInputText, m_limitInputFocused, m_limitInputGb);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            D2D1_POINT_2F dip = ClientToDip(hwnd, pt.x, pt.y);
            if (dip.y >= 0 && dip.y <= m_ui.GetMainHeaderHeight()) {
                HitAction act{}; int pay = 0; std::wstring p;
                HitTestMain(dip.x, dip.y, act, pay, p);
                if (act == HitAction::None) return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            D2D1_POINT_2F dip = ClientToDip(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            HitAction act{}; int pay = 0; std::wstring p;
            HitTestMain(dip.x, dip.y, act, pay, p);
            if (act != m_hoverAction || pay != m_hoverPayload) {
                m_hoverAction = act;
                m_hoverPayload = pay;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetCursor(LoadCursorW(nullptr, (act != HitAction::None) ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_MOUSELEAVE:
            if (m_hoverAction != HitAction::None) {
                m_hoverAction = HitAction::None;
                m_hoverPayload = 0;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_LBUTTONUP: {
            D2D1_POINT_2F dip = ClientToDip(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            HitAction act{}; int pay = 0; std::wstring path;
            HitTestMain(dip.x, dip.y, act, pay, path);
            if (act != HitAction::None) ExecuteAction(act, pay, path);
            else if (m_limitInputFocused) {
                m_limitInputFocused = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        case WM_CHAR: {
            if (m_limitInputFocused) {
                wchar_t ch = static_cast<wchar_t>(wp);
                if (ch >= L'0' && ch <= L'9') {
                    if (m_limitInputText == L"0") m_limitInputText.clear();
                    if (m_limitInputText.size() < 7) m_limitInputText.push_back(ch);
                } else if (ch == L'.' && m_limitInputText.find(L'.') == std::wstring::npos) {
                    if (m_limitInputText.empty()) m_limitInputText = L"0";
                    m_limitInputText.push_back(L'.');
                } else if (ch == L'\b') {
                    if (!m_limitInputText.empty()) m_limitInputText.pop_back();
                } else if (ch == L'\r') {
                    ApplyLimitFromInput();
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            m_scrollOffset = std::clamp(m_scrollOffset - (delta / 120.0f) * 38.0f, 0.0f, m_maxScroll);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_TRAYICON:
            if (lp == WM_LBUTTONUP || lp == WM_LBUTTONDBLCLK) {
                if (IsWindowVisible(hwnd)) HideMainWindow();
                else ShowMainWindow();
            } else if (lp == WM_RBUTTONUP) {
                ShowContextMenu(hwnd);
            }
            return 0;

        case WM_CLOSE:
            if (!m_exiting) {
                HideMainWindow();
                return 0;
            }
            break;

        case WM_QUERYENDSESSION:
            m_monitor.SaveConfig(m_cfg);
            m_monitor.SaveState();
            return TRUE;

        case WM_ENDSESSION:
            if (wp) m_monitor.Shutdown();
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, kTimerTick);
            RemoveTrayIcon();
            if (m_widgetHwnd) { DestroyWindow(m_widgetHwnd); m_widgetHwnd = nullptr; }
            if (m_taskbarHwnd) { DestroyWindow(m_taskbarHwnd); m_taskbarHwnd = nullptr; }
            m_monitor.Shutdown();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT AppWindow::HandleWidgetMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_SIZE:
            m_ui.ResizeWidget(LOWORD(lp), HIWORD(lp));
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            m_ui.RenderWidget(hwnd, m_snap, m_cfg, m_widgetHovered);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            if (!m_widgetHovered) { m_widgetHovered = true; InvalidateRect(hwnd, nullptr, FALSE); }
            D2D1_POINT_2F dip = ClientToDip(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            bool onBtn = false;
            for (const auto& h : m_ui.GetWidgetHits()) {
                if (dip.x >= h.rect.left && dip.x <= h.rect.right && dip.y >= h.rect.top && dip.y <= h.rect.bottom) {
                    onBtn = true; break;
                }
            }
            SetCursor(LoadCursorW(nullptr, onBtn ? IDC_HAND : IDC_SIZEALL));
            return 0;
        }
        case WM_MOUSELEAVE:
            if (m_widgetHovered) { m_widgetHovered = false; InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        case WM_LBUTTONDOWN: {
            D2D1_POINT_2F dip = ClientToDip(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            for (const auto& h : m_ui.GetWidgetHits()) {
                if (dip.x >= h.rect.left && dip.x <= h.rect.right && dip.y >= h.rect.top && dip.y <= h.rect.bottom) {
                    ExecuteAction(h.action, h.payload, h.extraPath);
                    return 0;
                }
            }
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        }
        case WM_LBUTTONDBLCLK:
            ShowMainWindow();
            return 0;
        case WM_RBUTTONUP:
            ShowContextMenu(hwnd);
            return 0;
        case WM_EXITSIZEMOVE: {
            RECT wr{}, wa{};
            GetWindowRect(hwnd, &wr);
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
            int w = wr.right - wr.left, h = wr.bottom - wr.top;
            int x = wr.left, y = wr.top;
            if (abs(x - wa.left) < 14) x = wa.left + 8;
            if (abs((wa.right - w) - x) < 14) x = wa.right - w - 8;
            if (abs(y - wa.top) < 14) y = wa.top + 8;
            if (abs((wa.bottom - h) - y) < 14) y = wa.bottom - h - 8;
            SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            m_cfg.widgetX = x; m_cfg.widgetY = y;
            m_monitor.SaveConfig(m_cfg);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT AppWindow::HandleTaskbarMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_SIZE:
            m_ui.ResizeTaskbar(LOWORD(lp), HIWORD(lp));
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            m_ui.RenderTaskbarWidget(hwnd, m_snap, m_cfg, m_taskbarHovered);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            if (!m_taskbarHovered) { m_taskbarHovered = true; InvalidateRect(hwnd, nullptr, FALSE); }
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return 0;
        }
        case WM_MOUSELEAVE:
            if (m_taskbarHovered) { m_taskbarHovered = false; InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        case WM_LBUTTONUP:
            if (IsWindowVisible(m_mainHwnd)) HideMainWindow();
            else ShowMainWindow();
            return 0;
        case WM_RBUTTONUP:
            ShowContextMenu(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace nv
