using Catarina.TtsCenter;

internal static class TtsCatalogueAndProductionAcceptance
{
    private sealed class Editor(bool allowed) : ITtsEditorAuthorization
    {
        public bool CanEditTtsConfiguration => allowed;
    }

    internal static void Run()
    {
        static void Check(bool ok, string text)
        {
            if (!ok) throw new InvalidOperationException("TTS_CATALOGUE_TEST_FAILED: " + text);
            Console.WriteLine("OK " + text);
        }
        static bool Throws<TException>(Action action) where TException : Exception
        {
            try { action(); return false; }
            catch (TException) { return true; }
        }
        var root = Path.Combine(Path.GetTempPath(),
            "catarina-tts-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            var repo = new TtsCatalogueRepository(root);
            var newView = repo.Read();
            Check(newView.IsNew && !File.Exists(repo.FilePath),
                "início sem gravar dados de configuração");
            Check(Throws<UnauthorizedAccessException>(() =>
                repo.Save(newView.Catalogue, newView.Revision, new Editor(false))),
                "salvar bloqueado sem autorização real do aplicativo");
            Check(!File.Exists(repo.FilePath),
                "acesso negado não cria arquivo de configuração");

            var saved = repo.Save(newView.Catalogue, newView.Revision, new Editor(true));
            Check(!saved.IsNew && File.Exists(repo.FilePath) &&
                  saved.Revision == repo.Read().Revision,
                  "gravação atômica e revisão SHA-256 conferidas");
            Check(Throws<InvalidOperationException>(() =>
                    repo.Save(newView.Catalogue, newView.Revision, new Editor(true))),
                  "salvamento de segunda janela com revisão antiga recusado");
            var roundtrip = repo.Read();
            roundtrip.Catalogue.Voices[0] = roundtrip.Catalogue.Voices[0]
                with { VoicePersona = "Jovem locutora de rádio" };
            var updated = repo.Save(roundtrip.Catalogue, roundtrip.Revision, new Editor(true));
            Check(updated.Revision != saved.Revision && File.Exists(repo.FilePath + ".bak"),
                "edição salva com backup de catálogo anterior");

            // A bad JSON must NOT make the system reset prompts or voices.
            File.WriteAllText(repo.FilePath, "{interrompido");
            Check(Throws<System.Text.Json.JsonException>(() => repo.Read()),
                "catálogo corrompido bloqueia carregamento em vez de apagar tudo");

            var catalogue = TtsProductionCatalogue.CreateTopTenStarter();
            var facts = new Dictionary<string,string>
            {
                ["ARTISTA"] = "Artista 10",
                ["MUSICA"] = "Música 10",
                ["POSICAO"] = "10"
            };
            var requestedAt = new DateTimeOffset(2026,11,12,18,0,0,
                TimeSpan.FromHours(-3));
            var manual = TtsProductionPlanner.Plan(catalogue,
                new TtsProductionRequest("top10_posicao",
                    "top10-2026-11-12", TtsTrigger.Manual, requestedAt, facts));
            var scheduled = TtsProductionPlanner.Plan(catalogue,
                new TtsProductionRequest("top10_posicao",
                    "top10-2026-11-12", TtsTrigger.Scheduled, requestedAt, facts));
            Check(manual.Artist == "Júlia Matos" && manual.ProviderVoiceId == "Kore" &&
                  manual.Command == "@TTS_TOP10_POSICAO" &&
                  manual.MediaKind == "TTS" && manual.ActualDuration is null &&
                  manual.NeedsScriptGeneration,
                  "comando TTS com artista, locutor, categoria e duração pendente");
            Check(manual.IdempotencyKey == scheduled.IdempotencyKey,
                "mesmo conteúdo manual/programado reaproveita identidade de cache");
            Check(TtsProductionPlanner.Plan(catalogue,
                new TtsProductionRequest("top10_posicao",
                    "top10-2026-11-13", TtsTrigger.Scheduled, requestedAt, facts))
                .IdempotencyKey != manual.IdempotencyKey,
                "nova edição invalida áudio de programa anterior");
            var changedFacts = new Dictionary<string,string>(facts) { ["MUSICA"] = "Outra" };
            Check(TtsProductionPlanner.Plan(catalogue,
                new TtsProductionRequest("top10_posicao",
                    "top10-2026-11-12", TtsTrigger.Manual, requestedAt, changedFacts))
                .IdempotencyKey != manual.IdempotencyKey,
                "mudança da música invalida cache");
            Check(Throws<TtsProductionBlockedException>(() =>
                TtsProductionPlanner.Plan(catalogue,
                    new TtsProductionRequest("top10_posicao",
                        "top10-2026-11-12", TtsTrigger.Scheduled, requestedAt))),
                "fala dependente de fatos recusa geração sem contexto");

            catalogue.Presets.Add(new TtsSpeechPreset(
                "boletim_fixo", "top10", "Aviso teste", SpeechKind.Drop,
                "julia-matos", "Mensagem institucional curta",
                "Tom calmo", "Exemplo não é texto a executar.",
                ScriptSource.FixedText, AutomationMode.Both, false,
                FixedSpeech: "Esta é a chamada oficial."));
            catalogue.Presets.Add(new TtsSpeechPreset(
                "hora_variavel", "top10", "Hora certa teste", SpeechKind.Clock,
                "julia-matos", "Apresentar hora",
                "Tom breve", "Um exemplo, não copiar.",
                ScriptSource.TemplateWithVariables, AutomationMode.Both, true,
                VariableTemplate: "Agora são {{HORA}}."));
            Check(catalogue.Validate().Count == 0,
                "prompts de texto fixo e com variáveis válidos");
            var fixedWork = TtsProductionPlanner.Plan(catalogue,
                new TtsProductionRequest("boletim_fixo",
                    "2026-11-12", TtsTrigger.Manual, requestedAt));
            Check(!fixedWork.NeedsScriptGeneration &&
                  fixedWork.ReadyToSpeakText == "Esta é a chamada oficial.",
                "texto fixo não copia exemplo nem aciona roteirização");
            Check(Throws<TtsProductionBlockedException>(() =>
                TtsProductionPlanner.Plan(catalogue,
                    new TtsProductionRequest("hora_variavel",
                        "2026-11-12", TtsTrigger.Scheduled, requestedAt,
                        new Dictionary<string,string> { ["LOCAL"] = "SC" }))),
                "campo de hora faltando bloqueia texto incompleto");
            var clock = TtsProductionPlanner.Plan(catalogue,
                new TtsProductionRequest("hora_variavel",
                    "2026-11-12", TtsTrigger.Scheduled, requestedAt,
                    new Dictionary<string,string> { ["HORA"] = "18h" }));
            Check(clock.ReadyToSpeakText == "Agora são 18h.",
                "hora certa utiliza dados fornecidos, sem inventar relógio");

            catalogue.Presets.Add(new TtsSpeechPreset(
                "manual_apenas", "top10", "Manual", SpeechKind.Drop,
                "julia-matos", "Somente manual", "", "Modelo de exemplo",
                AutomationMode: AutomationMode.Manual,
                RequiresVerifiedContext: false));
            Check(Throws<TtsProductionBlockedException>(() =>
                TtsProductionPlanner.Plan(catalogue,
                    new TtsProductionRequest("manual_apenas",
                        "2026-11-12", TtsTrigger.Scheduled, requestedAt))),
                "drop apenas manual não pode ser disparado automaticamente");

            var audioPath = Path.Combine(root, "sample.mp3");
            File.WriteAllBytes(audioPath, new byte[512]);
            var ready = TtsReadyAudio.FromVerifiedOutput(manual, audioPath,
                TimeSpan.FromSeconds(14.2), DateTimeOffset.UtcNow);
            Check(ready.Duration == TimeSpan.FromSeconds(14.2) &&
                  ready.Artist == "Júlia Matos" && ready.DisplayTitle.Contains("Top 10"),
                  "capa do áudio mostra locutora, programa, fala e tempo medido");
            Check(Throws<ArgumentOutOfRangeException>(() =>
                TtsReadyAudio.FromVerifiedOutput(manual,audioPath,TimeSpan.Zero,
                    DateTimeOffset.UtcNow)),
                "áudio gerado sem duração medida não é publicado no acervo");
        }
        finally
        {
            Directory.Delete(root, recursive: true);
        }
        Console.WriteLine("TTS_CATALOGUE_AND_PRODUCTION_ACCEPTANCE_OK");
    }
}
