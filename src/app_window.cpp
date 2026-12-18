#include "app_window.h"
#include <windowsx.h>
#include <dwmapi.h>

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

static const wchar_t* kMainClass   = L"NetViweMainWndClass";
static const wchar_t* kWidgetClass = L"NetViweWidgetWndClass";
static const UINT WM_TRAYICON      = WM_APP + 101;
static const UINT WM_SHOW_MAIN     = WM_APP + 102;
static const UINT_PTR kTimerTick   = 1;

enum MenuCmd {
    CMD_OPEN = 1001,
    CMD_WIDGET,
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
    m_monitor.SetMonitoring(m_cfg.monitoring);

    m_snap = m_monitor.GetSnapshot(m_cfg.lang);
    m_adminTaskActive = StartupManager::IsAdminTaskInstalled();

    if (firstRun) {
        // Auto-start enabled by default on Windows boot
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
    AddTrayIcon();

    if (!startMinimized) {
        ShowMainWindow();
    }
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

void AppWindow::ApplyWindowRounding(HWND hwnd, int radiusPx) {
    // Windows 11 native DWM rounded corners + shadow
    const DWORD DWMWA_WINDOW_CORNER_PREFERENCE_VAL = 33;
    const DWORD DWMWCP_ROUND_VAL = 2;
    DWORD pref = DWMWCP_ROUND_VAL;
    HRESULT hr = DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE_VAL, &pref, sizeof(pref));
    if (FAILED(hr)) {
        // Windows 10 fallback region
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
    int w = MulDiv(420, dpi, 96);
    int h = MulDiv(650, dpi, 96);

    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - h) / 2;

    m_mainHwnd = CreateWindowExW(
        WS_EX_APPWINDOW,
        kMainClass, L"NetViwe",
        WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
        x, y, w, h,
        nullptr, nullptr, m_hInst, this);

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
    m_widgetHwnd = CreateWindowExW(
        exStyle, kWidgetClass, L"NetViwe Widget",
        WS_POPUP,
        0, 0, w, h,
        nullptr, nullptr, m_hInst, this);

    SetLayeredWindowAttributes(m_widgetHwnd, 0, static_cast<BYTE>(m_cfg.widgetOpacity), LWA_ALPHA);
    PositionWidgetDefault();
    ApplyWindowRounding(m_widgetHwnd, MulDiv(14, dpi, 96));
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
    if (!m_widgetHwnd) return;
    SetWindowPos(m_widgetHwnd,
                 m_cfg.widgetTopMost ? HWND_TOPMOST : HWND_NOTOPMOST,
                 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    ShowWindow(m_widgetHwnd, m_cfg.showWidget ? SW_SHOWNOACTIVATE : SW_HIDE);
    if (m_cfg.showWidget) InvalidateRect(m_widgetHwnd, nullptr, FALSE);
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
    wcscpy_s(nid.szTip, L"NetViwe");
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
    std::wstring tip = L"NetViwe  ↓ " + FormatSpeed(m_snap.rxSpeed, m_cfg.speedInBits) +
                       L"  ↑ " + FormatSpeed(m_snap.txSpeed, m_cfg.speedInBits) +
                       L"\n" + GetStrings(m_cfg.lang).today + L": " +
                       FormatBytes(m_snap.todayRx + m_snap.todayTx, m_cfg.lang);
    wcsncpy_s(nid.szTip, tip.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void AppWindow::ShowContextMenu(HWND owner) {
    const Strings& S = GetStrings(m_cfg.lang);
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, CMD_OPEN, S.trayOpen);
    AppendMenuW(menu, MF_STRING | (m_cfg.showWidget ? MF_CHECKED : 0), CMD_WIDGET, S.trayWidget);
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

void AppWindow::RefreshSnapshot() {
    m_snap = m_monitor.GetSnapshot(m_cfg.lang);
    UpdateTrayTooltip();
    if (IsWindowVisible(m_mainHwnd)) InvalidateRect(m_mainHwnd, nullptr, FALSE);
    if (IsWindowVisible(m_widgetHwnd)) InvalidateRect(m_widgetHwnd, nullptr, FALSE);
}

D2D1_POINT_2F AppWindow::ClientToDip(HWND hwnd, int px, int py, ID2D1HwndRenderTarget*) {
    UINT dpi = GetDpiForWindowSafe(hwnd);
    if (dpi == 0) dpi = 96;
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
}

LRESULT CALLBACK AppWindow::MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<AppWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<AppWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMainMsg(hwnd, msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK AppWindow::WidgetWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<AppWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<AppWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleWidgetMsg(hwnd, msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT AppWindow::HandleMainMsg(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (m_taskbarCreatedMsg != 0 && msg == m_taskbarCreatedMsg) {
        m_trayAdded = false;
        AddTrayIcon();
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
                            m_scrollOffset, m_maxScroll, m_hoverAction, m_hoverPayload, m_adminTaskActive);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            D2D1_POINT_2F dip = ClientToDip(hwnd, pt.x, pt.y);
            if (dip.y >= 0 && dip.y <= m_ui.GetMainHeaderHeight()) {
                HitAction act{};
                int pay = 0;
                std::wstring p;
                HitTestMain(dip.x, dip.y, act, pay, p);
                if (act == HitAction::None) return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            D2D1_POINT_2F dip = ClientToDip(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            HitAction act{};
            int pay = 0;
            std::wstring p;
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
            HitAction act{};
            int pay = 0;
            std::wstring path;
            HitTestMain(dip.x, dip.y, act, pay, path);
            if (act != HitAction::None) ExecuteAction(act, pay, path);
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
            if (m_widgetHwnd) {
                DestroyWindow(m_widgetHwnd);
                m_widgetHwnd = nullptr;
            }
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
            if (!m_widgetHovered) {
                m_widgetHovered = true;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            D2D1_POINT_2F dip = ClientToDip(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            bool onBtn = false;
            for (const auto& h : m_ui.GetWidgetHits()) {
                if (dip.x >= h.rect.left && dip.x <= h.rect.right &&
                    dip.y >= h.rect.top && dip.y <= h.rect.bottom) {
                    onBtn = true;
                    break;
                }
            }
            SetCursor(LoadCursorW(nullptr, onBtn ? IDC_HAND : IDC_SIZEALL));
            return 0;
        }

        case WM_MOUSELEAVE:
            if (m_widgetHovered) {
                m_widgetHovered = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_LBUTTONDOWN: {
            D2D1_POINT_2F dip = ClientToDip(hwnd, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            for (const auto& h : m_ui.GetWidgetHits()) {
                if (dip.x >= h.rect.left && dip.x <= h.rect.right &&
                    dip.y >= h.rect.top && dip.y <= h.rect.bottom) {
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
            int w = wr.right - wr.left;
            int h = wr.bottom - wr.top;
            int x = wr.left;
            int y = wr.top;
            if (abs(x - wa.left) < 14) x = wa.left + 8;
            if (abs((wa.right - w) - x) < 14) x = wa.right - w - 8;
            if (abs(y - wa.top) < 14) y = wa.top + 8;
            if (abs((wa.bottom - h) - y) < 14) y = wa.bottom - h - 8;
            SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            m_cfg.widgetX = x;
            m_cfg.widgetY = y;
            m_monitor.SaveConfig(m_cfg);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace nv
