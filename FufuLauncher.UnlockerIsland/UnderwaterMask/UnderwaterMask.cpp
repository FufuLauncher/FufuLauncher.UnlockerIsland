/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "UnderwaterMask.h"

#include "../Config/Config.h"
#include "../Core/Utils.h"
#include "../MinHook/MinHook.h"
#include "../Patterns/Game73.h"

#include <atomic>
#include <cstdint>
#include <iostream>

namespace UnderwaterMask
{
    namespace
    {
        using MaskFunction = void(__fastcall*)(void*, float);
        using ClearFunction = void(__fastcall*)(void*);

        constexpr int MaxExceptionCount = 3;

        MaskFunction g_origPre = nullptr;
        MaskFunction g_origMain = nullptr;
        MaskFunction g_origPost = nullptr;
        ClearFunction g_clearMask = nullptr;

        std::atomic<int> g_exceptionCount{0};
        std::atomic<bool> g_forceFallback{false};

        bool IsDisabled()
        {
            if (g_forceFallback.load(std::memory_order_relaxed))
            {
                return false;
            }
            return Config::Get().disable_underwater_mask;
        }

        void OnException(const char* stage)
        {
            int count = g_exceptionCount.fetch_add(1, std::memory_order_relaxed) + 1;
            std::cout << "[ERR] UnderwaterMask exception in " << stage
                << " (count: " << count << "/" << MaxExceptionCount << ")" << std::endl;
            if (count >= MaxExceptionCount)
            {
                g_forceFallback.store(true, std::memory_order_relaxed);
                std::cout << "[WARN] UnderwaterMask disabled due to repeated exceptions, falling back to original." <<
                    std::endl;
            }
        }

        void InvokeClearMask(void* thisPtr)
        {
            if (!thisPtr || !IsValid(g_clearMask))
            {
                return;
            }

            __try
            {
                g_clearMask(thisPtr);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                OnException("ClearMask");
            }
        }

        void InvokeOriginal(MaskFunction original, void* thisPtr, float deltaTime)
        {
            if (!original)
            {
                return;
            }
            __try
            {
                return original(thisPtr, deltaTime);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return;
            }
        }

        void InvokeOrClear(MaskFunction original, void* thisPtr, float deltaTime, const char* stage)
        {
            if (!IsDisabled())
            {
                return InvokeOriginal(original, thisPtr, deltaTime);
            }

            __try
            {
                InvokeClearMask(thisPtr);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                OnException(stage);
                return InvokeOriginal(original, thisPtr, deltaTime);
            }
        }

        void __fastcall HookPre(void* thisPtr, float deltaTime)
        {
            return InvokeOrClear(g_origPre, thisPtr, deltaTime, "Pre");
        }

        void __fastcall HookMain(void* thisPtr, float deltaTime)
        {
            return InvokeOrClear(g_origMain, thisPtr, deltaTime, "Main");
        }

        void __fastcall HookPost(void* thisPtr, float deltaTime)
        {
            return InvokeOrClear(g_origPost, thisPtr, deltaTime, "Post");
        }

        bool InstallOne(void* target, void* hook, MaskFunction* original, const char* name)
        {
            if (!target)
            {
                return true;
            }

            if (MH_CreateHook(target, hook, reinterpret_cast<void**>(original)) == MH_OK)
            {
                std::cout << "[SCAN] UnderwaterMask " << name << " Hook Ready." << std::endl;
                return true;
            }

            std::cout << "[ERR] UnderwaterMask " << name << " Hook Failed." << std::endl;
            return false;
        }
    }

    void Init()
    {
        if (!Config::Get().disable_underwater_mask)
        {
            return;
        }

        auto* addrPre = Game73::UnderwaterPre.Resolve();
        auto* addrMain = Game73::UnderwaterMain.Resolve();
        auto* addrPost = Game73::UnderwaterPost.Resolve();
        auto* clearTarget = Game73::UnderwaterClear.Resolve();
        if (!addrPre || !addrMain || !addrPost || !clearTarget)
        {
            std::cout << "[WARN] UnderwaterMask entries unsupported.\n";
            return;
        }

        g_clearMask = reinterpret_cast<ClearFunction>(clearTarget);
        std::cout << "[SCAN] UnderwaterMask clear function found at: 0x"
            << std::hex << Game73::UnderwaterClear.Selected().rva << std::dec << std::endl;

        bool ok = true;
        ok &= InstallOne(addrPre, reinterpret_cast<void*>(HookPre), &g_origPre, "Pre");
        ok &= InstallOne(addrMain, reinterpret_cast<void*>(HookMain), &g_origMain, "Main");
        ok &= InstallOne(addrPost, reinterpret_cast<void*>(HookPost), &g_origPost, "Post");

        if (!ok)
        {
            std::cout << "[ERR] UnderwaterMask hook initialization failed." << std::endl;
        }
    }
}
