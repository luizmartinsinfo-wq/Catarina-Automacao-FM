namespace Catarina.Native.Services;

// One immutable, read-only overview row for each hour of the next 24 hours.
// This is a display projection only: it never enqueues or starts any audio.
public sealed record HourTimelineSlot(
    DateTime Start, DateTime End, string Label,
    int GradeBlocks, int MapBlocks, int AudioCount, int PendingCount,
    int QueuedBlocks, int PreparedBlocks,
    string Status, IReadOnlyList<PlannedAudioRow> Items)
{
    public bool HasPending => PendingCount > 0;
}

public static class HourTimelineProjection
{
    public static DateTime WindowStart(DateTime now) => now.Date.AddHours(now.Hour);

    public static IReadOnlyList<HourTimelineSlot> Create(
        DateTime from, IEnumerable<PlannedTxtBlock> blocks,
        IEnumerable<PlannedAudioRow> audio,
        IEnumerable<string>? queuedKeys = null,
        IEnumerable<string>? preparedKeys = null)
    {
        var start = WindowStart(from);
        var blockRows = blocks.ToArray();
        var audioRows = audio.ToArray();
        var queued = new HashSet<string>(queuedKeys ?? [], StringComparer.OrdinalIgnoreCase);
        var prepared = new HashSet<string>(preparedKeys ?? [], StringComparer.OrdinalIgnoreCase);
        var slots = new List<HourTimelineSlot>(24);
        for (var i = 0; i < 24; i++)
        {
            var at = start.AddHours(i);
            var until = at.AddHours(1);
            var hourBlocks = blockRows.Where(x => x.ScheduledAt >= at &&
                x.ScheduledAt < until).ToArray();
            var hourAudio = audioRows.Where(x => x.ScheduledAt >= at &&
                x.ScheduledAt < until).ToArray();
            var pending = hourAudio.Count(x =>
                x.Status is "PENDENTE" or "SEM CADASTRO" or "DINÂMICO");
            var queuedCount = hourBlocks.Count(x => queued.Contains(
                ManualBatchPreparationPlanner.Key(x)));
            var preparedCount = hourBlocks.Count(x => prepared.Contains(
                ManualBatchPreparationPlanner.Key(x)));
            var status = hourBlocks.Length == 0 ? "SEM PROGRAMAÇÃO" :
                pending > 0 ? "CONFERIR" :
                queuedCount > 0 ? "NA FILA" :
                preparedCount > 0 ? "PREPARADO" : "PROGRAMADO";
            slots.Add(new HourTimelineSlot(at, until,
                $"{at:dd/MM HH}:00–{until:HH}:00",
                hourBlocks.Count(x => x.Source == "GRADE"),
                hourBlocks.Count(x => x.Source == "MAPA"),
                hourAudio.Length, pending, queuedCount, preparedCount,
                status, hourAudio));
        }
        return slots;
    }
}
