#include "app_window.h"
#include <objbase.h>
#include <shobjidl.h>

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR cmdLine, int) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
        auto fn = reinterpret_cast<SetDpiCtxFn>(reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        if (fn) fn(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));
        else SetProcessDPIAware();
    }

    // Set explicit AppUserModelID for Windows 11 Taskbar & Start integration
    HMODULE shell32 = GetModuleHandleW(L"shell32.dll");
    if (shell32) {
        using AppIdFn = HRESULT(WINAPI*)(PCWSTR);
        auto setAppId = reinterpret_cast<AppIdFn>(reinterpret_cast<void*>(GetProcAddress(shell32, "SetCurrentProcessExplicitAppUserModelID")));
        if (setAppId) setAppId(L"PouyaAbsalan.NetViwe");
    }

    std::wstring args = cmdLine ? cmdLine : L"";
    bool isStartup = (args.find(L"--startup") != std::wstring::npos);
    bool startMinimized = (args.find(L"--minimized") != std::wstring::npos);
    bool isRelaunch = (args.find(L"--elevated-relaunch") != std::wstring::npos);

    HANDLE hMutex = nullptr;
    for (int attempt = 0; attempt < (isRelaunch ? 20 : 1); ++attempt) {
        hMutex = CreateMutexW(nullptr, FALSE, L"Local\\NetViweSingleInstanceMutex");
        if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(hMutex);
            hMutex = nullptr;
            if (isRelaunch) {
                Sleep(150);
                continue;
            }
            HWND existing = FindWindowW(L"NetViweMainWndClass", nullptr);
            if (existing) PostMessageW(existing, WM_APP + 102, 0, 0);
            return 0;
        }
        break;
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    int exitCode = 0;
    {
        nv::AppWindow app;
        if (app.Initialize(hInst, isStartup, startMinimized)) {
            exitCode = app.RunMessageLoop();
        }
    }

    CoUninitialize();
    if (hMutex) CloseHandle(hMutex);
    return exitCode;
}
