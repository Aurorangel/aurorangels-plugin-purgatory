#include "pch.h"

#include "barter_ui.h"
#include "gold.h"
#include "settings.h"

namespace infinitemerchantgold::gold
{
    namespace
    {
        constexpr RE::FormID gold_id = 0x0000000F;    // Gold001
        constexpr RE::FormID player_id = 0x00000014;  // the player

        std::mutex    g_lock;
        last_merchant g_last;

        // a leveled list made by the investor perk: its chance-none global is one of the
        // "PerkInvestor..." globals. nested lists are checked too (a few levels deep).
        bool has_investment(RE::TESLeveledList* a_list, int a_depth)
        {
            if (!a_list || a_depth > 3) {
                return false;
            }
            if (auto* global = a_list->chanceGlobal) {
                const char* edid = global->GetFormEditorID();
                if (edid && _strnicmp(edid, "PerkInvestor", 12) == 0 && global->value < 100.0f) {
                    return true;
                }
            }
            for (auto* form : a_list->GetContainedForms()) {
                if (auto* nested = form ? form->As<RE::TESLevItem>() : nullptr) {
                    if (has_investment(nested, a_depth + 1)) {
                        return true;
                    }
                }
            }
            return false;
        }

        bool container_has_investment(const RE::TESContainer* a_container)
        {
            if (!a_container) {
                return false;
            }
            bool found = false;
            a_container->ForEachContainerObject([&](RE::ContainerObject& a_entry) {
                if (auto* list = a_entry.obj ? a_entry.obj->As<RE::TESLevItem>() : nullptr) {
                    if (has_investment(list, 0)) {
                        found = true;
                        return RE::BSContainer::ForEachResult::kStop;
                    }
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            return found;
        }

        // the chest where the merchant keeps the gold and items it sells.
        RE::TESObjectREFR* merchant_chest(RE::Actor* a_actor)
        {
            auto* faction = a_actor ? a_actor->GetVendorFaction() : nullptr;
            return faction ? faction->vendorData.merchantContainer : nullptr;
        }

        bool is_invested(RE::Actor* a_actor, RE::TESObjectREFR* a_chest)
        {
            return (a_chest && container_has_investment(a_chest->GetContainer())) ||
                   container_has_investment(a_actor->GetContainer());
        }

        std::int32_t gold_in(RE::TESObjectREFR* a_ref)
        {
            std::int32_t total = 0;
            if (a_ref) {
                const auto counts = a_ref->GetInventoryCounts([](RE::TESBoundObject& a_obj) {
                    return a_obj.GetFormID() == gold_id;
                });
                for (const auto& [obj, count] : counts) {
                    total += count;
                }
            }
            return total;
        }

        // brings the merchant's gold to the target: adds what is missing, takes out what is
        // over. runs on the game's main thread.
        void balance(RE::Actor* a_actor)
        {
            if (!a_actor || a_actor == RE::PlayerCharacter::GetSingleton() || !settings::enabled()) {
                return;
            }
            auto* chest = merchant_chest(a_actor);
            if (!chest) {
                return;  // not a merchant
            }

            const bool invested = is_invested(a_actor, chest);
            last_merchant info{ a_actor->GetName(), invested, 0, 0 };

            if (invested || settings::all_merchants()) {
                // while trading, the barter menu keeps its own count of the merchant's gold:
                // that is the number the game pays from, so it is the one to trust.
                auto ui = RE::UI::GetSingleton();
                auto barter = ui ? ui->GetMenu<RE::BarterMenu>() : RE::GPtr<RE::BarterMenu>{};
                const bool in_barter = barter && ui->IsMenuOpen(RE::BarterMenu::MENU_NAME);

                info.gold_before = in_barter ? barter->GetRuntimeData().merchantGold : gold_in(chest);
                const auto change = settings::gold() - info.gold_before;  // + add, - remove

                auto* gold = RE::TESForm::LookupByID<RE::TESBoundObject>(gold_id);
                std::int32_t done = 0;
                if (gold && change > 0) {
                    chest->AddObjectToContainer(gold, nullptr, change, nullptr);
                    done = change;
                } else if (gold && change < 0) {
                    // you bought something and the merchant went over the target. above ~30000
                    // the game stops paying you, so the extra gold is taken out of the chest.
                    const auto removable = (std::min)(-change, gold_in(chest));
                    if (removable > 0) {
                        chest->RemoveItem(gold, removable, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                        done = -removable;
                    }
                }

                if (in_barter) {
                    barter_ui::apply(settings::show_infinite());
                }

                if (done != 0) {
                    info.gold_added = done;
                    if (in_barter) {
                        barter->GetRuntimeData().merchantGold += done;
                        RE::SendUIMessage::SendInventoryUpdateMessage(a_actor, nullptr);
                    }
                    SKSE::log::info("{}: {} -> {} gold ({}).", info.name, info.gold_before,
                        info.gold_before + done, invested ? "invested"sv : "every merchant is on"sv);
                }
            }

            if (!invested && !settings::all_merchants()) {
                auto* ui = RE::UI::GetSingleton();
                if (ui && ui->IsMenuOpen(RE::BarterMenu::MENU_NAME)) {
                    barter_ui::apply(false);  // normal merchant: keep the real number
                }
            }

            std::scoped_lock guard(g_lock);
            g_last = std::move(info);
        }

        void request_balance(RE::ActorHandle a_handle)
        {
            if (!settings::enabled()) {
                return;
            }
            SKSE::GetTaskInterface()->AddTask([a_handle] {
                if (auto actor = a_handle.get()) {
                    balance(actor.get());
                }
            });
        }

        RE::ActorHandle barter_target()
        {
            auto ref = RE::TESObjectREFR::LookupByHandle(RE::BarterMenu::GetTargetRefHandle());
            auto* actor = ref ? ref->As<RE::Actor>() : nullptr;
            return actor ? actor->GetHandle() : RE::ActorHandle{};
        }

        class event_sink final :
            public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
            public RE::BSTEventSink<RE::TESContainerChangedEvent>
        {
        public:
            static event_sink* get()
            {
                static event_sink singleton;
                return std::addressof(singleton);
            }

            // talking to a merchant: top up before the barter menu opens, so it shows the
            // full amount. opening the barter menu: top up again, in case it was opened
            // without dialogue (some mods do that).
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event || !a_event->opening) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const std::string_view name{ a_event->menuName.c_str() };
                if (name == RE::DialogueMenu::MENU_NAME) {
                    if (auto* topics = RE::MenuTopicManager::GetSingleton()) {
                        auto ref = topics->speaker.get();
                        if (auto* actor = ref ? ref->As<RE::Actor>() : nullptr) {
                            request_balance(actor->GetHandle());
                        }
                    }
                } else if (name == RE::BarterMenu::MENU_NAME) {
                    request_balance(barter_target());
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            // gold changed hands during barter:
            //  - you sold something: the merchant paid you, so top up again.
            //  - you bought something: the merchant got your gold, so trim it back to the target
            //    (keeps it under the ~30000 bug).
            RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_event,
                RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
            {
                if (a_event && a_event->baseObj == gold_id &&
                    (a_event->newContainer == player_id || a_event->oldContainer == player_id)) {
                    auto* ui = RE::UI::GetSingleton();
                    if (ui && ui->IsMenuOpen(RE::BarterMenu::MENU_NAME)) {
                        request_balance(barter_target());
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            event_sink() = default;
        };
    }

    void register_events()
    {
        auto* sink = event_sink::get();
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(sink);
        }
        if (auto* scripts = RE::ScriptEventSourceHolder::GetSingleton()) {
            scripts->AddEventSink<RE::TESContainerChangedEvent>(sink);
        }
        SKSE::log::info("listening to dialogue, barter and inventory events.");
    }

    last_merchant last()
    {
        std::scoped_lock guard(g_lock);
        return g_last;
    }
}
