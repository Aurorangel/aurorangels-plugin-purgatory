using System.Linq;
using HarmonyLib;
using ProgressionEducation;
using RimWorld;
using Verse;

namespace EscolaAutomatica
{
    // A Progression: Education proficiency class only advances with every student present (a skill
    // class starts only after the teacher waited two hours for the missing one),
    // and No Wasted Education cancels it for the day when one of them is downed.
    // Life Lessons already goes on without the missing students.
    [StaticConstructorOnStartup]
    public static class Faltas
    {
        static Faltas()
        {
            var harmony = new Harmony("aurora.escolaautomatica");
            harmony.Patch(AccessTools.Method(typeof(StudyGroup), nameof(StudyGroup.ClassIsActive)),
                postfix: new HarmonyMethod(typeof(Faltas), nameof(StartWithoutAbsent)));

            var noWasted = AccessTools.TypeByName("NoWastedEducation.StudyGroup_ValidateClassStatus_Patch");
            if (noWasted != null)
                harmony.Patch(AccessTools.Method(noWasted, "Postfix"),
                    prefix: new HarmonyMethod(typeof(Faltas), nameof(SkipNoWastedCancel)));
        }

        static bool SkipNoWastedCancel() => !EscolaMod.settings.faltas;

        // Start at once when everyone able to come is in place; otherwise after the same wait
        // Progression uses for skill classes. Someone has to be there.
        static void StartWithoutAbsent(StudyGroup __instance, ref bool __result)
        {
            var group = __instance;
            if (__result || !EscolaMod.settings.faltas || !(group.subjectLogic is ProficiencyClassLogic || group.subjectLogic is SkillClassLogic)) return;
            if (!group.students.Any(group.IsStudentPresentAndAttending)) return;
            __result = group.teacher?.jobs?.curDriver is JobDriver_Teach { waitingTicks: >= StudyGroup.MaxTeacherWaitingTicks }
                || group.students.All(p => group.IsStudentPresentAndAttending(p) || CannotCome(p, group));
        }

        static bool CannotCome(Pawn p, StudyGroup group) =>
            !GatheringsUtility.PawnCanStartOrContinueGathering(p)
            || HealthAIUtility.ShouldSeekMedicalRest(p)
            || p.Map != group.Map;
    }
}
