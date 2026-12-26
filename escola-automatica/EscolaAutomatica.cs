// AI 辅助生成
// Creates and keeps classes for Life Lessons and Progression: Education on its own.
// Auto classes are the ones whose name starts with Marca; anything else is left alone.
// The mod saves no data of its own, so removing it leaves only ordinary classes.
using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using LifeLessons;
using ProgressionEducation;
using RimWorld;
using UnityEngine;
using Verse;
using PEDef = ProgressionEducation.ProficiencyDef;
using LLDef = LifeLessons.ProficiencyDef;

namespace EscolaAutomatica
{
    public class Settings : ModSettings
    {
        public bool life = true, progression = true, peSkills = true, peProfs = true, faltas = true;
        public int lifeStart = 9, lifeHours = 3, peStart = 14, peHours = 3, maxStudents = 6;

        public override void ExposeData()
        {
            Scribe_Values.Look(ref life, "life", true);
            Scribe_Values.Look(ref progression, "progression", true);
            Scribe_Values.Look(ref peSkills, "peSkills", true);
            Scribe_Values.Look(ref peProfs, "peProfs", true);
            Scribe_Values.Look(ref faltas, "faltas", true);
            Scribe_Values.Look(ref lifeStart, "lifeStart", 9);
            Scribe_Values.Look(ref lifeHours, "lifeHours", 3);
            Scribe_Values.Look(ref peStart, "peStart", 14);
            Scribe_Values.Look(ref peHours, "peHours", 3);
            Scribe_Values.Look(ref maxStudents, "maxStudents", 6);
        }

        public List<int> LifeBlock => Enumerable.Range(lifeStart, lifeHours).Select(h => h % 24).ToList();

        // The two rooms never share an hour: an overlapping block moves to right after Life Lessons.
        public int PeStart => life && Enumerable.Range(peStart, peHours).Any(h => LifeBlock.Contains(h % 24))
            ? (lifeStart + lifeHours) % 24
            : peStart;
    }

    public class EscolaMod : Mod
    {
        internal static Settings settings;

        public EscolaMod(ModContentPack content) : base(content)
        {
            settings = GetSettings<Settings>();
        }

        public override string SettingsCategory() => Txt.T("Auto School", "Escola Automática");

        static int Slider(Listing_Standard list, string label, int value, int min, int max)
        {
            list.Label(label + value);
            return Mathf.RoundToInt(list.Slider(value, min, max));
        }

        public override void DoSettingsWindowContents(Rect inRect)
        {
            var list = new Listing_Standard();
            list.Begin(inRect);
            list.Label(Txt.T("Changes apply at the next in-game hour. Automatic classes have \"[Auto]\" in their name.", "As mudanças valem na próxima hora do jogo. Turmas automáticas têm \"[Auto]\" no nome."));
            list.CheckboxLabeled(Txt.T("Life Lessons (teacher desk)", "Life Lessons (mesa do professor)"), ref settings.life);
            settings.lifeStart = Slider(list, Txt.T("Starts at (h): ", "Começa às (h): "), settings.lifeStart, 0, 23);
            settings.lifeHours = Slider(list, Txt.T("Length (h): ", "Duração (h): "), settings.lifeHours, 1, 6);
            list.GapLine();
            list.CheckboxLabeled(Txt.T("Progression: Education (learning board, bell and desks)", "Progression: Education (lousa, sino e carteiras)"), ref settings.progression);
            list.CheckboxLabeled(Txt.T("Skill classes", "Aulas de habilidade"), ref settings.peSkills);
            list.CheckboxLabeled(Txt.T("Proficiency classes (weapons, vehicles, speech)", "Aulas de proficiência (armas, veículos, fala)"), ref settings.peProfs);
            list.CheckboxLabeled(Txt.T("Hold the proficiency class even if a student is missing", "A aula de proficiência acontece mesmo se algum aluno faltar"), ref settings.faltas);
            settings.peStart = Slider(list, Txt.T("Starts at (h): ", "Começa às (h): "), settings.peStart, 0, 23);
            settings.peHours = Slider(list, Txt.T("Length (h): ", "Duração (h): "), settings.peHours, 1, 6);
            if (settings.progression && settings.PeStart != settings.peStart)
                list.Label(Txt.T("Clashes with the Life Lessons hours: this class will start at ", "Bate com o horário do Life Lessons: esta aula vai começar às ") + settings.PeStart + "h.");
            list.GapLine();
            settings.maxStudents = Slider(list, Txt.T("Maximum students per class: ", "Máximo de alunos por turma: "), settings.maxStudents, 1, 15);
            list.End();
        }
    }

