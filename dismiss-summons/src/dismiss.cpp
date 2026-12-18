#include "pch.h"

#include "dismiss.h"
#include "settings.h"

namespace dismisssummons::dismiss
{
    namespace
    {
        using archetype = RE::EffectArchetypes::ArchetypeID;

        struct found
        {
            RE::ActiveEffect* effect{ nullptr };
            RE::ActorHandle   actor;  // the summoned creature / body (can be empty if it is gone)
        };

        // the actor an effect is commanding, or an empty handle.
        RE::ActorHandle commanded_actor(RE::ActiveEffect* a_effect, const RE::EffectSetting* a_base)
        {
            if (a_base->HasArchetype(archetype::kSummonCreature)) {
                return static_cast<RE::SummonCreatureEffect*>(a_effect)->commandedActor;
            }
            // kReanimate
            return static_cast<RE::ReanimateEffect*>(a_effect)->commandedActor;
        }
    }

    float power()
    {
        const auto* player = RE::PlayerCharacter::GetSingleton();
        const float level = player ? static_cast<float>(player->GetLevel()) : 1.0f;
        return settings::base_level() + level * settings::per_level();
    }

    result run()
    {
        result out;

        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return out;
        }

        const float max_level = power();
        const bool  any_level = settings::ignore_level();

        // 1. every summon / reanimate effect the player is running. the effect stays in the
        //    list even when the creature is in another cell, so this is what finds the "lost" ones.
        std::vector<found> targets;
        if (auto* magic_target = player->AsMagicTarget()) {
            if (auto* list = magic_target->GetActiveEffectList()) {
                for (auto* effect : *list) {
                    if (!effect || effect->flags.any(RE::ActiveEffect::Flag::kDispelled)) {
                        continue;
                    }
                    const auto* base = effect->GetBaseObject();
                    if (!base || !(base->HasArchetype(archetype::kSummonCreature) || base->HasArchetype(archetype::kReanimate))) {
                        continue;
                    }
                    if (effect->GetCasterActor().get() != player) {
                        continue;  // only what the player made
                    }
                    if (settings::only_conjuration() && base->GetMagickSkill() != RE::ActorValue::kConjuration) {
                        continue;
                    }

                    found f{ effect, commanded_actor(effect, base) };
                    if (!any_level) {
                        if (const auto actor = f.actor.get(); actor && static_cast<float>(actor->GetLevel()) > max_level) {
                            out.too_strong++;
                            continue;
                        }
                    }
                    targets.push_back(std::move(f));
                }
            }
        }

        // the list can change while we dispel, so we only dispel after collecting.
        for (auto& t : targets) {
            t.effect->Dispel(true);
            out.dismissed++;
        }

        // 2. make sure the creature is really gone. if the effect was already broken, the
        //    creature can still be walking around without anything controlling it.
        for (auto& t : targets) {
            if (const auto actor = t.actor.get(); actor && !actor->IsDead()) {
                actor->KillImmediate();
            }
        }

        // 3. summons of the player with no effect left (orphans) in the loaded cells. this step
        //    cannot tell which school made them, so it ignores "only conjuration".
        if (auto* lists = RE::ProcessLists::GetSingleton()) {
            for (auto& handle : lists->highActorHandles) {
                const auto actor = handle.get();
                if (!actor || actor.get() == player || actor->IsDead() || !actor->IsSummonedByPlayer()) {
                    continue;
                }
                if (!any_level && static_cast<float>(actor->GetLevel()) > max_level) {
                    continue;
                }
                actor->KillImmediate();
                out.dismissed++;
            }
        }

        SKSE::log::info("dismissed {} summon(s), {} skipped (above power {}).", out.dismissed, out.too_strong, max_level);
        return out;
    }

    void request(bool a_show_message)
    {
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask([a_show_message] {
                const auto r = run();
                if (a_show_message) {
                    const auto text = r.too_strong > 0
                        ? std::format("dismissed {} summon(s), {} too strong", r.dismissed, r.too_strong)
                        : std::format("dismissed {} summon(s)", r.dismissed);
                    RE::SendHUDMessage::ShowHUDMessage(text.c_str());
                }
            });
        }
    }
}
