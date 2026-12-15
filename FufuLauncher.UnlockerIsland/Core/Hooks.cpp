/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include "Hooks.h"
#include "PageShortcuts.h"
#include "../Scanner/Scanner.h"
#include "../Config/Config.h"
#include "Utils.h"
#include "../MinHook/MinHook.h"
#include "SharedState.h"
#include "../Patterns/Patterns.h"
#include "../Patterns/Game73.h"
#include "../Automation/Automation.h"
#include "../RainbowDamage/RainbowDamage.h"
#include "../HideUI/HideUI.h"
#include "../Visual/Visual.h"
#include "../UnderwaterMask/UnderwaterMask.h"
#include "../FreeCamera/FreeCamera.h"
#include "../Camera/Camera.h"
#include "../CameraOffset/CameraOffset.h"
#include "../CameraTweaks/CameraTweaks.h"
#include "../CameraDistance/CameraDistance.h"
#include "../CameraCollision/CameraCollision.h"
#include "../PaimonFollow/PaimonFollow.h"
#include "../ResinChoices/ResinChoices.h"
#include "../DomainMap/DomainMap.h"
#ifdef _M_X64
#include "../AntiCensor/AntiCensor.h"
#endif
#include <iostream>
#include <atomic>
#include <mutex>
#include <string>
#include <cstdint>
#include <cstring>
#include <d3d11.h>
#include <processthreadsapi.h>
#include <algorithm>
#include <fstream>
#include <iterator>

#pragma comment(lib, "d3d11.lib")

using SwitchInputMode = bool (*)(void*, int, int, void*);
static SwitchInputMode g_SwitchInputMode = nullptr;
static uint8_t** g_InputModules = nullptr;
static std::atomic<HCURSOR> g_PCGameCursor{nullptr};
static thread_local int g_CursorShowBalance = 0;

static void RestoreTouchCursorVisibility()
{
    while (g_CursorShowBalance > 0)
    {
        ShowCursor(FALSE);
        --g_CursorShowBalance;
    }
}

