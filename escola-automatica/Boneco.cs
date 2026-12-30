// AI 辅助生成
using System.Linq;
using HarmonyLib;
using ProgressionEducation;
using RimWorld;
using Verse;

namespace EscolaAutomatica
{
    // Progression: Education tells the student to stand ON a station without an interaction spot.
    // The VFE training dummy is solid, so no student ever got a class job. On a punching bag they
    // did stand on it, but a melee class only counts students standing NEXT to their station.
    [StaticConstructorOnStartup]
    public static class Boneco
    {
        static Boneco()
        {
            // The archery station is 1x5 with the student spot inside it: a melee class never counts
            // a student there (not next to it), so it stops being a melee station.
            foreach (var bench in SkillDefOf.Melee.modExtensions?.OfType<SkillBuildingRequirement>()
                ?? Enumerable.Empty<SkillBuildingRequirement>())
                bench.requiredBuildings.RemoveAll(d => d.defName == "VFEM2_ArcheryTarget");
            new Harmony("aurora.escolaautomatica.boneco").Patch(
                AccessTools.Method(typeof(JobDriver_AttendClass), nameof(JobDriver_AttendClass.DeskSpotForStudent)),
                postfix: new HarmonyMethod(typeof(Boneco), nameof(BesideSolidStation)));
        }

        static void BesideSolidStation(Thing desk, ref IntVec3 __result)
        {
            var map = desk?.Map;
            if (map == null) return;
            bool onTop = __result == desk.Position
                && (desk.def.defName == "Joy_PunchingBag" || desk.def.defName == "PE_StrikingBoard");
            if (!onTop && !__result.Impassable(map)) return;
            var side = desk.Rotation.FacingCell;
            // Front first, then clockwise.
            for (int i = 0; i < 4; i++, side = side.RotatedBy(Rot4.East))
            {
                var cell = desk.Position + side;
                if (cell.InBounds(map) && cell.Standable(map) && cell.GetEdifice(map) == null)
                {
                    __result = cell;
                    return;
                }
            }
        }
    }
}
