namespace Catarina.TtsCenter;

/// <summary>
/// Native Studio must implement this interface against the ACTUAL playback
/// engine. UI projection, ETA, TXT schedule and projected queue are not
/// authoritative evidence of a song's completed playback.
/// </summary>
public interface IStationArReadOnlySource
{
    StationArReadOnlySnapshot Observe(string programRunId);
}

public sealed record StationQueuedMusic(
    Guid? StablePlaylistItemId,
    string Artist,
    string Title,
    bool Enabled,
    string Kind);

public sealed record StationArReadOnlySnapshot(
    string RunId,
    DateTimeOffset CapturedAt,
    bool IsArAuthoritative,
    bool HasFullHistorySinceRunStart,
    IReadOnlyList<AirPlayback> PlaybackHistory,
    IReadOnlyList<StationQueuedMusic> ActualQueue,
    Guid? CurrentOnAirMusicId = null);

/// <summary>
/// Glue between a trustworthy station read model and TopTenCueComposer.
/// Does NOT reference or update the playlist/transport. If any required
/// identity or continuity evidence is absent, the spoken cue is blocked.
/// </summary>
public static class TopTenLiveCueBridge
{
    // The native QueueEntry.Kind is "Música", not the English enum name.
    // Do not infer music from file extension or from a filename.
    public static bool IsStationMusicKind(string? kind) =>
        string.Equals(kind, "Música", StringComparison.OrdinalIgnoreCase) ||
        string.Equals(kind, "Musica", StringComparison.OrdinalIgnoreCase) ||
        string.Equals(kind, "Music", StringComparison.OrdinalIgnoreCase);

    // Native QueueEntry.Id uses Guid.NewGuid().ToString("N"). Parse only the
    // actual occurrence ID, never hash an audio path to invent identity.
    public static Guid? TryNativeOccurrenceId(string? entryId) =>
        Guid.TryParseExact(entryId, "N", out var value) && value != Guid.Empty
            ? value : null;

    public static TopTenCueResult Prepare(
        TtsProductionCatalogue catalogue,
        TopTenRun run,
        TopTenCue cue,
        IStationArReadOnlySource source,
        DateTimeOffset now,
        RecapWindow window = RecapWindow.AllPlayed,
        DateTimeOffset? recapSince = null)
    {
        if (source is null) return TopTenCueResult.Reject("Leitor real do AR não está conectado.");
        if (string.IsNullOrWhiteSpace(run.RunId))
            return TopTenCueResult.Reject("Edição do programa sem identificação.");
        StationArReadOnlySnapshot? snapshot;
        try { snapshot = source.Observe(run.RunId); }
        catch (Exception ex) when (ex is IOException or InvalidOperationException)
        {
            return TopTenCueResult.Reject("Histórico real do AR indisponível: " + ex.Message);
        }
        if (snapshot is null ||
            !string.Equals(snapshot.RunId,run.RunId,StringComparison.Ordinal))
            return TopTenCueResult.Reject("Dados do AR não correspondem à edição atual.");
        if (!snapshot.IsArAuthoritative)
            return TopTenCueResult.Reject("Dados são apenas previsão da grade; não servem para locução factual.");
        if (!snapshot.HasFullHistorySinceRunStart)
            return TopTenCueResult.Reject(
                "Histórico incompleto após reinício; não arriscar repetir posições.");
        var delta = now - snapshot.CapturedAt;
        if (delta > TimeSpan.FromSeconds(10) || delta < TimeSpan.FromSeconds(-10))
            return TopTenCueResult.Reject("Dados do AR desatualizados; atualizar antes de gerar a fala.");
        if (snapshot.PlaybackHistory is null || snapshot.ActualQueue is null)
            return TopTenCueResult.Reject("Leitura do AR incompleta.");
        if (snapshot.PlaybackHistory.Any(e => e.IsMusic && e.EndedAt is not null &&
                                               e.EndedAt < e.StartedAt))
            return TopTenCueResult.Reject("Histórico musical contém horários invertidos.");
        if (snapshot.CurrentOnAirMusicId is Guid current && current != Guid.Empty &&
            snapshot.PlaybackHistory.Any(e => e.PlaylistItemId == current &&
                                             e.EndedAt is not null))
            return TopTenCueResult.Reject(
                "AR indica a mesma música no ar e concluída; atualizar histórico.");
        if (snapshot.ActualQueue.Any(q => q.Enabled &&
                IsStationMusicKind(q.Kind) &&
                (q.StablePlaylistItemId is null || q.StablePlaylistItemId == Guid.Empty)))
            return TopTenCueResult.Reject(
                "Fila musical não possui identificação de ocorrência; não presumir posição.");

        // The FIRST actual upcoming music in the real transport is decisive.
        // A stray music before the ranked one blocks announcing that rank;
        // commercials and TTS are not counted as tracks.
        var nextMusic = snapshot.ActualQueue.FirstOrDefault(q =>
            q.Enabled && IsStationMusicKind(q.Kind));
        var nextId = nextMusic?.StablePlaylistItemId;

        return TopTenCueComposer.Prepare(catalogue,new TopTenCueRequest(
            run, cue, snapshot.PlaybackHistory,
            cue == TopTenCue.AnnounceNext ? nextId : null,
            window, recapSince, now));
    }
}
