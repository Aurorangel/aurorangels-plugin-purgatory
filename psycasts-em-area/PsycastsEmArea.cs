// AI 辅助生成
using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using RimWorld;
using RimWorld.Planet;
using UnityEngine;
using VEF.Abilities;
using Verse;
using Verse.AI;
using Verse.AI.Group;
using Ability = VEF.Abilities.Ability;

namespace PsycastsEmArea
{
    public class Settings : ModSettings
    {
        public float mendRadius = 6f, qualityRadius = 6f, autoMendBelow = 1f;
        public bool onlyWeapons;
        public bool pauseInThreat = true;

        public override void ExposeData()
        {
            Scribe_Values.Look(ref mendRadius, "mendRadius", 6f);
            Scribe_Values.Look(ref qualityRadius, "qualityRadius", 6f);
            Scribe_Values.Look(ref autoMendBelow, "autoMendBelow", 1f);
            Scribe_Values.Look(ref onlyWeapons, "onlyWeapons");
            Scribe_Values.Look(ref pauseInThreat, "pauseInThreat", true);
        }
    }

    public class PsycastsEmAreaMod : Mod
    {
        public static Settings S;

        public PsycastsEmAreaMod(ModContentPack content) : base(content) => S = GetSettings<Settings>();

        public override string SettingsCategory() => Txt.T("Area psycasts", "Psycasts em Área");

        public override void DoSettingsWindowContents(Rect inRect)
        {
            var l = new Listing_Standard();
            l.Begin(inRect);
            l.Label(Txt.T($"Area mend: radius: {S.mendRadius:0} cells", $"Mend em área: raio: {S.mendRadius:0} casas"));
            S.mendRadius = Mathf.Round(l.Slider(S.mendRadius, 2f, 30f));
            l.Label(Txt.T($"Area enchant quality: radius: {S.qualityRadius:0} cells", $"Qualidade em área: raio: {S.qualityRadius:0} casas"));
            S.qualityRadius = Mathf.Round(l.Slider(S.qualityRadius, 2f, 30f));
            l.CheckboxLabeled(Txt.T("Area enchant quality: only weapons", "Qualidade em área: só armas"), ref S.onlyWeapons);
            l.GapLine();
            l.Label(Txt.T("Autocast: right-click the psycast button on each colonist. It only looks at items in stockpiles and storage.",
                "Autocast: botão direito no botão do psycast, em cada colono. Ele só procura itens em estoques e armazenamentos."));
            l.Label(Txt.T($"Autocast mend: only items below {S.autoMendBelow * 100f:0}% hit points", $"Autocast do mend: só itens abaixo de {S.autoMendBelow * 100f:0}% de durabilidade"));
            S.autoMendBelow = l.Slider(S.autoMendBelow, 0.1f, 1f);
            l.CheckboxLabeled(Txt.T("Autocast: stop while there is an active enemy on the map", "Autocast: parar enquanto houver inimigo ativo no mapa"), ref S.pauseInThreat);
            l.End();
        }
    }

    public abstract class Ability_Area : Ability
    {
        protected static Settings S => PsycastsEmAreaMod.S;

        // O que o clique manual conserta/melhora.
        public abstract bool Affects(Thing t);

        // O que faz o autocast escolher um lugar.
        public abstract bool Wants(Thing t);

        protected abstract string NothingText { get; }

        protected List<Thing> InArea(IntVec3 center)
        {
            var map = pawn.Map;
            var near = GenRadial.RadialDistinctThingsAround(center, map, GetRadiusForPawn(), true)
                .Where(t => !t.Position.Fogged(map)).ToList();
            // Livros na estante não ficam no mapa, ficam dentro dela.
            return near.Concat(near.OfType<Building_Bookcase>().SelectMany(b => b.HeldBooks)).Where(Affects).ToList();
        }

        public override bool ValidateTarget(LocalTargetInfo target, bool showMessages = true)
        {
            if (!base.ValidateTarget(target, showMessages)) return false;
            if (InArea(target.Cell).Count > 0) return true;
            if (showMessages) Messages.Message(NothingText, MessageTypeDefOf.RejectInput, false);
            return false;
        }

