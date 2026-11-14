using System.Collections.Concurrent;
using System.Globalization;
using System.Security.Cryptography;
using System.Text;
using System.Windows.Threading;
using Catarina.Native.Models;
using Catarina.Native.Services;
using Catarina.PlaylistCoreV2;
using NAudio.Wave;

namespace Catarina.Native;

/// <summary>
/// V2's first LIVE WPF integration. Forecasts what the existing engine will do,
/// but has no reference to its mutating methods. This does NOT switch the old
/// editor/journal to V2; that migration has a separate release gate.
/// </summary>
public partial class MainWindow
{
    private sealed record V2EtaRow(string Key, string Code, string Path, PlaylistKind Kind,
        bool Music, bool Loop, DateTimeOffset? HardClockAt, bool IsPlanned);
    private sealed record V2EtaLabel(string Time, string Caption, string Detail,
        DateTimeOffset? ActualEta = null);
    private static readonly ConcurrentDictionary<string, TimeSpan> V2DurationCache = new(StringComparer.OrdinalIgnoreCase);
    private readonly DispatcherTimer _v2EtaTimer = new() { Interval = TimeSpan.FromSeconds(15) };
    private long _v2EtaJobSequence;
    private bool _v2EtaBusy;
    private string _v2EtaRequestedSignature = "";
    private string _v2EtaPublishedSignature = "";
    private DateTime _v2EtaRequestedAtUtc = DateTime.MinValue;
    private IReadOnlyDictionary<string, V2EtaLabel> _v2EtaPublished = new Dictionary<string, V2EtaLabel>();

    private void InitializePlaylistV2Eta()
    {
        _v2EtaTimer.Tick += (_, _) =>
        {
            if (_loading || Dispatcher.HasShutdownStarted ||
                _operationalDragging || OperationalScheduleGrid is null) return;
            // Never write to the engine or to TXT; only ask the existing DataGrid
            // projection to reconsider its forecast annotations.
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
        };
        _v2EtaTimer.Start();
    }

    private OperationalScheduleRow[] AnnotatePlaylistV2Eta(
        IReadOnlyList<OperationalScheduleRow> allRows, QueueEntry? onAir,
        IReadOnlyList<QueueEntry> actualQueue)
    {
        IReadOnlyList<OperationalScheduleRow> keyedRows = allRows;
        try
        {
            var ids = _operatorJournal.StableCardKeys(allRows);
            keyedRows = allRows.Select(row => ids.TryGetValue(row.Key, out var id)
                ? row with { Key = "V2|" + id.ToString("N") } : row).ToArray();
        }
        catch (Exception ex) when (ex is IOException or InvalidDataException or InvalidOperationException)
        {
            StudioEventLog.Write("V2_CARD_KEY_UNAVAILABLE", ex.Message);
        }
        var fingerprint = V2EtaSignature(keyedRows, onAir, actualQueue);
        if (!_v2EtaBusy && (fingerprint != _v2EtaRequestedSignature ||
            DateTime.UtcNow - _v2EtaRequestedAtUtc >= TimeSpan.FromSeconds(15)))
        {
            _v2EtaBusy = true;
            _v2EtaRequestedSignature = fingerprint;
            _v2EtaRequestedAtUtc = DateTime.UtcNow;
            var sequence = ++_v2EtaJobSequence;
            var observed = DateTimeOffset.Now;
            var remaining = _engine.CurrentRemaining;
            var transport = !_engine.IsPlaying || _engine.IsWaitingOnPauseCommand
                ? ForecastTransport.Stopped
                : _engine.IsPaused ? ForecastTransport.Paused : ForecastTransport.Running;
            var fade = TimeSpan.FromSeconds(Math.Max(0, _engine.CrossfadeSeconds));
            var hardEnabled = HardScheduleCheckbox?.IsChecked == true;
            var entries = keyedRows.Where(r => r.State != "HISTÓRICO" && r.State != "PASSADO" &&
                r.State != "ESPACAMENTO" && r.State != "NO AR" && r.State != "DESATIVADO" &&
                r.State != "PAUSA ATIVA" && r.QueuedItem is null && r.PlannedItem is not null)
                .Select(r => V2Description(r.Key, r.Code, r.PlannedItem!.AudioPath,
                    r.QueuedItem?.Loop == true, r.QueuedItem is null && r.PlannedItem is not null,
                    r.Source, r.PlannedItem?.Block.HardStart == true && r.PlannedItem?.Position == 1
                        ? r.PlannedItem.ScheduledAt : null))
                .ToArray();
            var queueEntries = actualQueue.Where(q => q.Enabled).Select(q =>
                V2Description("FILA|" + q.Id, q.Code, q.Path, q.Loop, false,
                    q.BlockKey?.StartsWith("GRADE|", StringComparison.OrdinalIgnoreCase) == true
                        ? "GRADE" : q.BlockKey?.StartsWith("MAPA|", StringComparison.OrdinalIgnoreCase) == true
                        ? "MAPA" : "MANUAL", null, q)).ToArray();
            var current = onAir is null ? null : V2Description("AR|" + onAir.Id,
                onAir.Code, onAir.Path, onAir.Loop, false,
                onAir.BlockKey?.StartsWith("GRADE|", StringComparison.OrdinalIgnoreCase) == true
                    ? "GRADE" : "MANUAL", null, onAir);
            _ = Task.Run(() => V2CalculateEta(current, remaining, queueEntries,
                entries, observed, transport, fade, hardEnabled))
                .ContinueWith(task =>
                {
                    if (Dispatcher.HasShutdownStarted) return;
                    _ = Dispatcher.BeginInvoke(new Action(() =>
                    {
                        _v2EtaBusy = false;
                        if (task.IsFaulted)
                        {
                            StudioEventLog.Write("V2_ETA_ERRO", task.Exception?.GetBaseException().Message);
                            return;
                        }
                        if (!task.IsCompletedSuccessfully || sequence != _v2EtaJobSequence ||
                            _v2EtaRequestedSignature != fingerprint) return;
                        _v2EtaPublished = task.Result;
                        _v2EtaPublishedSignature = fingerprint;
                        _operationalScheduleSignature = "";
                        RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
                    }), DispatcherPriority.Background);
                }, TaskScheduler.Default);
        }

        if (_v2EtaPublishedSignature != fingerprint) return keyedRows.ToArray();
        return keyedRows.Select(row =>
        {
            if (!_v2EtaPublished.TryGetValue(row.Key, out var forecast)) return row;
            return row with { Time = forecast.Time, V2EtaCaption = forecast.Caption,
                V2EtaDetail = forecast.Detail };
        }).ToArray();
    }

