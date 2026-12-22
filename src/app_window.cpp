#include "app_window.h"
#include <windowsx.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <cwchar>

namespace nv {

static const wchar_t* kMainClass    = L"NetViewMainWndClass";
static const wchar_t* kWidgetClass  = L"NetViewWidgetWndClass";
static const wchar_t* kTaskbarClass = L"NetViewTaskbarWndClass";
static const UINT WM_TRAYICON       = WM_APP + 101;
static const UINT WM_SHOW_MAIN      = WM_APP + 102;
static const UINT_PTR kTimerTick        = 1;
static const UINT_PTR kTimerDrawer      = 2;
static const UINT_PTR kTimerUpdateCheck = 3;
static const int kHotkeyId              = 0x4E56;

enum MenuCmd {
    CMD_OPEN = 1001,
    CMD_WIDGET,
    CMD_TASKBAR_WIDGET,
    CMD_RESTORE_NET,
    CMD_PAUSE,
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

    std::wstring dataDir = ResolveDataDirectory(true);
    MigratePreviousDataIfNeeded(dataDir);
    bool firstRun = (GetFileAttributesW((dataDir + L"\\settings.ini").c_str()) == INVALID_FILE_ATTRIBUTES);

    m_monitor.Initialize(dataDir);
    m_cfg = m_monitor.LoadConfig();
    if (FirewallManager::IsCutoffFlagPresent(dataDir)) m_cfg.cutoffActive = true;

    m_monitor.SetMonitoring(m_cfg.monitoring);
    m_monitor.SetPublicIpEnabled(m_cfg.showPublicIp);
    m_monitor.ConfigurePing(m_cfg.pingEnabled, m_cfg.pingTargets, m_cfg.primaryPingIdx, m_cfg.pingIntervalSec);
    if (m_cfg.hotspotMode) FirewallManager::SetHotspotModeBlocked(true);

    SyncInputsFromConfig();
    m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
    m_uiState.adminTaskActive = StartupManager::IsAdminTaskInstalled();

    if (firstRun) {
        m_cfg.autoStart = true;
        StartupManager::SetAutoStart(true, m_snap.isAdmin);
        m_uiState.adminTaskActive = StartupManager::IsAdminTaskInstalled();
        m_monitor.SaveConfig(m_cfg);
    } else if (m_cfg.autoStart) {
        StartupManager::EnsureAutoStartPathCurrent(m_snap.isAdmin);
        m_uiState.adminTaskActive = StartupManager::IsAdminTaskInstalled();
    }

    CreateMainHwnd();
    CreateWidgetHwnd();
    CreateTaskbarHwnd();
    AddTrayIcon();
    RegisterConfiguredHotkey();

    if (!startMinimized) ShowMainWindow();
    UpdateWidgetVisibility();

