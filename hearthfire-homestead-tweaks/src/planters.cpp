#include "pch.h"

#include "planters.h"
#include "hatchery.h"
#include "refresh.h"
#include "scripts.h"
#include "settings.h"

namespace hht::planters
{
    namespace
    {
        constexpr RE::FormID player_id = 0x00000014;

        // scripts on the soil you see. their linked reference is the planter container.
        constexpr std::array soil_scripts{ "BYOHPlanterSoilScript"sv, "ccVSVSSE004_PlanterSoilScript"sv };

        // a container script and the names of its message properties.
        struct script_info
        {
            std::string_view              name;
            bool                          is_planter;  // growDays / resetDays / GrowPlantedItem()
            std::vector<std::string_view> messages;
        };

        const std::vector<script_info>& container_scripts()
        {
            static const std::vector<script_info> list{
                // hearthfire planters
                { "BYOHPlanterContainerScript"sv, true,
                    { "PlanterNotPlantableMESSAGE"sv, "PlanterOnlyOneItemMESSAGE"sv,
                        "PlanterPreviousItemRemovedMESSAGE"sv, "PlanterItemPlantedMESSAGE"sv } },
                // creation club farming (ccvsvsse004) planters
                { "ccVSVSSE004_PlanterContainerScript"sv, true,
                    { "msgItemPlanted"sv, "msgOnlyOne"sv, "msgPrevItemRemoved"sv } },
                // fish hatchery container (only its messages)
                { "BYOHFishHatcheryContainerScript"sv, false,
                    { "BYOHFishHatcheryOnlyOneItemMESSAGE"sv, "BYOHFishHatcherySuccessMESSAGE"sv } },
            };
            return list;
        }

        std::mutex g_lock;
        // planter / hatchery containers seen so far (to know where the player puts items).
        std::unordered_set<RE::FormID> g_containers;
        // messages found, and whether each one was a message box in the game data.
        std::unordered_map<RE::BGSMessage*, bool> g_messages;

        void set_message_style(RE::BGSMessage* a_message, bool a_was_box)
        {
            using flag = RE::BGSMessage::MessageFlag;
            if (settings::notifications() || !a_was_box) {
                a_message->flags.reset(flag::kMessageBox);
            } else {
                a_message->flags.set(flag::kMessageBox);
            }
        }

        void remember_message(RE::BGSMessage* a_message)
        {
            if (!a_message) {
                return;
            }
            bool was_box = false;
            {
                std::scoped_lock guard(g_lock);
                auto [it, added] = g_messages.try_emplace(
                    a_message, a_message->flags.any(RE::BGSMessage::MessageFlag::kMessageBox));
                was_box = it->second;
            }
            set_message_style(a_message, was_box);
        }

        // the soil script on this reference, if it is a planter soil.
        bool is_soil(RE::TESObjectREFR* a_ref)
        {
            for (const auto name : soil_scripts) {
                if (scripts::find(a_ref, name)) {
                    return true;
                }
            }
            return false;
        }

        void close_gift_menu()
        {
            SKSE::GetTaskInterface()->AddTask([] {
                auto* ui = RE::UI::GetSingleton();
                if (ui && ui->IsMenuOpen(RE::GiftMenu::MENU_NAME)) {
                    if (auto* queue = RE::UIMessageQueue::GetSingleton()) {
                        queue->AddMessage(RE::GiftMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
                    }
                }
            });
        }

        class event_sink final :
            public RE::BSTEventSink<RE::TESCellAttachDetachEvent>,
            public RE::BSTEventSink<RE::TESContainerChangedEvent>
        {
        public:
            static event_sink* get()
            {
                static event_sink singleton;
                return std::addressof(singleton);
            }

            // a reference was loaded: this runs before its own script gets OnCellAttach,
            // so the planter already has the new grow time when the soil asks it to check.
            RE::BSEventNotifyControl ProcessEvent(const RE::TESCellAttachDetachEvent* a_event,
                RE::BSTEventSource<RE::TESCellAttachDetachEvent>*) override
            {
                if (a_event && a_event->reference) {
                    if (a_event->attached) {
                        apply(a_event->reference.get());
                    } else {
                        refresh::untrack(a_event->reference->GetFormID());
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            // the player put something in a planter (or the hatchery): close the screen.
            RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_event,
                RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
            {
                if (!a_event || a_event->oldContainer != player_id || !settings::close_inventory()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                bool known = false;
                {
                    std::scoped_lock guard(g_lock);
                    known = g_containers.contains(a_event->newContainer);
                }
                if (known) {
                    close_gift_menu();
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            event_sink() = default;
        };
    }

    void apply_container(RE::TESObjectREFR* a_container, RE::TESObjectREFR* a_anchor)
    {
        if (!a_container) {
            return;
        }
        for (const auto& info : container_scripts()) {
            auto object = scripts::find(a_container, info.name);
            if (!object) {
                continue;
            }
            {
                std::scoped_lock guard(g_lock);
                g_containers.insert(a_container->GetFormID());
            }
            if (info.is_planter) {
                // the scripts count in days; the settings are whole hours.
                scripts::set_float(object, "growDays"sv, settings::hours_to_days(settings::grow_hours()));
                scripts::set_float(object, "resetDays"sv, settings::hours_to_days(settings::regrow_hours()));
                if (a_anchor) {
                    refresh::track(a_anchor, a_container, info.name, "GrowPlantedItem"sv);
                }
            }
            for (const auto property : info.messages) {
                remember_message(scripts::get_form<RE::BGSMessage>(object, property));
            }
        }
    }

    void apply(RE::TESObjectREFR* a_ref)
    {
        auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
        if (!base) {
            return;
        }

        if (base->Is(RE::FormType::Activator)) {
            // the soil of a planter: its container is the linked reference.
            if (is_soil(a_ref)) {
                apply_container(a_ref->GetLinkedRef(nullptr), a_ref);
                return;
            }
            // otherwise maybe the hatchery itself.
            hatchery::apply(a_ref);
            return;
        }

        // a container loaded with the cell (a mod could place one in the house). the soil
        // is what updates it, so there is no anchor here.
        if (base->Is(RE::FormType::NPC)) {
            apply_container(a_ref, nullptr);
        }
    }

    void apply_all()
    {
        SKSE::GetTaskInterface()->AddTask([] {
            // messages already found: switch box / notification right away.
            {
                std::scoped_lock guard(g_lock);
                for (const auto& [message, was_box] : g_messages) {
                    set_message_style(message, was_box);
                }
            }
            scripts::for_each_loaded_ref(apply);
        });
    }

    void reload_all()
    {
        SKSE::GetTaskInterface()->AddTask([] {
            refresh::clear();
            scripts::for_each_loaded_ref(apply);
        });
    }

    void register_events()
    {
        auto* sink = event_sink::get();
        if (auto* scripts_events = RE::ScriptEventSourceHolder::GetSingleton()) {
            scripts_events->AddEventSink<RE::TESCellAttachDetachEvent>(sink);
            scripts_events->AddEventSink<RE::TESContainerChangedEvent>(sink);
        }
        SKSE::log::info("planters: listening to cell load and inventory events.");
    }
}
