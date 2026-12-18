// copyright (c) 2026 aurorangel
// gpl-3.0-or-later. see LICENSE in the repo root.
//
#include "pch.h"

#include "nsm.h"

#include <REX/W32/KERNEL32.h>

namespace am::nsm
{
    namespace
    {
        // SetCustomSkillLevelForActor exists since api v5.
        constexpr std::uint32_t min_api_version = 5;
        SkillMenuAPI::Interface* g_api = nullptr;
    }

    bool connect()
    {
        auto dll = REX::W32::GetModuleHandleA("SkillMenu.dll");
        if (!dll) {
            SKSE::log::error("nsm dll not found. is new skill menu installed?");
            return false;
        }
        using get_api_t = void* (*)();
        const auto get_api = reinterpret_cast<get_api_t>(REX::W32::GetProcAddress(dll, "GetSkillMenuAPI"));
        const auto api = get_api ? static_cast<SkillMenuAPI::Interface*>(get_api()) : nullptr;
        if (!api || api->interfaceVersion < min_api_version) {
            SKSE::log::error("nsm api missing or older than v{}", min_api_version);
            return false;
        }
        g_api = api;
        SKSE::log::info("connected to nsm api v{}", api->interfaceVersion);
        return true;
    }

    SkillMenuAPI::Interface* api() { return g_api; }
}
