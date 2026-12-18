#pragma once
#include "netview_types.h"

namespace nv {

class StartupManager {
public:
    static bool SetAutoStart(bool enabled, bool preferAdminTask);
    static bool IsAutoStartEnabled();
    static bool IsAdminTaskInstalled();
    static bool InstallAdminStartupTask();
    static void RemoveAdminStartupTask();
    static bool RelaunchElevated(const std::wstring& extraArgs = L"");
};

} // namespace nv
