using Verse;

namespace PioneeringRapido
{
    // Portuguese when the game is in Portuguese, English otherwise.
    static class Txt
    {
        public static string T(string en, string pt) =>
            LanguageDatabase.activeLanguage?.folderName?.StartsWith("Portuguese") == true ? pt : en;
    }
}
