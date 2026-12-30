// AI 辅助生成
// Multiplies Life Lessons pioneering XP, scaling its daily soft cap by the same factor.
using System;
using HarmonyLib;
using UnityEngine;
using Verse;

namespace PioneeringRapido
{
    public class Settings : ModSettings
    {
        public int factor = 5;
        public bool autoPick = true;
        public override void ExposeData()
        {
            Scribe_Values.Look(ref factor, "factor", 5);
            Scribe_Values.Look(ref autoPick, "autoPick", true);
        }
    }

    public class PioneeringRapidoMod : Mod
    {
        internal static Settings settings;

        public PioneeringRapidoMod(ModContentPack content) : base(content)
        {
            settings = GetSettings<Settings>();
            // Patch after all mod assemblies are loaded.
            LongEventHandler.ExecuteWhenFinished(Patch);
        }

        static void Patch()
        {
            var harmony = new Harmony("aurora.pioneeringrapido");
            harmony.Patch(AccessTools.Method(typeof(Pawn), nameof(Pawn.GetGizmos)),
                postfix: new HarmonyMethod(typeof(QueueGizmo), nameof(QueueGizmo.Postfix)));
            var target = AccessTools.Method("LifeLessons.Util:LearnFromActivity");
            if (target == null) { Log.Error("[PioneeringRapido] LifeLessons.Util.LearnFromActivity not found."); return; }
            harmony.Patch(target,
                prefix: new HarmonyMethod(typeof(PioneeringRapidoMod), nameof(Prefix)),
                postfix: new HarmonyMethod(typeof(PioneeringRapidoMod), nameof(Postfix)));
        }

        public override string SettingsCategory() => Txt.T("Fast Pioneering", "Pioneering Rápido");

        public override void DoSettingsWindowContents(Rect inRect)
        {
            var list = new Listing_Standard();
            list.Begin(inRect);
            list.Label(Txt.T("Pioneering speed: ", "Velocidade do Pioneering: ") + settings.factor + "x");
            settings.factor = (int)Math.Round(list.Slider(settings.factor, 2f, 10f));
            list.CheckboxLabeled(Txt.T("Choose automatically when the queue ends", "Escolher sozinho quando a fila acabar"), ref settings.autoPick);
            list.End();
        }

        public class State
        {
            public ThingComp comp;
            public object def;
            public float today, total;
        }

        static float Get(object o, string field) => (float)AccessTools.Field(o.GetType(), field).GetValue(o);
        static void Set(object o, string field, float v) => AccessTools.Field(o.GetType(), field).SetValue(o, v);
        static object Record(ThingComp comp, object def) =>
            AccessTools.Method(comp.GetType(), "TryGetProficiency").Invoke(comp, new[] { def });

        // Counters are divided before the call so the daily cap is reached "factor" times later.
        public static void Prefix(object activity, Pawn pawn, ref float completedTicks, out State __state)
        {
            __state = null;
            var comp = pawn?.AllComps?.Find(c => c.GetType().FullName == "LifeLessons.ProficiencyComp");
            if (comp == null) return;
            var def = AccessTools.Field(activity.GetType(), "proficiency").GetValue(activity);
            if (def == null) return;
            var record = Record(comp, def);
            __state = new State
            {
                comp = comp,
                def = def,
                today = record == null ? 0f : Get(record, "xpEarnedToday"),
                total = Get(comp, "totalXpEarnedToday")
            };
            if (record != null) Set(record, "xpEarnedToday", __state.today / settings.factor);
            Set(comp, "totalXpEarnedToday", __state.total / settings.factor);
            completedTicks *= settings.factor;
        }

        // Restore the real counters, adding what was actually gained. A finalizer is not
        // needed for gameplay: a throw here would only skew today's counters.
        public static void Postfix(State __state)
        {
            if (__state == null) return;
            var gained = Get(__state.comp, "totalXpEarnedToday") - __state.total / settings.factor;
            var record = Record(__state.comp, __state.def);
            if (record != null) Set(record, "xpEarnedToday", __state.today + gained);
            Set(__state.comp, "totalXpEarnedToday", __state.total + gained);
        }
    }
}
