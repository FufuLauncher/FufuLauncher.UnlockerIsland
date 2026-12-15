/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <atomic>
#include <cstdint>
#include <cwchar>
#include <iostream>
#include <intrin.h>
#include "DomainMap.h"
#include "../Patterns/Patterns.h"
#include "../Patterns/Game73.h"
#include "../Scanner/Scanner.h"
#include "../Core/Compatibility.h"
#include "../MinHook/MinHook.h"

namespace
{
    std::atomic<bool> g_Enabled{false}, g_Ready{false}, g_Faulted{false};
#if defined(_M_X64)
    using SourceJump = void (*)(void*, uint32_t, void*);
    using TypeCheck = bool (*)(int, void*);
    SourceJump g_OriginalSource = nullptr;
    TypeCheck g_OriginalType = nullptr;
    const unsigned char* const* g_Modules = nullptr;
    void* g_DailyCaller = nullptr;
    thread_local bool g_SourceMapJump = false;

    template <typename T>
    T Read(const void* object, size_t offset)
    {
        return *reinterpret_cast<const T*>(static_cast<const unsigned char*>(object) + offset);
    }

    void* Object(const void* object, size_t offset)
    {
        return object ? Read<void*>(object, offset) : nullptr;
    }

    bool StableDomain()
    {
        using namespace Offsets::DomainMap;
        const auto modules = *g_Modules;
        if (!modules) return false;
        const auto scene = Object(Object(modules, ModuleSceneSlot.Get()), SceneRootToScene.Get());
        const auto script = Object(scene, SceneToScript.Get());
        const auto transition = Object(Object(modules, ModuleTransitionSlot.Get()),
                                       TransitionRootToObject.Get());
        const auto dungeon = Object(modules, ModuleDungeonSlot.Get());
        if (!scene || !script || !transition || !dungeon) return false;
        const auto dungeonId = Read<uint32_t>(dungeon, DungeonId.Get());
        return Read<int>(script, ScriptState) == 1 && Read<int>(scene, SceneState) == 4 &&
            Read<int>(transition, TransitionState.Get()) == 10 && dungeonId != 0 &&
            dungeonId == Read<uint32_t>(transition, TransitionDungeonId.Get());
    }

    void HookSourceJump(void* instance, uint32_t sourceId, void* methodInfo)
    {
        const bool previous = g_SourceMapJump;
        g_SourceMapJump = g_Enabled.load() && g_Ready.load() && !g_Faulted.load() && sourceId != 0;
        __try { g_OriginalSource(instance, sourceId, methodInfo); }
        __finally { g_SourceMapJump = previous; }
    }

    bool HookTypeCheck(int type, void* methodInfo)
    {
        const auto caller = _ReturnAddress();
        const bool native = g_OriginalType(type, methodInfo);
        if (!native || type != 3 || !g_SourceMapJump || !g_Enabled.load() || !g_Ready.load() || g_Faulted.load() ||
            caller != g_DailyCaller)
            return native;
        __try { if (StableDomain() && g_Enabled.load() && !g_Faulted.load()) return false; }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            g_Faulted.store(true);
            OutputDebugStringA("[DomainMap] Source state unavailable; native restriction retained.\n");
        }
        return native;
    }
#endif
}

void DomainMap::SetEnabled(bool enabled) { g_Enabled.store(enabled); }

bool DomainMap::IsInStableDomain()
{
#if defined(_M_X64)
    if (!g_Ready.load() || !g_Modules) return false;
    __try { return StableDomain(); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
#else
    return false;
#endif
}

void DomainMap::Init()
{
#if defined(_M_X64)
    using namespace Offsets::DomainMap;
    auto base = reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    const auto imageSize = Compatibility::GetImageSize();
    if (!imageSize)
    {
        std::cout << "[DomainMap] Unsupported build; native source restrictions retained.\n";
        return;
    }
    auto* source = Game73::SourceEntry.Resolve();
    auto* type = Game73::DungeonTypeCheck.Resolve();
    auto* guard = Game73::SourceGuard.Resolve();
    auto* guardCall = Game73::GuardCall.Resolve();
    if (!source || !type || !guard || !guardCall ||
        Scanner::ResolveRelative(guardCall, 1, 5) != guard) return;

    // Only the type-3 caller is eligible. The following type-6 call uses the same function.
    auto* call = Game73::DailyFightCall.Resolve();
    if (!call || Scanner::ResolveRelative(call + 5, 1, 5) != type) return;
    g_DailyCaller = call + DailyCallReturnBias;

    auto* modules = static_cast<unsigned char*>(Scanner::ResolveRelative(type + TypeToModules, 3, 7));
    if (modules != Scanner::ResolveRelative(guard + GuardToModules, 3, 7) ||
        modules < base || modules + sizeof(void*) > base + imageSize)
        return;
    g_Modules = reinterpret_cast<const unsigned char* const*>(modules);
    if (MH_CreateHook(source, reinterpret_cast<void*>(&HookSourceJump),
                      reinterpret_cast<void**>(&g_OriginalSource)) != MH_OK)
        return;
    if (MH_CreateHook(type, reinterpret_cast<void*>(&HookTypeCheck), reinterpret_cast<void**>(&g_OriginalType)) !=
        MH_OK)
    {
        MH_RemoveHook(source);
        return;
    }
    g_Ready.store(true);
    std::cout << "[DomainMap] Domain item-source navigation ready (default off).\n";
#endif
}