    private static string V2EtaSignature(IReadOnlyList<OperationalScheduleRow> rows,
        QueueEntry? onAir, IReadOnlyList<QueueEntry> pending)
    {
        var sb = new StringBuilder();
        sb.Append(onAir?.Id).Append('|').Append(onAir?.Loop).Append('|');
        foreach (var q in pending) sb.Append(q.Id).Append(':').Append(q.Path)
            .Append(':').Append(q.Loop).Append(':').Append(q.Enabled).Append('|');
        foreach (var row in rows)
            sb.Append(row.Key).Append(':').Append(row.Code).Append(':').Append(row.State)
                .Append(':').Append(row.PlannedItem?.AudioPath).Append(':')
                .Append(row.PlannedItem?.Block.Codes).Append('|');
        return Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(sb.ToString())));
    }

    private static V2EtaRow V2Description(string key, string code, string? path,
        bool loop, bool planned, string source, DateTime? hardClock,
        QueueEntry? queue = null)
    {
        var kind = code.Equals("@PAUSA", StringComparison.OrdinalIgnoreCase)
            ? PlaylistKind.Pause : code.Equals("@LEITURA", StringComparison.OrdinalIgnoreCase) ||
            queue?.ReadingTextPath?.Length > 0 ? PlaylistKind.Reading :
            queue?.Kind.Equals("TTS", StringComparison.OrdinalIgnoreCase) == true
                ? PlaylistKind.Tts : PlaylistKind.Audio;
        var hard = hardClock.HasValue
            ? new DateTimeOffset(DateTime.SpecifyKind(hardClock.Value, DateTimeKind.Unspecified),
                TimeZoneInfo.Local.GetUtcOffset(hardClock.Value)) : (DateTimeOffset?)null;
        return new(key, string.IsNullOrWhiteSpace(code) ? "@DESCONHECIDO" : code,
            path ?? "", kind, source == "GRADE" && kind == PlaylistKind.Audio,
            loop, hard, planned);
    }

    private static IReadOnlyDictionary<string, V2EtaLabel> V2CalculateEta(
        V2EtaRow? current, TimeSpan? currentRemaining, IReadOnlyList<V2EtaRow> queue,
        IReadOnlyList<V2EtaRow> future, DateTimeOffset observed,
        ForecastTransport transport, TimeSpan crossfade, bool hardEnabled)
    {
        var byId = new Dictionary<Guid, string>();
        ForecastOccurrence Make(V2EtaRow row, bool queued)
        {
            // These occurrence IDs are a per-calculation *forecast* identity,
            // NEVER a destructive edit target or replacement for V2 GUIDs.
            var id = Guid.NewGuid();
            byId.Add(id, row.Key);
            EffectiveLength? measured = null;
            if (row.Kind != PlaylistKind.Pause && row.Kind != PlaylistKind.Reading &&
                V2TryDuration(row.Path) is { } useful)
                measured = EffectiveLength.Measured(useful,
                    margin:TimeSpan.FromSeconds(2),music:row.Music,loop:row.Loop);
            return new ForecastOccurrence(id,row.Kind,row.Code,measured,
                LegacyQueueId:row.Key,IsQueued:queued,HardClockAt:row.HardClockAt);
        }
        var air = current is null ? null : Make(current,true);
        var remaining = air is not null && !current!.Loop &&
            currentRemaining.HasValue && currentRemaining.Value >= TimeSpan.Zero
            ? EffectiveLength.Measured(currentRemaining.Value,
                margin:TimeSpan.FromMilliseconds(750),music:current.Music) : null;
        var input = new ForecastInput(observed,transport,
            air is null ? null : new CurrentAirTiming(air,remaining),
            queue.Select(q => Make(q,true)).ToArray(),
            future.Select(f => Make(f,false)).ToArray(),
            TimeZoneInfo.Local,0,0,crossfade,TimeSpan.FromMilliseconds(500),
            hardEnabled ? HardClockForecastPolicy.EnforcedByEngine :
                HardClockForecastPolicy.NominalOnly,
            TimeSpan.FromSeconds(2));
        var snapshot = ContinuousEtaForecast.Calculate(input);
        var labels = new Dictionary<string,V2EtaLabel>(StringComparer.OrdinalIgnoreCase);
        foreach (var forecast in snapshot.Entries)
        {
            if (forecast.Occurrence.StableId is not Guid id || !byId.TryGetValue(id,out var key))
                continue;
            var view = ForecastClockFormatter.Format(forecast, input.StationZone, observed);
            var printed = view.Short;
            string caption;
            string shownTime;
            DateTimeOffset? reliableEta = null;
            if (view.HasActualPrediction && forecast.Certainty != ForecastCertainty.OnAir)
            {
                var predicted = forecast.EarliestLocal(input.StationZone);
                var latest = forecast.LatestLocal(input.StationZone);
                var middle = predicted.HasValue && latest.HasValue
                    ? predicted.Value + TimeSpan.FromTicks((latest.Value - predicted.Value).Ticks / 2)
                    : predicted;
                reliableEta = middle;
                shownTime = middle?.ToString("dd/MM HH:mm:ss",CultureInfo.InvariantCulture) ?? "—";
                caption = printed.StartsWith("≈",StringComparison.Ordinal) ? "≈ PREVISTO" : "PREVISTO";
            }
            else
            {
                shownTime = forecast.Certainty == ForecastCertainty.FixedClockNominal
                    ? forecast.NominalLocal(input.StationZone)?.ToString("dd/MM HH:mm:ss", CultureInfo.InvariantCulture) ?? "—"
                    : "—";
                caption = forecast.Certainty == ForecastCertainty.FixedClockNominal
                    ? "HORÁRIO TXT" : printed;
            }
            labels[key] = new(shownTime, caption, view.Detail, reliableEta);
        }
        return labels;
    }

    private static TimeSpan? V2TryDuration(string path)
    {
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path)) return null;
        try
        {
            var info = new FileInfo(path);
            var cacheKey = info.FullName + ":" + info.Length.ToString(CultureInfo.InvariantCulture) +
                ":" + info.LastWriteTimeUtc.Ticks.ToString(CultureInfo.InvariantCulture);
            if (V2DurationCache.TryGetValue(cacheKey,out var cached)) return cached;
            using var reader = new AudioFileReader(info.FullName);
            if (reader.TotalTime <= TimeSpan.Zero) return null;
            V2DurationCache[cacheKey] = reader.TotalTime;
            return reader.TotalTime;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
            ArgumentException or InvalidOperationException) { return null; }
    }
}