using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Catarina.PlaylistCoreV2;

// The clock forecast is a READ-ONLY projection. It does not change the AR,
// schedule, journal, or any device. Caller must supply the observed engine queue
// followed by an already reconciled future playlist (not stale TXT rows).
public enum ForecastTransport { Running, Paused, Stopped }
public enum ForecastCertainty { OnAir, Calculated, Approximate, FixedClockNominal, Conditional, Unavailable }
public enum HardClockForecastPolicy { NominalOnly, EnforcedByEngine }

/// <summary>
/// Effective on-air length, after intro/outro/silence markers. The bounds
/// express measurement error, not permission to play past an end marker.
/// A loop/reading/PAUSA has no predictable completion unless an operator
/// provides an explicit measured remaining duration for an active instance.
/// </summary>
public sealed record EffectiveLength(TimeSpan Minimum, TimeSpan Maximum,
    bool AllowsMusicCrossfade = false, bool Loops = false)
{
    public static EffectiveLength Measured(TimeSpan length, TimeSpan? margin = null,
        bool music = false, bool loop = false)
    {
        var epsilon = margin ?? TimeSpan.Zero;
        if (length < TimeSpan.Zero || epsilon < TimeSpan.Zero)
            throw new ArgumentOutOfRangeException(nameof(length));
        return new(length > epsilon ? length - epsilon : TimeSpan.Zero,
            length + epsilon, music, loop);
    }
    public void Validate()
    {
        if (Minimum < TimeSpan.Zero || Maximum < Minimum)
            throw new ArgumentOutOfRangeException(nameof(Minimum),
                "Effective duration must have non-negative ordered limits");
    }
}

/// <summary>One occurrence. StableId is the V2 item GUID, never a DataGrid position.
/// For legacy queued items whose identity cannot be mapped unambiguously, leave
/// StableId null, provide LegacyQueueId and do not pretend it matches a V2 item.
/// </summary>
public sealed record ForecastOccurrence(
    Guid? StableId, PlaylistKind Kind, string Code, EffectiveLength? Length,
    BlockId? Block = null, string? LegacyQueueId = null,
    bool IsQueued = false, DateTimeOffset? HardClockAt = null)
{
    public bool IsPause => Kind == PlaylistKind.Pause;
    public bool IsUnbounded => IsPause || Kind == PlaylistKind.Reading ||
        Length is null || Length.Loops;
}

/// <summary>Observed current AR item and the remaining useful-playback length.
/// Do not derive remaining duration by subtracting wall time from nominal TXT.
/// </summary>
public sealed record CurrentAirTiming(ForecastOccurrence Occurrence,
    EffectiveLength? Remaining, DateTimeOffset? ActualStartedAt = null);

/// <summary>
/// Already-ordered running queue and future source. FuturePlan must start
/// AFTER the real engine/playlist cursor; use stable IDs to avoid duplicates.
/// Missing/unmapped queue items are explicit unknown barriers, not discarded.
/// </summary>
public sealed record ForecastInput(
    DateTimeOffset ObservedAt,
    ForecastTransport Transport,
    CurrentAirTiming? OnAir,
    IReadOnlyList<ForecastOccurrence> PendingQueue,
    IReadOnlyList<ForecastOccurrence> FuturePlan,
    TimeZoneInfo StationZone,
    long PlaylistRevision,
    long ObservationSequence,
    TimeSpan MusicCrossfade,
    TimeSpan TransitionJitter,
    HardClockForecastPolicy HardClockPolicy = HardClockForecastPolicy.NominalOnly,
    TimeSpan? HardClockJitter = null);

