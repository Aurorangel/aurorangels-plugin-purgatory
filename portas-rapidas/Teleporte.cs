using HarmonyLib;
using RimWorld;
using Verse;
using Verse.AI;

namespace PortasRapidas
{
    // After the Teleport Door research (mod akreedz.teleportdoor), crossing any of the player's doors
    // jumps the pawn to another of the player's doors when that makes the walk much shorter.
    public static class Teleporte
    {
        const int MinCellsLeft = 20; // shorter walks are not worth a path search
        const int Tries = 3;         // path searches per crossing, at most

        static ResearchProjectDef research;
        static AccessTools.FieldRef<Pawn_PathFollower, Pawn> pawnOf;
        static readonly AccessTools.FieldRef<Pawn_PathFollower, PawnPath> curPath =
            AccessTools.FieldRefAccess<Pawn_PathFollower, PawnPath>("curPath");

        public static void Apply(Harmony harmony)
        {
            pawnOf = AccessTools.FieldRefAccess<Pawn_PathFollower, Pawn>("pawn");
            harmony.Patch(AccessTools.Method(typeof(Pawn_PathFollower), "SetupMoveIntoNextCell"),
                postfix: new HarmonyMethod(typeof(Teleporte), nameof(Postfix)));
            research = DefDatabase<ResearchProjectDef>.GetNamedSilentFail("TeleportDoorResearch_TeleportDoor");
        }

        static void Postfix(Pawn_PathFollower __instance)
        {
            if (research == null || !__instance.Moving || curPath(__instance) == null) return;
            int left = curPath(__instance).NodesLeftCount;
            if (left < MinCellsLeft) return;

            Pawn pawn = pawnOf(__instance);
            // Same users as the real teleport door (tool users, not hostile), minus prisoners and animal handlers.
            if (!pawn.Spawned || !pawn.RaceProps.ToolUser || pawn.Faction == null || pawn.IsPrisoner) return;
            if (pawn.roping != null && pawn.roping.IsRopingOthers) return;
            var here = pawn.Position.GetEdifice(pawn.Map) as Building_Door;
            if (here == null || here.Faction == null || !here.Faction.IsPlayer) return;
            // Real teleport doors are handled by their own mod.
            if (here.GetType().Name == "Building_TeleportDoor") return;
            if (!research.IsFinished || pawn.HostileTo(Faction.OfPlayer)) return;

            Map map = pawn.Map;
            IntVec3 goal = __instance.Destination.Cell;
            // Only doors whose straight line to the goal is under 60% of the walk left can win.
            float limit = left * 0.6f;
            float limitSq = limit * limit;
            var near = new System.Collections.Generic.List<Building_Door>();
            foreach (var building in map.listerBuildings.allBuildingsColonist)
                if (building is Building_Door door && door != here && door.Position.DistanceToSquared(goal) < limitSq)
                    near.Add(door);
            if (near.Count == 0) return;
            near.Sort((a, b) => a.Position.DistanceToSquared(goal).CompareTo(b.Position.DistanceToSquared(goal)));

            int tried = 0;
            foreach (var door in near)
            {
                if (!door.PawnCanOpen(pawn) || door.IsForbidden(pawn)) continue;
                PawnPath path = map.pathFinder.FindPathNow(door.Position, __instance.Destination, pawn, null, peMode(__instance));
                bool better = path.Found && path.NodesLeftCount < left * 0.6f;
                path.ReleaseToPool();
                if (better)
                {
                    pawn.Position = door.Position;
                    pawn.Drawer.tweener.Notify_Teleported();
                    __instance.ResetToCurrentPosition(); // asks for a new path from the new door
                    return;
                }
                if (++tried >= Tries) return;
            }
        }

        static readonly AccessTools.FieldRef<Pawn_PathFollower, PathEndMode> peMode =
            AccessTools.FieldRefAccess<Pawn_PathFollower, PathEndMode>("peMode");
    }
}