    public class Escola : GameComponent
    {
        const string Marca = "[Auto] ";
        static readonly FieldInfo StationSchedule = typeof(TeachingManagerComp)
            .GetField("schedule", BindingFlags.Instance | BindingFlags.NonPublic);

        public Escola(Game game) { }

        static Settings S => EscolaMod.settings;

        // Half an hour away from the hourly check of Life Lessons.
        public override void GameComponentTick()
        {
            if (GenTicks.TicksAbs % 2500 != 1250) return;
            try { LifeLessonsClasses(); }
            catch (Exception e) { Log.ErrorOnce("[EscolaAutomatica] Life Lessons: " + e, 847201); }
            try { ProgressionClasses(); }
            catch (Exception e) { Log.ErrorOnce("[EscolaAutomatica] Progression: " + e, 847202); }
        }

        static void Say(string text) => Messages.Message(Txt.T("Auto school: ", "Escola automática: ") + text, MessageTypeDefOf.NeutralEvent, false);

        static List<Pawn> People(Map map) => map.mapPawns.FreeColonistsSpawned
            .Where(p => !p.DevelopmentalStage.Baby() && !p.DevelopmentalStage.Newborn()).ToList();

        // Who is already taken by a class the player made, in any of these hours.
        static HashSet<Pawn> BusyByPlayer(List<int> hours)
        {
            var busy = new HashSet<Pawn>();
            foreach (var g in EducationManager.Instance.StudyGroups)
            {
                if (g.suspended || g.className.StartsWith(Marca)) continue;
                if (Enumerable.Range(0, g.Duration).Any(i => hours.Contains((g.startHour + i) % 24)))
                    busy.UnionWith(g.AllParticipants);
            }
            foreach (var schedule in Current.Game.GetComponent<LifeLessonsData>().schedules)
            {
                if (schedule.name.StartsWith(Marca)) continue;
                for (int day = 0; day < schedule.Count; day++)
                    foreach (var hour in hours)
                    {
                        var plan = schedule[day][hour];
                        if (plan == null) continue;
                        busy.UnionWith(plan.Students);
                        if (plan.teacher != null) busy.Add(plan.teacher);
                    }
            }
            return busy;
        }

        // ---------- Life Lessons ----------

        class Choice
        {
            public Pawn teacher;
            public LLDef subject;
            public List<Pawn> students;
            public int teachable;
        }

        // Teacher: knows the most things others can learn now. Subject: the one most people can learn.
        static Choice Choose(List<Pawn> free)
        {
            var comps = free.Where(p => p.TryGetComp<ProficiencyComp>() != null)
                .ToDictionary(p => p, p => p.TryGetComp<ProficiencyComp>());
            var defs = DefDatabase<LLDef>.AllDefsListForReading.Where(d => d.canBeTaughtInClass).ToList();
            Choice best = null;
            float bestSkill = -1f;
            foreach (var teacher in comps.Keys)
            {
                float factor = LearningUtil.CalculateTeacherEffectivenessFactor(teacher);
                if (factor <= 0f) continue;
                var knows = comps[teacher].CompletedProficiencies;
                var options = defs.Where(knows.Contains)
                    .Select(d => new { d, pupils = comps.Keys.Where(p => p != teacher && comps[p].CanLearn(d)).ToList() })
                    .Where(x => x.pupils.Count > 0)
                    .OrderByDescending(x => Math.Min(x.pupils.Count, S.maxStudents))
                    .ThenBy(x => x.d.costPractical + x.d.costTheoretical)
                    .ThenBy(x => x.d.defName)
                    .ToList();
                if (options.Count == 0) continue;
                float skill = factor * (1 + teacher.skills.GetSkill(SkillDefOf.Intellectual).Level);
                if (best != null && (options.Count < best.teachable || (options.Count == best.teachable && skill <= bestSkill)))
                    continue;
                var pick = options[0];
                best = new Choice
                {
                    teacher = teacher,
                    subject = pick.d,
                    teachable = options.Count,
                    students = pick.pupils.OrderBy(p => comps[p].CompletedProficiencies.Count).Take(S.maxStudents).ToList()
                };
                bestSkill = skill;
            }
            return best;
        }

