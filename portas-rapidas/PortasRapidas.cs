using System.Collections.Generic;
using System.Reflection.Emit;
using HarmonyLib;
using RimWorld;
using Verse;

namespace PortasRapidas
{
    // After the autodoor research, the player's unpowered doors open like a powered autodoor.
    [StaticConstructorOnStartup]
    public static class Patch
    {
        static readonly ThingDef Autodoor = DefDatabase<ThingDef>.GetNamedSilentFail("Autodoor");
        static readonly ResearchProjectDef Fallback = DefDatabase<ResearchProjectDef>.GetNamedSilentFail("Autodoors");

        static Patch()
        {
            var harmony = new Harmony("local.autodoorupgrade");
            Apply(harmony);
            Teleporte.Apply(harmony);
        }

        public static void Apply(Harmony harmony)
        {
            var transpiler = new HarmonyMethod(typeof(Patch), nameof(Transpiler));
            foreach (var name in new[] { "TicksToOpenNow", "SlowsPawns" })
                harmony.Patch(AccessTools.PropertyGetter(typeof(Building_Door), name), transpiler: transpiler);
        }

        // Only the two speed getters see the door as powered; power use, hacking, vacuum etc. are untouched.
        static IEnumerable<CodeInstruction> Transpiler(IEnumerable<CodeInstruction> code)
        {
            var original = AccessTools.PropertyGetter(typeof(Building_Door), nameof(Building_Door.DoorPowerOn));
            int found = 0;
            foreach (var i in code)
            {
                if (i.Calls(original))
                {
                    i.opcode = OpCodes.Call;
                    i.operand = AccessTools.Method(typeof(Patch), nameof(OpensAsPowered));
                    found++;
                }
                yield return i;
            }
            if (found == 0) Log.Warning("[Autodoor Upgrade] DoorPowerOn not found, speed not changed.");
        }

        public static bool OpensAsPowered(Building_Door door)
        {
            if (door.DoorPowerOn) return true;
            // Doors with a power socket (autodoors and mod powered doors) still need power.
            return door.powerComp == null && door.Faction != null && door.Faction.IsPlayer && Researched();
        }

        static bool Researched()
        {
            var needed = Autodoor?.researchPrerequisites;
            if (needed == null || needed.Count == 0) return Fallback != null && Fallback.IsFinished;
            for (int i = 0; i < needed.Count; i++)
                if (!needed[i].IsFinished) return false;
            return true;
        }
    }
}
