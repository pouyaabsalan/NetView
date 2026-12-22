#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <shellapi.h>
#include <objbase.h>
#include <tlhelp32.h>
#include <sddl.h>
#include <string>
#include <vector>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <algorithm>

namespace {

struct Color {
    float r, g, b, a;
    constexpr Color(uint32_t hex, float alpha = 1.0f)
        : r(((hex >> 16) & 0xFF) / 255.0f),
          g(((hex >> 8) & 0xFF) / 255.0f),
          b((hex & 0xFF) / 255.0f),
          a(alpha) {}
};

constexpr Color cBgMain   {0x0D1524};
constexpr Color cBgHeader {0x09101C};
constexpr Color cBgCard   {0x152033};
constexpr Color cBgHover  {0x1C2B45};
constexpr Color cBorder   {0x233452};
constexpr Color cGreen    {0x2EE58C};
constexpr Color cRed      {0xF87171};
constexpr Color cText     {0xFFFFFF};
constexpr Color cMuted    {0x94A3B8};

enum HitId { HIT_NONE = 0, HIT_CLOSE, HIT_LANG, HIT_AUTOSTART, HIT_SHORTCUT, HIT_ADMIN, HIT_INSTALL };
struct HitBox { D2D1_RECT_F r; HitId id; };

static std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

static bool IsAdminNow() {
    BOOL admin = FALSE;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID grp = nullptr;
    if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
                                 0, 0, 0, 0, 0, 0, &grp)) {
        CheckTokenMembership(nullptr, grp, &admin);
        FreeSid(grp);
    }
    return admin == TRUE;
}

static bool RunHidden(const std::wstring& cmd) {
    STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{}; std::wstring m = cmd;
    if (!CreateProcessW(nullptr, &m[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    WaitForSingleObject(pi.hProcess, 5000);
    DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return code == 0;
}

static void KillExistingNetView() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"NetView.exe") == 0 || _wcsicmp(pe.szExeFile, L"NetViwe.exe") == 0) {
                HANDLE h = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
                if (h) { TerminateProcess(h, 0); WaitForSingleObject(h, 2000); CloseHandle(h); }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

static bool CreateShortcutFile(const std::wstring& lnkPath, const std::wstring& targetExe, const std::wstring& workDir) {
    IShellLinkW* psl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                                reinterpret_cast<void**>(&psl))) || !psl) return false;
    psl->SetPath(targetExe.c_str());
    psl->SetWorkingDirectory(workDir.c_str());
    psl->SetIconLocation(targetExe.c_str(), 0);
    psl->SetDescription(L"NetView - Windows Network Monitor");
    IPersistFile* ppf = nullptr; bool ok = false;
    if (SUCCEEDED(psl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&ppf))) && ppf) {
        ok = SUCCEEDED(ppf->Save(lnkPath.c_str(), TRUE));
        ppf->Release();
    }
    psl->Release();
    return ok;
}

static std::wstring GetSpecialFolder(int csidl) {
    wchar_t buf[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, csidl, nullptr, SHGFP_TYPE_CURRENT, buf))) return buf;
    return L"";
}

static bool ExtractPayload(HINSTANCE hInst, const std::wstring& outExePath) {
    HRSRC res = FindResourceW(hInst, MAKEINTRESOURCEW(201), RT_RCDATA);
    if (!res) return false;
    DWORD rawSz = SizeofResource(hInst, res);
    HGLOBAL hMem = LoadResource(hInst, res);
    if (!hMem || rawSz <= 8) return false;
    const BYTE* raw = static_cast<const BYTE*>(LockResource(hMem));
    if (!raw || std::memcmp(raw, "NVPK", 4) != 0) return false;

    uint32_t uncompSz = 0; std::memcpy(&uncompSz, raw + 4, 4);
    if (uncompSz == 0 || uncompSz > 32 * 1024 * 1024) return false;

    std::vector<BYTE> out(uncompSz);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    using RtlDecompressFn = LONG(NTAPI*)(USHORT, PUCHAR, ULONG, PUCHAR, ULONG, PULONG);
    auto decomp = reinterpret_cast<RtlDecompressFn>(reinterpret_cast<void*>(GetProcAddress(ntdll, "RtlDecompressBuffer")));
    if (!decomp) return false;

    ULONG finalSz = 0;
    if (decomp(2, out.data(), uncompSz, const_cast<PUCHAR>(raw + 8), rawSz - 8, &finalSz) != 0) return false;

    HANDLE hFile = CreateFileW(outExePath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(hFile, out.data(), finalSz, &written, nullptr);
    CloseHandle(hFile);
    return ok && written == finalSz;
}

static std::wstring EscapeXml(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 8);
    for (wchar_t ch : s) {
        if (ch == L'&') out += L"&amp;";
        else if (ch == L'<') out += L"&lt;";
        else if (ch == L'>') out += L"&gt;";
        else if (ch == L'"') out += L"&quot;";
        else out.push_back(ch);
    }
    return out;
}

