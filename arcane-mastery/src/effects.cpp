// copyright (c) 2026 aurorangel
// gpl-3.0-or-later. see LICENSE in the repo root.
//
// effects that depend on who casts or who is hit. everything here is for the player only.
//
//  - magic effects: hook on MagicTarget::AddTarget (slot 1 of the magictarget vtable of character and
//    playercharacter, which is VTABLE[4], checked in commonlib). scales the magnitude before the effect is
//    applied. for effects with a level cap (calm, fear, frenzy, command, turn undead) the magnitude is the cap.
//  - weapon hits: hook on Actor::HandleHealthDamage (slot 0x104, checked in commonlib).
//  - events: siphon of bound weapons.
//  - update: permanent bound weapons, fire regen halt.

#include "pch.h"

#include "effects.h"
#include "perks.h"
#include "tree.h"

#include <algorithm>
#include <unordered_map>

namespace am::effects
{
    namespace
    {
        using A = RE::EffectArchetypes::ArchetypeID;
        using namespace am::id;

        constexpr float bonus33[] = { 0.0f, 0.33f, 0.66f, 1.0f };
        constexpr float mult235[] = { 1.0f, 2.0f, 3.0f, 5.0f };

        // ---------- helpers ----------

        // root perk: +25% per rank, up to +100%.
        float root_bonus()
        {
            const int rank = tree::has_perk(root_4) ? 4 : tree::rank3(root_1, root_2, root_3);
            return 0.25f * static_cast<float>(rank);
        }

        float bound_damage_bonus()
        {
            float bonus = root_bonus();
            if (tree::has_perk(conj_damage)) {
                bonus += 0.01f * static_cast<float>(tree::level());   // 1% per level, no cap
            }
            return bonus;
        }

        bool is_bound_weapon(const RE::TESObjectWEAP* a_weap) { return a_weap && a_weap->IsBound(); }

        bool is_damage_av(RE::ActorValue a_av)
        {
            return a_av == RE::ActorValue::kHealth || a_av == RE::ActorValue::kMagicka || a_av == RE::ActorValue::kStamina;
        }

        bool has_level_cap(A a_arch)
        {
            return a_arch == A::kCalm || a_arch == A::kDemoralize || a_arch == A::kFrenzy ||
                   a_arch == A::kCommandSummoned || a_arch == A::kTurnUndead;
        }

        // fire regen halt: target form id -> seconds left
        std::unordered_map<RE::FormID, float> g_regen_halt;
        std::unordered_map<RE::FormID, float> g_regen_saved;   // original heal rate mult of halted targets

        // multiplier for the magnitude of one effect cast by the player. 1.0 = untouched.
        float magnitude_factor(const RE::MagicItem* a_item, const RE::EffectSetting* a_base, RE::Actor* a_target)
        {
            const auto school = a_base->GetMagickSkill();
            const auto arch = a_base->GetArchetype();
            const bool hostile = a_base->IsHostile();
            const auto av = a_base->data.primaryAV;
            const bool is_ench = a_item && a_item->GetFormType() == RE::FormType::Enchantment;

            // level capped effects: only the level multipliers.
            if (has_level_cap(arch)) {
                if (school == RE::ActorValue::kIllusion) return mult235[tree::rank3(ill_level_1, ill_level_2, ill_level_3)];
                if (school == RE::ActorValue::kAlteration) return mult235[tree::rank3(alt_level_1, alt_level_2, alt_level_3)];
                if (school == RE::ActorValue::kRestoration) return mult235[tree::rank3(rest_level_1, rest_level_2, rest_level_3)];
                return 1.0f;
            }
            if (arch == A::kBoundWeapon) {
                return 1.0f;   // bound weapons are handled on the hit
            }

            // detect life: the magnitude is the range.
            if (arch == A::kDetectLife) {
                return mult235[tree::rank3(alt_detect_1, alt_detect_2, alt_detect_3)];
            }

            // damage effects (any school, spell or enchantment)
            if (hostile && is_damage_av(av)) {
                float bonus = root_bonus();
                if (is_ench) {
                    bonus += bonus33[tree::rank3(dest_ench_1, dest_ench_2, dest_ench_3)];
                }
                if (school == RE::ActorValue::kRestoration) {
                    bonus += bonus33[tree::rank3(rest_dmg_1, rest_dmg_2, rest_dmg_3)];
                }
                const auto  resist = a_base->data.resistVariable;
                const float elem = bonus33[tree::rank3(dest_elem_1, dest_elem_2, dest_elem_3)];
                const float other = bonus33[tree::rank3(dest_other_1, dest_other_2, dest_other_3)];
                if (resist == RE::ActorValue::kResistFire) {
                    bonus += elem;
                    if (elem > 0.0f && a_target) {
                        g_regen_halt[a_target->GetFormID()] = 3.0f + 6.0f * elem;   // 3s base, up to 9s
                    }
                } else if (resist == RE::ActorValue::kResistFrost) {
                    if (av == RE::ActorValue::kStamina) bonus += elem;   // only reinforces the drain
                } else if (resist == RE::ActorValue::kResistShock) {
                    if (av == RE::ActorValue::kMagicka) bonus += elem;
                } else if (school == RE::ActorValue::kDestruction) {
                    bonus += other;
                }
                return 1.0f + bonus;
            }

            // healing (restoration) and absorb
            const float heal = bonus33[tree::rank3(rest_heal_1, rest_heal_2, rest_heal_3)];
            if (arch == A::kAbsorb) {
                return 1.0f + heal;
            }
            if (school == RE::ActorValue::kRestoration && !hostile && av == RE::ActorValue::kHealth) {
                return 1.0f + root_bonus() + heal;
            }

            // protection spells of alteration (mage armor)
            if (school == RE::ActorValue::kAlteration && !hostile && av == RE::ActorValue::kDamageResist) {
                return mult235[tree::rank3(alt_armor_1, alt_armor_2, alt_armor_3)] * (1.0f + root_bonus());
            }

            // everything else of alteration, restoration, illusion: the root bonus
            if (school == RE::ActorValue::kAlteration || school == RE::ActorValue::kRestoration ||
                school == RE::ActorValue::kIllusion) {
                return 1.0f + root_bonus();
            }
            return 1.0f;
        }

