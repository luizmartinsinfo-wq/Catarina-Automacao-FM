namespace Catarina.TtsCenter;

/// <summary>
/// Verified research result from a trusted adapter. OpenAI script creation
/// and Google TTS are separate injected services; no API key is kept here.
/// </summary>
public sealed record TtsPlaylistVerifiedContext(
    IReadOnlyDictionary<string,string> Facts,
    DateTimeOffset? ObservedAt = null);

public sealed record TtsPlaylistAutoPreparationResult(
    TtsPlaylistPreparationDecision Decision,
    TtsPreparationStatus? Preparation,
    string? Notice = null);

/// <summary>
/// Side-effect boundary for automatic preparation from REAL native playlist
/// forecasts. The host must call ProcessForecastAsync when ETA or item
/// changes, on a worker thread. No polling from AR transport callbacks.
///
/// Integration is not enabled by registering recipes: until the native
/// playlist and research/voice providers call this, no generation occurs.
/// </summary>
public sealed class TtsPlaylistAutoPreparationCoordinator(
    TtsPreGenerationService worker,
    Func<TtsProductionRecipe,TtsPlaylistOccurrenceForecast,
        CancellationToken,Task<TtsPlaylistVerifiedContext?>> research)
{
    public async Task<TtsPlaylistAutoPreparationResult> ProcessForecastAsync(
        TtsProductionCatalogue catalogue,TtsProductionRecipe recipe,
        TtsPlaylistOccurrenceForecast forecast,DateTimeOffset now,
        CancellationToken cancellationToken=default)
    {
        ArgumentNullException.ThrowIfNull(catalogue);
        var decision=TtsPlaylistPreparationPlanner.Evaluate(recipe,forecast,now);
        if(!decision.ShouldPrepareNow)
            return new(decision,null,decision.Reason);

        if(recipe.Output==TtsRecipeOutput.ScriptOnly)
            return new(decision,null,
                "Este quadro produz somente roteiro; não enviar áudio ao AR.");
        if(recipe.Content==TtsRecipeContent.OperatorText)
            return new(decision,null,
                "Fala de texto colado exige texto fornecido pelo operador.");

        TtsPlaylistVerifiedContext? context=null;
        if(recipe.Content is TtsRecipeContent.OpenAiCurrentResearch or
            TtsRecipeContent.CurrentWeather)
        {
            // Fetch *before* asking the TTS engine; never pretend that
            // missing web research can be replaced with made-up facts.
            context=await research(recipe,forecast,cancellationToken)
                .ConfigureAwait(false);
            if(context?.Facts is not {Count:>0})
                return new(decision,
                    worker.ReportMissingFacts(recipe.Code,recipe.ProgramId,
                        recipe.Title,recipe.PresetId,forecast.ProgramRunId,
                        forecast.EstimatedExecution,now),
                    "Dados confirmados indisponíveis; nada foi gerado.");
            if(recipe.Content==TtsRecipeContent.CurrentWeather &&
               !TtsPlaylistPreparationPlanner.CurrentWeatherIsFresh(
                    context.ObservedAt,now))
                return new(decision,
                    worker.ReportMissingFacts(recipe.Code,recipe.ProgramId,
                        recipe.Title,recipe.PresetId,forecast.ProgramRunId,
                        forecast.EstimatedExecution,now),
                    "Temperatura atual sem medição recente. Não gerar.");
        }
        // One actual playlist card = one edition. Moving the card recalculates
        // the horizon but does not create a duplicate paid voice request.
        var uniqueRun=forecast.ProgramRunId+"|"+
            forecast.PlaylistItemId.ToString("N");
        var req=new TtsProductionRequest(recipe.PresetId,uniqueRun,
            TtsTrigger.Scheduled,now,context?.Facts);
        var preparationHorizon=
            forecast.EstimatedExecution!.Value-decision.PreparationOpensAt!.Value;
        var prepared=await worker.PrepareAsync(catalogue,req,
            forecast.EstimatedExecution,now,
            preparationHorizon,cancellationToken).ConfigureAwait(false);
        return new(decision,prepared,
            prepared.State is TtsPreparationState.Ready or
                TtsPreparationState.Reused
                ? "Áudio gerado; confirmar o item e os dados novamente antes de tocar."
                : prepared.Error);
    }
}
