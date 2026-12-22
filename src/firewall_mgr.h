#pragma once
#include "netview_types.h"
#include <vector>

namespace nv {

class FirewallManager {
public:
    static bool SetSystemInternetBlocked(bool block, const std::wstring& dataDir);
    static bool IsCutoffFlagPresent(const std::wstring& dataDir);

    static bool SetAppBlocked(const std::wstring& exeKey,
                              const std::wstring& exePath,
                              bool isService,
                              bool block);

    static bool SetAppThrottleBlocked(const std::wstring& exeKey,
                                      const std::wstring& exePath,
                                      bool isService,
                                      bool blockOut,
                                      bool blockIn);

    static void KillConnectionsForPids(const std::vector<uint32_t>& pids);

    static bool SetHotspotModeBlocked(bool enable);
    static void CleanupAllTemporaryRules();
};

} // namespace nv
