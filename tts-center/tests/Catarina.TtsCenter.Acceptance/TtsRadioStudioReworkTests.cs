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
