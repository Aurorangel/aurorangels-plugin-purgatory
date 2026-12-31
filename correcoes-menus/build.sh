# Compila e instala CorrecoesMenus.dll no Correcoes Locais.
G=F:/SteamLibrary/steamapps/common/RimWorld; W=F:/SteamLibrary/steamapps/workshop/content/294100
OUT=${1:-$G/Mods/CorrecoesLocais/Assemblies/CorrecoesMenus.dll}
refs=""; for d in $G/mscorlib.dll $G/netstandard.dll $G/System*.dll $G/Assembly-CSharp.dll $G/UnityEngine*.dll $G/Unity.*.dll $G/UnityStubs.dll $G/Waylith*.dll \
  $W/2009463077/1.7/Assemblies/0Harmony.dll $W/2920678419/1.6/Assemblies/LifeLessons.dll $W/3590863552/1.6/Assemblies/ProgressionEducation.dll \
  $W/2023507013/1.7/Assemblies/VEF.dll $W/2842502659/1.7/Assemblies/VanillaPsycastsExpanded.dll \
  $G/Mods/AparenciaDosGenes/1.7/Assemblies/GeneLooks.dll $G/Mods/PioneeringRapido/Assemblies/PioneeringRapido.dll; do [ -f "$d" ] && [[ $d != *.Native.dll ]] && refs="$refs -r:$d"; done
MSYS_NO_PATHCONV=1 dotnet "C:/Program Files/dotnet/sdk/10.0.405/Roslyn/bincore/csc.dll" -nologo -noconfig -nostdlib -t:library -langversion:latest -optimize -out:$OUT $refs "$(dirname "$0" | sed 's#^/d/#D:/#')/CorrecoesMenus.cs"
