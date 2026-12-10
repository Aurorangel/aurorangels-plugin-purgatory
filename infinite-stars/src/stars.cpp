// how it works (no hooks, no .esp, no papyrus):
//   1. at data load we find azura's star (Skyrim.esm 0x063B27) and the black star
//      (Skyrim.esm 0x063B29), plus every soul gem whose "linked to" (NAM0) points at them.
//      that second part picks up the per-soul-size star forms yastm creates.
//   2. we remember which soul each star holds. we look again when an item menu opens or closes
//      and whenever a star enters or leaves the player's inventory.
//   3. if a star is still in the inventory but is now empty, the soul was spent (recharge or
//      enchant), so we put the same soul back.
//   4. refills only happen when no item menu is open (inventory, enchanting, container, barter,
//      gift, favorites), so we never touch an item list the game ui is showing.

#include "pch.h"

#include "stars.h"
#include "settings.h"

#include <RE/S/SendHUDMessage.h>  // notifications (replaces DebugNotification in commonlib v20)

namespace infinitestars::stars
{
    namespace
    {
        constexpr RE::FormID       player_id = 0x14;
        constexpr RE::FormID       azuras_star_id = 0x063B27;
        constexpr RE::FormID       black_star_id = 0x063B29;
        constexpr std::string_view master_file = "Skyrim.esm"sv;

        using enabled_fn = bool (*)();

        // one star and every form that belongs to it.
        struct star_family
        {
            RE::TESSoulGem*                     base{ nullptr };  // the empty star from Skyrim.esm
            enabled_fn                          enabled{ nullptr };  // its on/off setting
            std::unordered_set<RE::TESSoulGem*> members;  // base + forms linked to it (e.g. yastm)
            RE::TESSoulGem*                     last_form{ nullptr };  // form that held the soul last time we looked
            RE::SOUL_LEVEL                      last_level{ RE::SOUL_LEVEL::kNone };

            void forget()
            {
                last_form = nullptr;
                last_level = RE::SOUL_LEVEL::kNone;
            }
        };

        std::vector<star_family>       g_families;
        std::unordered_set<RE::FormID> g_member_ids;  // read-only after data load; safe from any thread

        std::atomic_bool g_game_ready{ false };
        std::atomic_bool g_task_pending{ false };
        std::atomic_bool g_self_change{ false };

        // while we add/remove items ourselves, our own inventory events are ignored.
        struct self_change_guard
        {
            self_change_guard() { g_self_change = true; }
            ~self_change_guard() { g_self_change = false; }
        };

        int to_int(RE::SOUL_LEVEL a_level) { return static_cast<int>(a_level); }

        void add_family(RE::FormID a_id, enabled_fn a_enabled)
        {
            auto data_handler = RE::TESDataHandler::GetSingleton();
            auto base = data_handler->LookupForm<RE::TESSoulGem>(a_id, master_file);
            if (!base) {
                SKSE::log::error("could not find soul gem {:06X} in {}.", a_id, master_file);
                return;
            }

            star_family family;
            family.base = base;
            family.enabled = a_enabled;
            family.members.insert(base);

            for (auto gem : data_handler->GetFormArray<RE::TESSoulGem>()) {
                if (gem && gem->linkedSoulGem == base) {
                    family.members.insert(gem);
                }
            }

            for (auto gem : family.members) {
                g_member_ids.insert(gem->GetFormID());
                SKSE::log::info("  [{}] form {:08X} '{}', built-in soul {}.", base->GetName(), gem->GetFormID(),
                    gem->GetName(), to_int(gem->GetContainedSoul()));
            }

            g_families.push_back(std::move(family));
        }

        // ------------------------------------------------------------------
        // inventory helpers
        // ------------------------------------------------------------------
        constexpr std::array item_menus{
            RE::InventoryMenu::MENU_NAME,
            RE::CraftingMenu::MENU_NAME,
            RE::ContainerMenu::MENU_NAME,
            RE::BarterMenu::MENU_NAME,
            RE::GiftMenu::MENU_NAME,
            RE::FavoritesMenu::MENU_NAME,
        };

        bool is_item_menu(std::string_view a_name)
        {
            return std::ranges::find(item_menus, a_name) != item_menus.end();
        }

        bool item_menu_open()
        {
            auto ui = RE::UI::GetSingleton();
            if (!ui) {
                return true;  // be safe
            }
            return std::ranges::any_of(item_menus, [&](auto a_name) { return ui->IsMenuOpen(a_name); });
        }

