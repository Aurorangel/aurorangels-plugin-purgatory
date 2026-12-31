// Aulas e botoes. Vai numa DLL separada (CorrecoesMenus.dll) do Correcoes Locais; para desligar, apague-a.
// Fica fora de CorrecoesLocais/Source de proposito: a DLL principal compila tudo o que esta la.
using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.CompilerServices;
using HarmonyLib;
using RimWorld;
using UnityEngine;
using Verse;
using Verse.AI;

namespace CorrecoesMenus
{
    static class Txt
    {
        public static string T(string en, string pt) =>
            LanguageDatabase.activeLanguage?.folderName?.StartsWith("Portuguese") == true ? pt : en;
    }

    [StaticConstructorOnStartup]
    static class Inicio
    {
        public static readonly Harmony H = new Harmony("local.correcoes.menus");

        static Inicio()
        {
            // Depois dos patches dos outros mods, para poder tirar os botoes deles.
            LongEventHandler.ExecuteWhenFinished(() =>
            {
                Tentar("ghostdata.lifelessons", "saida da aula", SaidaDaAula.Aplicar);
                Tentar("ferny.progressioneducation", "barra da aula", BarraDaAula.Aplicar);
                Tentar("rw.mod.transmog", "Gene Looks", () => { if (Ativo("local.genelooks")) BotaoGeneLooks.Aplicar(); });
                Tentar("aurora.pioneeringrapido", "Pioneering", IconePioneering.Aplicar);
                Tentar("vanillaexpanded.vpsycastse", "psycasts", BotaoPsycasts.Aplicar);
            });
        }

        static bool Ativo(string mod) => ModsConfig.IsActive(mod);

        static void Tentar(string mod, string nome, Action aplicar)
        {
            if (!Ativo(mod)) return;
            try { aplicar(); }
            catch (Exception e) { Log.Error("[CorrecoesMenus] " + nome + ": " + e); }
        }

        public static HarmonyMethod M(Type tipo, string nome) => new HarmonyMethod(AccessTools.Method(tipo, nome));
    }

    // Life Lessons: o aluno sai quando completa a proficiencia daquela aula.
    static class SaidaDaAula
    {
        public static void Aplicar()
        {
            // Sem isto o proprio mod chamaria o aluno de volta (trabalho "rejoin class").
            Inicio.H.Patch(AccessTools.Method(typeof(LifeLessons.WorkGiver_RejoinClass), "HasJobOnThing"),
                postfix: Inicio.M(typeof(SaidaDaAula), nameof(NaoVoltar)));
            Inicio.H.Patch(AccessTools.Method(typeof(LifeLessons.LordJob_AttendClass), "LordJobTick"),
                postfix: Inicio.M(typeof(SaidaDaAula), nameof(Depois)));
        }

        static void NaoVoltar(Pawn pawn, Thing t, ref bool __result)
        {
            if (__result && t.TryGetComp<LifeLessons.TeachingManagerComp>()?.ActiveClass?.LordJob is LifeLessons.LordJob_AttendClass aula
                && aula.teachingProficiency != null && Aprendeu(pawn, aula.teachingProficiency))
                __result = false;
        }

        static bool Aprendeu(Pawn p, LifeLessons.ProficiencyDef def) =>
            p.TryGetComp<LifeLessons.ProficiencyComp>()?.CompletedProficiencies.Contains(def) == true;

