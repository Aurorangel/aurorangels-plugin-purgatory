using System.Linq;
using LifeLessons;
using ProgressionEducation;
using RimWorld;
using Verse;
using Verse.AI;

namespace EscolaAutomatica
{
    // In the hour before a class, sends its teacher to wait by the teacher desk or learning board.
    // The class itself is still started and run by Life Lessons or Progression: Education.
    public class WorkGiver_Ensinar : WorkGiver
    {
        public override Job NonScanJob(Pawn pawn)
        {
            var post = Post(pawn);
            if (post == null) return null;
            var map = pawn.Map;
            var cell = post.def.hasInteractionCell
                ? post.InteractionCell
                : GenAdj.CellsAdjacent8Way(post).FirstOrDefault(c => c.InBounds(map) && c.Standable(map));
            if (!cell.IsValid || !cell.InBounds(map) || !pawn.CanReach(cell, PathEndMode.OnCell, Danger.Some)) return null;
            if (pawn.Position != cell) return JobMaker.MakeJob(JobDefOf.Goto, cell);
            var wait = JobMaker.MakeJob(JobDefOf.Wait, cell);
            wait.expiryInterval = 250;
            wait.checkOverrideOnExpire = true;
            return wait;
        }

        static Thing Post(Pawn pawn)
        {
            var map = pawn.Map;
            if (map == null) return null;
            int hour = GenLocalDate.HourOfDay(map), next = (hour + 1) % 24;
            int today = GenLocalDate.DayOfQuadrum(map);

            var groups = EducationManager.Instance?.StudyGroups;
            if (groups != null)
                foreach (var g in groups)
                {
                    if (g.teacher != pawn || g.suspended || g.startHour != next) continue;
                    if (g.cancelledUntilTick > Find.TickManager.TicksGame + 2500) continue;
                    var board = g.classroom?.LearningBoard?.parent;
                    if (board != null && board.Spawned && board.Map == map) return board;
                }

            foreach (var building in map.listerBuildings.allBuildingsColonist)
            {
                var station = building.TryGetComp<TeachingManagerComp>();
                var schedule = station?.Schedule;
                if (schedule == null || station.ActiveClass != null) continue;
                var plan = schedule[next == 0 ? (today + 1) % schedule.Count : today][next];
                if (plan != null && plan.teacher == pawn && schedule[today][hour] != plan) return building;
            }
            return null;
        }
    }
}
