#include "pch.h"

#include "poison.h"

// how the "never used up" part works
// ----------------------------------
// on every hit, the game calls one function that takes the weapon's InventoryEntryData,
// lowers its ExtraPoison count by one and returns the poison to put on the target.
// it is called from two places:
//   - melee hits:  RelocationID(37799, 38748) + 0x148 (se/vr) / 0x153 (ae)
//   - arrow hits:  RelocationID(41778, 42859) + 0x11A (se/vr) / 0x11F (ae)
// these ids, offsets and the register holding the attacker at each place come from
// Poisoner's Aid by NoahBoddie (https://github.com/NoahBoddie/poison-aid, Hooks.h, DecrementPoison_Hook).
//
// both calls are redirected here. when the attacker is the player and the weapon has poison,
// that poison is returned without calling the original function, so the charge is never spent.
// everyone else goes through the original function unchanged.

namespace infinitepoison::poison
{
    namespace
    {
        // the original function: takes the weapon entry, spends one charge, returns the poison.
        using spend_fn = RE::AlchemyItem* (*)(RE::InventoryEntryData*);

        // one entry per patched place: 0 = arrows, 1 = melee.
        std::array<spend_fn, 2> g_original{};
        std::atomic_bool        g_hooks_installed{ false };

        std::mutex  g_result_lock;
        std::string g_last_result;

        void set_result(std::string a_text)
        {
            std::scoped_lock lock{ g_result_lock };
            g_last_result = std::move(a_text);
        }

        // first poison with charges left in the weapon entry, or nullptr.
        RE::ExtraPoison* find_poison(RE::InventoryEntryData* a_item)
        {
            if (!a_item || !a_item->extraLists) {
                return nullptr;
            }
            for (auto* list : *a_item->extraLists) {
                if (!list) {
                    continue;
                }
                auto* poison = list->GetByType<RE::ExtraPoison>();
                if (poison && poison->poison && poison->count > 0) {
                    return poison;
                }
            }
            return nullptr;
        }

        // runs instead of the original call. the small code stub below puts the attacker in the
        // second argument, because the game only passes the weapon entry.
        template <std::size_t I>
        RE::AlchemyItem* spend_thunk(RE::InventoryEntryData* a_item, RE::Character* a_attacker)
        {
            if (a_attacker && a_attacker->IsPlayerRef()) {
                if (auto* poison = find_poison(a_item)) {
                    return poison->poison;  // apply it, but do not spend the charge
                }
            }
            return g_original[I](a_item);
        }

        // machine code for the stub (15 bytes), written into the skse trampoline:
        //   mov rdx, <attacker register>   48 89 xx
        //   mov rax, <spend_thunk address> 48 B8 <8 bytes>
        //   jmp rax                        FF E0
        // rdx is free to use here: the original function only reads rcx.
        // the thunk then returns straight to the game's code.
        enum class attacker_register : std::uint8_t
        {
            rbx = 0xDA,  // modrm byte of "mov rdx, rbx"
            rbp = 0xEA,  // "mov rdx, rbp"
            rsi = 0xF2,  // "mov rdx, rsi"
        };

        std::uintptr_t write_stub(std::uintptr_t a_thunk, attacker_register a_register)
        {
            constexpr std::size_t size = 15;
            auto* code = static_cast<std::uint8_t*>(SKSE::GetTrampoline().allocate(size));

            code[0] = 0x48;
            code[1] = 0x89;
            code[2] = static_cast<std::uint8_t>(a_register);
            code[3] = 0x48;
            code[4] = 0xB8;
            std::memcpy(code + 5, &a_thunk, sizeof(a_thunk));
            code[13] = 0xFF;
            code[14] = 0xE0;

            return reinterpret_cast<std::uintptr_t>(code);
        }

        template <std::size_t I>
        bool install_one(std::string_view a_name, REL::RelocationID a_id, REL::VariantOffset a_offset, attacker_register a_register)
        {
            REL::Relocation<std::uintptr_t> place{ a_id, a_offset };
            const auto address = place.address();

            // safety check: the place must hold a 5-byte call (opcode E8).
            // if a game update moved things, skip it instead of breaking the game's code.
            if (*reinterpret_cast<const std::uint8_t*>(address) != 0xE8) {
                SKSE::log::error("{}: no call instruction at {:X}, hook skipped. poison will run out as usual for this attack type on this game version.", a_name, address);
                return false;
            }

            const auto stub = write_stub(reinterpret_cast<std::uintptr_t>(&spend_thunk<I>), a_register);
            const auto target = SKSE::GetTrampoline().write_call<5>(address, stub);
            g_original[I] = reinterpret_cast<spend_fn>(target);

            SKSE::log::info("{}: hooked at {:X}, original target {:X}.", a_name, address, target);
            return true;
        }

        // display name of a weapon entry ("iron sword", or the custom name if it was renamed).
        std::string weapon_name(RE::InventoryEntryData* a_entry)
        {
            const char* name = a_entry->GetDisplayName();
            return name && name[0] != '\0' ? name : a_entry->object->GetName();
        }
    }

    void install_hooks()
    {
        // arrows: the attacker is in rbp on ae, in rsi on se/vr.
        const bool arrows = install_one<0>("arrow hits",
            REL::RelocationID(41778, 42859), REL::VariantOffset(0x11A, 0x11F, 0x11A),
            REL::Module::IsAE() ? attacker_register::rbp : attacker_register::rsi);

        // melee: the attacker is in rbx on every game version.
        const bool melee = install_one<1>("melee hits",
            REL::RelocationID(37799, 38748), REL::VariantOffset(0x148, 0x153, 0x148),
            attacker_register::rbx);

        g_hooks_installed = arrows && melee;

        if (g_hooks_installed) {
            if (g_original[0] == g_original[1]) {
                SKSE::log::info("both hook places call the same function: offsets look correct.");
            } else {
                SKSE::log::warn("the hook places call different functions. if poison still runs out, report the log.");
            }
        }
    }

    bool are_hooks_installed()
    {
        return g_hooks_installed.load();
    }

    void clean_equipped()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->GetParentCell()) {
            return;  // no game loaded
        }
        auto* changes = player->GetInventoryChanges();
        if (!changes || !changes->entryList) {
            return;
        }

        std::string cleaned;
        for (auto* entry : *changes->entryList) {
            if (!entry || !entry->object || !entry->object->IsWeapon() || !entry->extraLists) {
                continue;
            }
            for (auto* list : *entry->extraLists) {
                if (!list) {
                    continue;
                }
                const bool equipped = list->HasType(RE::ExtraDataType::kWorn) || list->HasType(RE::ExtraDataType::kWornLeft);
                if (!equipped || !list->HasType(RE::ExtraDataType::kPoison)) {
                    continue;
                }
                list->RemoveByType(RE::ExtraDataType::kPoison);
                if (!cleaned.empty()) {
                    cleaned += ", ";
                }
                cleaned += weapon_name(entry);
            }
        }

        std::string text;
        if (cleaned.empty()) {
            text = "no poison to remove.";
        } else {
            SKSE::log::info("poison removed from: {}.", cleaned);
            text = std::format("poison removed from {}.", cleaned);
        }
        RE::SendHUDMessage::ShowHUDMessage(text.c_str());
        set_result(std::move(text));
    }

    void request_clean()
    {
        SKSE::GetTaskInterface()->AddTask([] { clean_equipped(); });
    }

    std::string last_result()
    {
        std::scoped_lock lock{ g_result_lock };
        return g_last_result;
    }
}
