namespace Catarina.TtsCenter;

/// <summary>
/// Only the actual native PLAYLIST execution forecast may supply this ETA.
/// Never substitute the TXT block label or a manually programmed clock time.
/// A new occurrence represents the same UI/AR item even when it is moved.
/// </summary>
public sealed record TtsPlaylistOccurrenceForecast(
    Guid PlaylistItemId, string Code, string ProgramRunId,
    DateTimeOffset? EstimatedExecution,
    bool Removed = false);

public enum TtsPlaylistPreparationAction
{
    Disabled,
    AwaitingRealEta,
    WaitingForWindow,
    PrepareNow,
    AwaitingLiveClock,
    AwaitingConfirmedMusic,
    Removed,
    ManualOnly,
    TooLate
}

public sealed record TtsPlaylistPreparationDecision(
    Guid PlaylistItemId, string Code, string ProgramRunId,
    TtsPlaylistPreparationAction Action,
    DateTimeOffset? ExpectedExecution,
    DateTimeOffset? PreparationOpensAt,
    string Reason)
{
    public bool ShouldPrepareNow => Action==TtsPlaylistPreparationAction.PrepareNow;
}

/// <summary>
/// Planner without side effects. A native host can evaluate this whenever
/// ETA, playlist, current item or settings change. It MUST NOT poll an API
/// from the AR callback, insert records, mutate the TXT or render audio.
/// </summary>
public static class TtsPlaylistPreparationPlanner
{
    public static TtsPlaylistPreparationDecision Evaluate(
        TtsProductionRecipe recipe,
        TtsPlaylistOccurrenceForecast occurrence,
        DateTimeOffset now)
    {
        ArgumentNullException.ThrowIfNull(recipe);
        ArgumentNullException.ThrowIfNull(occurrence);
        if(occurrence.PlaylistItemId==Guid.Empty ||
           string.IsNullOrWhiteSpace(occurrence.Code) ||
           string.IsNullOrWhiteSpace(occurrence.ProgramRunId))
            throw new ArgumentException("Item da playlist sem identificação estável.");
        if(!string.Equals(recipe.Code,occurrence.Code,
            StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException(
                "Código diferente do comando TTS associado ao item.");
        if(recipe.PreGenerationMinutes is <0 or >2880)
            throw new ArgumentOutOfRangeException(nameof(recipe),
                "Janela de antecipação inválida.");

        TtsPlaylistPreparationDecision Result(
            TtsPlaylistPreparationAction action,string reason,
            DateTimeOffset? opens=null)=>
            new(occurrence.PlaylistItemId,recipe.Code,occurrence.ProgramRunId,
                action,occurrence.EstimatedExecution,opens,reason);

        if(occurrence.Removed)
            return Result(TtsPlaylistPreparationAction.Removed,
                "O item foi removido da fila. Não gerar nem reutilizar áudio.");
        if(!recipe.Enabled)
            return Result(TtsPlaylistPreparationAction.Disabled,
                "Rotina desativada no cadastro.");
        if(recipe.Trigger==TtsRecipeTrigger.Manual)
            return Result(TtsPlaylistPreparationAction.ManualOnly,
                "Este quadro só é produzido sob comando humano.");
        if(occurrence.EstimatedExecution is null)
            return Result(TtsPlaylistPreparationAction.AwaitingRealEta,
                "Aguardar previsão de execução da playlist real.");
        var eta=occurrence.EstimatedExecution.Value;
        if(recipe.Content==TtsRecipeContent.CurrentClock)
            return Result(TtsPlaylistPreparationAction.AwaitingLiveClock,
                "A hora certa depende do minuto real do disparo, nunca da ETA.",
                eta);
        if(recipe.Content is TtsRecipeContent.NextConfirmedSong or
            TtsRecipeContent.PlayingSong)
            return Result(TtsPlaylistPreparationAction.AwaitingConfirmedMusic,
                "Aguarde a identidade da música confirmada pela saída AR.",
                eta);
        if(eta<now)
            return Result(TtsPlaylistPreparationAction.TooLate,
                "A ETA ficou no passado. Reavaliar a grade antes de gerar.");
        var minutes=recipe.Content==TtsRecipeContent.CurrentWeather
            ? Math.Min(recipe.PreGenerationMinutes,5)
            : recipe.PreGenerationMinutes;
        var begin=eta.AddMinutes(-minutes);
        if(now<begin)
            return Result(TtsPlaylistPreparationAction.WaitingForWindow,
                "O áudio será gerado próximo da entrada real da playlist.",
                begin);
        return Result(TtsPlaylistPreparationAction.PrepareNow,
            "Janela aberta. Preparar texto e voz no worker, fora do AR.",
            begin);
    }

    /// <summary>
    /// Used immediately before dispatch. A stable script can be reused,
    /// but an item removed or with a different identity cannot be played.
    /// Live weather and song/clock are additionally gated below.
    /// </summary>
    public static bool SameOccurrence(
        TtsPlaylistOccurrenceForecast preparedFor,
        TtsPlaylistOccurrenceForecast current)
    {
        return !current.Removed && !preparedFor.Removed &&
            preparedFor.PlaylistItemId==current.PlaylistItemId &&
            string.Equals(preparedFor.Code,current.Code,
                StringComparison.OrdinalIgnoreCase) &&
            string.Equals(preparedFor.ProgramRunId,current.ProgramRunId,
                StringComparison.Ordinal) &&
            current.EstimatedExecution is not null;
    }

    /// <summary>
    /// Current conditions are safe only with actual observed timestamp
    /// from a reputable weather source. If stale, cancel/refresh; NEVER
    /// announce an old temperature as "agora".
    /// </summary>
    public static bool CurrentWeatherIsFresh(
        DateTimeOffset? observedAt,DateTimeOffset actualPlayout)
    {
        if(observedAt is null)return false;
        var age=actualPlayout-observedAt.Value;
        return age>=TimeSpan.Zero && age<=TimeSpan.FromMinutes(5);
    }

    /// <summary>
    /// An announcement of "playing now" is allowed only when the confirmed
    /// AR item at the instant of playback matches the verified source item.
    /// </summary>
    public static bool PlayingSongIsStillCurrent(
        Guid confirmedSongAtGeneration,Guid confirmedSongAtPlayout) =>
        confirmedSongAtGeneration!=Guid.Empty &&
        confirmedSongAtGeneration==confirmedSongAtPlayout;
}
