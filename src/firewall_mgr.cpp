#include "firewall_mgr.h"
#include <initguid.h>
#include <netfw.h>
#include <oleauto.h>
#include <mutex>
#include <vector>

namespace nv {

static std::mutex g_fwMutex;

static std::wstring SanitizeRuleKey(const std::wstring& key) {
    std::wstring out;
    out.reserve(key.size());
    for (wchar_t ch : key) {
        if (iswalnum(ch) || ch == L'_' || ch == L'-') out.push_back(ch);
        else out.push_back(L'_');
    }
    return out;
}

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

static HRESULT OpenFwPolicyAndRules(INetFwPolicy2** outPol, INetFwRules** outRules) {
    HRESULT hr = CoCreateInstance(CLSID_NetFwPolicy2, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_INetFwPolicy2, reinterpret_cast<void**>(outPol));
    if (FAILED(hr) || !*outPol) return hr;
    if (outRules) {
        hr = (*outPol)->get_Rules(outRules);
        if (FAILED(hr)) {
            (*outPol)->Release();
            *outPol = nullptr;
        }
    }
    return hr;
}

static bool UpsertBlockRule(INetFwRules* rules,
                            const std::wstring& ruleName,
                            const std::wstring& exeKey,
                            const std::wstring& exePath,
                            bool isService,
                            NET_FW_RULE_DIRECTION dir,
                            bool enable) {
    BSTR bName = SysAllocString(ruleName.c_str());
    if (!bName) return false;

    if (!enable) {
        rules->Remove(bName);
        SysFreeString(bName);
        return true;
    }

    INetFwRule* rule = nullptr;
    HRESULT hr = rules->Item(bName, &rule);
    if (SUCCEEDED(hr) && rule) {
        rule->put_Enabled(VARIANT_TRUE);
        rule->Release();
        SysFreeString(bName);
        return true;
    }

    // Create new block rule
    hr = CoCreateInstance(CLSID_NetFwRule, nullptr, CLSCTX_INPROC_SERVER,
                          IID_INetFwRule, reinterpret_cast<void**>(&rule));
    if (FAILED(hr) || !rule) {
        SysFreeString(bName);
        return false;
    }

    BSTR bGrp = SysAllocString(L"NetView Rules");
    rule->put_Name(bName);
    if (bGrp) { rule->put_Grouping(bGrp); SysFreeString(bGrp); }
    rule->put_Action(NET_FW_ACTION_BLOCK);
    rule->put_Direction(dir);
    rule->put_Profiles(NET_FW_PROFILE2_ALL);
    rule->put_Enabled(VARIANT_TRUE);

    bool targetSet = false;
    if (isService && exeKey.rfind(L"svc:", 0) == 0) {
        std::wstring svc = exeKey.substr(4);
        BSTR bSvc = SysAllocString(svc.c_str());
        BSTR bApp = SysAllocString(L"%SystemRoot%\\system32\\svchost.exe");
        if (bApp) { rule->put_ApplicationName(bApp); SysFreeString(bApp); }
        if (bSvc) {
            if (SUCCEEDED(rule->put_ServiceName(bSvc))) targetSet = true;
            SysFreeString(bSvc);
        }
    } else if (!exePath.empty()) {
        BSTR bApp = SysAllocString(exePath.c_str());
        if (bApp) {
            if (SUCCEEDED(rule->put_ApplicationName(bApp))) targetSet = true;
            SysFreeString(bApp);
        }
    }

    bool ok = false;
    if (targetSet) {
        ok = SUCCEEDED(rules->Add(rule));
    }
    rule->Release();
    SysFreeString(bName);
    return ok;
}

bool FirewallManager::IsCutoffFlagPresent(const std::wstring& dataDir) {
    return GetFileAttributesW((dataDir + L"\\cutoff_active.flag").c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool FirewallManager::SetSystemInternetBlocked(bool block, const std::wstring& dataDir) {
    std::lock_guard<std::mutex> lock(g_fwMutex);
    bool comInit = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    bool ok = false;

    INetFwPolicy2* policy = nullptr;
    if (SUCCEEDED(OpenFwPolicyAndRules(&policy, nullptr)) && policy) {
        const NET_FW_PROFILE_TYPE2 profiles[3] = {
            NET_FW_PROFILE2_DOMAIN, NET_FW_PROFILE2_PRIVATE, NET_FW_PROFILE2_PUBLIC
        };
        const NET_FW_ACTION action = block ? NET_FW_ACTION_BLOCK : NET_FW_ACTION_ALLOW;
        int cnt = 0;
        for (auto p : profiles) {
            if (block) policy->put_FirewallEnabled(p, VARIANT_TRUE);
            if (SUCCEEDED(policy->put_DefaultOutboundAction(p, action))) cnt++;
        }
        policy->Release();
        ok = (cnt > 0);
    }

    if (!ok) {
        ok = RunNetshHidden(block
            ? L"advfirewall set allprofiles firewallpolicy blockinbound,blockoutbound"
            : L"advfirewall set allprofiles firewallpolicy blockinbound,allowoutbound");
    }

    if (comInit) CoUninitialize();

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

bool FirewallManager::SetAppBlocked(const std::wstring& exeKey,
                                    const std::wstring& exePath,
                                    bool isService,
                                    bool block) {
    std::lock_guard<std::mutex> lock(g_fwMutex);
    bool comInit = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    bool ok = false;

    INetFwPolicy2* pol = nullptr;
    INetFwRules* rules = nullptr;
    if (SUCCEEDED(OpenFwPolicyAndRules(&pol, &rules)) && rules) {
        std::wstring sk = SanitizeRuleKey(exeKey);
        bool o1 = UpsertBlockRule(rules, L"NetView_Blk_Out_" + sk, exeKey, exePath, isService, NET_FW_RULE_DIR_OUT, block);
        bool o2 = UpsertBlockRule(rules, L"NetView_Blk_In_" + sk, exeKey, exePath, isService, NET_FW_RULE_DIR_IN, block);
        ok = o1 && o2;
        rules->Release();
        pol->Release();
    }

    if (comInit) CoUninitialize();
    return ok;
}

bool FirewallManager::SetAppThrottleBlocked(const std::wstring& exeKey,
                                            const std::wstring& exePath,
                                            bool isService,
                                            bool blockOut,
                                            bool blockIn) {
    std::lock_guard<std::mutex> lock(g_fwMutex);
    bool comInit = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    bool ok = false;

    INetFwPolicy2* pol = nullptr;
    INetFwRules* rules = nullptr;
    if (SUCCEEDED(OpenFwPolicyAndRules(&pol, &rules)) && rules) {
        std::wstring sk = SanitizeRuleKey(exeKey);
        bool o1 = UpsertBlockRule(rules, L"NetView_Thr_Out_" + sk, exeKey, exePath, isService, NET_FW_RULE_DIR_OUT, blockOut);
        bool o2 = UpsertBlockRule(rules, L"NetView_Thr_In_" + sk, exeKey, exePath, isService, NET_FW_RULE_DIR_IN, blockIn);
        ok = o1 || o2;
        rules->Release();
        pol->Release();
    }

    if (comInit) CoUninitialize();
    return ok;
}

bool FirewallManager::SetHotspotModeBlocked(bool enable) {
    std::lock_guard<std::mutex> lock(g_fwMutex);
    bool comInit = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    bool ok = false;

    static const wchar_t* kHotspotServices[] = {
        L"dosvc", L"wuauserv", L"usosvc", L"bits", L"installservice", L"waasmedicsvc"
    };

    INetFwPolicy2* pol = nullptr;
    INetFwRules* rules = nullptr;
    if (SUCCEEDED(OpenFwPolicyAndRules(&pol, &rules)) && rules) {
        ok = true;
        for (const wchar_t* svc : kHotspotServices) {
            std::wstring key = std::wstring(L"svc:") + svc;
            ok &= UpsertBlockRule(rules, std::wstring(L"NetView_Hotspot_Out_") + svc, key, L"", true, NET_FW_RULE_DIR_OUT, enable);
            ok &= UpsertBlockRule(rules, std::wstring(L"NetView_Hotspot_In_") + svc, key, L"", true, NET_FW_RULE_DIR_IN, enable);
        }
        rules->Release();
        pol->Release();
    }

    if (comInit) CoUninitialize();
    return ok;
}

void FirewallManager::CleanupAllTemporaryRules() {
    std::lock_guard<std::mutex> lock(g_fwMutex);
    bool comInit = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));

    INetFwPolicy2* pol = nullptr;
    INetFwRules* rules = nullptr;
    if (SUCCEEDED(OpenFwPolicyAndRules(&pol, &rules)) && rules) {
        IUnknown* unk = nullptr;
        if (SUCCEEDED(rules->get__NewEnum(&unk)) && unk) {
            IEnumVARIANT* ev = nullptr;
            if (SUCCEEDED(unk->QueryInterface(IID_IEnumVARIANT, reinterpret_cast<void**>(&ev))) && ev) {
                std::vector<std::wstring> toRemove;
                VARIANT var{};
                ULONG fetched = 0;
                while (ev->Next(1, &var, &fetched) == S_OK && fetched == 1) {
                    if (var.vt == VT_DISPATCH && var.pdispVal) {
                        INetFwRule* r = nullptr;
                        if (SUCCEEDED(var.pdispVal->QueryInterface(IID_INetFwRule, reinterpret_cast<void**>(&r))) && r) {
                            BSTR name = nullptr;
                            if (SUCCEEDED(r->get_Name(&name)) && name) {
                                std::wstring wn(name);
                                if (wn.rfind(L"NetView_Thr_", 0) == 0 || wn.rfind(L"NetView_Hotspot_", 0) == 0) {
                                    toRemove.push_back(wn);
                                }
                                SysFreeString(name);
                            }
                            r->Release();
                        }
                    }
                    VariantClear(&var);
                }
                ev->Release();
                for (const auto& nm : toRemove) {
                    BSTR bn = SysAllocString(nm.c_str());
                    if (bn) { rules->Remove(bn); SysFreeString(bn); }
                }
            }
            unk->Release();
        }
        rules->Release();
        pol->Release();
    }

    if (comInit) CoUninitialize();
}

} // namespace nv