        public bool AutoCastOn(Pawn caster)
        {
            var map = caster.Map;
            if (map == null || !Free(caster)) return false;
            if (S.pauseInThreat && GenHostility.AnyHostileActiveThreatTo(map, Faction.OfPlayer)) return false;
            // Um conjurador por vez, para não gastar dois no mesmo monte.
            if (map.mapPawns.FreeColonistsSpawned.Any(p => p != caster && p.jobs?.curDriver is JobDriver_CastAbilityOnce
                    && p.GetComp<CompAbilities>()?.currentlyCasting?.def == def)) return false;

            var found = map.listerThings.ThingsInGroup(ThingRequestGroup.HaulableEver)
                .Where(t => t.Spawned && t.IsInValidStorage() && !t.IsForbidden(caster) && !t.Position.Fogged(map) && Wants(t))
                .Select(t => t.Position).ToList();
            foreach (var bookcase in map.listerBuildings.AllBuildingsColonistOfClass<Building_Bookcase>())
                if (!bookcase.IsForbidden(caster) && !bookcase.Position.Fogged(map))
                    found.AddRange(bookcase.HeldBooks.Where(Wants).Select(_ => bookcase.Position));
            if (found.Count == 0) return false;

            float r2 = GetRadiusForPawn() * GetRadiusForPawn();
            var cells = found.Distinct()
                .OrderByDescending(c => found.Count(o => c.DistanceToSquared(o) <= r2));
            foreach (var cell in cells)
            {
                if (!caster.CanReach(cell, PathEndMode.Touch, Danger.Some)) continue;
                CreateCastJob(new LocalTargetInfo(cell));
                return true;
            }
            return false;
        }

        // Não arranca o colono de ordem sua, sono, cirurgia, atendimento, ritual ou aula.
        private static bool Free(Pawn p)
        {
            if (p.Dead || p.Downed || p.Drafted || p.InMentalState || !p.Awake() || p.GetLord() != null) return false;
            var job = p.CurJob;
            if (job == null) return true;
            if (job.playerForced || p.jobs.curDriver is JobDriver_CastAbilityOnce) return false;
            var d = job.def;
            return d != JobDefOf.TendPatient && d != JobDefOf.Rescue && d != JobDefOf.DoBill && d != JobDefOf.BeatFire;
        }
    }

    // Conserta até 100%, sem depender da sensibilidade psíquica (pedido da Aurora).
    public class Ability_MendArea : Ability_Area
    {
        public override float GetRadiusForPawn() => S.mendRadius;

        public override string GetPowerForPawnDescription() =>
            Txt.T("Repairs every item to 100%", "Conserta cada item até 100%").Colorize(Color.cyan);

        protected override string NothingText => Txt.T("Nothing damaged in this area.", "Nada danificado nesta área.");

        private static bool Damaged(Thing t) => t.def.useHitPoints && t.HitPoints < t.MaxHitPoints;

        private static IEnumerable<ThingWithComps> Gear(Pawn p) =>
            (p.equipment?.AllEquipmentListForReading ?? Enumerable.Empty<ThingWithComps>())
                .Concat(p.apparel?.WornApparel.Cast<ThingWithComps>() ?? Enumerable.Empty<ThingWithComps>())
                .Where(Damaged);

        public override bool Affects(Thing t)
        {
            if (t is Pawn p) return p.RaceProps.Humanlike && p.Faction == pawn.Faction && Gear(p).Any();
            if (t.def.category == ThingCategory.Item) return Damaged(t);
            return t.def.category == ThingCategory.Building && t.Faction == pawn.Faction && Damaged(t);
        }

        public override bool Wants(Thing t) => !(t is Corpse) && Damaged(t)
            && t.HitPoints < t.MaxHitPoints * S.autoMendBelow;

        public override void Cast(params GlobalTargetInfo[] targets)
        {
            base.Cast(targets);
            foreach (var t in InArea(targets[0].Cell))
            {
                if (t is Pawn p) foreach (var g in Gear(p).ToList()) Mend(g);
                else Mend(t);
            }
        }