static std::wstring GetCurrentUserSidString() {
    HANDLE hToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) return L"";
    DWORD sz = 0;
    GetTokenInformation(hToken, TokenUser, nullptr, 0, &sz);
    std::wstring sidStr;
    if (sz > 0) {
        std::vector<BYTE> buf(sz);
        if (GetTokenInformation(hToken, TokenUser, buf.data(), sz, &sz)) {
            auto* tu = reinterpret_cast<TOKEN_USER*>(buf.data());
            LPWSTR str = nullptr;
            if (ConvertSidToStringSidW(tu->User.Sid, &str) && str) {
                sidStr = str;
                LocalFree(str);
            }
        }
    }
    CloseHandle(hToken);
    return sidStr;
}

static bool InstallBatterySafeTask(const std::wstring& targetExe, const std::wstring& workDir) {
    std::wstring sid = GetCurrentUserSidString();
    wchar_t tmpDir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmpDir);
    std::wstring xmlPath = std::wstring(tmpDir) + L"NetViewSetupTask.xml";
    std::wstring userTag = sid.empty() ? L"" : (L"      <UserId>" + EscapeXml(sid) + L"</UserId>\r\n");
    std::wstring xml =
        L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>\r\n"
        L"<Task version=\"1.3\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\r\n"
        L"  <Triggers>\r\n"
        L"    <LogonTrigger>\r\n"
        L"      <Enabled>true</Enabled>\r\n"
        L"      <Delay>PT2S</Delay>\r\n"
        + userTag +
        L"    </LogonTrigger>\r\n"
        L"  </Triggers>\r\n"
        L"  <Principals>\r\n"
        L"    <Principal id=\"Author\">\r\n"
        + userTag +
        L"      <LogonType>InteractiveToken</LogonType>\r\n"
        L"      <RunLevel>HighestAvailable</RunLevel>\r\n"
        L"    </Principal>\r\n"
        L"  </Principals>\r\n"
        L"  <Settings>\r\n"
        L"    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\r\n"
        L"    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>\r\n"
        L"    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>\r\n"
        L"    <AllowHardTerminate>false</AllowHardTerminate>\r\n"
        L"    <StartWhenAvailable>true</StartWhenAvailable>\r\n"
        L"    <RunOnlyIfNetworkAvailable>false</RunOnlyIfNetworkAvailable>\r\n"
        L"    <AllowStartOnDemand>true</AllowStartOnDemand>\r\n"
        L"    <Enabled>true</Enabled>\r\n"
        L"    <Hidden>false</Hidden>\r\n"
        L"    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>\r\n"
        L"    <Priority>7</Priority>\r\n"
        L"  </Settings>\r\n"
        L"  <Actions Context=\"Author\">\r\n"
        L"    <Exec>\r\n"
        L"      <Command>" + EscapeXml(targetExe) + L"</Command>\r\n"
        L"      <Arguments>--startup</Arguments>\r\n"
        L"      <WorkingDirectory>" + EscapeXml(workDir) + L"</WorkingDirectory>\r\n"
        L"    </Exec>\r\n"
        L"  </Actions>\r\n"
        L"</Task>\r\n";
    HANDLE hFile = CreateFileW(xmlPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        WORD bom = 0xFEFF;
        DWORD written = 0;
        WriteFile(hFile, &bom, 2, &written, nullptr);
        WriteFile(hFile, xml.data(), static_cast<DWORD>(xml.size() * sizeof(wchar_t)), &written, nullptr);
        CloseHandle(hFile);
        bool ok = RunHidden(std::wstring(L"schtasks.exe /Create /TN \"NetViewAutoStart\" /XML \"") + xmlPath + L"\" /F");
        DeleteFileW(xmlPath.c_str());
        if (ok) return true;
    }
    std::wstring tr = L"\\\"" + targetExe + L"\\\" --startup";
    return RunHidden(std::wstring(L"schtasks.exe /Create /TN \"NetViewAutoStart\" /TR \"") + tr + L"\" /SC ONLOGON /RL HIGHEST /F");
}