        void LifeLessonsClasses()
        {
            var data = Current.Game.GetComponent<LifeLessonsData>();
            var stations = Find.Maps.Where(m => m.IsPlayerHome || m.mapPawns.FreeColonistsSpawnedCount > 0)
                .SelectMany(m => m.listerBuildings.allBuildingsColonist)
                .Select(b => b.TryGetComp<TeachingManagerComp>())
                .Where(c => c != null)
                .OrderBy(c => c.parent.thingIDNumber)
                .ToList();
            var taken = BusyByPlayer(S.LifeBlock);
            var kept = new HashSet<ClassSchedule>();

            foreach (var station in stations)
            {
                var schedule = station.Schedule;
                if (schedule != null && !schedule.name.StartsWith(Marca)) continue; // the player's own
                if (!S.life) continue;

                var plan = schedule == null ? null : data.lessonPlans.Find(p => p.planName == schedule.name);
                if (station.ActiveClass != null)
                {
                    // Never change a class in progress.
                    kept.Add(schedule);
                    if (plan != null) { taken.UnionWith(plan.Students); taken.Add(plan.teacher); }
                    continue;
                }

                var choice = Choose(People(station.parent.Map).Where(p => !taken.Contains(p)).ToList());
                if (choice == null) continue;

                if (plan == null)
                {
                    var name = Marca + station.parent.thingIDNumber;
                    plan = data.lessonPlans.Find(p => p.planName == name);
                    if (plan == null)
                    {
                        plan = LessonPlan.Create();
                        plan.planName = name;
                        data.lessonPlans.Add(plan);
                    }
                    schedule = data.schedules.Find(x => x.name == name);
                    if (schedule == null)
                    {
                        schedule = ClassSchedule.Create();
                        schedule.name = name;
                        data.schedules.Add(schedule);
                    }
                    StationSchedule.SetValue(station, schedule);
                    schedule.RegisterBuilding((Building)station.parent);
                    Say(choice.teacher.LabelShortCap + Txt.T(" will teach ", " vai dar aula de ") + choice.subject.label + ".");
                }

                plan.teacher = choice.teacher;
                plan.Students = choice.students;
                plan.Proficiencies = new List<LLDef> { choice.subject };
                var block = S.LifeBlock;
                for (int day = 0; day < schedule.Count; day++)
                    for (int hour = 0; hour < 24; hour++)
                        schedule[day][hour] = block.Contains(hour) ? plan : null;

                taken.Add(choice.teacher);
                taken.UnionWith(choice.students);
                kept.Add(schedule);
            }

            // Drop auto classes with nothing left to teach, no station, or the option turned off.
            foreach (var schedule in data.schedules.Where(x => x.name.StartsWith(Marca) && !kept.Contains(x)).ToList())
            {
                var users = stations.Where(c => c.Schedule == schedule).ToList();
                if (users.Any(c => c.ActiveClass != null)) continue;
                foreach (var c in users) StationSchedule.SetValue(c, null);
                foreach (var plan in data.lessonPlans.Where(p => p.planName == schedule.name).ToList())
                {
                    plan.PurgeLessonPlan();
                    data.lessonPlans.Remove(plan);
                }
                data.schedules.Remove(schedule);
                Say(Txt.T("Life Lessons class closed (nothing to teach, no desk, or turned off).", "turma do Life Lessons encerrada (nada para ensinar, sem mesa ou desligada)."));
            }
        }

        // ---------- Progression: Education ----------

        static bool SameHours(StudyGroup g) => g.startHour == S.PeStart && g.endHour == (S.PeStart + S.peHours - 1) % 24;

        // True while every member can still be in this class (being away for a while is fine).
        static bool StillValid(StudyGroup g)
        {
            if (g.teacher == null || g.teacher.Dead || !g.teacher.IsColonist || g.students.Count == 0) return false;
            if (!g.subjectLogic.IsTeacherQualified(g.teacher)) return false;
            return g.students.All(p => p != null && !p.Dead && p.IsColonist && Wants(g, p));
        }

        static bool Wants(StudyGroup g, Pawn p)
        {
            if (!g.subjectLogic.IsStudentQualified(p)) return false;
            var skill = (g.subjectLogic as SkillClassLogic)?.SkillFocus;
            return skill == null || p.skills.GetSkill(skill).Level < g.teacher.skills.GetSkill(skill).Level;
        }

        static void Remove(StudyGroup g)
        {
            g.CancelClass();
            EducationManager.Instance.RemoveStudyGroup(g);
        }

