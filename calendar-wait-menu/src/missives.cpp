#include "pch.h"

#include "date.h"
#include "missives.h"

namespace cwm::missives
{
    namespace
    {
        constexpr auto plugin_name = "Missives.esp"sv;
        constexpr auto courier_script = "_M_QuestCourierScript";

        // missives stages: 40 = item picked up and deadline set, 100+ = done or failed.
        constexpr std::uint16_t stage_deadline_set = 40;
        constexpr std::uint16_t stage_finished = 100;

        std::mutex            g_lock;
        std::vector<Deadline> g_deadlines;

        RE::BSTSmartPointer<RE::BSScript::Object> courier_object(RE::TESQuest* a_quest)
        {
            RE::BSTSmartPointer<RE::BSScript::Object> object;
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!policy) {
                return object;
            }
            const auto handle = policy->GetHandleForObject(RE::TESQuest::FORMTYPE, a_quest);
            if (handle == policy->EmptyHandle()) {
                return object;
            }
            vm->FindBoundObject(handle, courier_script, object);
            return object;
        }

        template <class T>
        T* property_form(RE::BSScript::Object* a_object, std::string_view a_name)
        {
            const auto* variable = a_object->GetProperty(RE::BSFixedString(a_name));
            if (!variable || !variable->IsObject()) {
                return nullptr;
            }
            return variable->Unpack<T*>();
        }
    }

    bool installed()
    {
        auto* data = RE::TESDataHandler::GetSingleton();
        return data && data->LookupModByName(plugin_name);
    }

    void refresh()
    {
        std::vector<Deadline> found;

        auto* data = RE::TESDataHandler::GetSingleton();
        auto* calendar = RE::Calendar::GetSingleton();
        if (data && calendar && installed()) {
            const double now = date::now_minutes();
            const double days_passed = calendar->GetDaysPassed();

            for (auto* quest : data->GetFormArray<RE::TESQuest>()) {
                if (!quest || !quest->IsRunning()) {
                    continue;
                }
                const auto stage = quest->GetCurrentStageID();
                if (stage < stage_deadline_set || stage >= stage_finished) {
                    continue;
                }
                auto object = courier_object(quest);
                if (!object) {
                    continue;
                }
                auto* delivery = property_form<RE::TESGlobal>(object.get(), "DeliveryDate");
                if (!delivery) {
                    continue;
                }

                Deadline deadline;
                deadline.quest = quest->GetName();
                deadline.time = now + (static_cast<double>(delivery->value) - days_passed) * date::minutes_per_day;

                if (auto* alias = property_form<RE::BGSRefAlias>(object.get(), "Alias_recipient")) {
                    if (auto* recipient = alias->GetReference()) {
                        deadline.recipient = recipient->GetDisplayFullName();
                        if (auto* location = recipient->GetCurrentLocation()) {
                            deadline.place = location->GetName();
                        }
                    }
                }
                found.push_back(std::move(deadline));
            }
        }

        std::ranges::sort(found, {}, &Deadline::time);
        std::scoped_lock lock(g_lock);
        g_deadlines = std::move(found);
    }

    std::vector<Deadline> deadlines()
    {
        std::scoped_lock lock(g_lock);
        return g_deadlines;
    }

    std::vector<Deadline> deadlines_on_day(int a_day)
    {
        std::vector<Deadline> out;
        std::scoped_lock      lock(g_lock);
        for (const auto& deadline : g_deadlines) {
            if (deadline.last_day() == a_day) {
                out.push_back(deadline);
            }
        }
        return out;
    }
}