public sealed record ForecastEntry(
    ForecastOccurrence Occurrence,
    ForecastCertainty Certainty,
    DateTimeOffset? EarliestUtc,
    DateTimeOffset? LatestUtc,
    DateTimeOffset? NominalClockUtc,
    string Reason)
{
    // The UTC instants stay correct across midnight, offset changes and DST.
    public DateTimeOffset? EarliestLocal(TimeZoneInfo zone) => EarliestUtc is null
        ? null : TimeZoneInfo.ConvertTime(EarliestUtc.Value, zone);
    public DateTimeOffset? LatestLocal(TimeZoneInfo zone) => LatestUtc is null
        ? null : TimeZoneInfo.ConvertTime(LatestUtc.Value, zone);
    public DateTimeOffset? NominalLocal(TimeZoneInfo zone) => NominalClockUtc is null
        ? null : TimeZoneInfo.ConvertTime(NominalClockUtc.Value, zone);
    public TimeSpan? WindowWidth => EarliestUtc is not null && LatestUtc is not null
        ? LatestUtc.Value - EarliestUtc.Value : null;
}

public sealed record ForecastSnapshot(
    long PlaylistRevision, long ObservationSequence, DateTimeOffset CalculatedAt,
    IReadOnlyList<ForecastEntry> Entries, string Fingerprint)
{
    public ForecastEntry? Find(Guid id) => Entries.SingleOrDefault(e => e.Occurrence.StableId == id);
}

