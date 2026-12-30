using System.Collections.Generic;
using HarmonyLib;
using RimWorld;
using VanillaPsycastsExpanded;
using Verse;
using VefAbility = VEF.Abilities.Ability;

namespace PsycastCustoZero
{
    static class Recarga
    {
        // Last autocast per ability: without a cooldown, Better Autocasting would repeat buffs non-stop.
        static readonly Dictionary<VefAbility, int> UltimoAuto = new Dictionary<VefAbility, int>();

        public static void Patch(Harmony h)
        {
            h.Patch(AccessTools.Method(typeof(VefAbility), "GetCooldownForPawn"), postfix: M(nameof(NoCooldown)));
            // Also clears cooldowns that were already running.
            h.Patch(AccessTools.Method(typeof(VefAbility), "IsEnabledForPawn"), prefix: M(nameof(ClearVef)));
            h.Patch(AccessTools.PropertyGetter(typeof(Ability), "CanCast"), prefix: M(nameof(ClearVanilla)));
            var auto = GenTypes.GetTypeInAnyAssembly("BetterAutocastVPE.PsycastingHandler");
            if (auto != null)
                h.Patch(AccessTools.Method(auto, "HandleAbility"), prefix: M(nameof(AutoGap)), postfix: M(nameof(AutoDone)));
        }

        static HarmonyMethod M(string name) => new HarmonyMethod(typeof(Recarga), name);

        static bool Free(VefAbility a) =>
            Config.SemRecarga && a.def.GetModExtension<AbilityExtension_Psycast>() != null;

        static void NoCooldown(VefAbility __instance, ref int __result)
        {
            if (Free(__instance)) __result = 0;
        }

        static void ClearVef(VefAbility __instance)
        {
            if (__instance.cooldown > Find.TickManager.TicksGame && Free(__instance))
                __instance.cooldown = Find.TickManager.TicksGame;
        }

        static void ClearVanilla(Ability __instance, ref bool ___inCooldown)
        {
            if (Config.SemRecarga && __instance is Psycast) ___inCooldown = false;
        }

        // Autocast keeps the psycast's original rhythm; manual casts are free.
        static bool AutoGap(VefAbility __1, ref bool __result)
        {
            if (!Free(__1) || !UltimoAuto.TryGetValue(__1, out var last)) return true;
            int passed = Find.TickManager.TicksGame - last;
            if (passed < 0 || passed >= __1.def.cooldownTime) return true; // < 0: an older save was loaded
            __result = false;
            return false;
        }

        static void AutoDone(VefAbility __1, bool __result)
        {
            if (__result) UltimoAuto[__1] = Find.TickManager.TicksGame;
        }
    }
}
