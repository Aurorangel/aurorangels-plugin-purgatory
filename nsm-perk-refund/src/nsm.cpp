#include "pch.h"

#include "nsm.h"

#include <REX/W32/KERNEL32.h>   // GetModuleHandleA / GetProcAddress without <Windows.h>

namespace nsmperkrefund::nsm
{
    namespace
    {
        // RemoveCustomPerkForActor (v3) and ModActorPerkPoints / ModActorResource (v4).
        constexpr std::uint32_t min_api_version = 4;

        SkillMenuAPI::Interface* g_api = nullptr;
    }

    bool connect()
    {
        // the nsm dll is "SkillMenu.dll" (nsm 1.4.1). "NewSkillMenu.dll" is kept as a fallback
        // in case a future version renames it.
        auto dll = REX::W32::GetModuleHandleA("SkillMenu.dll");
        if (!dll) {
            dll = REX::W32::GetModuleHandleA("NewSkillMenu.dll");
        }
        if (!dll) {
            SKSE::log::error("new skill menu dll not found. is nsm installed?");
            return false;
        }

        using get_api_t = void* (*)();
        const auto get_api = reinterpret_cast<get_api_t>(REX::W32::GetProcAddress(dll, "GetSkillMenuAPI"));
        if (!get_api) {
            SKSE::log::error("GetSkillMenuAPI export not found in the nsm dll");
            return false;
        }

        const auto api = static_cast<SkillMenuAPI::Interface*>(get_api());
        if (!api) {
            SKSE::log::error("GetSkillMenuAPI returned null");
            return false;
        }
        if (api->interfaceVersion < min_api_version) {
            SKSE::log::error("nsm api version {} is too old (needs {} or newer)", api->interfaceVersion, min_api_version);
            return false;
        }

        g_api = api;
        SKSE::log::info("connected to nsm api (version {})", api->interfaceVersion);
        return true;
    }

    SkillMenuAPI::Interface* api()
    {
        return g_api;
    }
}
