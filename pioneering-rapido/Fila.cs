// AI 辅助生成
// Automatic pioneering queue for Life Lessons.
using System.Collections.Generic;
using System.Linq;
using LifeLessons;
using RimWorld;
using UnityEngine;
using Verse;

namespace PioneeringRapido
{
    public class PawnQueue : IExposable
    {
        public Pawn pawn;
        public List<ProficiencyDef> queue = new List<ProficiencyDef>();
        public ProficiencyDef assigned;
        public int assignedTick;
        // Not saved: proficiencies that made no progress; retried after a reload.
        public HashSet<ProficiencyDef> stalled = new HashSet<ProficiencyDef>();

        public void ExposeData()
        {
            Scribe_References.Look(ref pawn, "pawn");
            Scribe_Collections.Look(ref queue, "queue", LookMode.Def);
            Scribe_Defs.Look(ref assigned, "assigned");
            Scribe_Values.Look(ref assignedTick, "assignedTick");
            if (Scribe.mode == LoadSaveMode.PostLoadInit)
            {
                if (queue == null) queue = new List<ProficiencyDef>();
                queue.RemoveAll(d => d == null);
            }
        }
    }

    public class QueueComponent : GameComponent
    {
        const int Interval = 250;
        const int StallTicks = 120000; // two in-game days without XP

        List<PawnQueue> queues = new List<PawnQueue>();

        public QueueComponent(Game game) { }

        public override void ExposeData()
        {
            Scribe_Collections.Look(ref queues, "queues", LookMode.Deep);
            if (Scribe.mode == LoadSaveMode.PostLoadInit)
            {
                if (queues == null) queues = new List<PawnQueue>();
                queues.RemoveAll(q => q?.pawn == null);
            }
        }

        public PawnQueue For(Pawn pawn)
        {
            var q = queues.Find(x => x.pawn == pawn);
            if (q == null) queues.Add(q = new PawnQueue { pawn = pawn });
            return q;
        }

        public override void GameComponentTick()
        {
            if (Find.TickManager.TicksGame % Interval != 0) return;
            foreach (var pawn in PawnsFinder.AllMapsCaravansAndTravellingTransporters_Alive_FreeColonists.ToList())
                Advance(pawn);
        }

        public void Advance(Pawn pawn)
        {
            var comp = pawn.TryGetComp<ProficiencyComp>();
            var pioneering = comp?.Pioneering;
            if (pioneering == null || pawn.WorkTypeIsDisabled(WorkTypeDefOf.Research)) return;

            var q = For(pawn);
            var done = comp.CompletedProficiencies;
            q.queue.RemoveAll(done.Contains);

            // Never swap the target in the middle of a study activity.
            if (pioneering.CurrentActivity != null) return;

            var current = pioneering.proficiency;
            if (current != null && done.Contains(current)) current = null;
            int now = Find.TickManager.TicksGame;

            if (current != null && current == q.assigned)
            {
                if (!pawn.Spawned) q.assignedTick = now;
                var last = Mathf.Max(q.assignedTick, comp.TryGetProficiency(current)?.lastEarnedTick ?? 0);
                if (now - last > StallTicks)
                {
                    q.stalled.Add(current);
                    Messages.Message(pawn.LabelShortCap + Txt.T(": no progress on ", ": sem progresso em ") + current.label
                        + Txt.T(" for 2 days (missing something to study?). Trying another.", " há 2 dias (falta algo para estudar?). Tentando outra."), pawn, MessageTypeDefOf.NeutralEvent);
                    current = null;
                }
            }

            var next = q.queue.FirstOrDefault(d => comp.CanLearn(d) && !q.stalled.Contains(d));
            if (next == null)
            {
                if (current != null) return;
                if (PioneeringRapidoMod.settings.autoPick) next = BestUnlock(comp, q);
                if (next == null)
                {
                    if (pioneering.proficiency != null) pioneering.SetPioneeringProficiency(null);
                    return;
                }
            }
            if (next == pioneering.proficiency) return;
            pioneering.SetPioneeringProficiency(next);
            q.assigned = next;
            q.assignedTick = now;
            Messages.Message(pawn.LabelShortCap + Txt.T(" started Pioneering ", " começou o Pioneering de ") + next.label + ".", pawn, MessageTypeDefOf.NeutralEvent);
        }

        // The learnable proficiency that leads to the most unfinished research.
        static ProficiencyDef BestUnlock(ProficiencyComp comp, PawnQueue q)
        {
            var needs = DefDatabase<ResearchProjectDef>.AllDefsListForReading
                .Where(r => !r.IsFinished)
                .Select(r => r.GetModExtension<ResearchProficiencyExtension>())
                .Where(e => e != null)
                .Select(e => Closure(e.ResolvedRequirements()))
                .ToList();
            return DefDatabase<ProficiencyDef>.AllDefsListForReading
                .Where(d => d.canBePioneered && comp.CanLearn(d) && !q.stalled.Contains(d))
                .OrderByDescending(d => needs.Count(n => n.Contains(d)))
                .ThenBy(d => d.costPractical + d.costTheoretical)
                .FirstOrDefault();
        }

        static HashSet<ProficiencyDef> Closure(IEnumerable<ProficiencyDef> defs)
        {
            var set = new HashSet<ProficiencyDef>();
            foreach (var d in Chain(defs, set)) { }
            return set;
        }

