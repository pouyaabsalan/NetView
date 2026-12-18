#include "app_window.h"
#include <objbase.h>

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR cmdLine, int) {
    // Enable Per-Monitor DPI awareness (fallback if manifest not parsed on older OS)
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
        auto fn = reinterpret_cast<SetDpiCtxFn>(reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        if (fn) fn(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4))); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        else SetProcessDPIAware();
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
            if (existing) {
                PostMessageW(existing, WM_APP + 102, 0, 0);
            }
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
