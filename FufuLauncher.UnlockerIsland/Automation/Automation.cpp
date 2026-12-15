/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Automation.h"
#include "../Scanner/Scanner.h"
#include "../Patterns/Game73.h"
#include "../MinHook/MinHook.h"
#include <iostream>

namespace HelperAddr
{
    uintptr_t CookHandler = 0;
    uintptr_t CookPatchEntity = 0;
    uintptr_t CookPage = 0;
    uintptr_t ExpHandler = 0;
}

Fn_CookShowPage g_oCookShowPage = nullptr;

static uint32_t g_CookFireState = 0;
static uint32_t g_CookFireParam = 0;
bool g_CookReady = false;
BYTE g_CookHandlerPrologue[8] = {0};
static BYTE g_CookSnapEntity[9] = {0};
static volatile bool g_CookActive = false;
static volatile LONG g_CookLock = 0;

bool g_ExpReady = false;
BYTE g_ExpHandlerPrologue[8] = {0};
static volatile LONG g_ExpLock = 0;

volatile bool g_TrigCook = false;
volatile bool g_TrigExp = false;
DWORD g_LastCookTime = 0;
DWORD g_LastExpTime = 0;

static bool SEH_Memcmp(const void* p1, const void* p2, size_t sz)
{
    __try { return memcmp(p1, p2, sz) == 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void __fastcall hk_CookShowPage(__int64 page)
{
    if (g_CookActive && page)
    {
        g_CookActive = false;
        __try
        {
            uintptr_t v35 = *(uintptr_t*)(page + HelperField::CookCtxV35);
            if (v35)
            {
                uintptr_t v2 = *(uintptr_t*)(v35 + HelperField::CookCtxV2);
                if (v2)
                {
                    *reinterpret_cast<float*>(v2 + g_CookFireState) = 1.0f;
                    *reinterpret_cast<float*>(v2 + g_CookFireParam) = 1.0f;
                }
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    }

    __try
    {
        if (g_oCookShowPage)
        {
            g_oCookShowPage(page);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

static bool SEH_CallCookHandler(Fn_CookHandler handler, __int64 dummy)
{
    __try
    {
        handler(dummy, dummy);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// The 7.3 handler has a native branch for constructing a page without a
// world entity. Set its BPL flag and enter that branch for this call only.
// Keep the normal scene checks, page allocation, delegate and dispatch.
static void CallCooking()
{
    auto entity = reinterpret_cast<BYTE*>(HelperAddr::CookPatchEntity);
    if (!SEH_Memcmp(entity, g_CookSnapEntity, sizeof(g_CookSnapEntity))) return;
    BYTE jump[9] = {0x40, 0xB5, 0x01, 0xE9, 0, 0, 0, 0, 0x90};
    const auto displacement = static_cast<int32_t>(HelperAddr::CookPage -
        (HelperAddr::CookPatchEntity + 8));
    memcpy(jump + 4, &displacement, sizeof(displacement));
    DWORD protection = 0;
    if (!VirtualProtect(entity, sizeof(jump), PAGE_EXECUTE_READWRITE, &protection)) return;
    __try
    {
        memcpy(entity, jump, sizeof(jump));
        FlushInstructionCache(GetCurrentProcess(), entity, sizeof(jump));
        g_CookActive = true;
        SEH_CallCookHandler(reinterpret_cast<Fn_CookHandler>(HelperAddr::CookHandler), 0);
    }
    __finally
    {
        g_CookActive = false;
        memcpy(entity, g_CookSnapEntity, sizeof(jump));
        FlushInstructionCache(GetCurrentProcess(), entity, sizeof(jump));
        VirtualProtect(entity, sizeof(jump), protection, &protection);
    }
}

void DoCookingLogic()
{
    std::cout << "[Cook] Attempting to execute auto cook." << std::endl;

    if (!HelperAddr::CookHandler)
    {
        std::cout << "[Cook] Failed: CookHandler is null." << std::endl;
        return;
    }
    if (!g_CookReady)
    {
        std::cout << "[Cook] Failed: g_CookReady is false." << std::endl;
        return;
    }
    if (InterlockedCompareExchange(&g_CookLock, 1, 0) != 0)
    {
        std::cout << "[Cook] Failed: Currently executing (lock conflict)." << std::endl;
        return;
    }

    if (!SEH_Memcmp((void*)HelperAddr::CookHandler, g_CookHandlerPrologue, 8))
    {
        InterlockedExchange(&g_CookLock, 0);
        std::cout << "[Cook] Failed: Prologue changed or memory inaccessible." << std::endl;
        return;
    }

    CallCooking();
    InterlockedExchange(&g_CookLock, 0);
}

void InitCooking()
{
    auto handler = Game73::CookHandler.Resolve();
    auto entity = Game73::CookEntity.Resolve();
    auto page = Game73::CookPage.Resolve();
    auto fire = Game73::CookFire.Resolve();
    auto param = Game73::CookFireParam.Resolve();
    auto submit = Game73::CookSubmit.Resolve();
    auto show = Game73::ShowPage.Resolve();
    if (!handler || !entity || !page || !fire || !param || !submit || !show ||
        Scanner::ResolveRelative(submit + 3, 1, 5) != show ||
        MH_CreateHook(show, reinterpret_cast<void*>(hk_CookShowPage),
            reinterpret_cast<void**>(&g_oCookShowPage)) != MH_OK) return;
    HelperAddr::CookHandler = reinterpret_cast<uintptr_t>(handler);
    HelperAddr::CookPatchEntity = reinterpret_cast<uintptr_t>(entity);
    HelperAddr::CookPage = reinterpret_cast<uintptr_t>(page);
    memcpy(g_CookHandlerPrologue, handler, sizeof(g_CookHandlerPrologue));
    memcpy(g_CookSnapEntity, entity, sizeof(g_CookSnapEntity));
    // Both builds store the field displacements in the verified MOV instructions.
    memcpy(&g_CookFireState, fire + 0x11, sizeof(g_CookFireState));
    memcpy(&g_CookFireParam, param + 2, sizeof(g_CookFireParam));
    g_CookReady = true;
}

static bool SEH_CallExpHandler(Fn_ExpHandler handler, void* dummy)
{
    __try
    {
        handler(dummy, dummy);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

void DoExpeditionLogic()
{
    std::cout << "[Expedition] Attempting to execute auto expedition." << std::endl;

    if (!HelperAddr::ExpHandler)
    {
        std::cout << "[Expedition] Failed: ExpHandler is null." << std::endl;
        return;
    }
    if (!g_ExpReady)
    {
        std::cout << "[Expedition] Failed: g_ExpReady is false." << std::endl;
        return;
    }
    if (InterlockedCompareExchange(&g_ExpLock, 1, 0) != 0)
    {
        std::cout << "[Expedition] Failed: Currently executing (lock conflict)." << std::endl;
        return;
    }

    if (!SEH_Memcmp((void*)HelperAddr::ExpHandler, g_ExpHandlerPrologue, 8))
    {
        InterlockedExchange(&g_ExpLock, 0);
        std::cout << "[Expedition] Failed: Prologue changed or memory inaccessible." << std::endl;
        return;
    }

    // UInt32.TryParse(null, out id) selects the default expedition page.
    SEH_CallExpHandler(reinterpret_cast<Fn_ExpHandler>(HelperAddr::ExpHandler), nullptr);
    InterlockedExchange(&g_ExpLock, 0);
}

void InitExpedition()
{
    auto handler = Game73::Expedition.Resolve();
    auto submit = Game73::ExpeditionSubmit.Resolve();
    auto show = Game73::ShowPage.Resolve();
    if (!handler || !Game73::ExpeditionParse.Resolve() || !submit || !show ||
        Scanner::ResolveRelative(submit + 3, 1, 5) != show) return;
    HelperAddr::ExpHandler = reinterpret_cast<uintptr_t>(handler);
    memcpy(g_ExpHandlerPrologue, handler, sizeof(g_ExpHandlerPrologue));
    g_ExpReady = true;
}
