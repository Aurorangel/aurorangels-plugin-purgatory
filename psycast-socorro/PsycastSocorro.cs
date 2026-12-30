// AI 辅助生成
using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using RimWorld;
using UnityEngine;
using VEF.Abilities;
using Verse;
using Verse.AI;
using Verse.AI.Group;
using Ability = VEF.Abilities.Ability;

namespace PsycastSocorro
{
    public class Settings : ModSettings
    {
        public bool colonists = true, slaves = true, visitors = true, prisoners;
        public bool pauseInThreat = true;
        public float healingMinInjury = 15f, bleedMin = 0.6f, painMin = 0.4f;

        public override void ExposeData()
        {
            Scribe_Values.Look(ref colonists, "colonists", true);
            Scribe_Values.Look(ref slaves, "slaves", true);
            Scribe_Values.Look(ref visitors, "visitors", true);
            Scribe_Values.Look(ref prisoners, "prisoners", false);
            Scribe_Values.Look(ref pauseInThreat, "pauseInThreat", true);
            Scribe_Values.Look(ref healingMinInjury, "healingMinInjury", 15f);
            Scribe_Values.Look(ref bleedMin, "bleedMin", 0.6f);
            Scribe_Values.Look(ref painMin, "painMin", 0.4f);
        }
    }

    public class PsycastSocorroMod : Mod
    {
        public static Settings S;

        public PsycastSocorroMod(ModContentPack content) : base(content) => S = GetSettings<Settings>();

        public override string SettingsCategory() => "Psycast Socorro";

        public override void DoSettingsWindowContents(Rect inRect)
        {
            var l = new Listing_Standard();
            l.Begin(inRect);
            l.Label(Txt.T("Turn each psycast on or off per colonist by right-clicking its button. The time between attempts is the Better Autocasting one.", "Ligue ou desligue cada psycast com o botão direito no botão dele, em cada colono. O intervalo entre tentativas é o do Better Autocasting."));
            l.Label(Txt.T("Regrow limbs only works on someone in bed and leaves them in a coma for a day.", "Regrow limbs só atua em quem está na cama e deixa a pessoa em coma por um dia."));
            l.GapLine();
            l.Label(Txt.T($"Word of healing: minimum total injury: {S.healingMinInjury:0}", $"Word of healing: ferimento somado mínimo: {S.healingMinInjury:0}"));
            S.healingMinInjury = l.Slider(S.healingMinInjury, 1f, 100f);
            l.Label(Txt.T($"Stabilize: minimum bleeding: {S.bleedMin * 100f:0}% per day", $"Stabilize: sangramento mínimo: {S.bleedMin * 100f:0}% por dia"));
            S.bleedMin = l.Slider(S.bleedMin, 0.05f, 3f);
            l.Label(Txt.T($"Painblock: minimum pain: {S.painMin * 100f:0}%", $"Painblock: dor mínima: {S.painMin * 100f:0}%"));
            S.painMin = l.Slider(S.painMin, 0.05f, 1f);
            l.GapLine();
            l.CheckboxLabeled(Txt.T("Target: colonists", "Alvo: colonos"), ref S.colonists);
            l.CheckboxLabeled(Txt.T("Target: slaves", "Alvo: escravos"), ref S.slaves);
            l.CheckboxLabeled(Txt.T("Target: allied and neutral visitors, and rescued guests", "Alvo: visitantes aliados e neutros, e resgatados"), ref S.visitors);
            l.CheckboxLabeled(Txt.T("Target: prisoners", "Alvo: prisioneiros"), ref S.prisoners);
            l.GapLine();
            l.CheckboxLabeled(Txt.T("Stop while there is an active enemy on the map", "Parar enquanto houver inimigo ativo no mapa"), ref S.pauseInThreat);
            l.End();
        }
    }

    // Registra os psycasts dentro do Better Autocasting: botão direito e intervalo passam a ser os dele.
    [StaticConstructorOnStartup]
    public static class Socorro
    {
        private static readonly Dictionary<string, Func<Pawn, bool>> Needs = new Dictionary<string, Func<Pawn, bool>>
        {
            { "VPE_Stabilize", p => p.health.hediffSet.BleedRateTotal >= PsycastSocorroMod.S.bleedMin && !Has(p, "VPE_BlockBleeding") },
            { "VPE_WordofHealing", p => !Has(p, "VPE_Healing") && p.health.hediffSet.hediffs
                .Where(h => h is Hediff_Injury && !h.IsPermanent()).Sum(h => h.Severity) >= PsycastSocorroMod.S.healingMinInjury },
            { "VPE_Painblock", p => p.health.hediffSet.PainTotal >= PsycastSocorroMod.S.painMin && !Has(p, "PsychicAnesthesia") },
            { "VPE_RegrowLimbs", p => p.InBed() && !Has(p, "VPE_RegrowLimbs") && p.health.hediffSet.hediffs.Any(h => h is Hediff_MissingPart) },
        };