        struct scan_result
        {
            RE::TESSoulGem* filled_form{ nullptr };
            RE::SOUL_LEVEL  filled_level{ RE::SOUL_LEVEL::kNone };
            RE::TESSoulGem* empty_form{ nullptr };
        };

        scan_result scan(RE::PlayerCharacter* a_player, const star_family& a_family)
        {
            scan_result result;

            auto inventory = a_player->GetInventory([&](RE::TESBoundObject& a_obj) {
                auto gem = a_obj.As<RE::TESSoulGem>();
                return gem && a_family.members.contains(gem);
            });

            for (auto& [obj, data] : inventory) {
                auto& [count, entry] = data;
                if (count <= 0 || !entry) {
                    continue;
                }
                auto gem = obj->As<RE::TESSoulGem>();
                if (!gem) {
                    continue;
                }

                const auto level = entry->GetSoulLevel();
                if (level != RE::SOUL_LEVEL::kNone) {
                    if (!result.filled_form || level > result.filled_level) {
                        result.filled_form = gem;
                        result.filled_level = level;
                    }
                } else if (!result.empty_form) {
                    result.empty_form = gem;
                }
            }

            return result;
        }

        // a form that already has this soul built in (yastm style), preferring the one we saw last.
        RE::TESSoulGem* find_baked_form(const star_family& a_family, RE::SOUL_LEVEL a_level)
        {
            if (a_family.last_form && a_family.last_form->GetContainedSoul() == a_level) {
                return a_family.last_form;
            }
            for (auto gem : a_family.members) {
                if (gem->GetContainedSoul() == a_level) {
                    return gem;
                }
            }
            return nullptr;
        }

        // creates an empty ExtraDataList the way the game does.
        //
        // `new RE::ExtraDataList()` is not safe here: commonlib is built for se, ae and vr at once,
        // and in that mode the header hides the members, so the compiler thinks the class is tiny.
        // real sizes are 0x18 (se/vr) and 0x20 (ae 1.6.629+). we allocate 0x20 on the game heap
        // (so the game can free it later) and call the game's own constructor
        // (address library id se 11437 / ae 11583).
        RE::ExtraDataList* new_extra_data_list()
        {
            constexpr std::size_t size = 0x20;
            auto memory = RE::malloc(size);
            if (!memory) {
                return nullptr;
            }
            std::memset(memory, 0, size);

            auto x_list = static_cast<RE::ExtraDataList*>(memory);
            using ctor_t = void(RE::ExtraDataList*);
            REL::Relocation<ctor_t> ctor{ RELOCATION_ID(11437, 11583) };
            ctor(x_list);
            return x_list;
        }

        // vanilla style: the star keeps its base form and the soul lives in ExtraSoul.
        // edits the existing inventory entry in place, so quest aliases etc. stay intact.
        bool set_soul_in_place(RE::PlayerCharacter* a_player, RE::TESSoulGem* a_gem, RE::SOUL_LEVEL a_level)
        {
            auto changes = a_player->GetInventoryChanges();
            if (!changes || !changes->entryList) {
                return false;
            }

            for (auto entry : *changes->entryList) {
                if (!entry || entry->object != a_gem) {
                    continue;
                }

                if (entry->extraLists) {
                    for (auto x_list : *entry->extraLists) {
                        if (!x_list) {
                            continue;
                        }
                        if (auto x_soul = x_list->GetByType<RE::ExtraSoul>()) {
                            x_soul->soul = a_level;
                            return true;
                        }
                    }
                    for (auto x_list : *entry->extraLists) {
                        if (x_list) {
                            x_list->Add(new RE::ExtraSoul(a_level));
                            return true;
                        }
                    }
                }

                auto x_list = new_extra_data_list();
                if (!x_list) {
                    return false;
                }
                x_list->Add(new RE::ExtraSoul(a_level));
                entry->AddExtraList(x_list);
                return true;
            }

            return false;
        }