        static void Depois(LifeLessons.LordJob_AttendClass __instance)
        {
            var lord = __instance.lord;
            var def = __instance.teachingProficiency;
            if (lord == null || def == null || !lord.IsHashIntervalTick(250)) return;
            if (!(lord.CurLordToil is LifeLessons.LordToil_AttendClass)) return;
            var alunos = __instance.lessonPlan.Students;
            var saem = lord.ownedPawns.Where(p => alunos.Contains(p) && Aprendeu(p, def)).ToList();
            foreach (var p in saem)
            {
                // O mesmo que o botao "sair da aula" do proprio mod faz.
                lord.RemovePawn(p);
                if (p.jobs?.curDriver is LifeLessons.JobDriver_AttendClass) p.jobs.EndCurrentJob(JobCondition.InterruptForced);
                Messages.Message(p.LabelShortCap + Txt.T(" learned ", " aprendeu ") + def.label + Txt.T(" and left the class.", " e saiu da aula."),
                    p, MessageTypeDefOf.SilentInput, historical: false);
            }
            // Nenhum aluno na aula pode aprender mais nada dela: encerra, para quem ensina nao ficar ate o fim.
            // Conta so quem esta na aula; matriculado ausente ou sem pre-requisito nao segura a turma.
            if (!lord.ownedPawns.Any(p => alunos.Contains(p) && p.TryGetComp<LifeLessons.ProficiencyComp>()?.CanLearn(def) == true))
                Find.SignalManager.SendSignal(new Signal(__instance.CancelSignal));
        }
    }

    static class TickHash
    {
        public static bool IsHashIntervalTick(this Verse.AI.Group.Lord lord, int intervalo) =>
            (Find.TickManager.TicksGame + lord.loadID) % intervalo == 0;
    }

    // Progression: Education: a barra das aulas de skill soma a media do XP que os alunos ganharam de fato,
    // e nao a forca da professora.
    static class BarraDaAula
    {
        public static void Aplicar()
        {
            Inicio.H.Patch(AccessTools.Method(typeof(ProgressionEducation.SkillClassLogic), "ApplyLearningTick"),
                prefix: Inicio.M(typeof(BarraDaAula), nameof(Antes)), postfix: Inicio.M(typeof(BarraDaAula), nameof(Depois)));
            // So depois de o XP dos alunos estar contando.
            Inicio.H.Patch(AccessTools.Method(typeof(ProgressionEducation.StudyGroup), "AddProgress"),
                prefix: Inicio.M(typeof(BarraDaAula), nameof(SemProfessora)));
        }

        static SkillRecord Skill(object logic, Pawn student)
        {
            var def = ((ProgressionEducation.SkillClassLogic)logic).SkillFocus;
            return def == null ? null : student.skills?.GetSkill(def);
        }

        static void Antes(object __instance, Pawn student, out float __state) =>
            __state = Skill(__instance, student)?.xpSinceMidnight ?? 0f;

        static void Depois(object __instance, Pawn student, float __state)
        {
            var skill = Skill(__instance, student);
            if (skill == null) return;
            var turma = (ProgressionEducation.StudyGroup)AccessTools.Field(__instance.GetType(), "studyGroup").GetValue(__instance);
            float ganho = skill.xpSinceMidnight - __state;
            if (ganho > 0f && turma.students.Count > 0) turma.currentProgress += ganho / turma.students.Count;
        }

        static bool SemProfessora(ProgressionEducation.StudyGroup __instance) =>
            !(__instance.subjectLogic is ProgressionEducation.SkillClassLogic);
    }

    // Gene Looks: sai da barra de acoes e vai para o topo da aba Transmog.
    static class BotaoGeneLooks
    {
        public static void Aplicar()
        {
            var tipo = AccessTools.TypeByName("GeneLooks.Start");
            RuntimeHelpers.RunClassConstructor(tipo.TypeHandle);
            Inicio.H.Patch(AccessTools.Method(AccessTools.TypeByName("Transmog.ITab_Transmog"), "FillTab"),
                postfix: Inicio.M(typeof(BotaoGeneLooks), nameof(Desenhar)));
            Inicio.H.Unpatch(AccessTools.Method(typeof(Pawn), nameof(Pawn.GetGizmos)), HarmonyPatchType.Postfix, "local.genelooks");
        }

        static void Desenhar()
        {
            var p = Find.Selector.SingleSelectedThing as Pawn;
            if (p?.story == null || p.genes == null || !(p.IsColonist || p.IsPrisonerOfColony || p.IsSlaveOfColony)) return;
            Text.Font = GameFont.Small;
            var r = new Rect(16f, 8f, 180f, 28f);
            TooltipHandler.TipRegion(r, "GeneLooks_Desc".Translate());
            if (Widgets.ButtonText(r, "GeneLooks_Button".Translate()))
                Find.WindowStack.Add(new GeneLooks.LooksWindow(p));
        }
    }

