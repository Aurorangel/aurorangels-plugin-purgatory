// AI 辅助生成
// A computer that trains the practical part of Life Lessons proficiencies, choosing the subject by itself.
using System.Collections.Generic;
using System.Linq;
using LifeLessons;
using RimWorld;
using UnityEngine;
using Verse;
using Verse.AI;

namespace SimuladorPratica
{
    public class Settings : ModSettings
    {
        public int speed = 50, hours = 3;

        public override void ExposeData()
        {
            Scribe_Values.Look(ref speed, "speed", 50);
            Scribe_Values.Look(ref hours, "hours", 3);
        }
    }

    public class SimuladorMod : Mod
    {
        internal static Settings settings;

        public SimuladorMod(ModContentPack content) : base(content)
        {
            settings = GetSettings<Settings>();
        }

        public override string SettingsCategory() => Txt.T("Practice Simulator", "Simulador de Prática");

        public override void DoSettingsWindowContents(Rect inRect)
        {
            var list = new Listing_Standard();
            list.Begin(inRect);
            list.Label(Txt.T($"Training speed: {settings.speed}% of real practice", $"Velocidade do treino: {settings.speed}% da prática real"));
            settings.speed = Mathf.RoundToInt(list.Slider(settings.speed, 10, 200) / 5f) * 5;
            list.Label(Txt.T($"Maximum hours per day, per colonist: {settings.hours}", $"Máximo de horas por dia, por colono: {settings.hours}"));
            settings.hours = Mathf.RoundToInt(list.Slider(settings.hours, 1, 12));
            list.End();
        }
    }

    // Hours trained today, and which colonists already got the new work column switched on.
    public class Registro : GameComponent
    {
        Dictionary<string, int> ticks = new Dictionary<string, int>();
        HashSet<string> iniciados = new HashSet<string>();
        int day = -1;

        public Registro(Game game) { }

        public static Registro Instance => Current.Game.GetComponent<Registro>();

        void Roll()
        {
            if (day == GenDate.DaysPassed) return;
            day = GenDate.DaysPassed;
            ticks.Clear();
        }

        public bool HasTime(Pawn pawn)
        {
            Roll();
            ticks.TryGetValue(pawn.ThingID, out var used);
            return used < SimuladorMod.settings.hours * GenDate.TicksPerHour;
        }

        public void Add(Pawn pawn, int delta)
        {
            Roll();
            ticks.TryGetValue(pawn.ThingID, out var used);
            ticks[pawn.ThingID] = used + delta;
        }

        // A work type added to an existing game starts switched off; turn it on once per colonist.
        public override void GameComponentTick()
        {
            if (Find.TickManager.TicksGame % 250 != 0) return;
            var work = DefDatabase<WorkTypeDef>.GetNamed("AuroraSimular");
            foreach (var pawn in PawnsFinder.AllMapsCaravansAndTravellingTransporters_Alive_FreeColonists)
            {
                if (pawn.workSettings == null || !pawn.workSettings.EverWork || !iniciados.Add(pawn.ThingID)) continue;
                if (!pawn.WorkTypeIsDisabled(work)) pawn.workSettings.SetPriority(work, 3);
            }
        }

        public override void ExposeData()
        {
            Scribe_Collections.Look(ref ticks, "ticks", LookMode.Value, LookMode.Value);
            Scribe_Collections.Look(ref iniciados, "iniciados", LookMode.Value);
            Scribe_Values.Look(ref day, "day", -1);
            if (ticks == null) ticks = new Dictionary<string, int>();
            if (iniciados == null) iniciados = new HashSet<string>();
        }
    }

    public static class Treino
    {
        // Subjects still under today's cap first, then the one closest to done, then the shortest.
        public static LifeLessons.ProficiencyDef Choose(Pawn pawn)
        {
            var comp = pawn.TryGetComp<ProficiencyComp>();
            if (comp == null) return null;
            return DefDatabase<LifeLessons.ProficiencyDef>.AllDefsListForReading
                .Where(d => d.costPractical > 0 && comp.CanLearn(d))
                .Select(d => new { d, r = comp.TryGetProficiency(d) })
                .Where(x => x.r == null || x.r.PracticalXpEarnedPercent < 1f)
                .OrderBy(x => x.r != null && x.r.xpEarnedToday >= (x.d.costPractical + x.d.costTheoretical) * 0.2f)
                .ThenByDescending(x => x.r?.PracticalXpEarnedPercent ?? 0f)
                .ThenBy(x => x.d.costPractical)
                .Select(x => x.d)
                .FirstOrDefault();
        }
    }

