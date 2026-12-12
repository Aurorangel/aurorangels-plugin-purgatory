#include "pch.h"

#include "hatchery.h"
#include "planters.h"
#include "refresh.h"
#include "scripts.h"
#include "settings.h"

namespace hht::hatchery
{
    namespace
    {
        constexpr auto hatchery_script = "BYOHHouseFishHatcheryScript"sv;
        constexpr auto fish_list_property = "BYOHHouseFishContainerList"sv;
        constexpr auto spawn_days_property = "fSpawnDays"sv;
        constexpr auto vanilla_spawn_days = 1.0f;

        // salmon roe (HearthFires.esm), used when a fish has no roe of its own.
        constexpr RE::FormID salmon_roe_id = 0x003545;
        constexpr auto       hearthfires = "HearthFires.esm"sv;

        struct stock
        {
            float                                 last{ 0.0f };  // game day of the last breeding
            std::map<RE::FormID, std::int32_t>    items;         // fish / roe waiting
        };

        std::mutex                                  g_lock;
        std::unordered_map<RE::FormID, stock>       g_stock;     // by hatchery reference
        std::unordered_map<std::string, RE::FormID> g_roe_by_name;  // "salmon roe" -> form
        RE::FormID                                  g_salmon_roe{ 0 };
        std::mt19937                                g_random{ std::random_device{}() };