static void TrySwitchTouchScreen(bool enabled)
{
    // The settings callbacks dereference their page. Use the manager's
    // Mobile/TouchScreen and PC/KeyboardWithMouse pairs directly.
    if (!g_InputModules || !g_SwitchInputMode) return;
    __try
    {
        auto modules = *g_InputModules;
        if (!modules) return;
        auto manager = *reinterpret_cast<void**>(modules + Offsets::CameraTweaks::InputManagerSlot.Get());
        if (!manager || !g_SwitchInputMode(manager, enabled ? 0 : 1,
                enabled ? 0 : Offsets::CameraTweaks::KeyboardMouseMode, nullptr)) return;
        g_TouchScreenInit.store(enabled);
        if (!enabled) RestoreTouchCursorVisibility();
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
}
#pragma comment(lib, "MinHook/libMinHook.x64.lib")

using tSetCursor = HCURSOR(WINAPI*)(HCURSOR);
static tSetCursor o_SetCursor = nullptr;

static HCURSOR WINAPI hk_SetCursor(HCURSOR cursor)
{
    const bool touchMode = g_TouchScreenInit.load(std::memory_order_relaxed);
    const bool useSystemCursor = Config::Get().use_system_cursor;
    if (!touchMode && cursor && !useSystemCursor &&
        cursor != LoadCursorW(nullptr, IDC_ARROW))
        g_PCGameCursor.store(cursor, std::memory_order_relaxed);

    const HCURSOR pcCursor = g_PCGameCursor.load(std::memory_order_relaxed);
    if (touchMode && pcCursor)
        cursor = pcCursor;

    if (cursor && useSystemCursor)
    {
        static HCURSOR systemNormal = static_cast<HCURSOR>(LoadImageW(
            nullptr, IDC_ARROW, IMAGE_CURSOR, 0, 0,
            LR_SHARED | LR_DEFAULTSIZE));
        if (systemNormal) cursor = systemNormal;
    }
    HCURSOR previous = o_SetCursor ? o_SetCursor(cursor) : nullptr;
    if (touchMode && !cursor && previous && o_SetCursor)
    {
        o_SetCursor(previous);
        cursor = previous;
    }

    if (touchMode)
    {
        CURSORINFO info{sizeof(info)};
        if (cursor && GetCursorInfo(&info) && !(info.flags & CURSOR_SHOWING))
        {
            int count = -1;
            int attempts = 0;
            while (count < 0 && attempts < 8)
            {
                count = ShowCursor(TRUE);
                ++g_CursorShowBalance;
                ++attempts;
            }
        }
    }
    else
    {
        RestoreTouchCursorVisibility();
    }
    return previous;
}

static void StoreGameAddress(const char* name, void* address, std::atomic<void*>& target)
{
    if (!address)
    {
        std::cout << "[WARN] " << name << " failed 7.3 entry validation.\n";
        return;
    }
    LogOffset(name, address, address);
    target.store(address);
}

template<typename Callback>
static void InstallGameHook(const char* name, void* address, Callback callback, std::atomic<void*>& original)
{
    if (!address)
    {
        std::cout << "[WARN] " << name << " failed 7.3 entry validation.\n";
        return;
    }
    void* trampoline = nullptr;
    if (MH_CreateHook(address, reinterpret_cast<void*>(callback), &trampoline) != MH_OK)
    {
        std::cout << "[ERR] " << name << " hook creation failed.\n";
        return;
    }
    original.store(trampoline);
    LogOffset(name, address, address);
    std::cout << "[SCAN] " << name << " hook ready.\n";
}


static void __fastcall hk_UpdateInnerTarget(void* pThis, void* method)
{
    if (Config::Get().enable_low_render_scale)
    {
        uintptr_t p = (uintptr_t)pThis;
        *(float*)(p + 0x88) = Config::Get().render_scale_value;
        *(__int64*)(p + 0x94) = 0;
        *(__int64*)(p + 0x9C) = 0;
    }
    auto orig = (tUpdateInnerTarget)o_UpdateInnerTarget.load();
    if (orig) orig(pThis, method);
}

static void ClockPageOk_SafeLogic(void* pThis, bool& out_handled)
{
    out_handled = false;
    auto& cfg = Config::Get();
    auto orig = (tButtonClicked)o_ClockPageOk.load();

    if (cfg.debug_console)
    {
        std::cout << "[Clock Debug] OK Button Hook Triggered!" << std::endl;
    }

    if (cfg.enable_clock_speedup)
    {
        out_handled = true;

        if (orig && !IsBadReadPtr((void*)orig, 1))
        {
            orig(pThis);
        }

        auto finishFunc = (tButtonClicked)p_ClockPageFinish.load();
        if (finishFunc && !IsBadReadPtr((void*)finishFunc, 1))
        {
            if (cfg.debug_console)
            {
                std::cout << "[Clock Debug] Forcing Finish UI..." << std::endl;
            }
            finishFunc(pThis);
        }

        auto backFunc = (tClockPageBack)p_ClockPageBack.load();
        if (backFunc && !IsBadReadPtr((void*)backFunc, 1))
        {
            if (cfg.debug_console)
            {
                std::cout << "[Clock Debug] Forcing Back UI..." << std::endl;
            }
            backFunc(pThis, nullptr);
            return;
        }

        auto closeBtnFunc = (tButtonClicked)p_ClockPageClose.load();
        if (!closeBtnFunc || IsBadReadPtr((void*)closeBtnFunc, 1))
        {
            return;
        }
        if (cfg.debug_console)
        {
            std::cout << "[Clock Debug] Forcing Close UI..." << std::endl;
        }

        closeBtnFunc(pThis);
    }
}

void WINAPI hk_ClockPageOk(void* pThis)
{
    auto orig = (tButtonClicked)o_ClockPageOk.load();

    if (!pThis || IsBadReadPtr(pThis, sizeof(void*)))
    {
        if (orig && IsValidCodePtr(orig))
        {
            __try { orig(pThis); }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
            }
        }
        return;
    }

    bool handled = false;

    __try
    {
        ClockPageOk_SafeLogic(pThis, handled);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        handled = false;
    }

    if (!handled && orig && IsValidCodePtr(orig))
    {
        __try
        {
            orig(pThis);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    }
}

int32_t WINAPI hk_GetFrameCount()
{
    UpdateTitleWatermark();

    if (g_ShouldShowDialog.load())
    {
        g_ShouldShowDialog.store(false);
        std::lock_guard<std::mutex> lock(g_DialogMutex);

        auto fnStringNew = (FnStringNew)p_StringNew.load();
        auto fnShowDialog = (FnShowDialog)p_ShowDialog.load();

        bool dialogSuccess = false;

        if (fnStringNew != nullptr && fnShowDialog != nullptr &&
            !IsBadReadPtr((void*)fnStringNew, 1) &&
            !IsBadReadPtr((void*)fnShowDialog, 1))
        {
            SafeInvoke([&]
            {
                __int64 strMsg = fnStringNew(g_DialogText.c_str());
                __int64 strOk = fnStringNew("\xE7\xA1\xAE\xE8\xAE\xA4");
                __int64 strNo = fnStringNew("\xE5\x8F\x96\xE6\xB6\x88");

                if (strMsg && strOk && strNo)
                {
                    fnShowDialog(strMsg, strOk, strNo, 0, 0);
                    dialogSuccess = true;
                }
            });
        }

        if (!dialogSuccess)
        {
            g_StopDialogPolling.store(true);
        }
    }

    auto orig = (tGetFrameCount)o_GetFrameCount.load();
    if (!orig) return 60;
    int32_t ret = 60;
    SafeInvoke([&] { ret = orig(); });

    if (!Config::Get().enable_fps_clamp) return ret;

    if (ret >= 60) return 60;
    if (ret >= 45) return 45;
    if (ret >= 30) return 30;

    return ret;
}

auto WINAPI hk_GameUpdate(__int64 a1, const char* a2) -> __int64
{
    auto orig = (tGameUpdate)o_GameUpdate.load();
    return orig ? orig(a1, a2) : 0;
}

static void WINAPI hk_SetupPlayerProfilePage(void* pThis)
{
    auto orig = (tSetupPlayerProfilePage)o_SetupPlayerProfilePage.load();
    if (orig) orig(pThis);
    ApplyProfilePrivacyState();
}

static bool CheckCanUseShortcut()
{
    // A loaded domain may fail the native entry check's scene restriction.
    if (DomainMap::IsInStableDomain()) return true;

    auto checkEnter = (tCheckCanEnter)p_CheckCanEnter.load();
    if (checkEnter)
    {
        bool canEnter = false;
        SafeInvoke([&] { canEnter = checkEnter(); });
        return canEnter;
    }
    return true;
}

static bool IsActiveGameObject(const char* name)
{
    auto findString = (tFindString)p_FindString.load();
    auto findGameObject = (tFindGameObject)p_FindGameObject.load();
    auto getActive = (tGetActive)p_GetActive.load();
    if (!IsValid(findString) || !IsValid(findGameObject)) return false;

    bool active = false;
    SafeInvoke([&]
    {
        Il2CppString* objectName = findString(name);
        if (!objectName) return;

        void* gameObject = findGameObject(objectName);
        if (!gameObject) return;

        active = !IsValid(getActive) || getActive(gameObject);
    });
    return active;
}

static void OpenCraftPage()
{
    std::cout << "[Hotkey] Craft function triggered." << std::endl;
    auto findString = (tFindString)p_FindString.load();
    auto partner = (tCraftPartner)p_CraftPartner.load();
    if (!IsValid(findString) || !IsValid(partner)) return;

    SafeInvoke([&]
    {
        Il2CppString* str = findString(GameStrings::SynthesisPage);
        if (str) partner(str, nullptr, nullptr, nullptr, nullptr);
    });
}

static void UpdatePageShortcuts()
{
    const auto& cfg = Config::Get();
    const bool focused = CheckWindowFocused(GetForegroundWindow());
    static PageShortcuts::Hotkey craft, cooking, expedition;
    static PageShortcuts::Pages pages;
    static ULONGLONG lastPageCheck = 0;
    const auto keyDown = [](int key)
    {
        return key > 0 && key < 256 && (GetAsyncKeyState(key) & 0x8000) != 0;
    };

    // Sample all bindings before selecting one request, including shared bindings.
    const bool craftPressed = craft.Update(cfg.craft_key, keyDown(cfg.craft_key),
        cfg.enable_redirect_craft_override, focused);
    const bool cookingPressed = cooking.Update(cfg.auto_cook_key, keyDown(cfg.auto_cook_key),
        cfg.enable_auto_cook, focused);
    const bool expeditionPressed = expedition.Update(cfg.auto_expedition_key, keyDown(cfg.auto_expedition_key),
        cfg.enable_auto_expedition, focused);
    const bool pressed = craftPressed || cookingPressed || expeditionPressed;
    if (!pressed && !pages.IsBusy()) return;

    const auto now = GetTickCount64();
    if (pressed || now - lastPageCheck >= 50)
    {
        lastPageCheck = now;
        pages.Update(now, IsActiveGameObject(GameStrings::SynthesisPage) ||
            IsActiveGameObject(GameStrings::CookingPage) ||
            IsActiveGameObject(GameStrings::ExplorationPage));
    }
    if (!pressed || pages.IsBusy() || !CheckCanUseShortcut()) return;

    // Reserve the page before calling the game; creation can finish on a later callback.
    pages.BeginOpening(now);
    if (craftPressed)
        OpenCraftPage();
    else if (cookingPressed)
    {
        std::cout << "[Hotkey] Auto Cook function triggered." << std::endl;
        DoCookingLogic();
    }
    else
    {
        std::cout << "[Hotkey] Auto Expedition function triggered." << std::endl;
        DoExpeditionLogic();
    }
}

static bool IsDialogueOrCutsceneActive()
{
    static ULONGLONG lastCheck = 0;
    static bool cachedResult = false;

    ULONGLONG now = GetTickCount64();
    if (lastCheck != 0 && now - lastCheck < 1000) return cachedResult;
    lastCheck = now;

    cachedResult = IsActiveGameObject("TalkDialog") ||
        IsActiveGameObject("TalkDialogV1") ||
        IsActiveGameObject("InLevelCutScenePage");
    return cachedResult;
}

static bool IsCameraSensitivePageActive()
{
    return IsCameraPageActiveFromEvents();
}

bool Hooks::CanApplyCameraOffset()
{
    return !IsDialogueOrCutsceneActive();
}

static std::atomic<bool> g_IsAimingCamera{false};

static void UpdateCameraFeatures()
{
    auto& cfg = Config::Get();
    const int cameraOffsetKey = cfg.camera_offset_key;
    static bool previousCameraOffsetToggle = false;
    static bool previousFreeCameraActive = false;
    bool cameraOffsetToggle = cameraOffsetKey != 0 &&
        (GetAsyncKeyState(cameraOffsetKey) & 0x8000) != 0;
    if (cameraOffsetToggle && !previousCameraOffsetToggle)
    {
        cfg.enable_camera_offset = !cfg.enable_camera_offset;
        if (!cfg.enable_camera_offset) CameraOffset::SuspendImmediately();
    }
    previousCameraOffsetToggle = cameraOffsetToggle;

    const bool freeCameraActive = FreeCamera::IsActive();
    if (previousFreeCameraActive && !freeCameraActive)
    {
        CameraOffset::SuspendImmediately();
        Camera::Invalidate();
        previousFreeCameraActive = false;
        return;
    }
    previousFreeCameraActive = freeCameraActive;

    if ((cfg.enable_camera_offset || freeCameraActive) && IsCameraSensitivePageActive())
    {
        CameraOffset::SuspendImmediately();
        Camera::Invalidate();
        return;
    }

    Camera::Tick();
    if (freeCameraActive)
    {
        CameraOffset::SuspendImmediately();
        FreeCamera::Tick();
        return;
    }

    const bool isAimingCamera = g_IsAimingCamera.load(std::memory_order_relaxed);
    if (isAimingCamera) CameraOffset::SuspendImmediately();
    const bool dialogueOrCutsceneActive = cfg.enable_camera_offset &&
        IsDialogueOrCutsceneActive();
    CameraOffset::Tick(!isAimingCamera && !dialogueOrCutsceneActive, false);
}

void WINAPI hk_ChangeFov(void* __this, float value)
{
    if (!g_GameUpdateInit.load()) g_GameUpdateInit.store(true);

    auto& cfg = Config::Get();

    static int frameCounter = 0;
    frameCounter++;

    if (frameCounter >= 100)
    {
        frameCounter = 0;
        UpdateHideUID();
        UpdateHideMainUI();
        UpdateOpenMap();
        PaimonFollow::Tick();
    }


    UpdatePageShortcuts();

    if (cfg.enable_vsync_override)
    {
        auto setSync = (tSetSyncCount)o_SetSyncCount.load();
        if (IsValid(setSync)) SafeInvoke([&]() { setSync(0); });
    }

    if (g_GameUpdateInit.load() && g_TouchScreenInit.load() != cfg.use_touch_screen)
    {
        TrySwitchTouchScreen(cfg.use_touch_screen);
    }

    if (cfg.enable_fps_override)
    {
        auto setFps = (tSetFrameCount)o_SetFrameCount.load();
        if (IsValid(setFps)) SafeInvoke([&]() { setFps(cfg.selected_fps); });
    }

    bool isAimingCamera = value <= 30.0f;
    g_IsAimingCamera.store(isAimingCamera, std::memory_order_relaxed);
    bool pass_check = !cfg.enable_fov_limit_check || !isAimingCamera;
    if (pass_check && cfg.enable_fov_override)
    {
        value = cfg.fov_value;
    }

    auto orig = (tChangeFov)o_ChangeFov.load();
    if (orig) orig(__this, value);
    UpdateCameraFeatures();
}

bool Hooks::Init()
{
    if (!Offsets::InitOffsets())
    {
        std::cout << "[ERR] Unsupported executable. Expected YuanShen or GenshinImpact 7.3.\n";
        return false;
    }

    if (MH_Initialize() != MH_OK) return false;

#ifdef _M_X64
    if (Config::Get().enable_anti_censor)
        AntiCensor::Init();
#endif

    if (Config::Get().dump_offsets)
    {
        std::string filePath = GetOwnDllDir() + "\\offsets.txt";
        std::ofstream file(filePath, std::ios::trunc);
        if (file.is_open())
        {
            file << "Feature Offsets Dump" << '\n';
            file << "====================" << '\n';
            file << "Generated on module init." << '\n' << '\n';
        }
    }

    StoreGameAddress("GameObject.get_active", Game73::GetActive.Resolve(), p_GetActive);
    InstallGameHook("GetFrameCount", Game73::GetFrameCount.Resolve(), hk_GetFrameCount, o_GetFrameCount);
    StoreGameAddress("SetFrameCount", Game73::SetFrameCount.Resolve(), o_SetFrameCount);
    InstallGameHook("ChangeFOV", Game73::ChangeFOV.Resolve(), hk_ChangeFov, o_ChangeFov);

    auto* load = Game73::InputRoot.Resolve();
    g_InputModules = static_cast<uint8_t**>(Scanner::ResolveRelative(load, 3, 7));
    g_SwitchInputMode = reinterpret_cast<SwitchInputMode>(Game73::SwitchInput.Resolve());

    InstallGameHook("QuestBanner", Game73::QuestBanner.Resolve(), hk_SetupQuestBanner, o_SetupQuestBanner);
    InstallGameHook("SetupPlayerProfilePage", Game73::SetupPlayerProfilePage.Resolve(),
                    hk_SetupPlayerProfilePage, o_SetupPlayerProfilePage);
    StoreGameAddress("FindGameObject", Game73::FindGameObject.Resolve(), p_FindGameObject);
    InstallGameHook("SetActive", Game73::SetActive.Resolve(), hk_SetActive, o_SetActive);
    StoreGameAddress("GetName", Game73::GetName.Resolve(), p_GetName);
    InstallGameHook("DamageText", Game73::DamageText.Resolve(), hk_ShowDamage, o_ShowDamage);
    StoreGameAddress("FindString", Game73::StringNew.Resolve(), p_FindString);
    StoreGameAddress("CraftPartner", Game73::CraftPartner.Resolve(), p_CraftPartner);
    InstallGameHook("CraftEntry", Game73::CraftEntry.Resolve(), hk_CraftEntry, o_CraftEntry);
    StoreGameAddress("CheckCanEnter", Game73::CheckCanEnter.Resolve(), p_CheckCanEnter);
    StoreGameAddress("OpenTeamPage", Game73::OpenTeamPage.Resolve(), p_OpenTeamPage);
    if (Game73::TeamTimers.Resolve() && Game73::TeamReady.Resolve())
        InstallGameHook("OpenTeam", Game73::OpenTeam.Resolve(), hk_OpenTeam, o_OpenTeam);
    InstallGameHook("DisplayFog", Game73::DisplayFog.Resolve(), hk_DisplayFog, o_DisplayFog);
    InstallGameHook("PlayerPerspective", Game73::PlayerPerspective.Resolve(), hk_PlayerPerspective, o_PlayerPerspective);
    StoreGameAddress("SetSyncCount", Game73::SetSyncCount.Resolve(), o_SetSyncCount);
    StoreGameAddress("CheckCanOpenMap", Game73::CheckCanOpenMap.Resolve(), p_CheckCanOpenMap);
    ResinChoices::Init();
    StoreGameAddress("StringNew", Game73::StringNew.Resolve(), p_StringNew);
    StoreGameAddress("ShowDialog", Game73::ShowDialog.Resolve(), p_ShowDialog);
    StoreGameAddress("AvatarPaimonAppear", Game73::AvatarPaimonAppear.Resolve(), p_AvatarPaimonAppear);
    InstallGameHook("EventCamera", Game73::EventCamera.Resolve(), hk_EventCamera, o_EventCamera);

    InitCooking();
    InitExpedition();

    DWORD oldProtect;
    if (p_CheckCanOpenMap.load() && !VirtualProtect(p_CheckCanOpenMap.load(), 5, PAGE_EXECUTE_READWRITE, &oldProtect))
        p_CheckCanOpenMap.store(nullptr);

    {
        auto* ok = Game73::ClockPageOk.Resolve();
        auto* close = Game73::ClockPageClose.Resolve();
        auto* finish = Game73::ClockPageFinish.Resolve();
        auto* back = Game73::ClockPageBack.Resolve();
        if (ok && close && finish && back &&
            MH_CreateHook(ok, (void*)hk_ClockPageOk, (void**)&o_ClockPageOk) == MH_OK)
        {
            p_ClockPageClose.store(close);
            p_ClockPageFinish.store(finish);
            p_ClockPageBack.store(back);
            LogOffset("ClockPage.Ok", ok, ok);
            LogOffset("ClockPage.Close", close, close);
            LogOffset("ClockPage.Finish", finish, finish);
            LogOffset("ClockPage.Back", back, back);
            std::cout << "[SCAN] Clock page entries validated; speedup hook ready.\n";
        }
        else std::cout << "[WARN] Clock page entries unsupported; native clock retained.\n";
    }

    // Install once even when disabled, so a config reload can enable colors.
    {
        struct ColorHook { void* address; void* hook; void** original; };
        ColorHook hooks[] = {
            {Game73::DamageColorA.Resolve(), (void*)RainbowDamageFeature::HookGetColorA, (void**)&RainbowDamageFeature::g_oGetColorA},
            {Game73::DamageColorB.Resolve(), (void*)RainbowDamageFeature::HookGetColorB, (void**)&RainbowDamageFeature::g_oGetColorB},
            {Game73::DamageColor1.Resolve(), (void*)RainbowDamageFeature::HookGetColor1, (void**)&RainbowDamageFeature::g_oGetColor1},
            {Game73::DamageColor2.Resolve(), (void*)RainbowDamageFeature::HookGetColor2, (void**)&RainbowDamageFeature::g_oGetColor2},
            {Game73::DamageColor3.Resolve(), (void*)RainbowDamageFeature::HookGetColor3, (void**)&RainbowDamageFeature::g_oGetColor3},
            {Game73::DamageColor4.Resolve(), (void*)RainbowDamageFeature::HookGetColor4, (void**)&RainbowDamageFeature::g_oGetColor4}
        };
        const bool validated = std::all_of(std::begin(hooks), std::end(hooks),
            [](const ColorHook& hook) { return hook.address != nullptr; });
        if (validated)
        {
            size_t installed = 0;
            for (auto& hook : hooks)
            {
                if (MH_CreateHook(hook.address, hook.hook, hook.original) != MH_OK) break;
                ++installed;
            }
            if (installed == sizeof(hooks) / sizeof(hooks[0]))
            {
                auto thread = CreateThread(nullptr, 0, RainbowDamageFeature::ColorCycleThread, nullptr, 0, nullptr);
                if (thread) CloseHandle(thread);
                std::cout << "   -> Rainbow Damage Hooks Ready." << std::endl;
            }
            else
            {
                for (size_t i = 0; i < installed; ++i)
                {
                    MH_RemoveHook(hooks[i].address);
                    *hooks[i].original = nullptr;
                }
                std::cout << "[WARN] Damage color hooks failed; native colors retained.\n";
            }
        }
        else std::cout << "[WARN] Damage color entries unsupported; native colors retained.\n";
    }

    if (MH_CreateHookApi(L"user32.dll", "SetCursor", (void*)hk_SetCursor, (void**)&o_SetCursor) == MH_OK)
    {
        std::cout << "[SCAN] Hook SetCursor Ready." << '\n';
    }
    else
    {
        std::cout << "[SCAN] Hook SetCursor Failed." << '\n';
    }

    UnderwaterMask::Init();

    Camera::Init();
    CameraOffset::Init();
    FreeCamera::Init();

    CameraTweaks::Init();
    CameraDistance::Init();
    CameraCollision::Init();

    PaimonFollow::Init();

    DomainMap::Init();

    if (Config::Get().enable_low_render_scale)
        InstallGameHook("UpdateInnerTarget", Game73::UpdateInnerTarget.Resolve(),
                        hk_UpdateInnerTarget, o_UpdateInnerTarget);

    if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK)
    {
        std::cout << "[SCAN] MH_EnableHook Failed!" << '\n';
        return false;
    }

    return true;
}

bool Hooks::IsGameUpdateInit() { return o_GetFrameCount.load() != nullptr; }

void Hooks::TriggerReloadPopup()
{
    ApplyProfilePrivacyState();
    g_RequestReloadPopup.store(true);
}


void Hooks::Uninit()
{
}

void Hooks::UpdateVisuals()
{
}