    public class WorkGiver_Simular : WorkGiver_Scanner
    {
        public override ThingRequest PotentialWorkThingRequest =>
            ThingRequest.ForDef(DefDatabase<ThingDef>.GetNamed("AuroraSimuladorPratica"));

        public override PathEndMode PathEndMode => PathEndMode.InteractionCell;

        public override bool ShouldSkip(Pawn pawn, bool forced = false) =>
            pawn.TryGetComp<ProficiencyComp>() == null || (!forced && !Registro.Instance.HasTime(pawn));

        public override bool HasJobOnThing(Pawn pawn, Thing t, bool forced = false) =>
            t.Faction == pawn.Faction
            && !t.IsForbidden(pawn)
            && !t.IsBurning()
            && (t.TryGetComp<CompPowerTrader>()?.PowerOn ?? true)
            && pawn.CanReserveSittableOrSpot(t.InteractionCell, forced)
            && pawn.CanReserve(t, 1, -1, null, forced)
            && Treino.Choose(pawn) != null;

        public override Job JobOnThing(Pawn pawn, Thing t, bool forced = false) =>
            JobMaker.MakeJob(DefDatabase<JobDef>.GetNamed("AuroraSimular"), t);
    }

    public class JobDriver_Simular : JobDriver
    {
        LifeLessons.ProficiencyDef subject;

        public override bool TryMakePreToilReservations(bool errorOnFailed) =>
            pawn.Reserve(job.targetA, job, 1, -1, null, errorOnFailed)
            && pawn.ReserveSittableOrSpot(job.targetA.Thing.InteractionCell, job, errorOnFailed);

        public override void ExposeData()
        {
            base.ExposeData();
            Scribe_Defs.Look(ref subject, "subject");
        }

        public override string GetReport() =>
            subject == null ? base.GetReport() : Txt.T("training on the simulator: ", "treinando no simulador: ") + subject.label;

        protected override IEnumerable<Toil> MakeNewToils()
        {
            this.FailOnDestroyedNullOrForbidden(TargetIndex.A);
            this.FailOn(() => !(job.targetA.Thing.TryGetComp<CompPowerTrader>()?.PowerOn ?? true));
            yield return Toils_Goto.GotoThing(TargetIndex.A, PathEndMode.InteractionCell);

            // One hour at a time, so food, sleep and other work are looked at again in between.
            var train = ToilMaker.MakeToil("SimularPratica");
            train.initAction = () =>
            {
                subject = Treino.Choose(pawn);
                if (subject == null) EndJobWith(JobCondition.Succeeded);
            };
            train.tickIntervalAction = delta =>
            {
                pawn.rotationTracker.FaceTarget(job.targetA);
                var comp = pawn.TryGetComp<ProficiencyComp>();
                var record = comp.TryGetProficiency(subject);
                if ((record != null && record.PracticalXpEarnedPercent >= 1f)
                    || (!job.playerForced && !Registro.Instance.HasTime(pawn)))
                {
                    EndJobWith(JobCondition.Succeeded);
                    return;
                }
                Registro.Instance.Add(pawn, delta);
                comp.TryGainXp(LearningUtil.StandardXpPerTick * pawn.GetStatValue(StatDefOf.GlobalLearningFactor)
                    * SimuladorMod.settings.speed / 100f * delta, subject, ExperienceType.Practical);
            };
            train.WithProgressBar(TargetIndex.A, () =>
                pawn.TryGetComp<ProficiencyComp>().TryGetProficiency(subject)?.PracticalXpEarnedPercent ?? 0f);
            train.handlingFacing = true;
            train.defaultCompleteMode = ToilCompleteMode.Delay;
            train.defaultDuration = GenDate.TicksPerHour;
            yield return train;
        }
    }
}