    m_updater.SetNotifyWindow(m_mainHwnd);
    SetTimer(m_mainHwnd, kTimerTick, 1000, nullptr);
    SetTimer(m_mainHwnd, kTimerUpdateCheck, 3000, nullptr);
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

void AppWindow::SyncInputsFromConfig() {
    m_uiState.quotaInputGb = m_cfg.limitUnitGb;
    double val = m_uiState.quotaInputGb
        ? (static_cast<double>(m_cfg.limitBytes) / (1024.0 * 1024.0 * 1024.0))
        : (static_cast<double>(m_cfg.limitBytes) / (1024.0 * 1024.0));
    wchar_t buf[32]{};
    if (std::abs(val - std::round(val)) < 0.01) swprintf_s(buf, L"%.0f", std::round(val));
    else swprintf_s(buf, L"%.2f", val);
    m_uiState.quotaInputText = buf;
    m_uiState.pingInputText.clear();
}

void AppWindow::ApplyQuotaFromInput() {
    double val = wcstod(m_uiState.quotaInputText.c_str(), nullptr);
    if (val <= 0.0) val = 1.0;
    uint64_t mult = m_uiState.quotaInputGb ? (1024ULL * 1024ULL * 1024ULL) : (1024ULL * 1024ULL);
    m_cfg.limitBytes = static_cast<uint64_t>(val * static_cast<double>(mult));
    m_cfg.limitUnitGb = m_uiState.quotaInputGb;
    m_cfg.limitEnabled = true;
    m_limitNotified = false;
    m_uiState.focusedField = TextFieldId::None;
    SyncInputsFromConfig();
    if (GetQuotaUsedBytes(m_cfg, m_snap) < m_cfg.limitBytes) RestoreInternetAndClearEnforcement();
    m_monitor.SaveConfig(m_cfg);
}

void AppWindow::AddPingTargetFromInput() {
    std::wstring clean = m_uiState.pingInputText;
    while (!clean.empty() && iswspace(clean.back())) clean.pop_back();
    while (!clean.empty() && iswspace(clean.front())) clean.erase(clean.begin());
    if (!clean.empty()) {
        bool dup = false;
        for (const auto& t : m_cfg.pingTargets) {
            if (ToLower(t) == ToLower(clean)) { dup = true; break; }
        }
        if (!dup) {
            m_cfg.pingTargets.push_back(clean);
            m_cfg.pingTarget = clean;
        }
    }
    m_uiState.pingInputText.clear();
    m_uiState.focusedField = TextFieldId::None;
    m_monitor.ConfigurePing(m_cfg.pingEnabled, m_cfg.pingTargets, m_cfg.primaryPingIdx, m_cfg.pingIntervalSec);
    m_monitor.SaveConfig(m_cfg);
}

void AppWindow::BrowseAndBlockAppExe() {
    if (!m_snap.isAdmin) {
        ExecuteAction(HitAction::EnableAdmin, 0, L"");
        return;
    }
    wchar_t fileBuf[MAX_PATH]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = m_mainHwnd;
    ofn.lpstrFilter = L"Executables (*.exe)\0*.exe\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        m_monitor.AddCustomExeRule(fileBuf, true);
        m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
    }
}

void AppWindow::RestoreInternetAndClearEnforcement() {
    if (m_cfg.cutoffActive) {
        FirewallManager::SetSystemInternetBlocked(false, m_monitor.GetDataDir());
        m_cfg.cutoffActive = false;
    }
    if (m_quotaNonWlBlocked) {
        m_monitor.BlockNonWhitelistedActiveApps(false);
        m_quotaNonWlBlocked = false;
    }
    if (m_quotaThrottled) {
        m_monitor.SetQuotaThrottleActive(false);
        m_quotaThrottled = false;
    }
    m_monitor.SaveConfig(m_cfg);
}

void AppWindow::RegisterConfiguredHotkey() {
    if (!m_mainHwnd) return;
    UnregisterHotKey(m_mainHwnd, kHotkeyId);
    if (m_cfg.resetHotkey == HotkeyMode::CtrlShiftR) {
        RegisterHotKey(m_mainHwnd, kHotkeyId, MOD_CONTROL | MOD_SHIFT, 'R');
    } else if (m_cfg.resetHotkey == HotkeyMode::CtrlAltR) {
        RegisterHotKey(m_mainHwnd, kHotkeyId, MOD_CONTROL | MOD_ALT, 'R');
    }
}

void AppWindow::ApplyWindowRounding(HWND hwnd, int radiusPx) {
    const DWORD DWMWA_CORNER_PREF = 33;
    DWORD pref = 2; // DWMWCP_ROUND
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_CORNER_PREF, &pref, sizeof(pref)))) {
        RECT rc{}; GetClientRect(hwnd, &rc);
        SetWindowRgn(hwnd, CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, radiusPx, radiusPx), TRUE);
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

    auto dpiSz = m_ui.GetTargetDpi(nullptr);
    int w = MulDiv(452, static_cast<int>(dpiSz.width), 96);
    int h = MulDiv(720, static_cast<int>(dpiSz.height), 96);
    RECT wa{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - h) / 2;

    m_mainHwnd = CreateWindowExW(WS_EX_APPWINDOW, kMainClass, L"NetView V 0.0.6",
                                 WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
                                 x, y, w, h, nullptr, nullptr, m_hInst, this);
    ApplyWindowRounding(m_mainHwnd, MulDiv(14, static_cast<int>(dpiSz.width), 96));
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

    auto dpiSz = m_ui.GetTargetDpi(nullptr);
    int w = MulDiv(284, static_cast<int>(dpiSz.width), 96);
    int h = MulDiv(80, static_cast<int>(dpiSz.height), 96);
    DWORD exStyle = WS_EX_TOOLWINDOW | WS_EX_LAYERED | (m_cfg.widgetTopMost ? WS_EX_TOPMOST : 0);
    m_widgetHwnd = CreateWindowExW(exStyle, kWidgetClass, L"NetView Widget", WS_POPUP,
                                   0, 0, w, h, nullptr, nullptr, m_hInst, this);
    SetLayeredWindowAttributes(m_widgetHwnd, 0, static_cast<BYTE>(m_cfg.widgetOpacity), LWA_ALPHA);
    PositionWidgetDefault();
    ApplyWindowRounding(m_widgetHwnd, MulDiv(14, static_cast<int>(dpiSz.width), 96));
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

    auto dpiSz = m_ui.GetTargetDpi(nullptr);
    int w = MulDiv(260, static_cast<int>(dpiSz.width), 96);
    int h = MulDiv(36, static_cast<int>(dpiSz.height), 96);
    m_taskbarHwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED,
                                    kTaskbarClass, L"NetView Taskbar", WS_POPUP,
                                    0, 0, w, h, nullptr, nullptr, m_hInst, this);
    SetLayeredWindowAttributes(m_taskbarHwnd, 0, 245, LWA_ALPHA);
    PositionTaskbarWidget();
    ApplyWindowRounding(m_taskbarHwnd, MulDiv(8, static_cast<int>(dpiSz.width), 96));
}

