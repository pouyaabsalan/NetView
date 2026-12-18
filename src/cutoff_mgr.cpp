#include "cutoff_mgr.h"
#include <initguid.h>
#include <netfw.h>

namespace nv {

static bool RunNetshHidden(const std::wstring& args) {
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::wstring cmd = L"netsh.exe " + args;
    if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    WaitForSingleObject(pi.hProcess, 6000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return code == 0;
}

bool CutoffManager::IsCutoffFlagPresent(const std::wstring& dataDir) {
    return GetFileAttributesW((dataDir + L"\\cutoff_active.flag").c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool CutoffManager::SetSystemInternetBlocked(bool block, const std::wstring& dataDir) {
    bool ok = false;

    INetFwPolicy2* policy = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_NetFwPolicy2, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_INetFwPolicy2, reinterpret_cast<void**>(&policy));
    if (SUCCEEDED(hr) && policy) {
        const NET_FW_PROFILE_TYPE2 profiles[3] = {
            NET_FW_PROFILE2_DOMAIN,
            NET_FW_PROFILE2_PRIVATE,
            NET_FW_PROFILE2_PUBLIC
        };
        const NET_FW_ACTION action = block ? NET_FW_ACTION_BLOCK : NET_FW_ACTION_ALLOW;
        int succeededCount = 0;
        for (auto p : profiles) {
            if (block) {
                policy->put_FirewallEnabled(p, VARIANT_TRUE);
            }
            if (SUCCEEDED(policy->put_DefaultOutboundAction(p, action))) {
                succeededCount++;
            }
        }
        policy->Release();
        ok = (succeededCount > 0);
    }

    if (!ok) {
        ok = RunNetshHidden(block
            ? L"advfirewall set allprofiles firewallpolicy blockinbound,blockoutbound"
            : L"advfirewall set allprofiles firewallpolicy blockinbound,allowoutbound");
    }

    std::wstring flagPath = dataDir + L"\\cutoff_active.flag";
    if (ok) {
        if (block) {
            HANDLE h = CreateFileW(flagPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL, nullptr);
            if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        } else {
            DeleteFileW(flagPath.c_str());
        }
    }
    return ok;
}

} // namespace nv
