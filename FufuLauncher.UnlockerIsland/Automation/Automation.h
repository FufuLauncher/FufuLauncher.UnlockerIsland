/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include "../Core/SharedState.h"
#include <cstdint>

namespace HelperField
{
    constexpr uint32_t CookCtxV35 = 0x20;
    constexpr uint32_t CookCtxV2 = 0x10;
}

namespace HelperAddr
{
    extern uintptr_t CookHandler;
    extern uintptr_t CookPatchEntity;
    extern uintptr_t CookPage;
    extern uintptr_t ExpHandler;
}

typedef void (__fastcall *Fn_CookShowPage)(__int64);
typedef bool (__fastcall *Fn_CookHandler)(__int64, __int64);
typedef bool (__fastcall *Fn_ExpHandler)(void*, void*);

extern Fn_CookShowPage g_oCookShowPage;
extern BYTE g_CookHandlerPrologue[8];
extern BYTE g_ExpHandlerPrologue[8];
extern bool g_CookReady;
extern bool g_ExpReady;
extern volatile bool g_TrigCook;
extern volatile bool g_TrigExp;
extern DWORD g_LastCookTime;
extern DWORD g_LastExpTime;

void __fastcall hk_CookShowPage(__int64 page);

void DoCookingLogic();
void DoExpeditionLogic();

void InitCooking();
void InitExpedition();