        static Socorro()
        {
            try
            {
                // A lista de psycasts do Better Autocasting é interna e somente leitura; o dicionário por baixo não é.
                var field = GenTypes.GetTypeInAnyAssembly("BetterAutocastVPE.PsycastingHandler")
                    .GetField("abilityHandlers", BindingFlags.Static | BindingFlags.NonPublic);
                var readOnly = field.GetValue(null);
                var handlers = (IDictionary<string, Func<Pawn, Ability, bool>>)readOnly.GetType()
                    .GetProperty("Dictionary", BindingFlags.Instance | BindingFlags.NonPublic).GetValue(readOnly);

                foreach (var defName in Needs.Keys)
                {
                    handlers[defName] = TryCast;
                    // Só sem recrutar: recrutado, o colono não sai andando para socorrer.
                    BetterAutocastVPE.BetterAutocastVPE.Settings.UndraftedAutocastDefs.Add(defName);
                }
            }
            catch (Exception e)
            {
                Log.Error(Txt.T($"[Psycast Socorro] could not hook into Better Autocasting: {e}", $"[Psycast Socorro] não consegui entrar no Better Autocasting: {e}"));
            }
        }

        private static bool Has(Pawn p, string hediff) => p.health.hediffSet.hediffs.Any(h => h.def.defName == hediff);

        private static bool TryCast(Pawn caster, Ability ability)
        {
            var s = PsycastSocorroMod.S;
            var map = caster.Map;
            string defName = ability.def.defName;
            if (map == null || !Free(caster)) return false;
            if (s.pauseInThreat && GenHostility.AnyHostileActiveThreatTo(map, Faction.OfPlayer)) return false;

            // Alvos que alguém já está indo socorrer com o mesmo psycast.
            var taken = new HashSet<Thing>(map.mapPawns.FreeColonistsSpawned
                .Where(p => p.jobs?.curDriver is JobDriver_CastAbilityOnce && p.GetComp<CompAbilities>()?.currentlyCasting?.def == ability.def)
                .Select(p => p.CurJob.targetA.Thing));

            var targets = map.mapPawns.AllPawnsSpawned
                .Where(p => IsTarget(p, s) && Needs[defName](p) && !taken.Contains(p))
                .OrderBy(p => p.Position.DistanceToSquared(caster.Position));

            foreach (var target in targets)
            {
                if (target.Position.IsForbidden(caster) || !caster.CanReach(target, PathEndMode.Touch, Danger.Some) || !ability.ValidateTarget(target, false)) continue;
                ability.CreateCastJob((LocalTargetInfo)target);
                return true;
            }
            return false;
        }

        private static bool IsTarget(Pawn p, Settings s)
        {
            if (p.Dead || !p.RaceProps.Humanlike || p.HostileTo(Faction.OfPlayer)) return false;
            if (p.IsPrisoner) return s.prisoners && p.IsPrisonerOfColony;
            if (p.IsSlaveOfColony) return s.slaves;
            if (p.IsColonist) return s.colonists;
            // Resgatado que ainda vai entrar para a colônia não tem facção: só o anfitrião.
            if (p.Faction == null) return s.visitors && p.HostFaction == Faction.OfPlayer;
            return s.visitors && !p.Faction.IsPlayer && !p.Faction.HostileTo(Faction.OfPlayer);
        }

        // Não arranca o colono de ordem sua, sono, cirurgia, atendimento, ritual ou aula.
        private static bool Free(Pawn p)
        {
            if (p.Dead || p.Downed || p.Drafted || p.InMentalState || !p.Awake() || p.GetLord() != null) return false;
            var job = p.CurJob;
            if (job == null) return true;
            if (job.playerForced || p.jobs.curDriver is JobDriver_CastAbilityOnce) return false;
            var d = job.def;
            return d != JobDefOf.TendPatient && d != JobDefOf.Rescue && d != JobDefOf.BeatFire
                // Trabalho em bancada pode ser interrompido; cirurgia (conta feita numa pessoa) não.
                && !(d == JobDefOf.DoBill && job.targetA.Thing is Pawn);
        }
    }
}
