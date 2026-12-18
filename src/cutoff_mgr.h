#pragma once
#include "netviwe_types.h"

namespace nv {

class CutoffManager {
public:
    static bool SetSystemInternetBlocked(bool block, const std::wstring& dataDir);
    static bool IsCutoffFlagPresent(const std::wstring& dataDir);
};

} // namespace nv
