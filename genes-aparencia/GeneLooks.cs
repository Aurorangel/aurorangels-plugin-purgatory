using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.RegularExpressions;
using HarmonyLib;
using RimWorld;
using UnityEngine;
using Verse;

namespace GeneLooks
{
    [Flags]
    public enum Part { None = 0, Horns = 1, Ears = 2, Tail = 4, Wings = 8, Other = 16, Skin = 32, Head = 64, Body = 128, Fur = 256, All = 511 }

    public class Entry : IExposable
    {
        public Pawn pawn;
        public Part hidden;
        public HeadTypeDef head;
        public BodyTypeDef body;
        public FurDef fur;
        public Color? skinOverride, skinBase;

        public void ExposeData()
        {
            Scribe_References.Look(ref pawn, "pawn");
            Scribe_Values.Look(ref hidden, "hidden");
            Scribe_Defs.Look(ref head, "head");
            Scribe_Defs.Look(ref body, "body");
            Scribe_Defs.Look(ref fur, "fur");
            Scribe_Values.Look(ref skinOverride, "skinOverride");
            Scribe_Values.Look(ref skinBase, "skinBase");
        }
    }

    public class Looks : GameComponent
    {
        List<Entry> entries = new List<Entry>();
        Dictionary<Pawn, Entry> map = new Dictionary<Pawn, Entry>();
        public static Looks Current_ => Current.Game?.GetComponent<Looks>();

        public Looks(Game game) { }

        public override void ExposeData()
        {
            Scribe_Collections.Look(ref entries, "entries", LookMode.Deep);
            if (Scribe.mode != LoadSaveMode.PostLoadInit) return;
            entries = entries ?? new List<Entry>();
            entries.RemoveAll(e => e.pawn == null);
            map = entries.ToDictionary(e => e.pawn);
        }

        public Part Hidden(Pawn p) => map.TryGetValue(p, out var e) ? e.hidden : Part.None;

        public void Set(Pawn p, Part hidden)
        {
            if (!map.TryGetValue(p, out var e))
            {
                if (hidden == Part.None) return;
                map[p] = e = new Entry { pawn = p };
                entries.Add(e);
            }
            var changed = e.hidden ^ hidden;
            e.hidden = hidden;
            Apply(e);
            Restore(e, changed & ~hidden);
            Refresh(p);
        }

        // Genes, growth and xenotype changes can put the gene look back.
        public override void GameComponentTick()
        {
            if (Find.TickManager.TicksGame % 250 != 0) return;
            foreach (var e in entries)
                if (Apply(e)) Refresh(e.pawn);
        }

        static bool Apply(Entry e)
        {
            var p = e.pawn;
            var s = p?.story;
            if (s == null || p.genes == null) return false;
            var genes = p.genes.GenesListForReading.Where(g => g.Active).Select(g => g.def).ToList();
            bool changed = false;

            if ((e.hidden & Part.Head) != 0 && s.headType != null && genes.Any(g => g.forcedHeadTypes != null && g.forcedHeadTypes.Contains(s.headType)))
            {
                var normal = DefDatabase<HeadTypeDef>.AllDefs
                    .Where(h => h.randomChosen && h.requiredGenes.NullOrEmpty() && (h.gender == Gender.None || h.gender == p.gender))
                    .OrderByDescending(h => h.defName.Contains("Average_Normal")).FirstOrDefault();
                if (normal != null) { e.head = s.headType; s.headType = normal; changed = true; }
            }
            if ((e.hidden & Part.Body) != 0 && p.DevelopmentalStage.Adult() && genes.Any(g => g.bodyType != null))
            {
                var normal = p.gender == Gender.Female ? BodyTypeDefOf.Female : BodyTypeDefOf.Male;
                if (s.bodyType != normal) { e.body = s.bodyType; s.bodyType = normal; changed = true; }
            }
            if ((e.hidden & Part.Fur) != 0 && s.furDef != null)
            {
                e.fur = s.furDef; s.furDef = null; changed = true;
            }
            if ((e.hidden & Part.Skin) != 0)
            {
                if (s.skinColorOverride != null && genes.Any(g => g.skinColorOverride != null || g.skinIsHairColor))
                {
                    e.skinOverride = s.skinColorOverride; s.skinColorOverride = null; changed = true;
                }
                var natural = new Color(0.95f, 0.8f, 0.68f);
                if (s.SkinColorBase != natural && genes.Any(g => g.skinColorBase == s.SkinColorBase && g.endogeneCategory != EndogeneCategory.Melanin))
                {
                    e.skinBase = s.SkinColorBase; s.SkinColorBase = natural; changed = true;
                }
            }
            return changed;
        }

