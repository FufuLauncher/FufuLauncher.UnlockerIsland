/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include <cstdint>

namespace GameStrings
{
    inline constexpr const char* SynthesisPage = "SynthesisPage";
    inline constexpr const char* CookingPage = "CookingPage";
    inline constexpr const char* ExplorationPage = "ExplorationPage";
    inline constexpr const char* QuestBannerPath = "Canvas/Pages/InLevelMapPage/GrpMap/GrpPointTips/Layout/QuestBanner";
    inline constexpr const char* ProfileLayerPath = "/Canvas/Pages/PlayerProfilePage";
    inline constexpr const char* UIDPathMain = "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/UID";
    inline constexpr const char* ProfileUIDPath = "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/UID";
    inline constexpr const char* ProfileBirthdayTargets[] = {
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/Birthday",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/BirthDay",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/BirthdaySlot",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/GrpBirthday",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Left/GrpPlayerInfo/Birthday",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Left/GrpPlayerInfo/BirthdaySlot",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Left/GrpBaseInfo/Birthday",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Left/GrpBaseInfo/BirthdaySlot",
        "Birthday",
        "BirthDay",
        "BirthdaySlot",
        "Birthdate",
        "BirthDate",
        "GrpBirthday"
    };
    inline constexpr const char* UIDPathWatermark = "/BetaWatermarkCanvas(Clone)/Panel/TxtUID";

    inline constexpr const char* PaimonPath = "/EntityRoot/OtherGadgetRoot/NPC_Guide_Paimon(Clone)";
    inline constexpr const char* DivePaimonPath = "/EntityRoot/OtherGadgetRoot/NPC_Guide_Paimon_Dive(Clone)";
    inline constexpr const char* BeydPaimonPath = "/EntityRoot/OtherGadgetRoot/Beyd_NPC_Kanban_Paimon(Clone)";
}

namespace Offsets
{
    extern bool IsOS;

    struct RegionalOffset
    {
        uint32_t cn73, os73;

        uint32_t Get() const
        {
            return IsOS ? os73 : cn73;
        }
    };

    // Object fields and instruction positions, grouped by the owning feature.
    namespace Team
    {
        inline constexpr uint32_t IteratorOwner = 0x10;
        inline constexpr uint32_t IteratorState = 0x20;
        inline constexpr RegionalOffset LoadingDuration{0x670, 0x6B8};
        inline constexpr RegionalOffset LoadingElapsed{0x768, 0x6D8};
        inline constexpr RegionalOffset PageTransition{0x1D0, 0x200};
        inline constexpr RegionalOffset PageState{0x1B8, 0x1E0};
        inline constexpr int PageReady = 3;
    }

    namespace CameraTweaks
    {
        inline constexpr RegionalOffset InputManagerSlot{0x7170, 0x5FB0};
        inline constexpr RegionalOffset InputModeField{0x150, 0x15C};
        inline constexpr int KeyboardMouseMode = 2;
        inline constexpr RegionalOffset ViewInputActive{0x17BC, 0x1479};
        inline constexpr RegionalOffset ViewInputBinding{0x8D8, 0x758};
        inline constexpr RegionalOffset ViewInputEvent{0x440, 0x7E8};
        inline constexpr uint32_t ViewBindingOwner = 0x10;
        inline constexpr uint32_t ViewBindingTarget = 0x30;
        inline constexpr RegionalOffset BlenderDuration{0x1E0, 0x74};
        inline constexpr RegionalOffset BlenderElapsed{0x1DC, 0x7C};
    }

    namespace CameraDistance
    {
        inline constexpr uint32_t MaximumFields[] = {0x60, 0x64, 0x68, 0x6C, 0xA4, 0xA8, 0xAC};
        inline constexpr uint32_t StateMode = 0x13C;
        inline constexpr uint32_t StateBlend = 0x34;
        inline constexpr uint32_t StateRadiusMode = 0x4C4;
        inline constexpr RegionalOffset GlobalConfig{0x18, 0x20};
        inline constexpr uint32_t MinimumDistance = 0x34;
    }

    namespace CameraCollision
    {
        inline constexpr uint32_t DesiredPosition = 0x60; // unboxed input state
        inline constexpr uint32_t CameraMode = 0x240;
        inline constexpr uint32_t SkipProtection = 0x291;
        inline constexpr uint32_t EventTarget = 0x293;
        inline constexpr uint32_t Position = 0x30; // unboxed output pose
        inline constexpr uint32_t Orientation = 0x48;
        inline constexpr uint32_t LookAt = 0xA8;
    }

    namespace ResinChoices
    {
        inline constexpr uint32_t ArrayData = 0x20;
        inline constexpr uint32_t CachedNativePointer = 0x10;
        inline constexpr uint32_t RefreshSetupCall = 0x4C;
        inline constexpr RegionalOffset SetupViewRefreshJump{0x5A, 0x5D};
        inline constexpr uint32_t RefreshViewOperand = 0x2B;
        inline constexpr RegionalOffset SetupViewStoreOperand{0x3A, 0x3D};
        inline constexpr uint32_t InventorySlotOperand = 0x11;
        inline constexpr uint32_t InventoryCountCall = 0x1F;
        inline constexpr uint32_t GameObjectOperand = 0x25;
        inline constexpr uint32_t ListFieldOperand = 0x3;
    }

    namespace DomainMap
    {
        inline constexpr uint32_t DailyCallReturnBias = 0xA;
        inline constexpr uint32_t TypeToModules = 0x08;
        inline constexpr uint32_t GuardToModules = 0x12;

        inline constexpr RegionalOffset ModuleSceneSlot{0x7DF0, 0x7450};
        inline constexpr RegionalOffset ModuleTransitionSlot{0xE950, 0xEDE0};
        inline constexpr RegionalOffset ModuleDungeonSlot{0x62C0, 0x5F20};
        inline constexpr RegionalOffset SceneRootToScene{0x70, 0x98};
        inline constexpr RegionalOffset SceneToScript{0x28, 0x38};
        inline constexpr uint32_t ScriptState = 0x70;
        inline constexpr uint32_t SceneState = 0x58;
        inline constexpr RegionalOffset TransitionRootToObject{0x68, 0x38};
        inline constexpr RegionalOffset TransitionState{0x28, 0x30};
        inline constexpr RegionalOffset TransitionDungeonId{0x44, 0x58};
        inline constexpr RegionalOffset DungeonId{0x1D4, 0x1C0};
    }

    bool InitOffsets();
}