public static class ContinuousEtaForecast
{
    /// <summary>Generate hours or days ahead, honoring actual queue order and
    /// independent MAPA->GRADE block order. No artificial 4/6-hour limit.</summary>
    public static ForecastSnapshot Calculate(ForecastInput input)
    {
        ArgumentNullException.ThrowIfNull(input);
        if (input.PlaylistRevision < 0 || input.ObservationSequence < 0 ||
            input.MusicCrossfade < TimeSpan.Zero || input.TransitionJitter < TimeSpan.Zero ||
            input.HardClockJitter is { } hc && hc < TimeSpan.Zero)
            throw new ArgumentOutOfRangeException(nameof(input));
        ArgumentNullException.ThrowIfNull(input.StationZone);
        ArgumentNullException.ThrowIfNull(input.PendingQueue);
        ArgumentNullException.ThrowIfNull(input.FuturePlan);

        // Queue is authoritative for items already buffered. Never reorder
        // queued ads to fit TXT times. Drop only an identical stable V2 ID from
        // the future projection, not the same audio code (duplicates are legal).
        var sequence = new List<ForecastOccurrence>(
            input.PendingQueue.Count + input.FuturePlan.Count);
        var ids = new HashSet<Guid>();
        if (input.OnAir?.Occurrence.StableId is Guid playingId)
            ids.Add(playingId);
        foreach (var item in input.PendingQueue)
        {
            Validate(item);
            if (item.StableId is Guid id && !ids.Add(id))
                throw new InvalidDataException("Same V2 item ID appears twice in AR/queue");
            sequence.Add(item with { IsQueued = true });
        }
        foreach (var item in input.FuturePlan)
        {
            Validate(item);
            if (item.StableId is not Guid id)
                throw new InvalidDataException("A future planned item must have its permanent GUID");
            if (ids.Add(id)) sequence.Add(item with { IsQueued = false });
            // If already pending in actual AR, it must not be forecast twice.
        }
        // Do not fabricate timestamps for missing or stationary transport.
        var running = input.Transport == ForecastTransport.Running && input.OnAir is not null;
        var results = new List<ForecastEntry>(sequence.Count + (input.OnAir is null ? 0 : 1));
        DateTimeOffset? earliest = null, latest = null;
        ForecastOccurrence? previous = null;
        EffectiveLength? remaining = null;
        var conditional = false;
        var manualHold = false; // Once PAUSA/reading/loop holds AR, a hard TXT label is not a resume command.
        var reason = "";
        if (input.OnAir is { } current)
        {
            Validate(current.Occurrence);
            current.Remaining?.Validate();
            results.Add(new(current.Occurrence, ForecastCertainty.OnAir,
                current.ActualStartedAt?.ToUniversalTime(), current.ActualStartedAt?.ToUniversalTime(),
                null, input.Transport == ForecastTransport.Running
                    ? "Tocando agora: início observado, não horário TXT"
                    : "Áudio atual sem avanço automático confirmado"));
            previous = current.Occurrence;
            remaining = current.Remaining;
            if (running && remaining is not null && !remaining.Loops &&
                !previous.IsPause && previous.Kind != PlaylistKind.Reading)
            {
                earliest = input.ObservedAt.ToUniversalTime();
                latest = earliest;
            }
            else
            {
                conditional = true;
                reason = input.Transport switch
                {
                    ForecastTransport.Paused => "AR pausado: próximo horário depende de retomar",
                    ForecastTransport.Stopped => "AR parado: não há horário real de execução",
                    _ => "Restante do áudio no AR não foi medido ou depende do operador"
                };
            }
        }
        else
        {
            conditional = true;
            reason = "Não há áudio confirmado no AR; início da fila depende de PLAY";
        }

        foreach (var occurrence in sequence)
        {
            var hard = occurrence.HardClockAt?.ToUniversalTime();
            DateTimeOffset? candidateMin = null, candidateMax = null;
            var label = ForecastCertainty.Unavailable;
            var why = reason;
            if (!conditional && earliest.HasValue && latest.HasValue && remaining is not null)
            {
                var overlap = CrossfadeOverlap(previous, occurrence, remaining,
                    input.MusicCrossfade);
                candidateMin = earliest.Value + remaining.Minimum - overlap;
                candidateMax = latest.Value + remaining.Maximum - overlap + input.TransitionJitter;
                label = candidateMin == candidateMax ? ForecastCertainty.Calculated : ForecastCertainty.Approximate;
                why = "Previsão pela duração útil restante, sequência real e transições";
            }
            if (hard is { } nominal)
            {
                // Nominal hard-clock is NOT proof the AR will actually start
                // at that time. Only configured/verified engine enforcement
                // can turn the anchor into a projected execution instant.
                if (running && !manualHold &&
                    input.HardClockPolicy == HardClockForecastPolicy.EnforcedByEngine &&
                    nominal >= input.ObservedAt.ToUniversalTime())
                {
                    var tolerance = input.HardClockJitter ?? TimeSpan.Zero;
                    candidateMin = nominal - tolerance;
                    candidateMax = nominal + tolerance;
                    label = tolerance == TimeSpan.Zero ? ForecastCertainty.Calculated
                        : ForecastCertainty.Approximate;
                    why = "Horário rígido: considera execução forçada pelo motor do AR";
                    conditional = false;
                }
                else
                {
                    candidateMin = null;
                    candidateMax = null;
                    label = ForecastCertainty.FixedClockNominal;
                    why = "Horário rígido do TXT; execução real ainda não confirmada pelo AR";
                    conditional = true;
                }
            }
            else if (candidateMin is null || candidateMax is null)
            {
                label = conditional ? ForecastCertainty.Conditional : ForecastCertainty.Unavailable;
                why = string.IsNullOrEmpty(why) ? "Horário ainda não determinável" : why;
            }

            results.Add(new(occurrence, label, candidateMin, candidateMax, hard, why));

            if (label is ForecastCertainty.FixedClockNominal or ForecastCertainty.Conditional or
                ForecastCertainty.Unavailable)
            {
                earliest = null;
                latest = null;
                conditional = true;
                remaining = null;
                reason = occurrence.IsPause
                    ? "Após PAUSA, depende de PLAY manual"
                    : occurrence.Kind == PlaylistKind.Reading
                    ? "Após LEITURA, depende da conclusão pelo locutor"
                    : occurrence.Length?.Loops == true
                    ? "Após trilha em loop, depende de encerramento manual"
                    : why;
                previous = occurrence;
                continue;
            }
            earliest = candidateMin;
            latest = candidateMax;
            previous = occurrence;
            remaining = occurrence.Length;
            if (occurrence.IsPause || occurrence.Kind == PlaylistKind.Reading ||
                remaining is null || remaining.Loops)
            {
                // The PAUSA/loop START is forecastable; its END is not.
                conditional = true;
                manualHold |= occurrence.IsPause || occurrence.Kind == PlaylistKind.Reading ||
                    remaining?.Loops == true;
                reason = occurrence.IsPause
                    ? "PAUSA aguardará retomada manual; posteriores sem ETA confiável"
                    : occurrence.Kind == PlaylistKind.Reading
                    ? "LEITURA ao vivo depende da duração do locutor"
                    : remaining?.Loops == true
                    ? "Trilha em loop não tem horário definido de término"
                    : "Duração não medida (arquivo, TTS ou áudio não encontrado)";
            }
            else
            {
                conditional = false;
                reason = "";
            }
        }
        var hashSource = results.Select(r => new
        {
            r.Occurrence.StableId, r.Occurrence.Code, r.Certainty,
            r.EarliestUtc, r.LatestUtc, r.NominalClockUtc, r.Reason
        });
        var bytes = Encoding.UTF8.GetBytes(JsonSerializer.Serialize(hashSource, PlaylistJson.Options));
        var fingerprint = Convert.ToHexString(SHA256.HashData(bytes));
        return new(input.PlaylistRevision, input.ObservationSequence,
            input.ObservedAt, results, fingerprint);
    }