        void ProgressionClasses()
        {
            var manager = EducationManager.Instance;
            foreach (var g in manager.StudyGroups.Where(g => g.className.StartsWith(Marca)).ToList())
            {
                var enabled = S.progression && (g.subjectLogic is SkillClassLogic ? S.peSkills : S.peProfs);
                if (!enabled || !StillValid(g))
                {
                    Remove(g);
                    Say(Txt.T("class \"", "turma \"") + g.className.Substring(Marca.Length) + Txt.T("\" closed.", "\" encerrada."));
                }
                else if (!SameHours(g) && !g.suspended)
                {
                    TimeAssignmentUtility.ClearScheduleFromPawns(g, g.AllParticipants);
                    g.startHour = S.PeStart;
                    g.endHour = (S.PeStart + S.peHours - 1) % 24;
                    TimeAssignmentUtility.ApplyScheduleToPawns(g, g.AllParticipants);
                }
            }
            if (!S.progression) return;

            var hours = Enumerable.Range(S.PeStart, S.peHours).Select(h => h % 24).ToList();
            foreach (var room in manager.Classrooms.ToList())
            {
                var map = room.LearningBoard?.parent?.Map;
                if (map == null || !EducationUtility.HasBellOnMap(map, false)) continue;
                // One class per room and hour, the player's classes first.
                if (manager.StudyGroups.Any(g => g.classroom == room && (g.className.StartsWith(Marca)
                    || (!g.suspended && Enumerable.Range(0, g.Duration).Any(i => hours.Contains((g.startHour + i) % 24))))))
                    continue;

                var taken = BusyByPlayer(hours);
                foreach (var g in manager.StudyGroups.Where(g => g.className.StartsWith(Marca)))
                    taken.UnionWith(g.AllParticipants);
                Create(room, People(map).Where(p => !taken.Contains(p) && p.timetable != null).ToList());
            }
        }

        static StudyGroup Probe(Classroom room, int goal)
        {
            var g = new StudyGroup();
            g.students = new List<Pawn>();
            g.classroom = room;
            g.semesterGoal = goal;
            g.startHour = S.PeStart;
            g.endHour = (S.PeStart + S.peHours - 1) % 24;
            return g;
        }

        static IEnumerable<StudyGroup> Subjects(Classroom room)
        {
            if (S.peProfs)
                foreach (var track in DefDatabase<PEDef>.AllDefsListForReading)
                {
                    if (!ProficiencyUtility.IsTrackEnabled(track)) continue;
                    for (int i = 1; i < track.tiers.Count; i++)
                    {
                        var g = Probe(room, track.tiers[i].semesterGoal);
                        g.subjectLogic = new ProficiencyClassLogic(g) { proficiencyTrack = track, targetTier = track.tiers[i] };
                        if (g.subjectLogic.IsEnabled) yield return g;
                    }
                }
            if (S.peSkills)
                foreach (var skill in DefDatabase<SkillDef>.AllDefsListForReading)
                {
                    var g = Probe(room, 10000);
                    g.subjectLogic = new SkillClassLogic(g) { SkillFocus = skill };
                    yield return g;
                }
        }

        // Most students wins; then proficiencies (they end), then the weakest group.
        static void Create(Classroom room, List<Pawn> free)
        {
            StudyGroup best = null;
            int bestCount = 0;
            float bestRank = 0f;
            foreach (var g in Subjects(room))
            {
                int seats = Math.Min(g.subjectLogic.BenchCount, S.maxStudents);
                if (seats < 1) continue;
                var skill = (g.subjectLogic as SkillClassLogic)?.SkillFocus;
                var teachers = free.Where(p => g.subjectLogic.IsTeacherQualified(p))
                    .OrderByDescending(p => g.subjectLogic.CalculateTeacherScore(p))
                    .ThenByDescending(p => skill == null ? 0 : p.skills.GetSkill(skill).Level);
                var teacher = teachers.FirstOrDefault();
                if (teacher == null) continue;
                g.teacher = teacher;
                var pupils = free.Where(p => p != teacher && Wants(g, p))
                    .OrderBy(p => skill == null ? 0 : p.skills.GetSkill(skill).Level)
                    .Take(seats).ToList();
                if (pupils.Count == 0) continue;
                float rank = skill == null ? 1000f : -(float)pupils.Average(p => p.skills.GetSkill(skill).Level);
                if (pupils.Count < bestCount || (pupils.Count == bestCount && rank <= bestRank)) continue;
                g.students = pupils;
                best = g;
                bestCount = pupils.Count;
                bestRank = rank;
            }
            if (best == null) return;

            var manager = EducationManager.Instance;
            best.id = manager.GetNextStudyGroupId();
            best.timeAssignmentDefName = "PE_DynamicClass_" + best.GetUniqueLoadID();
            best.className = Marca + best.subjectLogic.LabelFocus + " (" + best.teacher.LabelShortCap + ")";
            manager.AddStudyGroup(best);
            TimeAssignmentUtility.GenerateTimeAssignmentDef(best);
            EducationManager.ApplyScheduleToPawns(best);
            Say(best.teacher.LabelShortCap + Txt.T(" will teach ", " vai dar aula de ") + best.subjectLogic.LabelFocus + Txt.T(" to ", " para ")
                + best.students.Count + Txt.T(" student(s) at ", " aluno(s) às ") + best.startHour + "h.");
        }
    }
}
