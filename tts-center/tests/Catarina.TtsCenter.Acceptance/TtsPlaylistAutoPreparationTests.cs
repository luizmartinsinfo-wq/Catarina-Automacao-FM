using Catarina.TtsCenter;

internal static class TtsPlaylistAutoPreparationAcceptance
{
    private sealed class TextWriter : ITtsScriptPreparationService
    {
        public int Count;
        public Task<string> WriteAsync(TtsProductionWorkOrder work,
            CancellationToken cancellationToken)
        {
            Count++;
            return Task.FromResult("Boa tarde! Informação confirmada, Catarina FM.");
        }
    }

    private sealed class VoiceWriter(string directory) : ITtsVoicePreparationService
    {
        public int Count;
        public Task<TtsRenderedAudio> RenderAsync(
            TtsProductionWorkOrder work,string text,CancellationToken cancellationToken)
        {
            Count++;
            var file=Path.Combine(directory,work.IdempotencyKey+".wav");
            File.WriteAllBytes(file,new byte[1800]);
            return Task.FromResult(new TtsRenderedAudio(file,TimeSpan.FromSeconds(8)));
        }
    }

    public static async Task RunAsync()
    {
        static void Check(bool ok,string description)
        {
            if(!ok)throw new InvalidOperationException(
                "TTS_PLAYLIST_AUTOMATION_FAILED: "+description);
            Console.WriteLine("OK "+description);
        }

        var folder=Path.Combine(Path.GetTempPath(),"tts-playlist-"+
            Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        try
        {
            var catalogue=TtsProductionCatalogue.CreateTopTenStarter();
            catalogue.Presets.Add(new TtsSpeechPreset(
                "sample_auto","top10","Teste de chamada programada",
                SpeechKind.Drop,"julia-matos","Voz objetiva","Natural",
                "Exemplo para orientação, não locução real.",
                ScriptSource.FixedText,AutomationMode.Both,
                RequiresVerifiedContext:false,
                FixedSpeech:"Você está ouvindo a Catarina FM."));
            var recipe=new TtsProductionRecipe(
                "sample_auto_recipe","top10","sample_auto",
                "@TTS_AUTO_TESTE","Chamada automática de teste",
                TtsRecipeTrigger.PlaylistCode,TtsRecipeContent.FixedScript,
                TtsRecipeOutput.VoiceOnly,true,0,0,5,
                FixedText:"Você está ouvindo a Catarina FM.");
            catalogue.Recipes.Add(recipe);
            Check(catalogue.Validate().Count==0,
                "comando de teste é válido com preparação em 5 minutos");

            var voice=new VoiceWriter(folder);
            var text=new TextWriter();
            var store=new TtsPreparationStateStore(folder);
            var worker=new TtsPreGenerationService(store,text,voice);
            var researchCount=0;
            var coordinator=new TtsPlaylistAutoPreparationCoordinator(
                worker,(r,f,t)=>
                {
                    researchCount++;
                    return Task.FromResult<TtsPlaylistVerifiedContext?>(null);
                });

            var now=new DateTimeOffset(2026,11,13,7,0,0,
                TimeSpan.FromHours(-3));
            var card=new TtsPlaylistOccurrenceForecast(
                Guid.NewGuid(),recipe.Code,"2026-11-13",now.AddMinutes(20));
            var far=await coordinator.ProcessForecastAsync(
                catalogue,recipe,card,now);
            Check(far.Preparation is null &&
                  far.Decision.Action==TtsPlaylistPreparationAction.WaitingForWindow &&
                  voice.Count==0 && text.Count==0,
                "nenhuma API acionada quando faltam 20 minutos");

            var near=await coordinator.ProcessForecastAsync(
                catalogue,recipe,card,now.AddMinutes(12));
            Check(near.Preparation?.State==TtsPreparationState.Ready &&
                  voice.Count==1 && text.Count==0 && researchCount==0 &&
                  File.Exists(near.Preparation.ReadyFile),
                "geração inicia 8 minutos antes visando áudio pronto 5 minutos antes");

            var repeated=await coordinator.ProcessForecastAsync(
                catalogue,recipe,card,now.AddMinutes(16));
            Check(repeated.Preparation?.State==TtsPreparationState.Reused &&
                  voice.Count==1,
                "atualizações repetidas da ETA não geram cobrança duplicada");

            var moved=card with {EstimatedExecution=now.AddHours(2)};
            var postponed=await coordinator.ProcessForecastAsync(
                catalogue,recipe,moved,now.AddMinutes(17));
            Check(postponed.Preparation is null && voice.Count==1,
                "mover o cartão para longe suspende novas gerações");

            var deleted=await coordinator.ProcessForecastAsync(
                catalogue,recipe,card with {Removed=true},
                now.AddMinutes(17));
            Check(deleted.Preparation is null && voice.Count==1,
                "remover o cartão não dispara áudio");

            var clock=catalogue.Recipes.Single(x=>x.Code=="@TTS_AC_HORA")
                with {Enabled=true};
            var clockItem=card with {Code=clock.Code};
            var beforeClock=await coordinator.ProcessForecastAsync(
                catalogue,clock,clockItem,now.AddMinutes(17));
            Check(beforeClock.Preparation is null &&
                  beforeClock.Decision.Action==
                    TtsPlaylistPreparationAction.AwaitingLiveClock,
                "hora certa depende do relógio no disparo, não de uma fala antiga");

            var weather=catalogue.Recipes.Single(x=>x.Code=="@TTS_PREVISAO")
                with {Enabled=true,Trigger=TtsRecipeTrigger.PlaylistCode,
                      Content=TtsRecipeContent.CurrentWeather,
                      PreGenerationMinutes=5};
            var current=card with {Code=weather.Code};
            var staleCoordinator=new TtsPlaylistAutoPreparationCoordinator(
                worker,(r,f,t)=>Task.FromResult<TtsPlaylistVerifiedContext?>(
                    new(new Dictionary<string,string>
                    {["LOCAL"]="São João do Sul",
                     ["TEMPERATURA"]="25 graus"},
                    now.AddMinutes(8))));
            var stale=await staleCoordinator.ProcessForecastAsync(
                catalogue,weather,current,now.AddMinutes(17));
            Check(stale.Preparation?.State==TtsPreparationState.WaitingForFacts &&
                voice.Count==1,
                "não grava temperatura AGORA com medição velha");

            var freshCoordinator=new TtsPlaylistAutoPreparationCoordinator(
                worker,(r,f,t)=>Task.FromResult<TtsPlaylistVerifiedContext?>(
                    new(new Dictionary<string,string>
                    {["LOCAL"]="São João do Sul",
                     ["TEMPERATURA"]="25 graus"},
                    now.AddMinutes(16))));
            var fresh=await freshCoordinator.ProcessForecastAsync(
                catalogue,weather,current,now.AddMinutes(17));
            Check(fresh.Preparation?.State==TtsPreparationState.Ready &&
                voice.Count==2 && text.Count==1,
                "condição atual confirmada prepara texto e voz perto do ar");

            Console.WriteLine("TTS_PLAYLIST_AUTOMATION_ACCEPTANCE_OK");
        }
        finally {Directory.Delete(folder,true);}
    }
}