    private static TimeSpan CrossfadeOverlap(ForecastOccurrence? before,
        ForecastOccurrence after, EffectiveLength remaining, TimeSpan configured)
    {
        if (before is null || before.Kind != PlaylistKind.Audio ||
            after.Kind != PlaylistKind.Audio ||
            remaining.AllowsMusicCrossfade != true ||
            after.Length?.AllowsMusicCrossfade != true || configured == TimeSpan.Zero)
            return TimeSpan.Zero;
        // The engine cannot overlap more than the actual remaining segment.
        // The lower bound determines a safe minimum for both forecast limits.
        return TimeSpan.FromTicks(Math.Min(configured.Ticks, Math.Min(remaining.Minimum.Ticks,
            after.Length.Minimum.Ticks)));
    }

    private static void Validate(ForecastOccurrence item)
    {
        ArgumentNullException.ThrowIfNull(item);
        if (string.IsNullOrWhiteSpace(item.Code))
            throw new InvalidDataException("Forecast occurrence without code");
        item.Length?.Validate();
    }

    /// <summary>Make future rows from a reconciled V2 snapshot. Caller MUST
    /// provide real cursor/completed/queued IDs; passing an entire past day
    /// as future would incorrectly replay historical blocks.</summary>
    public static IReadOnlyList<ForecastOccurrence> FromReconciledPlan(
        PlaylistState state, IReadOnlySet<Guid> futureIds,
        IReadOnlyDictionary<Guid, EffectiveLength> measured, TimeZoneInfo zone,
        IReadOnlySet<Guid>? alreadyQueued = null)
    {
        ArgumentNullException.ThrowIfNull(state);
        PlaylistRules.Validate(state);
        var planned = new List<ForecastOccurrence>();
        foreach (var block in PlaylistRules.InExecutionOrder(state))
        {
            for (var i = 0; i < block.Items.Count; i++)
            {
                var item = block.Items[i];
                if (!futureIds.Contains(item.Id) || alreadyQueued?.Contains(item.Id) == true)
                    continue;
                DateTimeOffset? hard = null;
                if (i == 0 && block.HardStart)
                    hard = ResolveHardClock(block.Id, zone);
                measured.TryGetValue(item.Id, out var length);
                planned.Add(new(item.Id, item.Kind, item.Code, length, block.Id,
                    HardClockAt: hard));
            }
        }
        return planned;
    }

    public static DateTimeOffset ResolveHardClock(BlockId id, TimeZoneInfo zone)
    {
        var local = DateTime.SpecifyKind(id.Date.ToDateTime(id.Clock), DateTimeKind.Unspecified);
        if (zone.IsInvalidTime(local) || zone.IsAmbiguousTime(local))
            throw new InvalidOperationException("Local hard-clock instant ambiguous; cannot give false exact ETA");
        return new DateTimeOffset(local, zone.GetUtcOffset(local));
    }
}