void AppWindow::PositionWidgetDefault() {
    RECT wr{}; GetWindowRect(m_widgetHwnd, &wr);
    int w = wr.right - wr.left, h = wr.bottom - wr.top;
    RECT wa{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = m_cfg.widgetX, y = m_cfg.widgetY;
    if (x < wa.left - w / 2 || x > wa.right - 20 || y < wa.top - 10 || y > wa.bottom - 20) {
        x = wa.right - w - 18;
        y = wa.bottom - h - 18;
    }
    SetWindowPos(m_widgetHwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void AppWindow::PositionTaskbarWidget() {
    if (!m_taskbarHwnd) return;
    bool anyMetric = (m_cfg.tbShowPing || m_cfg.tbShowDl || m_cfg.tbShowUl || m_cfg.tbShowData);
    if (!m_cfg.showTaskbarWidget || !anyMetric) {
        ShowWindow(m_taskbarHwnd, SW_HIDE);
        return;
    }
    HWND hTray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!hTray || !IsWindowVisible(hTray)) {
        ShowWindow(m_taskbarHwnd, SW_HIDE);
        return;
    }
    RECT trayR{}; GetWindowRect(hTray, &trayR);
    int trayH = trayR.bottom - trayR.top;
    if (trayH < 24) return;

    auto dpiSz = m_ui.GetTargetDpi(hTray);
    UINT dpi = static_cast<UINT>(dpiSz.width);
    float dipW = m_ui.ComputeTaskbarWidthDip(m_snap, m_cfg);
    int w = MulDiv(static_cast<int>(dipW), dpi, 96);
    int h = std::max(MulDiv(28, dpi, 96), trayH - MulDiv(8, dpi, 96));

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
    ApplyWindowRounding(m_taskbarHwnd, MulDiv(8, dpi, 96));
}

void AppWindow::ShowMainWindow() {
    if (!m_mainHwnd) return;
    if (IsIconic(m_mainHwnd)) ShowWindow(m_mainHwnd, SW_RESTORE);
    else ShowWindow(m_mainHwnd, SW_SHOW);
    SetForegroundWindow(m_mainHwnd);
    InvalidateRect(m_mainHwnd, nullptr, FALSE);
}

void AppWindow::HideMainWindow() { if (m_mainHwnd) ShowWindow(m_mainHwnd, SW_HIDE); }

void AppWindow::UpdateWidgetVisibility() {
    if (m_widgetHwnd) {
        int wantDipH = static_cast<int>(std::round(m_ui.ComputeWidgetHeightDip(m_snap, m_cfg)));
        if (wantDipH != m_lastWidgetDipH) {
            m_lastWidgetDipH = wantDipH;
            auto dpiSz = m_ui.GetTargetDpi(m_widgetHwnd);
            int wPx = MulDiv(284, static_cast<int>(dpiSz.width), 96);
            int hPx = MulDiv(wantDipH, static_cast<int>(dpiSz.height), 96);
            RECT wr{}, wa{}; GetWindowRect(m_widgetHwnd, &wr); SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
            int x = wr.left, y = wr.top;
            if (y + hPx > wa.bottom - 8) y = std::max<int>(wa.top + 8, wa.bottom - hPx - 8);
            SetWindowPos(m_widgetHwnd, m_cfg.widgetTopMost ? HWND_TOPMOST : HWND_NOTOPMOST,
                         x, y, wPx, hPx, SWP_NOACTIVATE);
            ApplyWindowRounding(m_widgetHwnd, MulDiv(14, static_cast<int>(dpiSz.width), 96));
        } else {
            SetWindowPos(m_widgetHwnd, m_cfg.widgetTopMost ? HWND_TOPMOST : HWND_NOTOPMOST,
                         0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        ShowWindow(m_widgetHwnd, m_cfg.showWidget ? SW_SHOWNOACTIVATE : SW_HIDE);
        if (m_cfg.showWidget) InvalidateRect(m_widgetHwnd, nullptr, FALSE);
    }
    if (m_taskbarHwnd) {
        bool anyMetric = (m_cfg.tbShowPing || m_cfg.tbShowDl || m_cfg.tbShowUl || m_cfg.tbShowData);
        if (m_cfg.showTaskbarWidget && anyMetric) {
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
    wcscpy_s(nid.szTip, L"NetView V 0.0.6");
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
    std::wstring tip = L"NetView  ↓ " + FormatSpeed(m_snap.rxSpeed, m_cfg.speedInBits) +
                       L"  ↑ " + FormatSpeed(m_snap.txSpeed, m_cfg.speedInBits) +
                       L"\n" + S.today + L": " + FormatBytes(m_snap.todayRx + m_snap.todayTx);
    if (m_snap.ping.latencyMs >= 0) tip += L"  •  " + std::to_wstring(m_snap.ping.latencyMs) + L" ms";
    wcsncpy_s(nid.szTip, tip.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void AppWindow::ShowBalloon(const wchar_t* title, const wchar_t* body, DWORD infoFlag) {
    if (!m_trayAdded || !m_mainHwnd) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = m_mainHwnd;
    nid.uID = 1;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = infoFlag | NIIF_RESPECT_QUIET_TIME;
    wcsncpy_s(nid.szInfoTitle, title, _TRUNCATE);
    wcsncpy_s(nid.szInfo, body, _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void AppWindow::ShowContextMenu(HWND owner) {
    const Strings& S = GetStrings(m_cfg.lang);
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, CMD_OPEN, S.trayOpen);
    AppendMenuW(menu, MF_STRING | (m_cfg.showWidget ? MF_CHECKED : 0), CMD_WIDGET, S.trayWidget);
    AppendMenuW(menu, MF_STRING | (m_cfg.showTaskbarWidget ? MF_CHECKED : 0), CMD_TASKBAR_WIDGET, S.trayTaskbar);
    if (m_cfg.cutoffActive || m_quotaNonWlBlocked || m_quotaThrottled) {
        AppendMenuW(menu, MF_STRING, CMD_RESTORE_NET, S.trayRestoreNet);
    }
    AppendMenuW(menu, MF_STRING, CMD_PAUSE, m_cfg.monitoring ? S.trayPause : S.trayResume);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CMD_EXIT, S.trayExit);

    POINT pt{}; GetCursorPos(&pt);
    SetForegroundWindow(owner);
    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, owner, nullptr);
    DestroyMenu(menu);

    switch (cmd) {
        case CMD_OPEN: ShowMainWindow(); break;
        case CMD_WIDGET: ExecuteAction(HitAction::ToggleWidget, 0, L""); break;
        case CMD_TASKBAR_WIDGET: ExecuteAction(HitAction::ToggleTaskbarWidget, 0, L""); break;
        case CMD_RESTORE_NET: ExecuteAction(HitAction::RestoreInternet, 0, L""); break;
        case CMD_PAUSE: ExecuteAction(HitAction::ToggleMonitor, 0, L""); break;
        case CMD_EXIT: m_exiting = true; DestroyWindow(m_mainHwnd); break;
        default: break;
    }
}

void AppWindow::CheckScheduledQuotaReset() {
    if (m_cfg.quotaResetSchedule == QuotaPeriod::Custom) return;
    std::wstring key;
    if (m_cfg.quotaResetSchedule == QuotaPeriod::Daily) key = TodayDateString();
    else if (m_cfg.quotaResetSchedule == QuotaPeriod::Weekly) key = CurrentWeekKey();
    else if (m_cfg.quotaResetSchedule == QuotaPeriod::Monthly) key = CurrentMonthPrefix();
    if (key.empty()) return;

    if (m_cfg.lastQuotaResetKey.empty()) {
        m_cfg.lastQuotaResetKey = key;
        m_monitor.SaveConfig(m_cfg);
        return;
    }
    if (m_cfg.lastQuotaResetKey != key) {
        m_cfg.lastQuotaResetKey = key;
        m_limitNotified = false;
        RestoreInternetAndClearEnforcement();
        if (m_cfg.quotaResetSchedule == QuotaPeriod::Daily) m_monitor.ResetTodayCounter();
        else if (m_cfg.quotaResetSchedule == QuotaPeriod::Monthly) m_monitor.ResetMonthCounter();
        m_monitor.SaveConfig(m_cfg);
    }
}

void AppWindow::CheckDataQuota() {
    if (!m_cfg.limitEnabled || m_cfg.limitBytes == 0) return;
    uint64_t used = GetQuotaUsedBytes(m_cfg, m_snap);
    if (used >= m_cfg.limitBytes) {
        if (!m_limitNotified) {
            m_limitNotified = true;
            const Strings& S = GetStrings(m_cfg.lang);
            ShowBalloon(S.quotaReachedTitle, S.quotaReachedBody, NIIF_WARNING);
            MessageBeep(MB_ICONWARNING);
        }
        if (m_cfg.quotaAction == QuotaAction::Throttle && !m_quotaThrottled) {
            m_quotaThrottled = true;
            m_monitor.SetQuotaThrottleActive(true);
        } else if (m_cfg.quotaAction == QuotaAction::BlockNonWhitelist && !m_quotaNonWlBlocked) {
            m_quotaNonWlBlocked = true;
            m_monitor.BlockNonWhitelistedActiveApps(true);
        } else if (m_cfg.quotaAction == QuotaAction::BlockSystem && !m_cfg.cutoffActive) {
            if (FirewallManager::SetSystemInternetBlocked(true, m_monitor.GetDataDir())) {
                m_cfg.cutoffActive = true;
                m_monitor.SaveConfig(m_cfg);
                ShowMainWindow();
            }
        }
    }
}

void AppWindow::RefreshSnapshot() {
    if (!m_trayAdded) AddTrayIcon();
    CheckScheduledQuotaReset();
    m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
    ++m_pingSliderTick;
    m_snap.pingSliderStep = m_pingSliderTick / 2;
    CheckDataQuota();
    UpdateTrayTooltip();
    if (m_cfg.showWidget && m_widgetHwnd) {
        int wantDipH = static_cast<int>(std::round(m_ui.ComputeWidgetHeightDip(m_snap, m_cfg)));
        if (wantDipH != m_lastWidgetDipH) UpdateWidgetVisibility();
    }
    if (m_cfg.showTaskbarWidget && m_taskbarHwnd) {
        PositionTaskbarWidget();
        if (IsWindowVisible(m_taskbarHwnd)) InvalidateRect(m_taskbarHwnd, nullptr, FALSE);
    }
    if (IsWindowVisible(m_mainHwnd)) InvalidateRect(m_mainHwnd, nullptr, FALSE);
    if (IsWindowVisible(m_widgetHwnd)) InvalidateRect(m_widgetHwnd, nullptr, FALSE);
}

void AppWindow::DoExport(bool isJson) {
    wchar_t fileBuf[MAX_PATH] = L"NetView_Report.csv";
    if (isJson) wcscpy_s(fileBuf, L"NetView_Report.json");

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = m_mainHwnd;
    ofn.lpstrFilter = isJson ? L"JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0"
                             : L"CSV Files (*.csv)\0*.csv\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = isJson ? L"json" : L"csv";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;

    if (GetSaveFileNameW(&ofn)) {
        bool ok = isJson ? m_monitor.ExportReportJson(fileBuf, m_uiState.historyPeriod, m_cfg.lang)
                         : m_monitor.ExportReportCsv(fileBuf, m_uiState.historyPeriod, m_cfg.lang);
        if (ok) {
            const Strings& S = GetStrings(m_cfg.lang);
            ShowBalloon(S.exportDoneTitle, S.exportDoneBody, NIIF_INFO);
        }
    }
}

D2D1_POINT_2F AppWindow::ClientToDip(HWND hwnd, int px, int py) {
    RECT rc{}; GetClientRect(hwnd, &rc);
    float cw = static_cast<float>(std::max(1L, rc.right - rc.left));
    float ch = static_cast<float>(std::max(1L, rc.bottom - rc.top));
    D2D1_SIZE_F dipSz = (hwnd == m_widgetHwnd) ? m_ui.GetWidgetDipSize(hwnd) : m_ui.GetMainDipSize(hwnd);
    return D2D1::Point2F(px * dipSz.width / cw, py * dipSz.height / ch);
}

void AppWindow::HitTestMain(float dipX, float dipY, HitAction& outAct, int& outPay, std::wstring& outKey) {
    outAct = HitAction::None;
    outPay = 0;
    outKey.clear();
    const auto& hits = m_ui.GetMainHits();
    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        const auto& r = it->rect;
        if (dipX >= r.left && dipX <= r.right && dipY >= r.top && dipY <= r.bottom) {
            outAct = it->action;
            outPay = it->payload;
            outKey = it->extraKey;
            return;
        }
    }
}

void AppWindow::ExecuteAction(HitAction action, int payload, const std::wstring& extraKey) {
    if (action != HitAction::FocusField) m_uiState.focusedField = TextFieldId::None;

    switch (action) {
        case HitAction::CloseToTray: HideMainWindow(); break;
        case HitAction::MinimizeWindow: ShowWindow(m_mainHwnd, SW_MINIMIZE); break;
        case HitAction::ToggleDrawer:
            m_uiState.drawerOpen = !m_uiState.drawerOpen;
            SetTimer(m_mainHwnd, kTimerDrawer, 16, nullptr);
            break;
        case HitAction::CloseDrawer:
            m_uiState.drawerOpen = false;
            SetTimer(m_mainHwnd, kTimerDrawer, 16, nullptr);
            break;
        case HitAction::NavigatePage:
            m_uiState.activePage = static_cast<Page>(payload);
            m_uiState.scrollOffset = 0.0f;
            if (m_uiState.drawerOpen) {
                m_uiState.drawerOpen = false;
                SetTimer(m_mainHwnd, kTimerDrawer, 16, nullptr);
            }
            break;
        case HitAction::SetLang:
            m_cfg.lang = static_cast<Lang>(std::clamp(payload, 0, kLangCount - 1));
            m_monitor.SaveConfig(m_cfg);
            m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
            m_snap.pingSliderStep = m_pingSliderTick / 2;
            break;
        case HitAction::ToggleHideIp:
            m_cfg.hideIp = !m_cfg.hideIp;
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::ToggleShowPublicIp:
            m_cfg.showPublicIp = !m_cfg.showPublicIp;
            m_monitor.SetPublicIpEnabled(m_cfg.showPublicIp);
            m_monitor.SaveConfig(m_cfg);
            m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
            m_snap.pingSliderStep = m_pingSliderTick / 2;
            break;
        case HitAction::ToggleHotspotMode:
            if (!m_snap.isAdmin) {
                ExecuteAction(HitAction::EnableAdmin, 0, L"");
                return;
            }
            m_cfg.hotspotMode = !m_cfg.hotspotMode;
            FirewallManager::SetHotspotModeBlocked(m_cfg.hotspotMode);
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::ToggleWidget:
            m_cfg.showWidget = !m_cfg.showWidget;
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::CycleWidgetMode:
            m_cfg.widgetMode = static_cast<WidgetMode>((static_cast<int>(m_cfg.widgetMode) + 1) % 3);
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::SetWidgetMode:
            m_cfg.widgetMode = static_cast<WidgetMode>(std::clamp(payload, 0, 2));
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
        case HitAction::ToggleMonitor:
            m_cfg.monitoring = !m_cfg.monitoring;
            m_monitor.SetMonitoring(m_cfg.monitoring);
            m_monitor.SaveConfig(m_cfg);
            m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
            break;
        case HitAction::SelectFilter:
            m_uiState.filter = static_cast<AppFilter>(payload);
            m_uiState.scrollOffset = 0.0f;
            break;
        case HitAction::ToggleAppSortOrder:
            m_cfg.appSortAsc = !m_cfg.appSortAsc;
            m_monitor.SaveConfig(m_cfg);
            m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
            m_snap.pingSliderStep = m_pingSliderTick / 2;
            break;
        case HitAction::TogglePinApp: {
            bool curPin = false;
            for (const auto& a : m_snap.apps) if (a.exeKey == extraKey) { curPin = a.rule.pinned; break; }
            m_monitor.SetAppPinned(extraKey, !curPin);
            m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
            break;
        }
        case HitAction::ToggleBlockApp: {
            if (!m_snap.isAdmin) { ExecuteAction(HitAction::EnableAdmin, 0, L""); return; }
            bool curBlk = false;
            for (const auto& a : m_snap.apps) if (a.exeKey == extraKey) { curBlk = a.rule.blocked; break; }
            m_monitor.SetAppBlocked(extraKey, !curBlk);
            m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
            break;
        }
        case HitAction::OpenSpeedCapModal: {
            m_uiState.speedCapModalOpen = true;
            m_uiState.speedCapExeKey = extraKey;
            m_uiState.speedCapAppName = extraKey;
            m_uiState.speedCapDlText = L"0";
            m_uiState.speedCapUlText = L"0";
            for (const auto& a : m_snap.apps) {
                if (a.exeKey == extraKey) {
                    m_uiState.speedCapAppName = a.displayName;
                    m_uiState.speedCapDlText = std::to_wstring(a.rule.dlLimitKbps);
                    m_uiState.speedCapUlText = std::to_wstring(a.rule.ulLimitKbps);
                    break;
                }
            }
            m_uiState.focusedField = TextFieldId::AppDlLimit;
            break;
        }
        case HitAction::ApplySpeedCap: {
            if (!m_snap.isAdmin) { ExecuteAction(HitAction::EnableAdmin, 0, L""); return; }
            uint64_t dlK = _wtoi64(m_uiState.speedCapDlText.c_str());
            uint64_t ulK = _wtoi64(m_uiState.speedCapUlText.c_str());
            m_monitor.SetAppSpeedLimit(m_uiState.speedCapExeKey, dlK, ulK);
            m_uiState.speedCapModalOpen = false;
            m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
            break;
        }
        case HitAction::ClearSpeedCap:
            m_monitor.SetAppSpeedLimit(m_uiState.speedCapExeKey, 0, 0);
            m_uiState.speedCapModalOpen = false;
            m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
            break;
        case HitAction::CancelSpeedCap:
            m_uiState.speedCapModalOpen = false;
            break;
        case HitAction::PromptReset:
            m_uiState.confirmReset = static_cast<ConfirmTarget>(payload);
            break;
        case HitAction::ConfirmResetYes: {
            ConfirmTarget tgt = m_uiState.confirmReset;
            m_uiState.confirmReset = ConfirmTarget::None;
            if (tgt == ConfirmTarget::Session) m_monitor.ResetSessionCounter();
            else if (tgt == ConfirmTarget::Today) m_monitor.ResetTodayCounter();
            else if (tgt == ConfirmTarget::Month) m_monitor.ResetMonthCounter();
            else if (tgt == ConfirmTarget::Watchlist) m_monitor.ResetWatchlistCounters();
            else if (tgt == ConfirmTarget::AllStats) m_monitor.ResetAllCounters();
            m_limitNotified = false;
            RestoreInternetAndClearEnforcement();
            m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
            break;
        }
        case HitAction::ConfirmResetCancel:
            m_uiState.confirmReset = ConfirmTarget::None;
            break;
        case HitAction::RestoreInternet:
            m_cfg.quotaAction = QuotaAction::NotifyOnly;
            RestoreInternetAndClearEnforcement();
            break;
        case HitAction::ToggleQuotaEnabled:
            m_cfg.limitEnabled = !m_cfg.limitEnabled;
            m_limitNotified = false;
            if (!m_cfg.limitEnabled) RestoreInternetAndClearEnforcement();
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::SetQuotaPeriod:
            m_cfg.quotaPeriod = static_cast<QuotaPeriod>(payload);
            m_limitNotified = false;
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::SetQuotaAction:
            m_cfg.quotaAction = static_cast<QuotaAction>(payload);
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::SetQuotaSchedule:
            m_cfg.quotaResetSchedule = static_cast<QuotaPeriod>(payload);
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::FocusField:
            m_uiState.focusedField = static_cast<TextFieldId>(payload);
            break;
        case HitAction::ToggleQuotaUnit:
            m_uiState.quotaInputGb = !m_uiState.quotaInputGb;
            break;
        case HitAction::ApplyQuotaInput:
            ApplyQuotaFromInput();
            break;
        case HitAction::ApplyQuotaPreset: {
            uint64_t mb = static_cast<uint64_t>(payload);
            m_cfg.limitBytes = mb * 1024ULL * 1024ULL;
            m_cfg.limitUnitGb = (mb >= 1024);
            m_cfg.limitEnabled = true;
            m_limitNotified = false;
            SyncInputsFromConfig();
            if (GetQuotaUsedBytes(m_cfg, m_snap) < m_cfg.limitBytes) RestoreInternetAndClearEnforcement();
            m_monitor.SaveConfig(m_cfg);
            break;
        }
        case HitAction::ClearAllAppRules:
            m_monitor.ClearAllAppRules();
            m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
            break;
        case HitAction::BrowseAndBlockApp:
            BrowseAndBlockAppExe();
            break;
        case HitAction::SetHistoryPeriod:
            m_uiState.historyPeriod = static_cast<HistoryPeriod>(payload);
            break;
        case HitAction::ExportCsv:
            DoExport(false);
            break;
        case HitAction::ExportJson:
            DoExport(true);
            break;
        case HitAction::ToggleAutoStart:
            m_cfg.autoStart = !m_cfg.autoStart;
            StartupManager::SetAutoStart(m_cfg.autoStart, m_snap.isAdmin);
            m_uiState.adminTaskActive = StartupManager::IsAdminTaskInstalled();
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::TogglePortable:
            m_cfg.portableMode = !m_cfg.portableMode;
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::CycleHotkey:
            m_cfg.resetHotkey = static_cast<HotkeyMode>((static_cast<int>(m_cfg.resetHotkey) + 1) % 3);
            RegisterConfiguredHotkey();
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::EnableAdmin:
        case HitAction::InstallAdminTask:
            if (m_snap.isAdmin) {
                StartupManager::SetAutoStart(true, true);
                m_cfg.autoStart = true;
                m_uiState.adminTaskActive = StartupManager::IsAdminTaskInstalled();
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
            if (!extraKey.empty()) {
                std::wstring args = L"/select,\"" + extraKey + L"\"";
                ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
            }
            break;
        case HitAction::OpenDataDir:
            ShellExecuteW(nullptr, L"open", m_monitor.GetDataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case HitAction::TogglePingEnabled:
            m_cfg.pingEnabled = !m_cfg.pingEnabled;
            m_monitor.ConfigurePing(m_cfg.pingEnabled, m_cfg.pingTargets, m_cfg.primaryPingIdx, m_cfg.pingIntervalSec);
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::SetPingInterval:
            m_cfg.pingIntervalSec = payload;
            m_monitor.ConfigurePing(m_cfg.pingEnabled, m_cfg.pingTargets, m_cfg.primaryPingIdx, m_cfg.pingIntervalSec);
            m_monitor.SaveConfig(m_cfg);
            break;
        case HitAction::AddPingTarget:
            AddPingTargetFromInput();
            break;
        case HitAction::RemovePingTarget:
            if (payload >= 0 && payload < static_cast<int>(m_cfg.pingTargets.size())) {
                m_cfg.pingTargets.erase(m_cfg.pingTargets.begin() + payload);
                if (m_cfg.primaryPingIdx >= static_cast<int>(m_cfg.pingTargets.size())) {
                    m_cfg.primaryPingIdx = std::max(0, static_cast<int>(m_cfg.pingTargets.size()) - 1);
                }
                m_monitor.ConfigurePing(m_cfg.pingEnabled, m_cfg.pingTargets, m_cfg.primaryPingIdx, m_cfg.pingIntervalSec);
                m_monitor.SaveConfig(m_cfg);
            }
            break;
        case HitAction::SetPrimaryPingTarget:
            if (payload >= 0 && payload < static_cast<int>(m_cfg.pingTargets.size())) {
                m_cfg.primaryPingIdx = payload;
                m_monitor.ConfigurePing(m_cfg.pingEnabled, m_cfg.pingTargets, m_cfg.primaryPingIdx, m_cfg.pingIntervalSec);
                m_monitor.SaveConfig(m_cfg);
            }
            break;
        case HitAction::ToggleTbShowPing:
            m_cfg.tbShowPing = !m_cfg.tbShowPing;
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::ToggleTbPingSlider:
            m_cfg.tbPingSlider = !m_cfg.tbPingSlider;
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::ToggleTbShowDl:
            m_cfg.tbShowDl = !m_cfg.tbShowDl;
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::ToggleTbShowUl:
            m_cfg.tbShowUl = !m_cfg.tbShowUl;
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::ToggleTbShowData:
            m_cfg.tbShowData = !m_cfg.tbShowData;
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::SetTbDataSource:
            m_cfg.tbDataSource = static_cast<TaskbarDataSource>(payload);
            m_monitor.SaveConfig(m_cfg);
            UpdateWidgetVisibility();
            break;
        case HitAction::ToggleSettingsCat:
            if (payload >= 0 && payload < 5) {
                m_uiState.setCatOpen[payload] = !m_uiState.setCatOpen[payload];
            }
            break;
        case HitAction::CheckUpdates:
            m_updater.CheckForUpdatesAsync();
            break;
        case HitAction::DownloadUpdate:
            m_updater.DownloadAndApplyAsync(m_cfg.portableMode);
            break;
        case HitAction::OpenGitHub:
            ShellExecuteW(nullptr, L"open", kGitHubUrl, nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case HitAction::OpenTelegram:
            ShellExecuteW(nullptr, L"open", kTelegramUrl, nullptr, nullptr, SW_SHOWNORMAL);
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
        PositionTaskbarWidget();
        return 0;
    }

    switch (msg) {
        case WM_SHOW_MAIN:
            ShowMainWindow();
            return 0;

        case WM_HOTKEY:
            if (wp == kHotkeyId) {
                m_monitor.ResetSessionCounter();
                m_snap = m_monitor.GetSnapshot(m_cfg.lang, m_cfg.appSortAsc);
                InvalidateRect(hwnd, nullptr, FALSE);
                if (IsWindowVisible(m_widgetHwnd)) InvalidateRect(m_widgetHwnd, nullptr, FALSE);
                if (IsWindowVisible(m_taskbarHwnd)) InvalidateRect(m_taskbarHwnd, nullptr, FALSE);
            }
            return 0;

        case WM_UPDATE_STATUS:
            m_updInfo = m_updater.GetInfo();
            if (m_updInfo.state == UpdateState::Available && !m_updateNotified) {
                m_updateNotified = true;
                const Strings& S = GetStrings(m_cfg.lang);
                std::wstring msg = std::wstring(L"V ") + m_updInfo.latestVersion + L" — " + S.updBanner;
                ShowBalloon(S.updTitle, msg.c_str(), NIIF_INFO);
            } else if (m_updInfo.state == UpdateState::ReadyToRestart) {
                m_exiting = true;
                DestroyWindow(hwnd);
                return 0;
            }
            if (IsWindowVisible(hwnd)) InvalidateRect(hwnd, nullptr, FALSE);
            return 0;

        case WM_TIMER:
            if (wp == kTimerTick) {
                RefreshSnapshot();
            } else if (wp == kTimerUpdateCheck) {
                KillTimer(hwnd, kTimerUpdateCheck);
                m_updater.CheckForUpdatesAsync();
            } else if (wp == kTimerDrawer) {
                float target = m_uiState.drawerOpen ? 1.0f : 0.0f;
                float diff = target - m_uiState.drawerProgress;
                if (std::abs(diff) < 0.05f) {
                    m_uiState.drawerProgress = target;
                    KillTimer(hwnd, kTimerDrawer);
                } else {
                    m_uiState.drawerProgress += diff * 0.35f;
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_SIZE:
            m_ui.ResizeMain(LOWORD(lp), HIWORD(lp));
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            m_ui.RenderMain(hwnd, m_snap, m_cfg, m_uiState, m_updInfo);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            D2D1_POINT_2F dip = ClientToDip(hwnd, pt.x, pt.y);
            if (dip.y >= 0 && dip.y <= m_ui.GetMainHeaderHeight() &&
                m_uiState.confirmReset == ConfirmTarget::None && !m_uiState.speedCapModalOpen) {
                HitAction act{}; int pay = 0; std::wstring k;
                HitTestMain(dip.x, dip.y, act, pay, k);
                if (act == HitAction::None) return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            D2D1_POINT_2F dip = ClientToDip(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            HitAction act{}; int pay = 0; std::wstring key;
            HitTestMain(dip.x, dip.y, act, pay, key);
            if (act != m_uiState.hoveredAction || pay != m_uiState.hoveredPayload || key != m_uiState.hoveredKey) {
                m_uiState.hoveredAction = act;
                m_uiState.hoveredPayload = pay;
                m_uiState.hoveredKey = key;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetCursor(LoadCursorW(nullptr, (act != HitAction::None) ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_MOUSELEAVE:
            if (m_uiState.hoveredAction != HitAction::None) {
                m_uiState.hoveredAction = HitAction::None;
                m_uiState.hoveredPayload = 0;
                m_uiState.hoveredKey.clear();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_LBUTTONUP: {
            D2D1_POINT_2F dip = ClientToDip(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            HitAction act{}; int pay = 0; std::wstring key;
            HitTestMain(dip.x, dip.y, act, pay, key);
            if (act != HitAction::None) ExecuteAction(act, pay, key);
            else if (m_uiState.focusedField != TextFieldId::None) {
                m_uiState.focusedField = TextFieldId::None;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        case WM_CHAR: {
            if (m_uiState.focusedField == TextFieldId::None) return 0;
            wchar_t ch = static_cast<wchar_t>(wp);
            if (m_uiState.focusedField == TextFieldId::PingTarget) {
                if (ch == L'\b') { if (!m_uiState.pingInputText.empty()) m_uiState.pingInputText.pop_back(); }
                else if (ch == L'\r') AddPingTargetFromInput();
                else if (ch >= 33 && ch <= 126 && m_uiState.pingInputText.size() < 48) {
                    m_uiState.pingInputText.push_back(ch);
                }
            } else {
                std::wstring* target = &m_uiState.quotaInputText;
                bool allowDot = true;
                if (m_uiState.focusedField == TextFieldId::AppDlLimit) { target = &m_uiState.speedCapDlText; allowDot = false; }
                else if (m_uiState.focusedField == TextFieldId::AppUlLimit) { target = &m_uiState.speedCapUlText; allowDot = false; }

                if (ch >= L'0' && ch <= L'9') {
                    if (*target == L"0") target->clear();
                    if (target->size() < 7) target->push_back(ch);
                } else if (allowDot && ch == L'.' && target->find(L'.') == std::wstring::npos) {
                    if (target->empty()) *target = L"0";
                    target->push_back(L'.');
                } else if (ch == L'\b') {
                    if (!target->empty()) target->pop_back();
                } else if (ch == L'\r') {
                    if (m_uiState.focusedField == TextFieldId::QuotaCap) ApplyQuotaFromInput();
                    else ExecuteAction(HitAction::ApplySpeedCap, 0, L"");
                }
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_MOUSEWHEEL: {
            if (!m_uiState.drawerOpen && m_uiState.confirmReset == ConfirmTarget::None && !m_uiState.speedCapModalOpen) {
                int delta = GET_WHEEL_DELTA_WPARAM(wp);
                m_uiState.scrollOffset = std::clamp(m_uiState.scrollOffset - (delta / 120.0f) * 38.0f, 0.0f, m_uiState.maxScroll);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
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
            if (!m_exiting) { HideMainWindow(); return 0; }
            break;

        case WM_QUERYENDSESSION:
            m_monitor.SaveConfig(m_cfg);
            m_monitor.SaveState();
            return TRUE;

        case WM_ENDSESSION:
            if (wp) m_monitor.Shutdown();
            return 0;

        case WM_DESTROY:
            UnregisterHotKey(hwnd, kHotkeyId);
            KillTimer(hwnd, kTimerTick);
            KillTimer(hwnd, kTimerDrawer);
            KillTimer(hwnd, kTimerUpdateCheck);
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
        case WM_SIZE: m_ui.ResizeWidget(LOWORD(lp), HIWORD(lp)); return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{}; BeginPaint(hwnd, &ps);
            m_ui.RenderWidget(hwnd, m_snap, m_cfg, m_widgetHovered);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0}; TrackMouseEvent(&tme);
            if (!m_widgetHovered) { m_widgetHovered = true; InvalidateRect(hwnd, nullptr, FALSE); }
            D2D1_POINT_2F dip = ClientToDip(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            bool onBtn = false;
            for (const auto& h : m_ui.GetWidgetHits()) {
                if (dip.x >= h.rect.left && dip.x <= h.rect.right && dip.y >= h.rect.top && dip.y <= h.rect.bottom) { onBtn = true; break; }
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
                    ExecuteAction(h.action, h.payload, h.extraKey);
                    return 0;
                }
            }
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        }
        case WM_LBUTTONDBLCLK: ShowMainWindow(); return 0;
        case WM_RBUTTONUP: ShowContextMenu(hwnd); return 0;
        case WM_EXITSIZEMOVE: {
            RECT wr{}, wa{}; GetWindowRect(hwnd, &wr); SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
            int w = wr.right - wr.left, h = wr.bottom - wr.top, x = wr.left, y = wr.top;
            if (abs(x - wa.left) < 14) x = wa.left + 8;
            if (abs((wa.right - w) - x) < 14) x = wa.right - w - 8;
            if (abs(y - wa.top) < 14) y = wa.top + 8;
            if (abs((wa.bottom - h) - y) < 14) y = wa.bottom - h - 8;
            SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            m_cfg.widgetX = x; m_cfg.widgetY = y; m_monitor.SaveConfig(m_cfg);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT AppWindow::HandleTaskbarMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_SIZE: m_ui.ResizeTaskbar(LOWORD(lp), HIWORD(lp)); return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{}; BeginPaint(hwnd, &ps);
            m_ui.RenderTaskbarWidget(hwnd, m_snap, m_cfg, m_taskbarHovered);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0}; TrackMouseEvent(&tme);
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
        case WM_RBUTTONUP: ShowContextMenu(hwnd); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace nv
