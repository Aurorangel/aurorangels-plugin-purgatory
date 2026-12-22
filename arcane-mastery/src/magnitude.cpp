// copyright (c) 2026 aurorangel
// gpl-3.0-or-later. see LICENSE in the repo root.
//
#include "pch.h"

#include "magnitude.h"
#include "perks.h"
#include "tree.h"

namespace am::magnitude
{
    namespace
    {
        using A = RE::EffectArchetypes::ArchetypeID;
        using namespace am::id;

        constexpr float bonus33[] = { 0.0f, 0.33f, 0.66f, 1.0f };
        constexpr float mult235[] = { 1.0f, 2.0f, 3.0f, 5.0f };

        bool is_damage_av(RE::ActorValue a_av)
        {
            return a_av == RE::ActorValue::kHealth || a_av == RE::ActorValue::kMagicka || a_av == RE::ActorValue::kStamina;
        }

        bool has_level_cap(A a_arch)
        {
            return a_arch == A::kCalm || a_arch == A::kDemoralize || a_arch == A::kFrenzy ||
                   a_arch == A::kCommandSummoned || a_arch == A::kTurnUndead;
        }
    }

    float root_bonus()
    {
        const int rank = tree::has_perk(root_4) ? 4 : tree::rank3(root_1, root_2, root_3);
        return 0.25f * static_cast<float>(rank);
    }

    float bound_weapon_bonus()
    {
        float bonus = root_bonus();
        if (tree::has_perk(conj_damage)) {
            bonus += 0.01f * static_cast<float>(tree::level());
        }
        return bonus;
    }

    float paralysis_duration_mult() { return mult235[tree::rank3(alt_level_1, alt_level_2, alt_level_3)]; }

    float fire_halt_seconds(const RE::EffectSetting* a_base)
    {
        if (!a_base || !a_base->IsHostile() || a_base->data.resistVariable != RE::ActorValue::kResistFire ||
            !is_damage_av(a_base->data.primaryAV)) {
            return 0.0f;
        }
        const float elem = bonus33[tree::rank3(dest_elem_1, dest_elem_2, dest_elem_3)];
        return elem > 0.0f ? 3.0f + 6.0f * elem : 0.0f;   // 3s base, up to 9s
    }

    float factor(const RE::MagicItem* a_item, const RE::EffectSetting* a_base)
    {
        // these effects are scaled by the perk entry points in arcanemastery.esp (like ordinator does),
        // which the game applies by itself: fire/frost/shock damage, restore health, armor spells,
        // paralysis and influence effects (calm, fear, frenzy...). nothing to patch here.
        for (const RE::FormID kw : { 0x1CEADu, 0x1CEAEu, 0x1CEAFu, 0x1CEB0u, 0x1EA70u, 0x1EA72u, 0x78098u }) {
            if (a_base->HasKeywordID(kw)) {
                return 1.0f;
            }
        }
        const auto school = a_base->GetMagickSkill();
        const auto arch = a_base->GetArchetype();
        const bool hostile = a_base->IsHostile();
        const auto av = a_base->data.primaryAV;
        const bool is_ench = a_item && a_item->GetFormType() == RE::FormType::Enchantment;

        if (has_level_cap(arch)) {
            if (school == RE::ActorValue::kIllusion) return mult235[tree::rank3(ill_level_1, ill_level_2, ill_level_3)];
            if (school == RE::ActorValue::kAlteration) return mult235[tree::rank3(alt_level_1, alt_level_2, alt_level_3)];
            if (school == RE::ActorValue::kRestoration) return mult235[tree::rank3(rest_level_1, rest_level_2, rest_level_3)];
            return 1.0f;
        }
        if (arch == A::kBoundWeapon) {
            return 1.0f;   // the weapon itself is patched
        }
        if (arch == A::kDetectLife) {
            return mult235[tree::rank3(alt_detect_1, alt_detect_2, alt_detect_3)];
        }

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
            } else if (resist == RE::ActorValue::kResistFrost) {
                if (av == RE::ActorValue::kStamina) bonus += elem;   // only reinforces the drain
            } else if (resist == RE::ActorValue::kResistShock) {
                if (av == RE::ActorValue::kMagicka) bonus += elem;
            } else if (school == RE::ActorValue::kDestruction) {
                bonus += other;
            }
            return 1.0f + bonus;
        }

        const float heal = bonus33[tree::rank3(rest_heal_1, rest_heal_2, rest_heal_3)];
        if (arch == A::kAbsorb) {
            return 1.0f + heal;
        }
        if (school == RE::ActorValue::kRestoration && !hostile && av == RE::ActorValue::kHealth) {
            return 1.0f + root_bonus() + heal;
        }
        if (school == RE::ActorValue::kAlteration && !hostile && av == RE::ActorValue::kDamageResist) {
            return mult235[tree::rank3(alt_armor_1, alt_armor_2, alt_armor_3)] * (1.0f + root_bonus());
        }
        if (school == RE::ActorValue::kAlteration || school == RE::ActorValue::kRestoration ||
            school == RE::ActorValue::kIllusion) {
            return 1.0f + root_bonus();
        }
        return 1.0f;
    }
}