        std::string lower(std::string_view a_text)
        {
            std::string result{ a_text };
            std::ranges::transform(result, result.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return result;
        }

        float days_passed()
        {
            auto* calendar = RE::Calendar::GetSingleton();
            return calendar ? calendar->GetDaysPassed() : 0.0f;
        }

        bool is_roe_or_shell(std::string_view a_name)
        {
            return a_name.find("roe") != std::string_view::npos || a_name.find("egg") != std::string_view::npos ||
                   a_name.find("clam") != std::string_view::npos;
        }

        // the roe a fish leaves: "<fish> roe" / "<fish> eggs" / "<fish> egg" if the game has
        // one (any mod), otherwise salmon roe. 0 = none (roe itself, eggs, clams).
        RE::FormID roe_for(RE::TESForm* a_fish)
        {
            const std::string name = lower(a_fish ? a_fish->GetName() : "");
            if (name.empty() || is_roe_or_shell(name)) {
                return 0;
            }
            for (const auto suffix : { " roe"sv, " eggs"sv, " egg"sv }) {
                if (auto it = g_roe_by_name.find(name + std::string(suffix)); it != g_roe_by_name.end()) {
                    return it->second;
                }
            }
            return g_salmon_roe;
        }

        RE::TESObjectREFR* fish_container(RE::TESObjectREFR* a_hatchery)
        {
            return a_hatchery ? a_hatchery->GetLinkedRef(nullptr) : nullptr;
        }

        // adds the breeding since the last time to this hatchery's stock.
        void breed(RE::TESObjectREFR* a_hatchery, const scripts::object_ptr& a_script, stock& a_stock)
        {
            const float now = days_passed();
            const float step = settings::hours_to_days(settings::breed_hours());
            if (a_stock.last <= 0.0f || a_stock.last > now) {
                a_stock.last = now;  // first time seen (or a save from the past): start counting now
                return;
            }
            const auto times = static_cast<std::int32_t>(std::floor((now - a_stock.last) / step));
            if (times <= 0) {
                return;
            }
            a_stock.last += static_cast<float>(times) * step;

            auto* list = scripts::get_form<RE::BGSListForm>(a_script, fish_list_property);
            auto* container = fish_container(a_hatchery);
            if (!list || !container) {
                return;
            }
            const auto inside = container->GetInventoryCounts();
            const auto max = settings::max_fish();
            const auto chance = settings::roe() ? settings::roe_chance() : 0;
            std::uniform_int_distribution<int> roll(1, 100);

            for (const auto& [object, count] : inside) {
                if (!object || count <= 0 || !list->HasForm(object)) {
                    continue;
                }
                auto& fish = a_stock.items[object->GetFormID()];
                fish = (std::min)(max, fish + times);

                const auto roe_id = chance > 0 ? roe_for(object) : 0;
                if (roe_id == 0) {
                    continue;
                }
                std::int32_t roe = 0;
                for (std::int32_t i = 0; i < times; ++i) {
                    if (roll(g_random) <= chance) {
                        ++roe;
                    }
                }
                if (roe > 0) {
                    auto& waiting = a_stock.items[roe_id];
                    waiting = (std::min)(max, waiting + roe);
                }
            }
        }

        // gives everything waiting in this hatchery to the player, with one notification.
        void collect(RE::TESObjectREFR* a_hatchery)
        {
            auto script = scripts::find(a_hatchery, hatchery_script);
            if (!script) {
                return;
            }
            std::map<RE::FormID, std::int32_t> items;
            {
                std::scoped_lock guard(g_lock);
                auto& entry = g_stock[a_hatchery->GetFormID()];
                breed(a_hatchery, script, entry);
                items.swap(entry.items);
            }

            auto* player = RE::PlayerCharacter::GetSingleton();
            std::string text;
            for (const auto& [id, count] : items) {
                auto* object = RE::TESForm::LookupByID<RE::TESBoundObject>(id);
                if (!object || count <= 0) {
                    continue;
                }
                player->AddObjectToContainer(object, nullptr, count, nullptr);
                text += std::format("{}{} {}", text.empty() ? "" : ", ", count, lower(object->GetName()));
            }
            if (!text.empty()) {
                const auto message = "hatchery: " + text;
                RE::SendHUDMessage::ShowHUDMessage(message.c_str());
                SKSE::log::info("{}", message);
            }
        }

        class event_sink final : public RE::BSTEventSink<RE::TESActivateEvent>
        {
        public:
            static event_sink* get()
            {
                static event_sink singleton;
                return std::addressof(singleton);
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent* a_event,
                RE::BSTEventSource<RE::TESActivateEvent>*) override
            {
                if (!a_event || !a_event->objectActivated || !a_event->actionRef ||
                    !a_event->actionRef->IsPlayerRef() || !settings::hatchery_enabled()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                auto* ref = a_event->objectActivated.get();
                auto* base = ref->GetBaseObject();
                if (base && base->Is(RE::FormType::Activator)) {
                    collect(ref);
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            event_sink() = default;
        };

        constexpr std::uint32_t record_version = 1;
    }

    void apply(RE::TESObjectREFR* a_ref)
    {
        auto script = scripts::find(a_ref, hatchery_script);
        if (!script) {
            return;
        }
        // the fish in the water follow the breed time too (vanilla when the mod is off).
        scripts::set_float(script, spawn_days_property,
            settings::hatchery_enabled() ? settings::hours_to_days(settings::breed_hours()) : vanilla_spawn_days);
        // the water fish show up while you are there, not only when you come back.
        refresh::track(a_ref, a_ref, hatchery_script, "SpawnFish"sv);
        // its fish container lives in the same storage cell as the planter containers:
        // reached through the link, for its messages and the "close inventory" option.
        planters::apply_container(fish_container(a_ref), nullptr);

        if (settings::hatchery_enabled()) {
            std::scoped_lock guard(g_lock);
            breed(a_ref, script, g_stock[a_ref->GetFormID()]);
        }
    }

    void init()
    {
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            return;
        }
        if (auto* salmon = data->LookupForm(salmon_roe_id, hearthfires)) {
            g_salmon_roe = salmon->GetFormID();
        }
        for (auto* ingredient : data->GetFormArray<RE::IngredientItem>()) {
            const std::string name = lower(ingredient ? ingredient->GetName() : "");
            if (name.ends_with(" roe") || name.ends_with(" egg") || name.ends_with(" eggs")) {
                g_roe_by_name.try_emplace(name, ingredient->GetFormID());
            }
        }
        SKSE::log::info("hatchery: {} roe items found.", g_roe_by_name.size());
    }

    void register_events()
    {
        if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) {
            events->AddEventSink<RE::TESActivateEvent>(event_sink::get());
        }
        SKSE::log::info("hatchery: listening to activations.");
    }

    summary waiting()
    {
        summary result;
        std::scoped_lock guard(g_lock);
        for (const auto& [hatchery, entry] : g_stock) {
            ++result.hatcheries;
            for (const auto& [id, count] : entry.items) {
                result.items += count;
            }
        }
        return result;
    }

    // record: count, then per hatchery: ref id, last day, item count, then (item id, count).
    void save(SKSE::SerializationInterface* a_intfc)
    {
        std::scoped_lock guard(g_lock);
        if (!a_intfc->OpenRecord('STCK', record_version)) {
            SKSE::log::error("could not open the co-save record.");
            return;
        }
        const auto count = static_cast<std::uint32_t>(g_stock.size());
        a_intfc->WriteRecordData(count);
        for (const auto& [hatchery, entry] : g_stock) {
            const auto items = static_cast<std::uint32_t>(entry.items.size());
            a_intfc->WriteRecordData(hatchery);
            a_intfc->WriteRecordData(entry.last);
            a_intfc->WriteRecordData(items);
            for (const auto& [id, amount] : entry.items) {
                a_intfc->WriteRecordData(id);
                a_intfc->WriteRecordData(amount);
            }
        }
    }

    void load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version, std::uint32_t)
    {
        if (a_version != record_version) {
            SKSE::log::warn("unknown co-save version {}, skipped.", a_version);
            return;
        }
        std::scoped_lock guard(g_lock);
        g_stock.clear();
        std::uint32_t count = 0;
        a_intfc->ReadRecordData(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            RE::FormID    hatchery = 0;
            stock         entry;
            std::uint32_t items = 0;
            a_intfc->ReadRecordData(hatchery);
            a_intfc->ReadRecordData(entry.last);
            a_intfc->ReadRecordData(items);
            for (std::uint32_t j = 0; j < items; ++j) {
                RE::FormID   id = 0;
                std::int32_t amount = 0;
                a_intfc->ReadRecordData(id);
                a_intfc->ReadRecordData(amount);
                // the load order may have changed since the save: fix the ids.
                if (RE::FormID fixed = 0; a_intfc->ResolveFormID(id, fixed) && amount > 0) {
                    entry.items[fixed] = amount;
                }
            }
            if (RE::FormID fixed = 0; a_intfc->ResolveFormID(hatchery, fixed)) {
                g_stock[fixed] = std::move(entry);
            }
        }
        SKSE::log::info("hatchery: {} hatcheries read from the co-save.", g_stock.size());
    }

    void revert()
    {
        std::scoped_lock guard(g_lock);
        g_stock.clear();
    }
}
