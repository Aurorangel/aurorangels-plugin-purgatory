using System.Linq;
using HarmonyLib;
using ProgressionEducation;
using Verse;

namespace EscolaAutomatica
{
    // Progression: Education only starts a class while the teacher's timetable holds it.
    // Better Pawn Control puts its saved timetables back (opening the Schedule tab is enough)
    // and erases those hours, so they are written again right after it, and checked every
    // 250 ticks for anything else that does the same.
    public class Agenda : GameComponent
    {
        public Agenda(Game game) { }

        public override void GameComponentTick()
        {
            if (Find.TickManager.TicksGame % 250 == 0) Repor();
        }

        internal static void Repor()
        {
            var classes = EducationManager.Instance?.StudyGroups;
            if (classes == null) return;
            var vivas = classes.Select(g => g.timeAssignmentDefName).ToHashSet();
            foreach (var g in classes)
            {
                // Cancelled for the day: the hours stay free until Progression: Education puts them
                // back itself. Better Pawn Control may still hold them, so they are cleared again.
                if (g.cancelledUntilTick > Find.TickManager.TicksGame)
                {
                    var ocupados = g.AllParticipants.Where(p => p?.timetable?.times?.Any(t => t?.defName == g.timeAssignmentDefName) == true).ToList();
                    if (ocupados.Count > 0) TimeAssignmentUtility.ClearScheduleFromPawns(g, ocupados);
                    continue;
                }
                if (g.suspended || !g.AllParticipants.Any(p => Faltando(g, p, vivas))) continue;
                TimeAssignmentUtility.ApplyScheduleToPawns(g, g.AllParticipants);
                Log.Message("[EscolaAutomatica] Class hours put back in the timetable: " + g.className);
            }
        }

        // A class hour held by something that is not an existing class: a normal assignment,
        // or a class that was already removed. Another existing class there is left alone.
        static bool Faltando(StudyGroup g, Pawn p, System.Collections.Generic.HashSet<string> vivas)
        {
            var horas = p?.timetable?.times;
            if (horas == null || horas.Count < 24) return false;
            return Enumerable.Range(0, g.Duration).Select(i => horas[(g.startHour + i) % 24]?.defName)
                .Any(nome => nome != null && nome != g.timeAssignmentDefName && !vivas.Contains(nome));
        }
    }

    [StaticConstructorOnStartup]
    public static class AgendaBetterPawnControl
    {
        static AgendaBetterPawnControl()
        {
            var tipo = AccessTools.TypeByName("BetterPawnControl.ScheduleManager");
            if (tipo == null) return;
            // The one-argument overload calls this one.
            var carregar = AccessTools.GetDeclaredMethods(tipo)
                .FirstOrDefault(m => m.Name == "LoadState" && m.GetParameters().Length == 3);
            if (carregar == null)
            {
                Log.Warning("[EscolaAutomatica] Better Pawn Control changed; class hours are only restored every few seconds.");
                return;
            }
            new Harmony("aurora.escolaautomatica.agenda").Patch(carregar,
                postfix: new HarmonyMethod(typeof(Agenda), nameof(Agenda.Repor)));
        }
    }
}
