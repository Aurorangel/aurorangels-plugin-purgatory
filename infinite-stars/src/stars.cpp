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
//   5. a star is only touched after it has stayed in the same state for a short while (400 ms,
//      1.5 s with acquisitive soul gems). other mods move stars around for a moment while they
//      trap a soul, and we must not act in the middle of that.
//   6. rescue: if a star leaves the player's inventory and goes to nowhere (it is destroyed, e.g. by
//      a broken acquisitive soul gems install), it is given back with the soul it held.

#include "pch.h"

#include "stars.h"
#include "compat.h"
#include "settings.h"

#include <chrono>
#include <optional>
#include <thread>
#include <unordered_map>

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

            // when the current "empty" / "gone" state was first seen (for the settle time).
            std::optional<std::chrono::steady_clock::time_point> empty_since;
            std::optional<std::chrono::steady_clock::time_point> absent_since;

            void forget()
            {
                last_form = nullptr;
                last_level = RE::SOUL_LEVEL::kNone;
                empty_since.reset();
                absent_since.reset();
            }
        };

        constexpr std::size_t max_families = 4;

        std::vector<star_family>                    g_families;
        std::unordered_map<RE::FormID, std::size_t> g_member_family;  // form id -> index in g_families; read-only after data load
        std::array<std::atomic_bool, max_families>  g_destroyed{};     // a star of this family was destroyed (set by the event)

        std::atomic_bool g_game_ready{ false };
        std::atomic_bool g_task_pending{ false };
        std::atomic_bool g_self_change{ false };
        std::atomic_bool g_timer_pending{ false };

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

            const auto index = g_families.size();
            for (auto gem : family.members) {
                g_member_family[gem->GetFormID()] = index;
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

        // gives the player one star with the soul in it (used by the rescue). returns how, or nullptr.
        const char* give_star(RE::PlayerCharacter* a_player, star_family& a_family, RE::SOUL_LEVEL a_level)
        {
            if (a_level == RE::SOUL_LEVEL::kNone) {
                a_player->AddObjectToContainer(a_family.base, nullptr, 1, nullptr);
                a_family.last_form = a_family.base;
                return "star given back (it was empty)";
            }
            if (auto baked = find_baked_form(a_family, a_level)) {
                a_player->AddObjectToContainer(baked, nullptr, 1, nullptr);
                a_family.last_form = baked;
                return "star given back (form with the soul built in)";
            }
            if (auto x_list = new_extra_data_list()) {
                x_list->Add(new RE::ExtraSoul(a_level));
                a_player->AddObjectToContainer(a_family.base, x_list, 1, nullptr);
                a_family.last_form = a_family.base;
                return "star given back with its soul";
            }
            return nullptr;
        }

        void notify_player(const star_family& a_family, std::string_view a_text)
        {
            if (settings::notify()) {
                const auto text = std::format("{} {}", a_family.base->GetName(), a_text);
                RE::SendHUDMessage::ShowHUDMessage(text.c_str());  // top-left notification
            }
        }

        // after we touch the inventory: the player must still have the star. if not, put it back.
        void verify_star(RE::PlayerCharacter* a_player, star_family& a_family, RE::SOUL_LEVEL a_level)
        {
            const auto check = scan(a_player, a_family);
            if (check.filled_form || check.empty_form) {
                return;
            }
            SKSE::log::error("'{}' is missing after we changed the inventory. giving it back.", a_family.base->GetName());
            self_change_guard guard;
            give_star(a_player, a_family, a_level);
        }

        void refill(RE::PlayerCharacter* a_player, star_family& a_family, RE::TESSoulGem* a_empty_form)
        {
            const auto  level = a_family.last_level;
            const char* how = nullptr;

            {
                self_change_guard guard;

                if (auto baked = find_baked_form(a_family, level)) {
                    // yastm style: swap the empty star for the form that has this soul built in.
                    // the new form is added first and the empty one removed after, so the player
                    // never ends up without the star.
                    a_player->AddObjectToContainer(baked, nullptr, 1, nullptr);
                    a_player->RemoveItem(a_empty_form, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                    a_family.last_form = baked;
                    how = "swapped to the form with the soul built in";
                } else if (set_soul_in_place(a_player, a_empty_form, level)) {
                    a_family.last_form = a_empty_form;
                    how = "soul set in place";
                } else if (auto x_list = new_extra_data_list()) {
                    // last resort: the star has no extra data to edit. take it out and put it back with the soul.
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
            verify_star(a_player, a_family, level);
            notify_player(a_family, "keeps its soul.");
        }

        void rescue(RE::PlayerCharacter* a_player, star_family& a_family)
        {
            const auto level = a_family.last_level;
            const char* how = nullptr;
            {
                self_change_guard guard;
                how = give_star(a_player, a_family, level);
            }
            if (!how) {
                SKSE::log::error("could not give back '{}'.", a_family.base->GetName());
                return;
            }
            SKSE::log::warn("'{}' was destroyed (it left the inventory to nowhere). {}, soul level {}.",
                a_family.base->GetName(), how, to_int(level));
            notify_player(a_family, "was destroyed by another mod and was given back.");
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

            using clock = std::chrono::steady_clock;
            const auto now = clock::now();
            const auto settle = std::chrono::milliseconds(compat::settle_ms());

            const bool can_touch = !item_menu_open();
            const bool verbose = settings::verbose_log();

            // true when the family has to wait; also remembers the shortest wait to check again.
            std::optional<std::chrono::milliseconds> next_check;
            auto settled = [&](std::optional<clock::time_point>& a_since) {
                if (!a_since) {
                    a_since = now;
                }
                const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - *a_since);
                if (elapsed >= settle) {
                    return true;
                }
                const auto left = settle - elapsed;
                if (!next_check || left < *next_check) {
                    next_check = left;
                }
                return false;
            };

            for (std::size_t i = 0; i < g_families.size(); ++i) {
                auto& family = g_families[i];

                if (!family.enabled()) {
                    // turned off: drop what we knew. when it is turned on again, the soul it holds
                    // at that moment is the one that will be kept.
                    family.forget();
                    g_destroyed[i] = false;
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
                    family.empty_since.reset();
                    family.absent_since.reset();
                    g_destroyed[i] = false;
                    continue;
                }

                if (result.empty_form) {
                    // the star is in the inventory and empty. if it held a soul before, that soul was spent.
                    family.absent_since.reset();
                    g_destroyed[i] = false;

                    if (family.last_level == RE::SOUL_LEVEL::kNone || !can_touch) {
                        // never filled yet (the player has to trap a soul once), or a menu is open: wait.
                        family.empty_since.reset();
                        continue;
                    }
                    if (settled(family.empty_since)) {
                        family.empty_since.reset();
                        refill(player, family, result.empty_form);
                    }
                    continue;
                }

                // the star is not in the inventory.
                family.empty_since.reset();

                if (g_destroyed[i] && settings::rescue()) {
                    // it did not go to a container or to the ground: it was destroyed. wait a moment
                    // (in case another mod is about to return it), then give it back.
                    if (can_touch && settled(family.absent_since)) {
                        family.absent_since.reset();
                        g_destroyed[i] = false;
                        rescue(player, family);
                    }
                    continue;
                }

                // sold, dropped, stored... never create one.
                if (verbose && family.last_level != RE::SOUL_LEVEL::kNone) {
                    SKSE::log::info("'{}' left the inventory, forgetting its soul.", family.base->GetName());
                }
                family.forget();
                g_destroyed[i] = false;
            }

            if (next_check) {
                request_check_in(static_cast<int>(next_check->count()) + 30);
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
                if (!a_event || g_self_change) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const bool from_player = a_event->oldContainer == player_id;
                if (!from_player && a_event->newContainer != player_id) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto it = g_member_family.find(a_event->baseObj);
                if (it == g_member_family.end()) {
                    return RE::BSEventNotifyControl::kContinue;
                }

                // left the player, and did not go to any container or to the ground: destroyed.
                if (from_player && a_event->newContainer == 0 && !a_event->reference) {
                    g_destroyed[it->second] = true;
                }
                request_check();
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
        g_member_family.clear();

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
        for (std::size_t i = 0; i < g_families.size(); ++i) {
            g_families[i].forget();
            g_destroyed[i] = false;
        }
    }

    void on_game_loaded()
    {
        for (std::size_t i = 0; i < g_families.size(); ++i) {
            g_families[i].forget();
            g_destroyed[i] = false;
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

    void request_check_in(int a_ms)
    {
        if (!g_game_ready || g_families.empty()) {
            return;
        }
        if (g_timer_pending.exchange(true)) {
            return;  // a timer is already running
        }
        std::thread([a_ms] {
            std::this_thread::sleep_for(std::chrono::milliseconds(a_ms));
            g_timer_pending = false;
            request_check();
        }).detach();
    }
}
