#include "startup_mgr.h"
#include <shellapi.h>
#include <sddl.h>
#include <fstream>
#include <vector>

namespace nv {

static const wchar_t* kRunKeyPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* kRunValueName = L"NetView";
static const wchar_t* kTaskName = L"NetViewAutoStart";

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
    WaitForSingleObject(pi.hProcess, 6000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    if (outExitCode) *outExitCode = code;
    return code == 0;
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

bool StartupManager::IsAdminTaskInstalled() {
    DWORD code = 1;
    if (RunHiddenCommand(std::wstring(L"schtasks.exe /Query /TN \"") + kTaskName + L"\"", &code)) {
        return code == 0;
    }
    return false;
}

bool StartupManager::InstallAdminStartupTask() {
    std::wstring exe = GetExePath();
    std::wstring dir = GetExeDirectory();
    std::wstring sid = GetCurrentUserSidString();

    wchar_t tmpDir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmpDir);
    std::wstring xmlPath = std::wstring(tmpDir) + L"NetViewStartupTask.xml";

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
        + (sid.empty() ? L"" : (L"      <UserId>" + EscapeXml(sid) + L"</UserId>\r\n")) +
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
        L"      <Command>" + EscapeXml(exe) + L"</Command>\r\n"
        L"      <Arguments>--startup</Arguments>\r\n"
        L"      <WorkingDirectory>" + EscapeXml(dir) + L"</WorkingDirectory>\r\n"
        L"    </Exec>\r\n"
        L"  </Actions>\r\n"
        L"</Task>\r\n";

    HANDLE hFile = CreateFileW(xmlPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    WORD bom = 0xFEFF;
    DWORD written = 0;
    WriteFile(hFile, &bom, 2, &written, nullptr);
    WriteFile(hFile, xml.data(), static_cast<DWORD>(xml.size() * sizeof(wchar_t)), &written, nullptr);
    CloseHandle(hFile);

    std::wstring cmd = std::wstring(L"schtasks.exe /Create /TN \"") + kTaskName + L"\" /XML \"" + xmlPath + L"\" /F";
    bool ok = RunHiddenCommand(cmd);
    DeleteFileW(xmlPath.c_str());

    if (!ok) {
        std::wstring tr = L"\\\"" + exe + L"\\\" --startup";
        ok = RunHiddenCommand(std::wstring(L"schtasks.exe /Create /TN \"") + kTaskName +
                              L"\" /TR \"" + tr + L"\" /SC ONLOGON /RL HIGHEST /F");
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

    bool taskOk = false;
    if (preferAdminTask) {
        taskOk = InstallAdminStartupTask();
    }

    // Always maintain HKCU\Run entry: --startup-fallback if Task Scheduler is active,
    // or --startup if standard user, guaranteeing NetView opens after reboot on every PC!
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, nullptr, 0, KEY_SET_VALUE,
                        nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        std::wstring val = L"\"" + GetExePath() + (taskOk ? L"\" --startup-fallback" : L"\" --startup");
        LSTATUS st = RegSetValueExW(hKey, kRunValueName, 0, REG_SZ,
                                    reinterpret_cast<const BYTE*>(val.c_str()),
                                    static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(hKey);
        return taskOk || (st == ERROR_SUCCESS);
    }
    return taskOk;
}

void StartupManager::EnsureAutoStartPathCurrent(bool preferAdminTask) {
    std::wstring expectedPrefix = L"\"" + GetExePath() + L"\"";
    HKEY hKey = nullptr;
    std::wstring currentVal;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS) {
        wchar_t buf[1024]{};
        DWORD sz = sizeof(buf);
        DWORD type = 0;
        if (RegQueryValueExW(hKey, kRunValueName, nullptr, &type, reinterpret_cast<BYTE*>(buf), &sz) == ERROR_SUCCESS) {
            currentVal = buf;
        }
        RegCloseKey(hKey);
    }
    if (currentVal.rfind(expectedPrefix, 0) != 0 || (preferAdminTask && !IsAdminTaskInstalled())) {
        SetAutoStart(true, preferAdminTask);
    }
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
