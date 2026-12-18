#pragma once
#include "netview_types.h"
#include <unordered_map>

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

    static bool SetHotspotModeBlocked(bool enable);
    static void CleanupAllTemporaryRules();
};

} // namespace nv