public enum ForecastPublishResult { Published, Unchanged, IgnoredOlder, RejectedDivergent }

/// <summary>
/// Forecast updates every tick, but must never let a delayed stale sample
/// overwrite the latest on-air timing or a new playlist revision.
/// </summary>
public sealed class ForecastRevisionGate
{
    public ForecastSnapshot? Current { get; private set; }

    public ForecastPublishResult TryPublish(ForecastSnapshot incoming)
    {
        ArgumentNullException.ThrowIfNull(incoming);
        if (Current is null || incoming.PlaylistRevision > Current.PlaylistRevision ||
            incoming.PlaylistRevision == Current.PlaylistRevision &&
                incoming.ObservationSequence > Current.ObservationSequence)
        {
            Current = incoming;
            return ForecastPublishResult.Published;
        }
        if (incoming.PlaylistRevision < Current.PlaylistRevision ||
            incoming.ObservationSequence < Current.ObservationSequence)
            return ForecastPublishResult.IgnoredOlder;
        return incoming.Fingerprint == Current.Fingerprint
            ? ForecastPublishResult.Unchanged : ForecastPublishResult.RejectedDivergent;
    }
}

/// <summary>Compact presentation text for the existing card; no XAML changes.
/// Clock text is always labelled a PREVISION, never an exact guarantee.</summary>
public sealed record ForecastClockText(string Short, string Detail, bool HasActualPrediction);
public static class ForecastClockFormatter
{
    public static ForecastClockText Format(ForecastEntry entry, TimeZoneInfo zone,
        DateTimeOffset observedAt)
    {
        ArgumentNullException.ThrowIfNull(entry);
        ArgumentNullException.ThrowIfNull(zone);
        var localNow = TimeZoneInfo.ConvertTime(observedAt, zone);
        if (entry.Certainty == ForecastCertainty.OnAir)
            return new("NO AR", "Áudio já em execução; início observado pelo motor", true);
        if (entry.Certainty == ForecastCertainty.FixedClockNominal)
        {
            var nominal = entry.NominalLocal(zone);
            var when = nominal is { } instant ? Clock(instant, localNow) : "?";
            return new($"TXT {when}",
                "Horário fixo programado, ainda não confirmado como início real", false);
        }
        var from = entry.EarliestLocal(zone);
        var until = entry.LatestLocal(zone);
        if (from is null || until is null)
        {
            var waiting = entry.Reason.Contains("PAUSA", StringComparison.OrdinalIgnoreCase)
                ? "APÓS PAUSA" : entry.Reason.Contains("LEITURA", StringComparison.OrdinalIgnoreCase)
                ? "APÓS LEITURA" : entry.Reason.Contains("loop", StringComparison.OrdinalIgnoreCase)
                ? "APÓS TRILHA" : "HORÁRIO INDEFINIDO";
            return new(waiting, entry.Reason, false);
        }
        var center = from.Value + TimeSpan.FromTicks((until.Value - from.Value).Ticks / 2);
        if (until.Value - from.Value >= TimeSpan.FromMinutes(1))
            return new($"PREV. {Clock(center,localNow)}",
                $"Janela estimada: {Clock(from.Value,localNow)} a {Clock(until.Value,localNow)}. " +
                entry.Reason, true);
        if (from.Value == until.Value)
            return new($"PREV. {Clock(center,localNow)}",
                "Horário calculado com os dados conhecidos; sujeito a intervenção e variação real", true);
        return new($"≈ {Clock(center,localNow)}",
            $"Entre {Clock(from.Value,localNow)} e {Clock(until.Value,localNow)}. " + entry.Reason, true);
    }

    private static string Clock(DateTimeOffset local, DateTimeOffset nowLocal) =>
        local.Date == nowLocal.Date ? local.ToString("HH:mm:ss")
        : local.ToString("dd/MM HH:mm:ss");
}