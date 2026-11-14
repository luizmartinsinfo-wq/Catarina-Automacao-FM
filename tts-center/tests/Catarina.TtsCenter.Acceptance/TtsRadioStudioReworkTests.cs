using System;
using System.IO;
using System.Linq;
using Catarina.TtsCenter;

internal static class TtsRadioStudioReworkAcceptance
{
    public static void Run()
    {
        static void Check(bool ok,string description)
        {
            if(!ok)throw new InvalidOperationException(
                "TTS_RADIO_STUDIO_REWORK_FAILED: "+description);
            Console.WriteLine("OK "+description);
        }
        Check(!TtsRadioScriptQuality.IsDeveloped(
            SpeechKind.Opening,"Bom dia! Catarina FM, a rádio da nossa terra!") &&
            TtsRadioScriptQuality.IsDeveloped(SpeechKind.Opening,
                string.Join(" ",Enumerable.Repeat("Locução criativa e envolvente.",24))) &&
            TtsRadioScriptQuality.MinimumWords(SpeechKind.Clock)==0,
            "roteiros de programa exigem desenvolvimento, hora certa continua breve");

        var studio=TtsProductionCatalogue.CreateTopTenStarter();
        var ac=studio.Programs.Single(p=>p.Id=="acorda_catarina");
        var free=TtsFreeSpeechPreset.ForProgram(ac);
        Check(free.Kind==SpeechKind.Other &&
              !TtsScriptVariables.NeedsLiveResolution(free.VariableTemplate) &&
              !free.RequiresVerifiedContext &&
              free.VoiceId==ac.DefaultVoiceId &&
              TtsFreeSpeechPreset.ForProgram(ac).Id==free.Id,
            "fala livre estável usa locutor do programa e não exige relógio/AR");
        var six=TtsFreeSpeechPreset.ProductionSlots(ac);
        Check(six.Count==6 &&
              six.Select(x=>x.Id).Distinct().Count()==6 &&
              six.All(x=>x.ProgramId=="acorda_catarina" &&
                  !x.RequiresVerifiedContext) &&
              six.First().Kind==SpeechKind.Opening &&
              six.Last().Kind==SpeechKind.Closing &&
              six[1].ScriptPrompt.Contains("Piter Xóier") &&
              six[3].ScriptPrompt.Contains("comunidades"),
            "Acorda Catarina oferece seis blocos editoriais não dinâmicos, "+
            "sem depender da hora certa");
        studio.Presets.AddRange(six);
        studio.Presets.Add(free);
        var code=CommandCode.ForPreset(free.Id);
        studio.Recipes.Add(new TtsProductionRecipe(
            "manual_"+free.Id,ac.Id,free.Id,code,free.Name,
            TtsRecipeTrigger.Manual,TtsRecipeContent.OpenAiCurrentResearch,
            TtsRecipeOutput.ScriptAndVoice));
        var draft=TtsProgrammeBatchPlanner.Build(studio,ac.Id,
            "2026-11-13-acorda",
            [new("fala-livre-1",code)],
            TtsEditionDelivery.ReviewThenVoice).Editions.Single();
        Check(draft.Phase==TtsEditionPhase.WaitingForText &&
              !draft.DependsOnLiveData &&
              TtsFreeSpeechPreset.MayUseOneClickVoice(free,draft),
            "fala livre pode criar e aprovar texto sem hora certa real");
        var prepared=TtsEditorialWorkflow.SetGeneratedOrEditedText(
            draft,"Uma nova manhã de música e companhia para quem está "+
            "acompanhando a Catarina FM. Nossa programação segue com energia "+
            "e boas histórias para os ouvintes de toda a região.");
        var ready=TtsEditorialWorkflow.ApproveText(prepared);
        Check(ready.Phase==TtsEditionPhase.TextApproved &&
              ready.ScriptHash==ready.ApprovedScriptHash,
            "texto manual de fala livre pode ser aprovado para gerar Google TTS");
        Check(TtsFreeSpeechPreset.MayUseOneClickVoice(six[0],draft) &&
              TtsFreeSpeechPreset.IsProductionHelper(six[5]),
            "os modelos simples do programa também permitem texto e voz "+
            "num único comando");
        Check(!TtsFreeSpeechPreset.MayUseOneClickVoice(
                  free,draft with {Delivery=TtsEditionDelivery.LivePresenterText}) &&
              !TtsFreeSpeechPreset.MayUseOneClickVoice(
                  free,draft with {DependsOnLiveData=true}) &&
              !TtsFreeSpeechPreset.MayUseOneClickVoice(
                  studio.Presets.Single(p=>p.Id=="ac_hora_certa"),draft),
            "um clique jamais contorna a verificação de hora certa ou leitura ao vivo");

        var folder=Path.Combine(Path.GetTempPath(),
            "tts-radio-studio-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        try
        {
            var styles=new TtsVoicePerformanceStore(
                Path.Combine(folder,"styles.json"));
            var top=new TtsVoicePerformanceProfile("julia-top10","julia-matos",
                "Top 10 jovem",
                "Jovem, animada, ágil e calorosa; entusiasmo na contagem.",
                "top10");
            var horoscope=new TtsVoicePerformanceProfile("julia-horoscopo",
                "julia-matos","Horóscopo leve",
                "Suave, envolvente e acolhedora, sem exagero.",
                "bomdia87");
            styles.Save([top,horoscope]);
            Check(styles.ForVoice("julia-matos","top10").Count==1 &&
                  styles.ForVoice("julia-matos","bomdia87").Single().Id==
                  "julia-horoscopo",
                "a mesma voz mantém dois estilos para programas diferentes");
            styles.Save([top with
            {
                Direction="Jovem, com dicção e ritmo ainda mais animados."
            },horoscope]);
            Check(styles.Read().Count==2 &&
                  styles.Read().First().Direction.Contains("mais animados"),
                "edita estilo sem duplicar a voz ou perder outros perfis");

            var catalogue=TtsProductionCatalogue.CreateTopTenStarter();
            var episode=TtsProgrammeBatchPlanner.Build(catalogue,
                "bomdia87","2026-11-13-bomdia87",
                [new("bloco-01","@TTS_HOROS_A")],
                TtsEditionDelivery.ReviewThenVoice).Editions.Single();
            var storage=new TtsEditorialEditionStore(
                Path.Combine(folder,"editions"));
            storage.Save(episode);
            Check(storage.ReadProgramme("bomdia87","2026-11-13-bomdia87")
                      .Count==1,
                "o bloco permanece registrado enquanto não excluído");
            storage.ArchiveEdition(episode.EditionId);
            Check(storage.ReadProgramme("bomdia87","2026-11-13-bomdia87")
                      .Count==0 &&
                  Directory.EnumerateFiles(Path.Combine(folder,
                      "editions","ArchivedEditions")).Count()==1,
                "excluir fala retira do programa mas guarda backup recuperável");
            Check(catalogue.Recipes.Any(r=>r.Code=="@TTS_AC_HORA"),
                "exclusão de fala não afeta o catálogo dos comandos");
        }
        finally {Directory.Delete(folder,true);}
        Console.WriteLine("TTS_RADIO_STUDIO_REWORK_ACCEPTANCE_OK");
    }
}
