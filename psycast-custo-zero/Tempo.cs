using System;
using HarmonyLib;
using UnityEngine;
using VanillaPsycastsExpanded;
using Verse;

namespace PsycastCustoZero
{
    public class Config : ModSettings
    {
        public static float Reducao = 50f; // % cut from psycast casting time
        public static bool SemRecarga = true;
        public override void ExposeData()
        {
            Scribe_Values.Look(ref Reducao, "reducaoTempo", 50f);
            Scribe_Values.Look(ref SemRecarga, "semRecarga", true);
        }
        public static float Fator => 1f - Reducao / 100f;
    }

    public class CustoZeroMod : Mod
    {
        public CustoZeroMod(ModContentPack content) : base(content) => GetSettings<Config>();

        public override string SettingsCategory() => "Psycast Custo Zero";

        public override void DoSettingsWindowContents(Rect inRect)
        {
            var l = new Listing_Standard();
            l.Begin(inRect);
            l.Label("PsycastCustoZero_CastTime".Translate(Config.Reducao.ToString("0")));
            Config.Reducao = (float)Math.Round(l.Slider(Config.Reducao, 0f, 100f) / 5f) * 5f;
            l.CheckboxLabeled("PsycastCustoZero_NoCooldown".Translate(), ref Config.SemRecarga,
                "PsycastCustoZero_NoCooldownTip".Translate());
            l.End();
        }
    }

    static class Tempo
    {
        public static void Patch(Harmony h)
        {
            // VEF psycasts (Vanilla Psycasts Expanded).
            h.Patch(AccessTools.Method(typeof(VEF.Abilities.Ability), "GetCastTimeForPawn"),
                postfix: new HarmonyMethod(typeof(Tempo), nameof(Vef)));
            // Vanilla-style psycasts (Royalty and mods that use Verb_CastPsycast).
            h.Patch(AccessTools.PropertyGetter(typeof(Verb), "WarmupTime"),
                postfix: new HarmonyMethod(typeof(Tempo), nameof(Vanilla)));
        }

        static void Vef(VEF.Abilities.Ability __instance, ref int __result)
        {
            if (__instance.def.GetModExtension<AbilityExtension_Psycast>() != null)
                __result = Mathf.RoundToInt(__result * Config.Fator);
        }

        static void Vanilla(Verb __instance, ref float __result)
        {
            if (__instance is RimWorld.Verb_CastPsycast) __result *= Config.Fator;
        }
    }
}