    // Pioneering: icone pequeno na fileira do topo da aba Bio, no lugar do botao de acao.
    static class IconePioneering
    {
        static Pawn atual;
        static bool trocou;
        static int fileiras;

        public static void Aplicar()
        {
            var alvo = AccessTools.Method(typeof(CharacterCardUtility), "DoTopStack");
            Inicio.H.Patch(alvo, prefix: Inicio.M(typeof(IconePioneering), nameof(Guardar)),
                transpiler: Inicio.M(typeof(IconePioneering), nameof(Trocar)));
            if (trocou)
                Inicio.H.Unpatch(AccessTools.Method(typeof(Pawn), nameof(Pawn.GetGizmos)), HarmonyPatchType.Postfix, "aurora.pioneeringrapido");
            else
                Log.Warning("[CorrecoesMenus] fileira da aba Bio nao encontrada; o botao do Pioneering continua na barra.");
        }

        static void Guardar(Pawn pawn) => atual = pawn;

        static IEnumerable<CodeInstruction> Trocar(IEnumerable<CodeInstruction> codigo)
        {
            fileiras = 0;
            foreach (var c in codigo)
            {
                if (c.opcode == OpCodes.Call && c.operand is MethodInfo m && m.Name == "DrawElementStack"
                    && m.IsGenericMethod && m.GetGenericArguments()[0] == typeof(GenUI.AnonymousStackElement))
                {
                    // So a segunda fileira (a da cor favorita); a primeira e a da descricao.
                    if (++fileiras == 2)
                    {
                        c.operand = AccessTools.Method(typeof(IconePioneering), nameof(Fileira));
                        trocou = true;
                    }
                }
                yield return c;
            }
        }

        // Mesma assinatura de GenUI.DrawElementStack<AnonymousStackElement>.
        static Rect Fileira(Rect rect, float altura, List<GenUI.AnonymousStackElement> itens,
            GenUI.StackElementDrawer<GenUI.AnonymousStackElement> desenhar,
            GenUI.StackElementWidthGetter<GenUI.AnonymousStackElement> largura,
            float margemLinha, float margem, bool reordenar)
        {
            var p = atual;
            if (Current.ProgramState == ProgramState.Playing && p != null && p.IsColonistPlayerControlled
                && p.TryGetComp<LifeLessons.ProficiencyComp>()?.Pioneering != null)
            {
                itens.Add(new GenUI.AnonymousStackElement
                {
                    width = altura,
                    drawer = r =>
                    {
                        Widgets.DrawHighlightIfMouseover(r);
                        GUI.DrawTexture(r, ThingDefOf.SimpleResearchBench.uiIcon, ScaleMode.ScaleToFit);
                        TooltipHandler.TipRegion(r, Txt.T("Pioneering queue", "Fila de Pioneering"));
                        if (Widgets.ButtonInvisible(r)) Find.WindowStack.Add(new PioneeringRapido.QueueWindow(p));
                    }
                });
            }
            return GenUI.DrawElementStack(rect, altura, itens, desenhar, largura, margemLinha, margem, reordenar);
        }
    }

    // Psycasts: um botao so na barra, que abre todos. Com varios colonos selecionados fica como antes.
    static class BotaoPsycasts
    {
        public static void Aplicar() =>
            Inicio.H.Patch(AccessTools.Method(typeof(Pawn), nameof(Pawn.GetGizmos)),
                postfix: new HarmonyMethod(typeof(BotaoPsycasts), nameof(Juntar)) { priority = Priority.Last });

        public static bool EhPsycast(Gizmo g) =>
            g is VEF.Abilities.Command_Ability c && c.ability.def.HasModExtension<VanillaPsycastsExpanded.AbilityExtension_Psycast>();