        static void Restore(Entry e, Part shown)
        {
            var s = e.pawn.story;
            if (s == null) return;
            // Skip anything whose gene was removed while it was hidden.
            var genes = e.pawn.genes?.GenesListForReading.Where(g => g.Active).Select(g => g.def).ToList() ?? new List<GeneDef>();
            if ((shown & Part.Head) != 0 && e.head != null)
            {
                if (genes.Any(g => g.forcedHeadTypes != null && g.forcedHeadTypes.Contains(e.head))) s.headType = e.head;
                e.head = null;
            }
            if ((shown & Part.Body) != 0 && e.body != null)
            {
                if (genes.Any(g => g.bodyType != null)) s.bodyType = e.body;
                e.body = null;
            }
            if ((shown & Part.Fur) != 0 && e.fur != null)
            {
                if (genes.Any(g => g.fur == e.fur)) s.furDef = e.fur;
                e.fur = null;
            }
            if ((shown & Part.Skin) != 0)
            {
                if (e.skinOverride != null && genes.Any(g => g.skinColorOverride != null || g.skinIsHairColor)) s.skinColorOverride = e.skinOverride;
                if (e.skinBase != null && genes.Any(g => g.skinColorBase == e.skinBase)) s.SkinColorBase = e.skinBase.Value;
                e.skinOverride = e.skinBase = null;
            }
        }

        static void Refresh(Pawn p)
        {
            p.Drawer.renderer.SetAllGraphicsDirty();
            PortraitsCache.SetDirty(p);
            GlobalTextureAtlasManager.TryMarkPawnFrameSetDirty(p);
        }
    }

    public class LooksWindow : Window
    {
        static readonly Part[] Parts = { Part.Horns, Part.Ears, Part.Tail, Part.Wings, Part.Other, Part.Skin, Part.Head, Part.Body, Part.Fur };
        readonly Pawn pawn;

        public LooksWindow(Pawn p)
        {
            pawn = p;
            doCloseX = true;
            closeOnClickedOutside = true;
        }

        public override Vector2 InitialSize => new Vector2(420f, 480f);

        public override void DoWindowContents(Rect rect)
        {
            var looks = Looks.Current_;
            var hidden = looks.Hidden(pawn);
            var next = hidden;
            var l = new Listing_Standard();
            l.Begin(rect);
            l.Label("GeneLooks_Title".Translate(pawn.LabelShortCap));
            l.GapLine();
            foreach (var part in Parts)
            {
                bool hide = (next & part) != 0;
                l.CheckboxLabeled(("GeneLooks_" + part).Translate(), ref hide);
                next = hide ? next | part : next & ~part;
            }
            l.Gap();
            if (l.ButtonText("GeneLooks_HideAll".Translate())) next = Part.All;
            if (l.ButtonText("GeneLooks_ShowAll".Translate())) next = Part.None;
            bool copy = l.ButtonText("GeneLooks_CopyAll".Translate());
            l.End();
            if (next != hidden) looks.Set(pawn, next);
            if (copy)
                foreach (var other in PawnsFinder.AllMapsCaravansAndTravellingTransporters_Alive_FreeColonists.ToList())
                    looks.Set(other, next);
        }
    }

    [StaticConstructorOnStartup]
    static class Start
    {
        static readonly Texture2D Icon = ContentFinder<Texture2D>.Get("UI/Gizmos/ViewGenes");

        static Start()
        {
            var h = new Harmony("local.genelooks");
            h.Patch(AccessTools.Method(typeof(DynamicPawnRenderNodeSetup_Genes), "GetDynamicNodes"),
                postfix: new HarmonyMethod(typeof(Start), nameof(Filter)));
            h.Patch(AccessTools.Method(typeof(Pawn), nameof(Pawn.GetGizmos)),
                postfix: new HarmonyMethod(typeof(Start), nameof(Gizmos)));
        }

        static void Filter(Pawn pawn, ref IEnumerable<(PawnRenderNode node, PawnRenderNode parent)> __result)
        {
            var hidden = Looks.Current_?.Hidden(pawn) ?? Part.None;
            if (hidden != Part.None)
                __result = __result.Where(x => (hidden & Kind(x.node.gene.def)) == 0);
        }

        static Part Kind(GeneDef g)
        {
            var name = g.defName + " " + g.label + " " + string.Join(" ", g.exclusionTags ?? new List<string>());
            if (Regex.IsMatch(name, "horn|antler|chifre", RegexOptions.IgnoreCase)) return Part.Horns;
            if (Regex.IsMatch(name, "tail|cauda", RegexOptions.IgnoreCase)) return Part.Tail;
            if (Regex.IsMatch(name, "wing|asas", RegexOptions.IgnoreCase)) return Part.Wings;
            if (Regex.IsMatch(name, @"Ears|_Ear|\bears?\b|orelha", RegexOptions.IgnoreCase)) return Part.Ears;
            return Part.Other;
        }

        static IEnumerable<Gizmo> Gizmos(IEnumerable<Gizmo> __result, Pawn __instance)
        {
            foreach (var g in __result) yield return g;
            var p = __instance;
            if (p.story == null || p.genes == null || !(p.IsColonist || p.IsPrisonerOfColony || p.IsSlaveOfColony)) yield break;
            yield return new Command_Action
            {
                defaultLabel = "GeneLooks_Button".Translate(),
                defaultDesc = "GeneLooks_Desc".Translate(),
                icon = Icon,
                action = () => Find.WindowStack.Add(new LooksWindow(p))
            };
        }
    }
}
