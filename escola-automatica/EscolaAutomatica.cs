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
        public bool life = true, progression = true, peSkills = true, peProfs = true, faltas = true, profsFirst = true;
        public int lifeStart = 9, lifeHours = 3, peStart = 14, peHours = 3, maxStudents = 6, target = 20, goal = 10;
        public bool extra = true;
        public int extraStart = 17, extraHours = 3;

        public override void ExposeData()
        {
            Scribe_Values.Look(ref life, "life", true);
            Scribe_Values.Look(ref progression, "progression", true);
            Scribe_Values.Look(ref peSkills, "peSkills", true);
            Scribe_Values.Look(ref peProfs, "peProfs", true);
            Scribe_Values.Look(ref faltas, "faltas", true);
            Scribe_Values.Look(ref profsFirst, "profsFirst", true);
            Scribe_Values.Look(ref lifeStart, "lifeStart", 9);
            Scribe_Values.Look(ref lifeHours, "lifeHours", 3);
            Scribe_Values.Look(ref peStart, "peStart", 14);
            Scribe_Values.Look(ref peHours, "peHours", 3);
            Scribe_Values.Look(ref maxStudents, "maxStudents", 6);
            Scribe_Values.Look(ref target, "target", 20);
            Scribe_Values.Look(ref goal, "goal", 10);
            Scribe_Values.Look(ref extra, "extra", true);
            Scribe_Values.Look(ref extraStart, "extraStart", 17);
            Scribe_Values.Look(ref extraHours, "extraHours", 3);
        }

        public List<int> LifeBlock => Enumerable.Range(lifeStart, lifeHours).Select(h => h % 24).ToList();

        // The two rooms never share an hour: an overlapping block moves to right after Life Lessons.
        public int PeStart => life && Enumerable.Range(peStart, peHours).Any(h => LifeBlock.Contains(h % 24))
            ? (lifeStart + lifeHours) % 24
            : peStart;

        // The extra block moves forward past the two other blocks; -1 when the day has no room for it.
        public int ExtraStart
        {
            get
            {
                var used = new HashSet<int>(life ? LifeBlock : new List<int>());
                used.UnionWith(Enumerable.Range(PeStart, peHours).Select(h => h % 24));
                for (int i = 0; i < 24; i++)
                {
                    int start = (extraStart + i) % 24;
                    if (!Enumerable.Range(start, extraHours).Any(h => used.Contains(h % 24))) return start;
                }
                return -1;
            }
        }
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
            settings.target = Slider(list, Txt.T("Skill classes take each student up to level: ", "Aulas de habilidade levam cada aluno até o nível: "), settings.target, 5, 20);
            // Same range as the Semester goal slider of Progression: Education (1,000 to 100,000).
            settings.goal = Slider(list, Txt.T("XP goal of each skill class (thousands): ", "Meta de XP de cada turma de habilidade (em milhares): "), settings.goal, 1, 100);
            list.CheckboxLabeled(Txt.T("Proficiency classes (weapons, vehicles, speech)", "Aulas de proficiência (armas, veículos, fala)"), ref settings.peProfs);
            list.CheckboxLabeled(Txt.T("Proficiencies first, even for a single student (skills come after)", "Proficiências primeiro, mesmo para um aluno só (habilidades depois)"), ref settings.profsFirst);
            list.CheckboxLabeled(Txt.T("Start classes without students who cannot come", "Começar a aula sem o aluno que não pode vir"), ref settings.faltas);
            settings.peStart = Slider(list, Txt.T("Starts at (h): ", "Começa às (h): "), settings.peStart, 0, 23);
            settings.peHours = Slider(list, Txt.T("Length (h): ", "Duração (h): "), settings.peHours, 1, 6);
            if (settings.progression && settings.PeStart != settings.peStart)
                list.Label(Txt.T("Clashes with the Life Lessons hours: this class will start at ", "Bate com o horário do Life Lessons: esta aula vai começar às ") + settings.PeStart + "h.");
            list.CheckboxLabeled(Txt.T("Extra skill class each day, for students with no proficiency left to learn", "Aula de habilidade extra por dia, para quem já não tem proficiência para aprender"), ref settings.extra);
            settings.extraStart = Slider(list, Txt.T("Extra class starts at (h): ", "Aula extra começa às (h): "), settings.extraStart, 0, 23);
            settings.extraHours = Slider(list, Txt.T("Extra class length (h): ", "Duração da aula extra (h): "), settings.extraHours, 1, 6);
            if (settings.progression && settings.extra && settings.ExtraStart != settings.extraStart)
                list.Label(Txt.T("Clashes with another class block: the extra class will start at ", "Bate com outro horário de aula: a aula extra vai começar às ") + settings.ExtraStart + "h.");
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

        // Markers in the class name, so nothing of ours has to go into the save.
        const string Extra = " +", Pausa = " ||";

        static bool IsExtra(StudyGroup g) => g.className.EndsWith(Extra) || g.className.EndsWith(Extra + Pausa);

        static List<int> Hours(int start, int length) => Enumerable.Range(start, length).Select(h => h % 24).ToList();

        static bool Overlaps(StudyGroup g, List<int> hours) =>
            Enumerable.Range(0, g.Duration).Any(i => hours.Contains((g.startHour + i) % 24));

        static bool InClass(StudyGroup g) => Overlaps(g, new List<int> { GenLocalDate.HourOfDay(g.Map) });

        // True while every member can still be in this class (being away for a while is fine).
        static bool StillValid(StudyGroup g)
        {
            if (g.teacher == null || g.teacher.Dead || !g.teacher.IsColonist || g.students.Count == 0) return false;
            if (!g.subjectLogic.IsTeacherQualified(g.teacher)) return false;
            if (!g.students.All(p => p != null && !p.Dead && p.IsColonist && Wants(g, p))) return false;
            // The extra class is only for who has no proficiency left to learn.
            return !IsExtra(g) || g.Map == null || !g.students.Any(Pending(g.classroom, People(g.Map)).Contains);
        }

        static bool Wants(StudyGroup g, Pawn p)
        {
            if (!g.subjectLogic.IsStudentQualified(p)) return false;
            var skill = (g.subjectLogic as SkillClassLogic)?.SkillFocus;
            return skill == null || p.skills.GetSkill(skill).Level < S.target;
        }

        // Who still has a proficiency that some colonist can teach them in this room now.
        // Nobody teaches it, they cannot learn it, no bench or no research: it does not count.
        static HashSet<Pawn> Pending(Classroom room, List<Pawn> people)
        {
            var pending = new HashSet<Pawn>();
            if (!S.profsFirst || !S.peProfs) return pending;
            foreach (var g in Proficiencies(room, S.PeStart, S.peHours))
            {
                if (g.subjectLogic.BenchCount < 1) continue;
                var teachers = people.Where(p => g.subjectLogic.IsTeacherQualified(p)).ToList();
                pending.UnionWith(people.Where(p => teachers.Any(t => t != p) && g.subjectLogic.IsStudentQualified(p)));
            }
            return pending;
        }

        static void Remove(StudyGroup g)
        {
            g.CancelClass();
            EducationManager.Instance.RemoveStudyGroup(g);
        }

        static void Close(StudyGroup g)
        {
            Remove(g);
            Say(Txt.T("class \"", "turma \"") + g.className.Substring(Marca.Length) + Txt.T("\" closed.", "\" encerrada."));
        }

        // One active class per room and hour.
        static bool RoomTaken(Classroom room, List<int> hours, StudyGroup except) => EducationManager.Instance.StudyGroups
            .Any(g => g != except && g.classroom == room && !g.suspended && Overlaps(g, hours));

        void ProgressionClasses()
        {
            var manager = EducationManager.Instance;
            foreach (var g in manager.StudyGroups.Where(g => g.className.StartsWith(Marca)).ToList())
            {
                bool extra = IsExtra(g);
                int start = extra ? S.ExtraStart : S.PeStart, length = extra ? S.extraHours : S.peHours;
                var enabled = S.progression && (!extra || (S.extra && start >= 0))
                    && (g.subjectLogic is SkillClassLogic ? S.peSkills : S.peProfs);
                if (!enabled || !StillValid(g)) { Close(g); continue; }
                // The slider also changes classes already running.
                if (g.subjectLogic is SkillClassLogic) g.semesterGoal = S.goal * 1000;
                bool allDown = g.students.All(p => p.Downed);
                if (g.suspended)
                {
                    // Only the ones paused here come back; a class the player suspended stays so.
                    if (!g.className.EndsWith(Pausa) || allDown || RoomTaken(g.classroom, Hours(start, length), g)) continue;
                    g.className = g.className.Substring(0, g.className.Length - Pausa.Length);
                    g.suspended = false;
                    g.startHour = start;
                    g.endHour = (start + length - 1) % 24;
                    TimeAssignmentUtility.ApplyScheduleToPawns(g, g.AllParticipants);
                }
                else if (allDown && g.Map != null && !InClass(g))
                {
                    // Nobody can come: free the room, keeping any progress already made.
                    if (g.currentProgress <= 0f) { Close(g); continue; }
                    TimeAssignmentUtility.ClearScheduleFromPawns(g, g.AllParticipants);
                    g.suspended = true;
                    if (!g.className.EndsWith(Pausa)) g.className += Pausa;
                }
                else if (g.startHour != start || g.endHour != (start + length - 1) % 24)
                {
                    TimeAssignmentUtility.ClearScheduleFromPawns(g, g.AllParticipants);
                    g.startHour = start;
                    g.endHour = (start + length - 1) % 24;
                    TimeAssignmentUtility.ApplyScheduleToPawns(g, g.AllParticipants);
                }
            }
            if (!S.progression) return;

            foreach (var room in manager.Classrooms.ToList())
            {
                var map = room.LearningBoard?.parent?.Map;
                if (map == null || !EducationUtility.HasBellOnMap(map, false)) continue;
                Fill(room, map, S.PeStart, S.peHours, false);
                if (S.extra && S.peSkills && S.ExtraStart >= 0) Fill(room, map, S.ExtraStart, S.extraHours, true);
            }
        }

        static void Fill(Classroom room, Map map, int start, int length, bool extra)
        {
            var manager = EducationManager.Instance;
            var hours = Hours(start, length);
            var old = manager.StudyGroups.FirstOrDefault(g => g.classroom == room && !g.suspended
                && g.className.StartsWith(Marca) && IsExtra(g) == extra);
            if (RoomTaken(room, hours, old)) return;
            // A skill class gives way, between classes, to a proficiency that became possible.
            if (old != null && (extra || !S.profsFirst || !(old.subjectLogic is SkillClassLogic) || InClass(old))) return;

            var taken = BusyByPlayer(hours);
            foreach (var g in manager.StudyGroups.Where(g => g != old && !g.suspended && g.className.StartsWith(Marca) && Overlaps(g, hours)))
                taken.UnionWith(g.AllParticipants);
            var free = People(map).Where(p => !taken.Contains(p) && p.timetable != null).ToList();
            // The extra block never takes anyone out of bed.
            if (extra) free.RemoveAll(p => hours.Any(h => p.timetable.times[h] == TimeAssignmentDefOf.Sleep));

            var best = Choose(room, free, Pending(room, People(map)), start, length, !extra && S.peProfs, S.peSkills);
            if (best == null || (old != null && !(best.subjectLogic is ProficiencyClassLogic))) return;
            if (old != null) Close(old);

            best.id = manager.GetNextStudyGroupId();
            best.timeAssignmentDefName = "PE_DynamicClass_" + best.GetUniqueLoadID();
            best.className = Marca + best.subjectLogic.LabelFocus + " (" + best.teacher.LabelShortCap + ")" + (extra ? Extra : "");
            manager.AddStudyGroup(best);
            TimeAssignmentUtility.GenerateTimeAssignmentDef(best);
            EducationManager.ApplyScheduleToPawns(best);
            Say(best.teacher.LabelShortCap + Txt.T(" will teach ", " vai dar aula de ") + best.subjectLogic.LabelFocus + Txt.T(" to ", " para ")
                + best.students.Count + Txt.T(" student(s) at ", " aluno(s) às ") + best.startHour + "h.");
        }

        static StudyGroup Probe(Classroom room, int goal, int start, int length)
        {
            var g = new StudyGroup();
            g.students = new List<Pawn>();
            g.classroom = room;
            g.semesterGoal = goal;
            g.startHour = start;
            g.endHour = (start + length - 1) % 24;
            return g;
        }

        static IEnumerable<StudyGroup> Proficiencies(Classroom room, int start, int length)
        {
            foreach (var track in DefDatabase<PEDef>.AllDefsListForReading)
            {
                if (!ProficiencyUtility.IsTrackEnabled(track)) continue;
                for (int i = 1; i < track.tiers.Count; i++)
                {
                    var g = Probe(room, track.tiers[i].semesterGoal, start, length);
                    g.subjectLogic = new ProficiencyClassLogic(g) { proficiencyTrack = track, targetTier = track.tiers[i] };
                    if (g.subjectLogic.IsEnabled) yield return g;
                }
            }
        }

        static IEnumerable<StudyGroup> Skills(Classroom room, int start, int length)
        {
            foreach (var skill in DefDatabase<SkillDef>.AllDefsListForReading)
            {
                var g = Probe(room, S.goal * 1000, start, length);
                g.subjectLogic = new SkillClassLogic(g) { SkillFocus = skill };
                yield return g;
            }
        }

        // Most students wins; then proficiencies (they end), then the weakest group.
        static StudyGroup Choose(Classroom room, List<Pawn> free, HashSet<Pawn> pending, int start, int length, bool profs, bool skills)
        {
            StudyGroup best = null;
            int bestCount = 0;
            float bestRank = 0f;
            var subjects = Enumerable.Empty<StudyGroup>();
            if (profs) subjects = Proficiencies(room, start, length);
            if (skills) subjects = subjects.Concat(Skills(room, start, length));
            foreach (var g in subjects)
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
                var pupils = free.Where(p => p != teacher && !p.Downed && Wants(g, p) && (skill == null || !pending.Contains(p)))
                    .OrderBy(p => skill == null ? 0 : p.skills.GetSkill(skill).Level)
                    .Take(seats).ToList();
                if (pupils.Count == 0) continue;
                float rank = skill == null ? 1000f : -(float)pupils.Average(p => p.skills.GetSkill(skill).Level);
                // A proficiency (rank 1000) beats any skill class when it has priority.
                bool wins = S.profsFirst && best != null && (skill == null) != (bestRank >= 1000f)
                    ? skill == null
                    : pupils.Count > bestCount || (pupils.Count == bestCount && rank > bestRank);
                if (best != null && !wins) continue;
                g.students = pupils;
                best = g;
                bestCount = pupils.Count;
                bestRank = rank;
            }
            return best;
        }
    }
}