        // Prerequisites first. "seen" also guards against cycles.
        public static IEnumerable<ProficiencyDef> Chain(IEnumerable<ProficiencyDef> defs, HashSet<ProficiencyDef> seen)
        {
            if (defs == null) yield break;
            foreach (var d in defs)
            {
                if (d == null || !seen.Add(d)) continue;
                foreach (var p in Chain(d.prerequisites, seen)) yield return p;
                yield return d;
            }
        }
    }

    public static class QueueGizmo
    {
        public static void Postfix(Pawn __instance, ref IEnumerable<Gizmo> __result)
        {
            if (!__instance.IsColonistPlayerControlled || __instance.TryGetComp<ProficiencyComp>()?.Pioneering == null) return;
            __result = __result.Concat(new Gizmo[]
            {
                new Command_Action
                {
                    defaultLabel = Txt.T("Pioneering queue", "Fila de Pioneering"),
                    defaultDesc = Txt.T("View and build the queue of proficiencies this colonist studies alone.", "Ver e montar a fila de proficiências que este colono estuda sozinho."),
                    icon = ThingDefOf.SimpleResearchBench.uiIcon,
                    action = () => Find.WindowStack.Add(new QueueWindow(__instance))
                }
            });
        }
    }

    public class QueueWindow : Window
    {
        const float Row = 32f;
        readonly Pawn pawn;
        Vector2 leftScroll, rightScroll;

        public QueueWindow(Pawn pawn)
        {
            this.pawn = pawn;
            doCloseX = true;
            draggable = true;
        }

        public override Vector2 InitialSize => new Vector2(760f, 600f);

        public override void DoWindowContents(Rect inRect)
        {
            var component = Current.Game.GetComponent<QueueComponent>();
            var comp = pawn.TryGetComp<ProficiencyComp>();
            var q = component.For(pawn);
            var done = comp.CompletedProficiencies;
            var now = comp.Pioneering.proficiency;

            float w = (inRect.width - 16f) / 2f;
            Widgets.Label(new Rect(0f, 0f, w, 50f), Txt.T("Click to queue (prerequisites are added too):", "Clique para pôr na fila (os pré-requisitos entram junto):"));
            Widgets.Label(new Rect(w + 16f, 0f, w, 50f), Txt.T("Queue for ", "Fila de ") + pawn.LabelShortCap
                + Txt.T("\nStudying: ", "\nEstudando: ") + (now == null ? Txt.T("nothing", "nada") : now.label));

            var all = DefDatabase<ProficiencyDef>.AllDefsListForReading
                .Where(d => d.canBePioneered && !done.Contains(d) && !q.queue.Contains(d))
                .OrderBy(d => d.label).ToList();
            var outer = new Rect(0f, 54f, w, inRect.height - 54f);
            var view = new Rect(0f, 0f, w - 20f, all.Count * Row);
            Widgets.BeginScrollView(outer, ref leftScroll, view);
            for (int i = 0; i < all.Count; i++)
                if (Widgets.ButtonText(new Rect(0f, i * Row, view.width, Row - 2f), all[i].LabelCap))
                    Add(component, q, done, all[i]);
            Widgets.EndScrollView();

            outer = new Rect(w + 16f, 54f, w, inRect.height - 94f);
            view = new Rect(0f, 0f, w - 20f, q.queue.Count * Row);
            Widgets.BeginScrollView(outer, ref rightScroll, view);
            for (int i = 0; i < q.queue.Count; i++)
            {
                var d = q.queue[i];
                Widgets.Label(new Rect(0f, i * Row + 4f, view.width - 40f, Row - 4f),
                    (i + 1) + ". " + d.label + (comp.CanLearn(d) ? "" : Txt.T(" (waiting for prerequisite)", " (esperando pré-requisito)")));
                if (Widgets.ButtonText(new Rect(view.width - 34f, i * Row, 34f, Row - 2f), "X"))
                {
                    // Also drop queued items that depend on the removed one.
                    q.queue.RemoveAll(x => QueueComponent.Chain(new[] { x }, new HashSet<ProficiencyDef>()).Contains(d));
                    break;
                }
            }
            Widgets.EndScrollView();

            if (Widgets.ButtonText(new Rect(w + 16f, inRect.height - 36f, w, 34f), Txt.T("Clear queue", "Limpar fila")))
                q.queue.Clear();
        }

        void Add(QueueComponent component, PawnQueue q, List<ProficiencyDef> done, ProficiencyDef target)
        {
            var practice = new List<string>();
            foreach (var d in QueueComponent.Chain(new[] { target }, new HashSet<ProficiencyDef>()))
            {
                if (done.Contains(d)) continue;
                if (!d.canBePioneered) practice.Add(d.label);
                else if (!q.queue.Contains(d)) q.queue.Add(d);
                q.stalled.Remove(d);
            }
            if (practice.Count > 0)
                Messages.Message(Txt.T("Practice only, learn it separately: ", "Só na prática, aprenda por fora: ") + string.Join(", ", practice)
                    + Txt.T(". Whatever depends on it waits in the queue.", ". O que depende disso fica esperando na fila."), pawn, MessageTypeDefOf.CautionInput, false);
            component.Advance(pawn);
        }
    }
}
