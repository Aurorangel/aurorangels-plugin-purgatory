using HarmonyLib;
using RimWorld;
using VanillaPsycastsExpanded;
using VanillaPsycastsExpanded.Skipmaster;
using VanillaPsycastsExpanded.Technomancer;
using Verse;

namespace PsycastCustoZero
{
    [StaticConstructorOnStartup]
    static class Start
    {
        static Start()
        {
            var h = new Harmony("local.psycastcustozero");
            h.Patch(AccessTools.Method(typeof(Pawn_PsychicEntropyTracker), "TryAddEntropy"),
                prefix: new HarmonyMethod(typeof(Start), nameof(NoHeat)));
            var zero = new HarmonyMethod(typeof(Start), nameof(Zero));
            h.Patch(AccessTools.PropertyGetter(typeof(Pawn_Construct), "MinHeat"), postfix: zero);
            h.Patch(AccessTools.PropertyGetter(typeof(Skipdoor), "MinHeat"), postfix: zero);
            // Word of Serenity has a fixed psyfocus cost that ignores VPE_PsyfocusCostFactor.
            h.Patch(AccessTools.Method(typeof(AbilityExtension_PsycastWordOfSerenity), "PsyfocusCostForTarget"),
                postfix: new HarmonyMethod(typeof(Start), nameof(NoFocus)));
            Tempo.Patch(h);
            Recarga.Patch(h);
        }

        static void NoFocus(ref float __result) => __result = 0f;

        // Explosion (neural heat blast, an attack) and Pawn (heat transfer) keep working.
        static bool NoHeat(float value, Thing source, ref bool __result)
        {
            if (value <= 0f || source is Explosion || source is Pawn) return true;
            __result = true;
            return false;
        }

        static void Zero(ref int __result) => __result = 0;
    }
}