        void refill(RE::PlayerCharacter* a_player, star_family& a_family, RE::TESSoulGem* a_empty_form)
        {
            const auto  level = a_family.last_level;
            const char* how = nullptr;

            {
                self_change_guard guard;

                if (auto baked = find_baked_form(a_family, level)) {
                    // yastm style: swap the empty star for the form that has this soul built in.
                    a_player->RemoveItem(a_empty_form, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                    a_player->AddObjectToContainer(baked, nullptr, 1, nullptr);
                    a_family.last_form = baked;
                    how = "swapped to the form with the soul built in";
                } else if (set_soul_in_place(a_player, a_empty_form, level)) {
                    a_family.last_form = a_empty_form;
                    how = "soul set in place";
                } else if (auto x_list = new_extra_data_list()) {
                    x_list->Add(new RE::ExtraSoul(level));
                    a_player->RemoveItem(a_empty_form, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                    a_player->AddObjectToContainer(a_empty_form, x_list, 1, nullptr);
                    a_family.last_form = a_empty_form;
                    how = "re-added with the soul";
                } else {
                    SKSE::log::error("could not create an extra data list, '{}' was not refilled.", a_family.base->GetName());
                    return;
                }
            }

            SKSE::log::info("refilled '{}' with soul level {} ({}).", a_family.base->GetName(), to_int(level), how);

            if (settings::notify()) {
                const auto text = std::format("{} keeps its soul.", a_family.base->GetName());
                RE::SendHUDMessage::ShowHUDMessage(text.c_str());  // top-left notification
            }
        }

        // ------------------------------------------------------------------
        // core logic (always runs on the main thread, through the skse task queue)
        // ------------------------------------------------------------------
        void reconcile()
        {
            if (!g_game_ready) {
                return;
            }
            auto player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }

            const bool can_refill = !item_menu_open();
            const bool verbose = settings::verbose_log();

            for (auto& family : g_families) {
                if (!family.enabled()) {
                    // turned off: drop what we knew. when it is turned on again, the soul it holds
                    // at that moment is the one that will be kept.
                    family.forget();
                    continue;
                }

                const auto result = scan(player, family);

                if (result.filled_form) {
                    if (verbose && (result.filled_form != family.last_form || result.filled_level != family.last_level)) {
                        SKSE::log::info("'{}' now holds soul level {} (form {:08X}).", family.base->GetName(),
                            to_int(result.filled_level), result.filled_form->GetFormID());
                    }
                    family.last_form = result.filled_form;
                    family.last_level = result.filled_level;
                    continue;
                }

                if (!result.empty_form) {
                    // the star is no longer in the inventory (sold, dropped, stored...). never create one.
                    if (verbose && family.last_level != RE::SOUL_LEVEL::kNone) {
                        SKSE::log::info("'{}' left the inventory, forgetting its soul.", family.base->GetName());
                    }
                    family.forget();
                    continue;
                }

                // the star is in the inventory and empty. if it held a soul before, that soul was spent.
                if (family.last_level == RE::SOUL_LEVEL::kNone) {
                    continue;  // never filled yet: the player has to trap a soul once
                }
                if (!can_refill) {
                    continue;  // wait until the item menu closes
                }

                refill(player, family, result.empty_form);
            }
        }

        // ------------------------------------------------------------------
        // events
        // ------------------------------------------------------------------
        class event_sink final :
            public RE::BSTEventSink<RE::TESContainerChangedEvent>,
            public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            static event_sink* get()
            {
                static event_sink singleton;
                return std::addressof(singleton);
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_event,
                RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
            {
                if (a_event && !g_self_change &&
                    (a_event->oldContainer == player_id || a_event->newContainer == player_id) &&
                    g_member_ids.contains(a_event->baseObj)) {
                    request_check();
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                // opening: remember the soul before the player can spend it.
                // closing: refill if it was spent.
                if (a_event && is_item_menu(std::string_view{ a_event->menuName.c_str() })) {
                    request_check();
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            event_sink() = default;
        };
    }

    void find_stars()
    {
        g_families.clear();
        g_member_ids.clear();

        // both stars are always found, so they can be turned on and off in the menu during play.
        add_family(azuras_star_id, settings::azuras_star);
        add_family(black_star_id, settings::black_star);

        SKSE::log::info("found {} star(s).", g_families.size());
    }

    void register_events()
    {
        if (g_families.empty()) {
            return;
        }
        auto sink = event_sink::get();
        if (auto scripts = RE::ScriptEventSourceHolder::GetSingleton()) {
            scripts->AddEventSink<RE::TESContainerChangedEvent>(sink);
        }
        if (auto ui = RE::UI::GetSingleton()) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(sink);
        }
        SKSE::log::info("listening to inventory and menu events.");
    }

    void on_pre_load_game()
    {
        g_game_ready = false;
        for (auto& family : g_families) {
            family.forget();
        }
    }

    void on_game_loaded()
    {
        for (auto& family : g_families) {
            family.forget();
        }
        g_game_ready = true;
        request_check();  // only remembers the souls: an empty star on load is left alone
    }

    void request_check()
    {
        if (!g_game_ready || g_families.empty()) {
            return;
        }
        if (g_task_pending.exchange(true)) {
            return;  // already queued for this frame
        }
        SKSE::GetTaskInterface()->AddTask([] {
            g_task_pending = false;
            reconcile();
        });
    }
}
