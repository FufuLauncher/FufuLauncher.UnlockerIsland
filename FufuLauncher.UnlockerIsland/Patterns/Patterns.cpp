/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Patterns.h"
#include "Game73.h"
#include <iostream>

namespace Offsets
{
    bool IsOS = false;

    bool InitOffsets()
    {
        const auto game = GetModuleHandleW(nullptr);
        const bool isOS = game == GetModuleHandleW(L"GenshinImpact.exe");
        if (!isOS && game != GetModuleHandleW(L"YuanShen.exe")) return false;

        // Both resolvers check the selected PE fingerprint before reading code.
        IsOS = isOS;
        if (!Game73::GetFrameCount.Resolve() || !Game73::ChangeFOV.Resolve()) return false;
        std::cout << "[INFO] Selected 7.3 " << (IsOS ? "OS" : "CN") << " offsets\n";
        return true;
    }
}