        static IEnumerable<Gizmo> Juntar(IEnumerable<Gizmo> __result, Pawn __instance)
        {
            bool juntar = Find.Selector.NumSelected == 1;
            VEF.Abilities.Command_Ability primeiro = null;
            foreach (var g in __result)
            {
                if (juntar && EhPsycast(g)) { if (primeiro == null) primeiro = (VEF.Abilities.Command_Ability)g; continue; }
                yield return g;
            }
            if (primeiro == null) yield break;
            var pawn = __instance;
            yield return new Command_Action
            {
                defaultLabel = "Psycasts",
                defaultDesc = Txt.T("Open all psycasts. Right-click a psycast in the window to toggle autocast.",
                    "Abre todos os psycasts. O botão direito num psycast da janela liga ou desliga o autocast."),
                icon = DefDatabase<ThingDef>.GetNamedSilentFail("PsychicAmplifier")?.uiIcon ?? (Texture)primeiro.icon,
                Order = primeiro.Order,
                action = () =>
                {
                    if (!Find.WindowStack.TryRemove(typeof(JanelaPsycasts))) Find.WindowStack.Add(new JanelaPsycasts(pawn));
                }
            };
        }
    }

    class JanelaPsycasts : Window
    {
        // Miniaturas, como os botoes encolhidos do proprio jogo; o nome aparece ao passar o mouse.
        const float Lado = 36f, Vao = 4f;
        const int Colunas = 8;
        const float Topo = 26f;
        readonly Pawn pawn;
        int linhas = 1;

        public JanelaPsycasts(Pawn pawn)
        {
            this.pawn = pawn;
            doCloseX = true;
            draggable = true;
            preventCameraMotion = false;
            absorbInputAroundWindow = false;
            linhas = Mathf.Max(1, Mathf.CeilToInt(Botoes().Count / (float)Colunas));
        }

        protected override float Margin => 8f;

        // +16 para a barra de rolagem.
        public override Vector2 InitialSize =>
            new Vector2(Colunas * (Lado + Vao) + 16f + Margin * 2, Mathf.Min(linhas * (Lado + Vao) + Topo + Margin * 2, UI.screenHeight - 200f));

        protected override void SetInitialSizeAndPosition()
        {
            base.SetInitialSizeAndPosition();
            // Logo acima da barra de acoes, sem cobrir o painel do colono.
            windowRect.x = 450f;
            windowRect.y = UI.screenHeight - 135f - windowRect.height;
        }

        List<Gizmo> Botoes() =>
            pawn.GetComp<VEF.Abilities.CompAbilities>()?.GetGizmos().Where(BotaoPsycasts.EhPsycast).ToList() ?? new List<Gizmo>();

        Vector2 rolagem;

        public override void DoWindowContents(Rect inRect)
        {
            if (Find.Selector.SingleSelectedThing != pawn) { Close(); return; }
            Text.Font = GameFont.Small;
            Widgets.Label(new Rect(0f, 0f, inRect.width - 24f, Topo), pawn.LabelShortCap);
            var botoes = Botoes();
            var area = new Rect(0f, Topo, inRect.width, inRect.height - Topo);
            var conteudo = new Rect(0f, 0f, area.width - 16f, Mathf.CeilToInt(botoes.Count / (float)Colunas) * (Lado + Vao));
            Widgets.BeginScrollView(area, ref rolagem, conteudo);
            for (int i = 0; i < botoes.Count; i++)
            {
                var pos = new Vector2(i % Colunas * (Lado + Vao), i / Colunas * (Lado + Vao));
                var r = ((Command)botoes[i]).GizmoOnGUIShrunk(pos, Lado, new GizmoRenderParms());
                if (r.State != GizmoState.Interacted && r.State != GizmoState.OpenedFloatMenu) continue;
                bool direito = r.InteractEvent.button == 1;
                botoes[i].ProcessInput(r.InteractEvent);
                if (!direito) Close(doCloseSound: false);
            }
            Widgets.EndScrollView();
        }
    }
}
