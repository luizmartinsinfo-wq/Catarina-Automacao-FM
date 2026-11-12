namespace Catarina.PlaylistCoreV2.Shadow;

/// <summary>
/// Data copied READ-ONLY from StudioPlaybackEngine.CurrentEntrySnapshot(),
/// QueueSnapshot(), CurrentRemaining, and the audio analyzer/catalogue.
/// The adapter does not hold or call the native engine, nor WPF controls.
/// </summary>
public sealed record ObservedEngineItem(
    LegacyQueueObservation QueueIdentity, PlaylistKind Kind,
    EffectiveLength? UsefulLength, bool IsLoop = false);

public sealed record ObservedEngineTiming(
    DateTimeOffset ObservedAt, ForecastTransport Transport,
    ObservedEngineItem? NowPlaying, TimeSpan? ActualRemaining,
    IReadOnlyList<ObservedEngineItem> ActualPendingQueue,
    long ObservationSequence);

public static class LegacyEngineEtaAdapter
{
    /// <summary>
    /// Caller MUST provide reconciled future V2 IDs after the real queue
    /// cursor, never all TXT items from the beginning of the day.
    /// No data is written to playlist or engine. Never infer current identity
    /// from displayed index or from a repeated code without exact match.
    /// </summary>
    public static ForecastInput Build(
        PlaylistState state, ObservedEngineTiming engine,
        IReadOnlySet<Guid> reconciledFutureIds,
        IReadOnlyDictionary<Guid, EffectiveLength> measuredFutureLengths,
        TimeZoneInfo stationZone, TimeSpan musicCrossfade,
        TimeSpan transitionJitter,
        HardClockForecastPolicy hardClockPolicy = HardClockForecastPolicy.NominalOnly)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(engine);
        PlaylistRules.Validate(state);
        ArgumentNullException.ThrowIfNull(engine.ActualPendingQueue);
        ArgumentNullException.ThrowIfNull(reconciledFutureIds);
        ArgumentNullException.ThrowIfNull(measuredFutureLengths);
        ArgumentNullException.ThrowIfNull(stationZone);

        ForecastOccurrence Adapt(ObservedEngineItem item, bool onAir)
        {
            ArgumentNullException.ThrowIfNull(item);
            var association = StationShadowBridge.Associate(state,item.QueueIdentity,onAir);
            if (association.Status == QueueAssociationStatus.Ambiguous)
                throw new InvalidDataException(
                    "Queued repeated code/path cannot be identified reliably; ETA projection blocked");
            // The legacy 'IsPauseCommand' is also set for LEITURA. Require the
            // explicit command code before classifying a manual pause.
            var kind = item.QueueIdentity.Code.Equals("@PAUSA",StringComparison.OrdinalIgnoreCase)
                ? PlaylistKind.Pause
                : item.QueueIdentity.Code.Equals("@LEITURA",StringComparison.OrdinalIgnoreCase)
                ? PlaylistKind.Reading : item.Kind;
            var length = item.UsefulLength;
            if (item.IsLoop && length is { } known)
                length = known with { Loops = true };
            return new ForecastOccurrence(association.StableItemId,kind,
                item.QueueIdentity.Code,length,association.Block,
                LegacyQueueId:item.QueueIdentity.LegacyId,IsQueued:!onAir);
        }
        CurrentAirTiming? current = null;
        if (engine.NowPlaying is { } playing)
        {
            var occurrence = Adapt(playing,true);
            EffectiveLength? remaining = null;
            if (engine.ActualRemaining is { } duration && duration >= TimeSpan.Zero &&
                engine.Transport == ForecastTransport.Running && !playing.IsLoop)
                remaining = EffectiveLength.Measured(duration,
                    margin:TimeSpan.FromMilliseconds(250),
                    music:occurrence.Length?.AllowsMusicCrossfade == true);
            current = new(occurrence,remaining);
        }
        var actualPending = engine.ActualPendingQueue.Select(e=>Adapt(e,false)).ToArray();
        var queueIds = actualPending.Where(q=>q.StableId.HasValue)
            .Select(q=>q.StableId!.Value).ToHashSet();
        if (current?.Occurrence.StableId is Guid id) queueIds.Add(id);
        var future = ContinuousEtaForecast.FromReconciledPlan(state,
            reconciledFutureIds,measuredFutureLengths,stationZone,queueIds);
        return new ForecastInput(engine.ObservedAt,engine.Transport,current,
            actualPending,future,stationZone,state.Revision,engine.ObservationSequence,
            musicCrossfade,transitionJitter,hardClockPolicy);
    }
}