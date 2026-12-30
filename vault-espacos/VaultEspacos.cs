using System.Collections.Generic;
using System.Linq;
using HarmonyLib;
using UndergroundVault;
using UnityEngine;
using Verse;

namespace VaultEspacos
{
    [StaticConstructorOnStartup]
    public static class Init
    {
        static Init()
        {
            foreach (var def in DefDatabase<ThingDef>.AllDefsListForReading)
            {
                var ext = def.GetModExtension<BuildingUpgradesExtension>();
                if (ext != null) AddSlots(ext);
            }
            new Harmony("local.vaultmoduleslots").PatchAll();
        }

        // One slot per module allowed. A new slot shares the cell of an original one; only the icon moves.
        public static void AddSlots(BuildingUpgradesExtension ext)
        {
            int original = ext.ConstructionOffset?.Count ?? 0;
            if (original == 0 || ext.AvailableUpgrades == null) return;
            int wanted = ext.AvailableUpgrades.Sum(u => u.maxAmount);
            for (int i = original; i < wanted; i++)
            {
                var cell = ext.ConstructionOffset[(i - original) % original];
                foreach (var rot in new[] { Rot4.North, Rot4.East, Rot4.South, Rot4.West })
                {
                    var offsets = ext.DrawOffset(rot);
                    var taken = offsets.Select((o, n) => Flat(ext.ConstructionOffset[n], rot) + o).ToList();
                    var icon = FreeSpot(taken, original);
                    offsets.Add(icon - Flat(cell, rot));
                }
                ext.ConstructionOffset.Add(cell);
            }
        }

        static Vector3 Flat(IntVec3 cell, Rot4 rot) => rot.AsQuat * cell.ToVector3();

        // The free position nearest to the original icons, preferring the side closer to the building's centre.
        static Vector3 FreeSpot(List<Vector3> taken, int original)
        {
            const float step = 0.26f;
            for (int ring = 1; ; ring++)
            {
                var found = new List<Vector3>();
                for (int b = 0; b < original; b++)
                    for (int x = -ring; x <= ring; x++)
                        for (int z = -ring; z <= ring; z++)
                        {
                            var p = taken[b] + new Vector3(x * step, 0f, z * step);
                            if (taken.All(t => (t - p).sqrMagnitude >= 0.25f * 0.25f)) found.Add(p);
                        }
                if (found.Count > 0) return found.OrderBy(p => p.sqrMagnitude).First();
            }
        }
    }

    // Vaults already in the save have a shorter slot list.
    [HarmonyPatch(typeof(Building_UVTerminal), nameof(Building_UVTerminal.SpawnSetup))]
    static class PadSlots
    {
        static void Postfix(Building_UVTerminal __instance)
        {
            var t = __instance;
            int slots = t.def.GetModExtension<BuildingUpgradesExtension>()?.ConstructionOffset?.Count ?? 0;
            if (t.Upgrades == null) t.Upgrades = new List<Building_UVTerminal.UVModule>();
            if (t.UpgradesToInstal == null) t.UpgradesToInstal = new List<Building_UVUpgrade>();
            while (t.Upgrades.Count < slots) t.Upgrades.Add(new Building_UVTerminal.UVModule(t.Upgrades.Count, null));
            while (t.UpgradesToInstal.Count < slots) t.UpgradesToInstal.Add(null);
        }
    }

    // Two install frames can now sit on the same cell; neither may erase the other.
    [HarmonyPatch(typeof(GenSpawn), nameof(GenSpawn.SpawningWipes))]
    static class KeepFrames
    {
        static void Postfix(BuildableDef newEntDef, BuildableDef oldEntDef, ref bool __result)
        {
            if (__result && newEntDef == oldEntDef && newEntDef.defName == "UVUpgradeFrame") __result = false;
        }
    }
}
