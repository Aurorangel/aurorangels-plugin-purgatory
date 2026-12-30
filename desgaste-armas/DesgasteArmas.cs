// AI 辅助生成
// Scales HitPoints loss of weapons equipped by player pawns.
// Repairs (gains) and Destroy() are untouched.
using HarmonyLib;
using RimWorld;
using UnityEngine;
using Verse;

namespace DesgasteArmas
{
    public class Settings : ModSettings
    {
        public float factor; // 0 = never wears, 1 = vanilla
        public override void ExposeData() => Scribe_Values.Look(ref factor, "factor", 0f);
    }

    [HarmonyPatch(typeof(Thing), nameof(Thing.HitPoints), MethodType.Setter)]
    public class DesgasteArmasMod : Mod
    {
        static Settings settings;

        public DesgasteArmasMod(ModContentPack content) : base(content)
        {
            settings = GetSettings<Settings>();
            // Patch after all mod assemblies are loaded.
            LongEventHandler.ExecuteWhenFinished(
                () => new Harmony("aurora.desgastearmas").PatchAll(typeof(DesgasteArmasMod).Assembly));
        }

        public override string SettingsCategory() => Txt.T("Weapon Wear", "Desgaste de Armas");

        public override void DoSettingsWindowContents(Rect inRect)
        {
            var list = new Listing_Standard();
            list.Begin(inRect);
            list.Label(Txt.T("Wear on weapons equipped by colonists: ", "Desgaste das armas equipadas pelos colonos: ") + Mathf.RoundToInt(settings.factor * 100f) + "%"
                       + (settings.factor == 0f ? Txt.T(" (never wear out)", " (nunca gastam)") : ""));
            settings.factor = Mathf.Round(list.Slider(settings.factor, 0f, 1f) * 20f) / 20f;
            list.End();
        }

        public static void Prefix(Thing __instance, ref int value)
        {
            var current = __instance.HitPoints;
            if (value >= current) return;
            if (!(__instance.ParentHolder is Pawn_EquipmentTracker tracker) || !__instance.def.IsWeapon) return;
            if (tracker.pawn.Faction != Faction.OfPlayerSilentFail) return;
            value = current - GenMath.RoundRandom((current - value) * settings.factor);
        }
    }
}
