// AI 辅助生成
// Alta garantida para pacientes do mod Hospital (Adamas.Hospital).
using System.Collections.Generic;
using System.Linq;
using Hospital;
using RimWorld;
using UnityEngine;
using Verse;
using Verse.AI;
using Verse.AI.Group;

namespace AltaHospital;

public class AltaSettings : ModSettings
{
    public float diasCurado = 1f;
    public float diasParaSair = 1f;
    public bool retirarPreso = true;

    public override void ExposeData()
    {
        Scribe_Values.Look(ref diasCurado, "diasCurado", 1f);
        Scribe_Values.Look(ref diasParaSair, "diasParaSair", 1f);
        Scribe_Values.Look(ref retirarPreso, "retirarPreso", true);
    }
}

public class AltaMod : Mod
{
    public static AltaSettings S;

    public AltaMod(ModContentPack content) : base(content) => S = GetSettings<AltaSettings>();

    public override string SettingsCategory() => Txt.T("Hospital Discharge (local)", "Alta do Hospital (local)");

    public override void DoSettingsWindowContents(Rect inRect)
    {
        var l = new Listing_Standard();
        l.Begin(inRect);
        l.Label(Txt.T($"Days cured before forced discharge: {S.diasCurado:0.00}", $"Dias curado até a alta forçada: {S.diasCurado:0.00}"));
        S.diasCurado = Mathf.Round(l.Slider(S.diasCurado, 0.25f, 10f) * 4f) / 4f;
        l.Label(Txt.T($"Days to leave the map after discharge: {S.diasParaSair:0.00}", $"Dias para sair do mapa depois da alta: {S.diasParaSair:0.00}"));
        S.diasParaSair = Mathf.Round(l.Slider(S.diasParaSair, 0.25f, 5f) * 4f) / 4f;
        l.CheckboxLabeled(Txt.T("Remove from the map anyone who could not leave in time", "Retirar do mapa quem não conseguiu sair nesse prazo"), ref S.retirarPreso,
            Txt.T("On: anyone who cannot walk or has no path to the edge leaves the map, as if their faction picked them up. Off: they are only told to walk to the edge.", "Ligado: quem não anda ou não tem caminho até a borda some do mapa, como se a facção tivesse buscado. Desligado: só manda andar até a borda."));
        l.End();
    }
}

// Só olha pawns que estão na lista de pacientes do mod Hospital.
public class AltaMapComponent : MapComponent
{
    private const int Intervalo = 500;
    private Dictionary<int, int> curadoDesde = new();
    private Dictionary<int, int> altaEm = new();

    public AltaMapComponent(Map map) : base(map) { }

    public override void ExposeData()
    {
        Scribe_Collections.Look(ref curadoDesde, "curadoDesde", LookMode.Value, LookMode.Value);
        Scribe_Collections.Look(ref altaEm, "altaEm", LookMode.Value, LookMode.Value);
        curadoDesde ??= new();
        altaEm ??= new();
    }

    public override void MapComponentTick()
    {
        if (Find.TickManager.TicksGame % Intervalo != 0) return;
        var hosp = map.GetComponent<HospitalMapComponent>();
        if (hosp?.Patients == null || hosp.Patients.Count == 0)
        {
            curadoDesde.Clear();
            altaEm.Clear();
            return;
        }

        int agora = Find.TickManager.TicksGame;
        bool perigo = GenHostility.AnyHostileActiveThreatToPlayer(map);
        var vistos = new HashSet<int>();

        foreach (var (p, dados) in hosp.Patients.Select(kv => (kv.Key, kv.Value)).ToList())
        {
            if (p == null || !p.Spawned || p.Map != map || p.Dead) continue;
            int id = p.thingIDNumber;
            vistos.Add(id);
            if (p.Faction == Faction.OfPlayer || p.IsPrisonerOfColony || p.IsSlaveOfColony || p.IsQuestLodger()
                || p.HostileTo(Faction.OfPlayer)) continue;

            if (!dados.Dismissed)
            {
                altaEm.Remove(id);
                if (!Curado(p)) { curadoDesde.Remove(id); continue; }
                if (!curadoDesde.TryGetValue(id, out int desde)) { curadoDesde[id] = agora; continue; }
                if (perigo || agora - desde < AltaMod.S.diasCurado * GenDate.TicksPerDay) continue;

                // Cirurgia cancelada pelo jogo deixa essa marca presa e o mod nunca solta o paciente.
                dados.HasPendingSurgeryBill = false;
                hosp.PatientLeaves(p); // cobra a conta e dá goodwill, como na saída normal
                altaEm[id] = agora;
                MandarSair(p);
                continue;
            }

            curadoDesde.Remove(id);
            if (!altaEm.TryGetValue(id, out int alta))
            {
                altaEm[id] = agora;
                if (p.GetLord() == null) MandarSair(p);
                continue;
            }
            if (agora - alta < AltaMod.S.diasParaSair * GenDate.TicksPerDay) continue;
            // Quem foi dispensado ainda doente e caído fica até melhorar.
            if (p.Downed && !Curado(p)) continue;

            if (AltaMod.S.retirarPreso)
            {
                Messages.Message(Txt.T($"{p.LabelShortCap} could not leave alone and was picked up.", $"{p.LabelShortCap} não conseguiu sair sozinho e foi buscado."), p, MessageTypeDefOf.NeutralEvent, historical: false);
                p.ExitMap(false, Rot4.Random);
            }
            else
            {
                altaEm[id] = agora;
                if (p.GetLord()?.LordJob is not LordJob_ExitMapBest) MandarSair(p);
            }
        }

        foreach (int id in curadoDesde.Keys.Where(k => !vistos.Contains(k)).ToList()) curadoDesde.Remove(id);
        foreach (int id in altaEm.Keys.Where(k => !vistos.Contains(k)).ToList()) altaEm.Remove(id);
    }

    // Nada mais a tratar. Não exige andar: quem sarou mas não anda também recebe alta.
    private static bool Curado(Pawn p)
    {
        var s = p.health.hediffSet;
        return p.health.surgeryBills.Count == 0
            && s.BleedRateTotal <= 0.001f
            && !s.HasImmunizableNotImmuneHediff()
            && !s.HasTendedAndHealingInjury()
            && !p.health.hediffSet.InLabor()
            && !s.hediffs.Any(h => !h.def.chronic && h.TendableNow());
    }

    private void MandarSair(Pawn p)
    {
        p.GetLord()?.Notify_PawnLost(p, PawnLostCondition.ForcedByPlayerAction);
        LordMaker.MakeNewLord(p.Faction, new LordJob_ExitMapBest(LocomotionUrgency.Walk, false, true), map, new List<Pawn> { p });
        if (!p.Downed) p.jobs?.EndCurrentJob(JobCondition.InterruptForced);
    }
}
