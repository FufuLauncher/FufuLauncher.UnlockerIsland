/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Patterns.h"
#include "CN73.h"
#include <cstdio>
#include <iostream>

std::string GetOwnDllDir();

namespace Offsets
{
    std::string GetActiveOffset;
    std::string GetComponent;
    std::string GetText;
    std::string ClockPageOkOffset;
    std::string ClockPageCloseOffset;
    std::string ClockPageFinishOffset;
    std::string ClockPageBackOffset;
    std::string TouchInputOffset;
    std::string InnerDispatcherOffset;
    std::string EventCameraOffset;
    std::string DamageColorAOffset;
    std::string DamageColorBOffset;
    std::string DamageColor1Offset;
    std::string DamageColor2Offset;
    std::string DamageColor3Offset;
    std::string DamageColor4Offset;
    std::string UpdateInnerTargetOffset;
    std::string SetActiveOffset;

    bool IsOS = false;

    void InitOffsets(bool isOS)
    {
        IsOS = isOS;
        if (isOS)
        {
            GetActiveOffset = Patterns::OS::GetActiveOffset;
            GetComponent = Patterns::OS::GetComponent;
            GetText = Patterns::OS::GetText;
            ClockPageOkOffset = Patterns::OS::ClockPageOkOffset;
            ClockPageCloseOffset = Patterns::OS::ClockPageCloseOffset;
            ClockPageFinishOffset = Patterns::OS::ClockPageFinishOffset;
            ClockPageBackOffset = Patterns::OS::ClockPageBackOffset;
            TouchInputOffset = Patterns::OS::TouchInputOffset;
            InnerDispatcherOffset = Patterns::OS::InnerDispatcherOffset;
            EventCameraOffset = Patterns::OS::EventCameraOffset;
            DamageColorAOffset = Patterns::OS::DamageColorA;
            DamageColorBOffset = Patterns::OS::DamageColorB;
            DamageColor1Offset = Patterns::OS::DamageColor1;
            DamageColor2Offset = Patterns::OS::DamageColor2;
            DamageColor3Offset = Patterns::OS::DamageColor3;
            DamageColor4Offset = Patterns::OS::DamageColor4;
            UpdateInnerTargetOffset = Patterns::OS::UpdateInnerTargetOffset;
            SetActiveOffset = Patterns::OS::SetActiveOffset;
            std::cout << "[INFO] Pre-initialized Global (OS) Offsets from hardcode" << std::endl;
        }
        else
        {
            const auto hex = [](const CN73::Site& site)
            {
                char buffer[9]{};
                std::snprintf(buffer, sizeof(buffer), "%X", site.rva);
                return std::string(buffer);
            };
            GetComponent.clear();
            GetText = "151A6030";
            TouchInputOffset.clear(); // CN uses the input manager, not a settings page instance.
            InnerDispatcherOffset = "957E280";
            GetActiveOffset = hex(CN73::GetActive);
            ClockPageOkOffset = hex(CN73::ClockPageOk);
            ClockPageCloseOffset = hex(CN73::ClockPageClose);
            ClockPageBackOffset = hex(CN73::ClockPageBack);
            ClockPageFinishOffset = hex(CN73::ClockPageFinish);
            EventCameraOffset = hex(CN73::EventCamera);
            UpdateInnerTargetOffset = hex(CN73::UpdateInnerTarget);
            SetActiveOffset = hex(CN73::SetActive);
            DamageColorAOffset = hex(CN73::DamageColorA);
            DamageColorBOffset = hex(CN73::DamageColorB);
            DamageColor1Offset = hex(CN73::DamageColor1);
            DamageColor2Offset = hex(CN73::DamageColor2);
            DamageColor3Offset = hex(CN73::DamageColor3);
            DamageColor4Offset = hex(CN73::DamageColor4);
            std::cout << "[INFO] Pre-initialized China (CN) Offsets from hardcode" << std::endl;
        }
    }
}
