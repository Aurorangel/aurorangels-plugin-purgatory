using HarmonyLib;
using Verse;

namespace MapaMundiRapido
{
    // Builds the world map layers while the save loads, so the World button opens without the wait.
    [StaticConstructorOnStartup]
    public static class Startup
    {
        static Startup()
        {
            new Harmony("local.mapamundirapido").Patch(AccessTools.Method(typeof(Game), nameof(Game.FinalizeInit)),
                postfix: new HarmonyMethod(typeof(Startup), nameof(AfterLoad)));
        }

        public static void AfterLoad()
        {
            LongEventHandler.ExecuteWhenFinished(() =>
            {
                // Same call the game makes on the first World opening.
                if (Find.World?.renderer?.RegenerateLayersIfDirtyInLongEvent() == true)
                    Log.Message("[MapaMundiRapido] building the world map during loading");
            });
        }
    }
}
