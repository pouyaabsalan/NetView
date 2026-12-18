#include "startup_mgr.h"
#include <shellapi.h>

namespace nv {

static const wchar_t* kRunKeyPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* kRunValueName = L"NetViwe";
static const wchar_t* kTaskName = L"NetViweAutoStart";

static bool RunHiddenCommand(const std::wstring& cmdLine, DWORD* outExitCode = nullptr) {
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::wstring mutCmd = cmdLine;
    if (!CreateProcessW(nullptr, &mutCmd[0], nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    WaitForSingleObject(pi.hProcess, 5000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    if (outExitCode) *outExitCode = code;
    return code == 0;
}

bool StartupManager::IsAdminTaskInstalled() {
    DWORD code = 1;
    if (RunHiddenCommand(std::wstring(L"schtasks.exe /Query /TN \"") + kTaskName + L"\"", &code)) {
        return code == 0;
    }
    return false;
}

bool StartupManager::InstallAdminStartupTask() {
    std::wstring exe = GetExePath();
    std::wstring tr = L"\\\"" + exe + L"\\\" --startup";
    std::wstring cmd = std::wstring(L"schtasks.exe /Create /TN \"") + kTaskName +
                       L"\" /TR \"" + tr + L"\" /SC ONLOGON /RL HIGHEST /F";
    bool ok = RunHiddenCommand(cmd);
    if (ok) {
        // Remove HKCU Run duplicate so Windows doesn't spawn twice
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            RegDeleteValueW(hKey, kRunValueName);
            RegCloseKey(hKey);
        }
    }
    return ok;
}

void StartupManager::RemoveAdminStartupTask() {
    RunHiddenCommand(std::wstring(L"schtasks.exe /Delete /TN \"") + kTaskName + L"\" /F");
}

bool StartupManager::SetAutoStart(bool enabled, bool preferAdminTask) {
    if (!enabled) {
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            RegDeleteValueW(hKey, kRunValueName);
            RegCloseKey(hKey);
        }
        RemoveAdminStartupTask();
        return true;
    }

    if (preferAdminTask && InstallAdminStartupTask()) {
        return true;
    }

    // Standard HKCU Run fallback (works for every user without UAC)
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, nullptr, 0, KEY_SET_VALUE,
                        nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        std::wstring val = L"\"" + GetExePath() + L"\" --startup";
        LSTATUS st = RegSetValueExW(hKey, kRunValueName, 0, REG_SZ,
                                    reinterpret_cast<const BYTE*>(val.c_str()),
                                    static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(hKey);
        return st == ERROR_SUCCESS;
    }
    return false;
}

bool StartupManager::IsAutoStartEnabled() {
    if (IsAdminTaskInstalled()) return true;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS) {
        DWORD type = 0, sz = 0;
        LSTATUS st = RegQueryValueExW(hKey, kRunValueName, nullptr, &type, nullptr, &sz);
        RegCloseKey(hKey);
        if (st == ERROR_SUCCESS && sz > 0) return true;
    }
    return false;
}

bool StartupManager::RelaunchElevated(const std::wstring& extraArgs) {
    std::wstring exe = GetExePath();
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.lpVerb = L"runas";
    sei.lpFile = exe.c_str();
    sei.lpParameters = extraArgs.empty() ? nullptr : extraArgs.c_str();
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei) == TRUE;
}

} // namespace nv