        // ---------- hook: MagicTarget::AddTarget ----------

        template <int N>
        struct add_target_hook
        {
            static bool thunk(RE::MagicTarget* a_this, RE::MagicTarget::AddTargetData& a_data)
            {
                const auto player = RE::PlayerCharacter::GetSingleton();
                if (player && a_data.caster == player && a_data.effect && a_data.effect->baseEffect) {
                    const auto target_ref = a_this->GetTargetStatsObject();
                    const auto target = target_ref ? target_ref->As<RE::Actor>() : nullptr;
                    const float factor = magnitude_factor(a_data.magicItem, a_data.effect->baseEffect, target);
                    if (factor != 1.0f) {
                        a_data.magnitude *= factor;
                    }

                    // paralysis has no level cap, so the alteration perk multiplies its duration instead.
                    // the shared effect data is changed only during this call and then put back.
                    const auto base = a_data.effect->baseEffect;
                    if (base->GetArchetype() == A::kParalysis && base->GetMagickSkill() == RE::ActorValue::kAlteration) {
                        const float mult = mult235[tree::rank3(alt_level_1, alt_level_2, alt_level_3)];
                        if (mult != 1.0f) {
                            const auto original = a_data.effect->effectItem.duration;
                            a_data.effect->effectItem.duration = static_cast<std::uint32_t>(std::lround(static_cast<float>(original) * mult));
                            const bool result = func(a_this, a_data);
                            a_data.effect->effectItem.duration = original;
                            return result;
                        }
                    }
                }
                return func(a_this, a_data);
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };

        // ---------- hook: Actor::HandleHealthDamage (weapon hits) ----------

        struct health_damage_hook
        {
            static void thunk(RE::Character* a_this, RE::Actor* a_attacker, float a_damage)
            {
                if (a_attacker && a_attacker->IsPlayerRef()) {
                    const auto entry = a_attacker->GetAttackingWeapon();
                    const auto weap = entry && entry->object ? entry->object->As<RE::TESObjectWEAP>() : nullptr;
                    if (is_bound_weapon(weap)) {
                        // multiplying keeps working whatever the sign of the damage is.
                        a_damage *= 1.0f + bound_damage_bonus();

                        // armor penetration: take back the part of the armor reduction that is ignored.
                        // assumes the damage already went through armor (damage = raw * (1 - f)).
                        const float pen = bonus33[tree::rank3(conj_pen_1, conj_pen_2, conj_pen_3)];
                        if (pen > 0.0f && a_this) {
                            const float f = std::min(0.8f, a_this->AsActorValueOwner()->GetActorValue(RE::ActorValue::kDamageResist) * 0.0012f);
                            if (f > 0.0f && f < 0.8f + 0.0001f) {
                                a_damage *= (1.0f - f * (1.0f - pen)) / (1.0f - f);
                            }
                        }
                    }
                }
                func(a_this, a_attacker, a_damage);
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };

        // ---------- siphon of bound weapons ----------

        void siphon(RE::PlayerCharacter* a_player)
        {
            for (const auto av : { RE::ActorValue::kHealth, RE::ActorValue::kMagicka, RE::ActorValue::kStamina }) {
                const float max = a_player->AsActorValueOwner()->GetPermanentActorValue(av) +
                    a_player->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, av);
                // restores damage taken (this version of commonlib has the 2 argument form only).
                a_player->AsActorValueOwner()->RestoreActorValue(av, max * 0.02f);
            }
        }

        class hit_sink final : public RE::BSTEventSink<RE::TESHitEvent>
        {
        public:
            static hit_sink* get() { static hit_sink s; return &s; }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                const auto player = RE::PlayerCharacter::GetSingleton();
                if (!a_event || !player || a_event->cause.get() != player || !tree::has_perk(conj_siphon)) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto weap = RE::TESForm::LookupByID<RE::TESObjectWEAP>(a_event->source);
                if (is_bound_weapon(weap)) {
                    siphon(player);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // ---------- per frame-ish work ----------

        // while a bound weapon is drawn its timer is held at 0. when the player sheathes, the bound
        // effect is dispelled. a short grace avoids dispelling right after the cast, before the weapon is drawn.
        int g_sheathed_ticks = 0;

        void hold_bound_weapons()
        {
            const auto player = RE::PlayerCharacter::GetSingleton();
            if (!player || !tree::has_perk(conj_perm)) {
                g_sheathed_ticks = 0;
                return;
            }
            const bool drawn = player->AsActorState()->IsWeaponDrawn();
            g_sheathed_ticks = drawn ? 0 : g_sheathed_ticks + 1;

            const auto list = player->AsMagicTarget()->GetActiveEffectList();
            if (!list) {
                return;
            }
            for (const auto effect : *list) {
                const auto base = effect ? effect->GetBaseObject() : nullptr;
                if (!base || base->GetArchetype() != A::kBoundWeapon) {
                    continue;
                }
                if (drawn) {
                    effect->elapsedSeconds = 0.0f;
                } else if (g_sheathed_ticks >= 4 && effect->elapsedSeconds > 2.0f) {   // about 1 second sheathed
                    effect->Dispel(true);
                } else {
                    effect->elapsedSeconds = std::min(effect->elapsedSeconds, 1.0f);   // keep it alive during the grace
                }
            }
        }

        // fire halts natural healing: sets the heal rate multiplier to 0 while the timer runs.
        void halt_regen(float a_dt)
        {
            for (auto it = g_regen_halt.begin(); it != g_regen_halt.end();) {
                const auto actor = RE::TESForm::LookupByID<RE::Actor>(it->first);
                if (!actor || actor->IsDead()) {
                    g_regen_saved.erase(it->first);
                    it = g_regen_halt.erase(it);
                    continue;
                }
                const auto owner = actor->AsActorValueOwner();
                if (!g_regen_saved.contains(it->first)) {
                    g_regen_saved[it->first] = owner->GetBaseActorValue(RE::ActorValue::kHealRateMult);
                    owner->SetBaseActorValue(RE::ActorValue::kHealRateMult, 0.0f);
                }
                it->second -= a_dt;
                if (it->second <= 0.0f) {
                    owner->SetBaseActorValue(RE::ActorValue::kHealRateMult, g_regen_saved[it->first]);
                    g_regen_saved.erase(it->first);
                    it = g_regen_halt.erase(it);
                } else {
                    ++it;
                }
            }
        }
    }

    void install()
    {
        if (const auto src = RE::ScriptEventSourceHolder::GetSingleton()) {
            src->AddEventSink<RE::TESHitEvent>(hit_sink::get());
        }

        REL::Relocation<std::uintptr_t> character_magic{ RE::VTABLE_Character[4] };
        REL::Relocation<std::uintptr_t> player_magic{ RE::VTABLE_PlayerCharacter[4] };
        add_target_hook<0>::func = character_magic.write_vfunc(0x01, add_target_hook<0>::thunk);
        add_target_hook<1>::func = player_magic.write_vfunc(0x01, add_target_hook<1>::thunk);

        REL::Relocation<std::uintptr_t> character{ RE::VTABLE_Character[0] };
        health_damage_hook::func = character.write_vfunc(0x104, health_damage_hook::thunk);

        SKSE::log::info("effects installed");
    }

    // called about every 250 ms
    void update()
    {
        hold_bound_weapons();
        halt_regen(0.25f);
    }
}