        private static void Mend(Thing t)
        {
            t.HitPoints = t.MaxHitPoints;
            // Atualiza os avisos de "precisa de reparo" e de listas de dano.
            if (t is Building b) t.Map.listerBuildingsRepairable.Notify_BuildingRepaired(b);
        }
    }

    // +1 nível por item a cada uso, até legendary para qualquer colono (pedido da Aurora).
    public class Ability_QualityArea : Ability_Area
    {
        private const QualityCategory Max = QualityCategory.Legendary;

        public override float GetRadiusForPawn() => S.qualityRadius;

        public override string GetPowerForPawnDescription() => "VPE.MaxQuality".Translate(Max.GetLabel()).Colorize(Color.cyan);

        protected override string NothingText => "VPE.QualityTooHigh".Translate(Max.GetLabel());

        // Livros: só com o Enchant Quality Plus, que guarda o título e reescala os bônus quando a qualidade sobe.
        private static readonly MethodInfo SaveBook = GenTypes
            .GetTypeInAnyAssembly("EnchantQualityPlus.Technomancer.BookContentHelper")?.GetMethod("SaveBookContent");
        private static readonly FieldInfo BookOption = GenTypes
            .GetTypeInAnyAssembly("EnchantQualityPlus.Settings")?.GetField("AllowBookTargeting");

        private static bool BooksAllowed => SaveBook != null && (BookOption == null || (bool)BookOption.GetValue(null));

        private CompQuality Upgradable(Thing t)
        {
            if (t.def.category != ThingCategory.Item) return null;
            var inner = t.GetInnerIfMinified();
            if ((inner is Book && !BooksAllowed) || (S.onlyWeapons && !inner.def.IsRangedWeapon && !inner.def.IsMeleeWeapon)) return null;
            var q = inner.TryGetComp<CompQuality>();
            return q != null && q.Quality < Max ? q : null;
        }

        public override bool Affects(Thing t) => Upgradable(t) != null;

        public override bool Wants(Thing t) => Upgradable(t) != null;

        public override void Cast(params GlobalTargetInfo[] targets)
        {
            base.Cast(targets);
            foreach (var t in InArea(targets[0].Cell))
            {
                var q = Upgradable(t);
                if (q == null) continue;
                if (t.GetInnerIfMinified() is Book book)
                {
                    SaveBook.Invoke(null, new object[] { book, q.Quality });
                    q.SetQuality(q.Quality + 1, null);
                }
                else q.SetQuality(q.Quality + 1, ArtGenerationContext.Colony);
                var spark = t.Spawned ? t.TrueCenter() : t.PositionHeld.ToVector3Shifted();
                for (int i = 0; i < 4; i++) FleckMaker.ThrowMicroSparks(spark, pawn.Map);
            }
        }
    }

    // Registra os dois no Better Autocasting: botão direito e intervalo passam a ser os dele.
    [StaticConstructorOnStartup]
    public static class Registro
    {
        static Registro()
        {
            try
            {
                var field = GenTypes.GetTypeInAnyAssembly("BetterAutocastVPE.PsycastingHandler")
                    .GetField("abilityHandlers", BindingFlags.Static | BindingFlags.NonPublic);
                var readOnly = field.GetValue(null);
                var handlers = (IDictionary<string, Func<Pawn, Ability, bool>>)readOnly.GetType()
                    .GetProperty("Dictionary", BindingFlags.Instance | BindingFlags.NonPublic).GetValue(readOnly);

                foreach (var defName in new[] { "Aurora_MendArea", "Aurora_EnchantQualityArea" })
                {
                    handlers[defName] = (caster, ability) => ability is Ability_Area area && area.AutoCastOn(caster);
                    BetterAutocastVPE.BetterAutocastVPE.Settings.UndraftedAutocastDefs.Add(defName);
                }
            }
            catch (Exception e)
            {
                Log.Error(Txt.T($"[Area psycasts] could not hook into Better Autocasting: {e}", $"[Psycasts em Área] não consegui entrar no Better Autocasting: {e}"));
            }
        }
    }
}