static bool PerformInstall(HINSTANCE hInst, bool optFa, bool optAutoStart, bool optDesktop, bool optLaunch) {
    std::wstring localApp = GetSpecialFolder(CSIDL_LOCAL_APPDATA);
    if (localApp.empty()) return false;
    std::wstring installDir = localApp + L"\\NetView";
    std::wstring dataDir = installDir + L"\\data";
    CreateDirectoryW(installDir.c_str(), nullptr);
    CreateDirectoryW(dataDir.c_str(), nullptr);

    KillExistingNetView();

    std::wstring targetExe = installDir + L"\\NetView.exe";
    if (!ExtractPayload(hInst, targetExe)) return false;

    wchar_t selfPath[MAX_PATH]{}; GetModuleFileNameW(nullptr, selfPath, MAX_PATH);
    std::wstring uninstExe = installDir + L"\\Uninstall.exe";
    CopyFileW(selfPath, uninstExe.c_str(), FALSE);

    std::wstring cfgPath = dataDir + L"\\settings.ini";
    // Migrate previous NetViwe data if NetView data is empty
    if (GetFileAttributesW((dataDir + L"\\usage_history.tsv").c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::wstring oldData = localApp + L"\\NetViwe\\data";
        const wchar_t* dfiles[4] = {L"usage_history.tsv", L"app_history.tsv", L"rules.tsv", L"settings.ini"};
        for (const wchar_t* f : dfiles) {
            std::wstring s = oldData + L"\\" + f;
            std::wstring d = dataDir + L"\\" + f;
            if (GetFileAttributesW(s.c_str()) != INVALID_FILE_ATTRIBUTES &&
                GetFileAttributesW(d.c_str()) == INVALID_FILE_ATTRIBUTES) {
                CopyFileW(s.c_str(), d.c_str(), TRUE);
            }
        }
    }
    if (GetFileAttributesW(cfgPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::ofstream out(WideToUtf8(cfgPath).c_str(), std::ios::binary);
        if (out.is_open()) {
            out << "lang=" << (optFa ? "fa" : "en") << "\n";
            out << "autostart=" << (optAutoStart ? "1" : "0") << "\n";
            out << "show_widget=1\nshow_taskbar_widget=1\nwidget_topmost=1\nping_enabled=1\nping_targets=8.8.8.8|1.1.1.1\n";
        }
    }

    if (optDesktop) {
        std::wstring desktop = GetSpecialFolder(CSIDL_DESKTOPDIRECTORY);
        if (!desktop.empty()) CreateShortcutFile(desktop + L"\\NetView.lnk", targetExe, installDir);
    }
    std::wstring startMenu = GetSpecialFolder(CSIDL_PROGRAMS);
    if (!startMenu.empty()) CreateShortcutFile(startMenu + L"\\NetView.lnk", targetExe, installDir);

    const wchar_t* runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    if (optAutoStart) {
        bool taskOk = false;
        if (IsAdminNow()) {
            taskOk = InstallBatterySafeTask(targetExe, installDir);
        }
        HKEY hk = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, runKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
            std::wstring val = L"\"" + targetExe + (taskOk ? L"\" --startup-fallback" : L"\" --startup");
            RegSetValueExW(hk, L"NetView", 0, REG_SZ, reinterpret_cast<const BYTE*>(val.c_str()),
                           static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
            RegCloseKey(hk);
        }
    }

    HKEY uk = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\NetView",
                        0, nullptr, 0, KEY_SET_VALUE, nullptr, &uk, nullptr) == ERROR_SUCCESS) {
        auto setStr = [&](const wchar_t* name, const std::wstring& val) {
            RegSetValueExW(uk, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(val.c_str()),
                           static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
        };
        setStr(L"DisplayName", L"NetView");
        setStr(L"DisplayVersion", L"0.0.5");
        setStr(L"Publisher", L"PouyaDev (Pouya Absalan)");
        setStr(L"DisplayIcon", targetExe);
        setStr(L"InstallLocation", installDir);
        setStr(L"UninstallString", L"\"" + uninstExe + L"\" /uninstall");
        DWORD one = 1;
        RegSetValueExW(uk, L"NoModify", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&one), sizeof(DWORD));
        RegSetValueExW(uk, L"NoRepair", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&one), sizeof(DWORD));
        RegCloseKey(uk);
    }

    if (optLaunch) ShellExecuteW(nullptr, L"open", targetExe.c_str(), nullptr, installDir.c_str(), SW_SHOWNORMAL);
    return true;
}

