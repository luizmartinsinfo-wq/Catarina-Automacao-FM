using Catarina.TtsCenter;

internal static class TtsPlaylistPreparationAcceptance
{
    public static void Run()
    {
        static void Check(bool condition,string description)
        {
            if(!condition)throw new InvalidOperationException(
                "TTS_PLAYLIST_PREP_FAILED: "+description);
            Console.WriteLine("OK "+description);
        }

        var catalogue=TtsProductionCatalogue.CreateTopTenStarter();
        var weatherRecipe=catalogue.Recipes.Single(x=>x.Code=="@TTS_PREVISAO")
            with { Enabled=true,Trigger=TtsRecipeTrigger.PlaylistCode,
                   PreGenerationMinutes=5 };
        var time=new DateTimeOffset(2026,11,13,7,20,0,
            TimeSpan.FromHours(-3));
        var item=new TtsPlaylistOccurrenceForecast(Guid.NewGuid(),
            weatherRecipe.Code,"bomdia-2026-11-13",time.AddMinutes(20));

        var far=TtsPlaylistPreparationPlanner.Evaluate(
            weatherRecipe,item,time);
        Check(far.Action==TtsPlaylistPreparationAction.WaitingForWindow &&
              far.PreparationOpensAt==time.AddMinutes(12) &&
              far.DesiredReadyBy==time.AddMinutes(15),
            "comando espera até T-8 para tentar ficar pronto em T-5");

        var justBefore=TtsPlaylistPreparationPlanner.Evaluate(
            weatherRecipe,item,time.AddMinutes(11).AddSeconds(59));
        Check(justBefore.Action==TtsPlaylistPreparationAction.WaitingForWindow,
            "não começa antes do buffer necessário para entregar em T-5");

        var close=TtsPlaylistPreparationPlanner.Evaluate(
            weatherRecipe,item,time.AddMinutes(12));
        Check(close.ShouldPrepareNow,
            "aos 8 minutos abre geração para buscar prontidão aos 5");

        var ten=weatherRecipe with { PreGenerationMinutes=10 };
        Check(TtsPlaylistPreparationPlanner.Evaluate(
            ten,item,time.AddMinutes(7)).ShouldPrepareNow,
            "meta de áudio pronto T-10 inicia produção T-13");

        var moved=item with {EstimatedExecution=time.AddHours(2)};
        Check(TtsPlaylistPreparationPlanner.Evaluate(
            weatherRecipe,moved,time.AddMinutes(15)).Action==
            TtsPlaylistPreparationAction.WaitingForWindow,
            "mover bloco futuro recalcula janela, não segue horário antigo");

        var removed=item with {Removed=true};
        Check(TtsPlaylistPreparationPlanner.Evaluate(
            weatherRecipe,removed,time.AddMinutes(15)).Action==
            TtsPlaylistPreparationAction.Removed &&
            !TtsPlaylistPreparationPlanner.SameOccurrence(item,removed),
            "item removido não recebe áudio pendurado no catálogo");

        var noEta=item with {EstimatedExecution=null};
        Check(TtsPlaylistPreparationPlanner.Evaluate(
            weatherRecipe,noEta,time).Action==
            TtsPlaylistPreparationAction.AwaitingRealEta,
            "não adivinha o horário a partir do TXT");

        var clock=catalogue.Recipes.Single(r=>r.Code=="@TTS_AC_HORA")
            with {Enabled=true,PreGenerationMinutes=0};
        var clockItem=item with {Code=clock.Code};
        Check(TtsPlaylistPreparationPlanner.Evaluate(
            clock,clockItem,time.AddMinutes(15)).Action==
            TtsPlaylistPreparationAction.AwaitingLiveClock,
            "hora certa NÃO prepara frase 5 minutos antes");

        var currentSong=catalogue.Recipes.Single(r=>r.Code=="@TTS_REFRAO")
            with {Enabled=true};
        var songItem=item with {Code=currentSong.Code};
        Check(TtsPlaylistPreparationPlanner.Evaluate(
            currentSong,songItem,time.AddMinutes(15)).Action==
            TtsPlaylistPreparationAction.AwaitingConfirmedMusic,
            "chamada musical espera a identidade confirmada no AR");

        var weatherNow=weatherRecipe with {
            Content=TtsRecipeContent.CurrentWeather,
            PreGenerationMinutes=10};
        Check(TtsPlaylistPreparationPlanner.Evaluate(weatherNow,item,
            time.AddMinutes(10)).Action==
            TtsPlaylistPreparationAction.WaitingForWindow &&
            TtsPlaylistPreparationPlanner.Evaluate(weatherNow,item,
                time.AddMinutes(17)).ShouldPrepareNow,
            "temperatura AGORA abre janela curta de 3 minutos");

        Check(TtsPlaylistPreparationPlanner.CurrentWeatherIsFresh(
            time,time.AddMinutes(4)) &&
              !TtsPlaylistPreparationPlanner.CurrentWeatherIsFresh(
                time,time.AddMinutes(6)) &&
              !TtsPlaylistPreparationPlanner.CurrentWeatherIsFresh(
                null,time),
            "temperatura sem observação fresca não pode ir ao ar");

        var a=Guid.NewGuid();var b=Guid.NewGuid();
        Check(TtsPlaylistPreparationPlanner.PlayingSongIsStillCurrent(a,a) &&
             !TtsPlaylistPreparationPlanner.PlayingSongIsStillCurrent(a,b),
            "não anuncia música antiga como tocando agora");

        Check(!TtsPlaylistPreparationPlanner.SameOccurrence(item,
            item with {ProgramRunId="outro-dia"}) &&
              TtsPlaylistPreparationPlanner.SameOccurrence(item,
            item with {EstimatedExecution=time.AddMinutes(21)}),
            "códigos preservam item real ao mover e invalidam edição antiga");

        Console.WriteLine("TTS_PLAYLIST_PREPARATION_ACCEPTANCE_OK");
    }
}
