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
#include "magnitude.h"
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

        // ---------- helpers ----------

        bool is_bound_weapon(const RE::TESObjectWEAP* a_weap) { return a_weap && a_weap->IsBound(); }

        // fire regen halt: target form id -> seconds left
        std::unordered_map<RE::FormID, float> g_regen_halt;
        std::unordered_map<RE::FormID, float> g_regen_saved;   // original heal rate mult of halted targets

        // ---------- hook: MagicTarget::AddTarget ----------
        // magnitudes are patched in the spell data (patch.cpp), so the card shows them. this hook only
        // marks fire targets for the regen halt.

        // true while the player's own effect is being applied (CheckResistance runs inside AddTarget).
        thread_local bool t_player_effect = false;

        // piercing magic: spells ignore 33/66/100% of the resistance of the target. CheckResistance returns
        // the damage multiplier (1 - resistance), so the ignored part is given back. weakness (over 1) is kept.
        template <int N>
        struct check_resistance_hook
        {
            static float thunk(RE::MagicTarget* a_this, RE::MagicItem* a_item, RE::Effect* a_effect, RE::TESBoundObject* a_object)
            {
                float result = func(a_this, a_item, a_effect, a_object);
                if (t_player_effect && result < 1.0f) {
                    const float pen = bonus33[tree::rank3(conj_pen_1, conj_pen_2, conj_pen_3)];
                    result += (1.0f - result) * pen;
                }
                return result;
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };

        template <int N>
        struct add_target_hook
        {
            static bool thunk(RE::MagicTarget* a_this, RE::MagicTarget::AddTargetData& a_data)
            {
                const auto player = RE::PlayerCharacter::GetSingleton();
                struct reset_flag { ~reset_flag() { t_player_effect = false; } } reset;
                t_player_effect = player && a_data.caster == player;
                if (player && a_data.caster == player && a_data.effect && a_data.effect->baseEffect) {
                    const float seconds = magnitude::fire_halt_seconds(a_data.effect->baseEffect);
                    if (seconds > 0.0f) {
                        const auto target_ref = a_this->GetTargetStatsObject();
                        if (target_ref && target_ref->As<RE::Actor>()) {
                            g_regen_halt[target_ref->GetFormID()] = seconds;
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
                        // the bound weapon damage itself is patched in the weapon data (patch.cpp).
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
        check_resistance_hook<0>::func = character_magic.write_vfunc(0x0A, check_resistance_hook<0>::thunk);
        check_resistance_hook<1>::func = player_magic.write_vfunc(0x0A, check_resistance_hook<1>::thunk);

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