static void PerformUninstall() {
    KillExistingNetView();
    RunHidden(L"schtasks.exe /Delete /TN \"NetViewAutoStart\" /F");
    HKEY hk = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hk) == ERROR_SUCCESS) {
        RegDeleteValueW(hk, L"NetView"); RegCloseKey(hk);
    }
    RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\NetView");

    std::wstring desktop = GetSpecialFolder(CSIDL_DESKTOPDIRECTORY);
    if (!desktop.empty()) DeleteFileW((desktop + L"\\NetView.lnk").c_str());
    std::wstring startMenu = GetSpecialFolder(CSIDL_PROGRAMS);
    if (!startMenu.empty()) DeleteFileW((startMenu + L"\\NetView.lnk").c_str());

    std::wstring localApp = GetSpecialFolder(CSIDL_LOCAL_APPDATA);
    if (!localApp.empty()) {
        std::wstring installDir = localApp + L"\\NetView";
        DeleteFileW((installDir + L"\\NetView.exe").c_str());
        std::wstring cmd = L"/c timeout /t 2 /nobreak >nul & rmdir /s /q \"" + installDir + L"\"";
        ShellExecuteW(nullptr, L"open", L"cmd.exe", cmd.c_str(), nullptr, SW_HIDE);
    }
}

class SetupWindow {
public:
    bool Init(HINSTANCE hInst) {
        m_hInst = hInst;
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &m_d2d))) return false;
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                       reinterpret_cast<IUnknown**>(&m_dw)))) return false;

        IDWriteFontCollection* fonts = nullptr;
        if (SUCCEEDED(m_dw->GetSystemFontCollection(&fonts, TRUE)) && fonts) {
            UINT32 idx = 0; BOOL ex = FALSE;
            if (SUCCEEDED(fonts->FindFamilyName(L"Peyda", &idx, &ex)) && ex) m_font = L"Peyda";
            else m_font = L"Segoe UI";
            fonts->Release();
        }
        auto mk = [&](float sz, DWRITE_FONT_WEIGHT w, IDWriteTextFormat** out) {
            m_dw->CreateTextFormat(m_font.c_str(), nullptr, w, DWRITE_FONT_STYLE_NORMAL,
                                   DWRITE_FONT_STRETCH_NORMAL, sz, L"", out);
            if (*out) (*out)->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        };
        mk(16.0f, DWRITE_FONT_WEIGHT_BOLD, &m_fTitle);
        mk(13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, &m_fHead);
        mk(12.0f, DWRITE_FONT_WEIGHT_REGULAR, &m_fBody);
        mk(10.5f, DWRITE_FONT_WEIGHT_REGULAR, &m_fSmall);

        WNDCLASSEXW wc{}; wc.cbSize = sizeof(wc); wc.lpfnWndProc = WndProc; wc.hInstance = hInst;
        wc.hIcon = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(101), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); wc.lpszClassName = L"NetViewSetupWnd";
        RegisterClassExW(&wc);

        HDC hdc = GetDC(nullptr);
        UINT dpi = hdc ? static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX)) : 96;
        if (hdc) ReleaseDC(nullptr, hdc);
        int w = MulDiv(440, dpi, 96), h = MulDiv(366, dpi, 96);
        RECT wa{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        m_hwnd = CreateWindowExW(WS_EX_APPWINDOW, L"NetViewSetupWnd", L"NetView Setup", WS_POPUP | WS_SYSMENU,
                                 wa.left + ((wa.right - wa.left) - w) / 2,
                                 wa.top + ((wa.bottom - wa.top) - h) / 2, w, h, nullptr, nullptr, hInst, this);
        DWORD pref = 2;
        if (FAILED(DwmSetWindowAttribute(m_hwnd, 33, &pref, sizeof(pref)))) {
            RECT rc{}; GetClientRect(m_hwnd, &rc);
            SetWindowRgn(m_hwnd, CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, 16, 16), TRUE);
        }
        ShowWindow(m_hwnd, SW_SHOW);
        return true;
    }

    int Run() {
        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        return static_cast<int>(msg.wParam);
    }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        SetupWindow* s = nullptr;
        if (msg == WM_NCCREATE) {
            s = static_cast<SetupWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));
        } else {
            s = reinterpret_cast<SetupWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        return s ? s->Handle(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
    }

    D2D1_POINT_2F ToDip(int px, int py) {
        HDC hdc = GetDC(m_hwnd);
        UINT dpi = hdc ? static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX)) : 96;
        if (hdc) ReleaseDC(m_hwnd, hdc);
        return D2D1::Point2F(px * 96.0f / dpi, py * 96.0f / dpi);
    }

    void DrawStr(const std::wstring& txt, IDWriteTextFormat* fmt, D2D1_RECT_F r, Color c,
                 bool rtl, DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING) {
        IDWriteTextLayout* lay = nullptr;
        if (SUCCEEDED(m_dw->CreateTextLayout(txt.c_str(), (UINT32)txt.size(), fmt,
                                             std::max(1.0f, r.right - r.left),
                                             std::max(1.0f, r.bottom - r.top), &lay)) && lay) {
            lay->SetReadingDirection(rtl ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT);
            lay->SetTextAlignment(align);
            lay->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            m_brush->SetColor(D2D1::ColorF(c.r, c.g, c.b, c.a));
            m_rt->DrawTextLayout(D2D1::Point2F(r.left, r.top), lay, m_brush);
            lay->Release();
        }
    }

    void Render() {
        if (!m_rt) {
            RECT rc{}; GetClientRect(m_hwnd, &rc);
            m_d2d->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),
                                          D2D1::HwndRenderTargetProperties(m_hwnd, D2D1::SizeU(rc.right, rc.bottom)), &m_rt);
            if (!m_rt) return;
            m_rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
            m_rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &m_brush);
        }
        m_hits.clear();
        D2D1_SIZE_F sz = m_rt->GetSize();
        float W = sz.width, H = sz.height, pad = 20.0f;
        bool rtl = m_fa;

        auto fillRR = [&](D2D1_RECT_F r, float rad, Color c) {
            m_brush->SetColor(D2D1::ColorF(c.r, c.g, c.b, c.a));
            m_rt->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), m_brush);
        };
        auto strokeRR = [&](D2D1_RECT_F r, float rad, Color c) {
            m_brush->SetColor(D2D1::ColorF(c.r, c.g, c.b, c.a));
            m_rt->DrawRoundedRectangle(D2D1::RoundedRect(r, rad, rad), m_brush, 1.0f);
        };

        m_rt->BeginDraw();
        m_rt->Clear(D2D1::ColorF(cBgMain.r, cBgMain.g, cBgMain.b, 1.0f));
        m_brush->SetColor(D2D1::ColorF(cBgHeader.r, cBgHeader.g, cBgHeader.b, 1.0f));
        m_rt->FillRectangle(D2D1::RectF(0, 0, W, 50), m_brush);

        DrawStr(m_fa ? L"نصب آسان NetView (V 0.0.5)" : L"NetView V 0.0.5 Installer", m_fTitle,
                rtl ? D2D1::RectF(140, 8, W - pad, 42) : D2D1::RectF(pad, 8, W - 140, 42),
                cText, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);

        D2D1_RECT_F rClose = rtl ? D2D1::RectF(pad, 12, pad + 26, 38) : D2D1::RectF(W - pad - 26, 12, W - pad, 38);
        D2D1_RECT_F rLang  = rtl ? D2D1::RectF(pad + 34, 12, pad + 92, 38) : D2D1::RectF(W - pad - 92, 12, W - pad - 34, 38);
        if (m_hover == HIT_CLOSE) fillRR(rClose, 6, Color(0xF87171, 0.25f));
        if (m_hover == HIT_LANG)  fillRR(rLang, 6, cBgHover);
        DrawStr(L"✕", m_fSmall, rClose, m_hover == HIT_CLOSE ? cRed : cMuted, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawStr(L"فا | EN", m_fSmall, rLang, cText, false, DWRITE_TEXT_ALIGNMENT_CENTER);
        m_hits.push_back({rClose, HIT_CLOSE});
        m_hits.push_back({rLang, HIT_LANG});

        D2D1_RECT_F intro = {pad, 64, W - pad, 122};
        fillRR(intro, 10, cBgCard); strokeRR(intro, 10, cBorder);
        DrawStr(m_fa ? L"پایش مصرف • لیست منتخب • کنترل سرعت و بلاک • نمایشگر کنار ساعت"
                     : L"Per-App Monitor • Watchlist • Limits & Block • Taskbar Readout",
                m_fBody, D2D1::RectF(intro.left + 12, intro.top + 6, intro.right - 12, intro.top + 30),
                cGreen, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawStr(m_fa ? L"مسیر نصب: %LOCALAPPDATA%\\NetView" : L"Install folder: %LOCALAPPDATA%\\NetView",
                m_fSmall, D2D1::RectF(intro.left + 12, intro.top + 30, intro.right - 12, intro.bottom - 6),
                cMuted, false, rtl ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);

        struct Opt { const wchar_t* fa; const wchar_t* en; HitId id; bool val; };
        Opt opts[3] = {
            {L"اجرای خودکار هنگام روشن شدن ویندوز (پیش‌فرض)", L"Start automatically with Windows (Default)", HIT_AUTOSTART, m_autoStart},
            {L"ساخت میانبر روی دسکتاپ و منوی استارت", L"Create Desktop & Start Menu shortcuts", HIT_SHORTCUT, m_desktop},
            {L"فعال‌سازی پایش هسته‌ای، بلاک و کنترل سرعت (ادمین)", L"Enable Kernel ETW, blocking & throttling (Admin)", HIT_ADMIN, m_admin}
        };
        float y = 136;
        for (int i = 0; i < 3; ++i) {
            D2D1_RECT_F rr = {pad, y, W - pad, y + 44};
            fillRR(rr, 8, (m_hover == opts[i].id) ? cBgHover : cBgCard);
            D2D1_RECT_F chk = rtl ? D2D1::RectF(rr.left + 12, rr.top + 12, rr.left + 32, rr.bottom - 12)
                                  : D2D1::RectF(rr.right - 32, rr.top + 12, rr.right - 12, rr.bottom - 12);
            fillRR(chk, 5, opts[i].val ? cGreen : cBgHeader);
            if (!opts[i].val) strokeRR(chk, 5, cBorder);
            if (opts[i].val) DrawStr(L"✓", m_fSmall, chk, cBgHeader, false, DWRITE_TEXT_ALIGNMENT_CENTER);
            D2D1_RECT_F tr = rtl ? D2D1::RectF(chk.right + 10, rr.top, rr.right - 12, rr.bottom)
                                 : D2D1::RectF(rr.left + 12, rr.top, chk.left - 10, rr.bottom);
            DrawStr(m_fa ? opts[i].fa : opts[i].en, m_fBody, tr, cText, rtl, DWRITE_TEXT_ALIGNMENT_LEADING);
            m_hits.push_back({rr, opts[i].id});
            y += 52;
        }

        D2D1_RECT_F btn = {pad, H - 62, W - pad, H - 18};
        fillRR(btn, 10, (m_hover == HIT_INSTALL) ? Color(0x40F29C) : cGreen);
        DrawStr(m_fa ? L"نصب سریع و اجرای NetView" : L"Install & Launch NetView",
                m_fHead, btn, cBgHeader, rtl, DWRITE_TEXT_ALIGNMENT_CENTER);
        m_hits.push_back({btn, HIT_INSTALL});

        if (m_rt->EndDraw() == D2DERR_RECREATE_TARGET) { m_brush->Release(); m_brush = nullptr; m_rt->Release(); m_rt = nullptr; }
    }

    LRESULT Handle(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
            case WM_PAINT: { PAINTSTRUCT ps{}; BeginPaint(hwnd, &ps); Render(); EndPaint(hwnd, &ps); return 0; }
            case WM_NCHITTEST: {
                POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}; ScreenToClient(hwnd, &pt);
                D2D1_POINT_2F d = ToDip(pt.x, pt.y);
                if (d.y <= 50) {
                    for (auto& h : m_hits) if (d.x >= h.r.left && d.x <= h.r.right && d.y >= h.r.top && d.y <= h.r.bottom) return HTCLIENT;
                    return HTCAPTION;
                }
                return HTCLIENT;
            }
            case WM_MOUSEMOVE: {
                D2D1_POINT_2F d = ToDip(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
                HitId next = HIT_NONE;
                for (auto& h : m_hits) if (d.x >= h.r.left && d.x <= h.r.right && d.y >= h.r.top && d.y <= h.r.bottom) next = h.id;
                if (next != m_hover) { m_hover = next; InvalidateRect(hwnd, nullptr, FALSE); }
                SetCursor(LoadCursorW(nullptr, next != HIT_NONE ? IDC_HAND : IDC_ARROW));
                return 0;
            }
            case WM_LBUTTONUP: {
                D2D1_POINT_2F d = ToDip(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
                for (auto& h : m_hits) {
                    if (d.x >= h.r.left && d.x <= h.r.right && d.y >= h.r.top && d.y <= h.r.bottom) {
                        if (h.id == HIT_CLOSE) DestroyWindow(hwnd);
                        else if (h.id == HIT_LANG) { m_fa = !m_fa; InvalidateRect(hwnd, nullptr, FALSE); }
                        else if (h.id == HIT_AUTOSTART) { m_autoStart = !m_autoStart; InvalidateRect(hwnd, nullptr, FALSE); }
                        else if (h.id == HIT_SHORTCUT) { m_desktop = !m_desktop; InvalidateRect(hwnd, nullptr, FALSE); }
                        else if (h.id == HIT_ADMIN) { m_admin = !m_admin; InvalidateRect(hwnd, nullptr, FALSE); }
                        else if (h.id == HIT_INSTALL) {
                            if (m_admin && !IsAdminNow()) {
                                wchar_t self[MAX_PATH]{}; GetModuleFileNameW(nullptr, self, MAX_PATH);
                                std::wstring args = std::wstring(L"/doinstall ") +
                                    (m_fa ? L"1 " : L"0 ") + (m_autoStart ? L"1 " : L"0 ") + (m_desktop ? L"1" : L"0");
                                SHELLEXECUTEINFOW sei{}; sei.cbSize = sizeof(sei); sei.lpVerb = L"runas";
                                sei.lpFile = self; sei.lpParameters = args.c_str(); sei.nShow = SW_SHOWNORMAL;
                                if (ShellExecuteExW(&sei)) { DestroyWindow(hwnd); return 0; }
                            }
                            if (PerformInstall(m_hInst, m_fa, m_autoStart, m_desktop, true)) DestroyWindow(hwnd);
                            else MessageBoxW(hwnd, m_fa ? L"خطا در نصب فایل‌ها!" : L"Installation failed.", L"NetView", MB_ICONERROR);
                        }
                        break;
                    }
                }
                return 0;
            }
            case WM_DESTROY: PostQuitMessage(0); return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    HINSTANCE m_hInst = nullptr;
    HWND m_hwnd = nullptr;
    ID2D1Factory* m_d2d = nullptr;
    IDWriteFactory* m_dw = nullptr;
    ID2D1HwndRenderTarget* m_rt = nullptr;
    ID2D1SolidColorBrush* m_brush = nullptr;
    IDWriteTextFormat* m_fTitle = nullptr;
    IDWriteTextFormat* m_fHead = nullptr;
    IDWriteTextFormat* m_fBody = nullptr;
    IDWriteTextFormat* m_fSmall = nullptr;
    std::wstring m_font = L"Peyda";
    std::vector<HitBox> m_hits;
    HitId m_hover = HIT_NONE;
    bool m_fa = true, m_autoStart = true, m_desktop = true, m_admin = true;
};

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR cmdLine, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::wstring args = cmdLine ? cmdLine : L"";
    if (args.find(L"/uninstall") != std::wstring::npos) { PerformUninstall(); CoUninitialize(); return 0; }
    if (args.find(L"/silent") != std::wstring::npos) {
        bool launch = (args.find(L"/launch") != std::wstring::npos);
        bool ok = PerformInstall(hInst, true, true, true, launch);
        CoUninitialize(); return ok ? 0 : 1;
    }
    if (args.find(L"/doinstall") != std::wstring::npos) {
        int p1 = 1, p2 = 1, p3 = 1;
        swscanf_s(args.c_str(), L"/doinstall %d %d %d", &p1, &p2, &p3);
        bool ok = PerformInstall(hInst, p1 != 0, p2 != 0, p3 != 0, true);
        CoUninitialize(); return ok ? 0 : 1;
    }
    SetupWindow wnd; int rc = 0;
    if (wnd.Init(hInst)) rc = wnd.Run();
    CoUninitialize();
    return rc;
}
