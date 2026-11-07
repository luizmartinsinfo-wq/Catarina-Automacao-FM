namespace Catarina.Native.Services;

// One immutable, read-only overview row for each hour of the next 24 hours.
// This is a display projection only: it never enqueues or starts any audio.
public sealed record HourTimelineSlot(
    DateTime Start, DateTime End, string Label,
    int GradeBlocks, int MapBlocks, int AudioCount, int PendingCount,
    string Status, IReadOnlyList<PlannedAudioRow> Items)
{
    public bool HasPending => PendingCount > 0;
}

public static class HourTimelineProjection
{
    public static DateTime WindowStart(DateTime now) => now.Date.AddHours(now.Hour);

    public static IReadOnlyList<HourTimelineSlot> Create(
        DateTime from, IEnumerable<PlannedTxtBlock> blocks,
        IEnumerable<PlannedAudioRow> audio)
    {
        var start = WindowStart(from);
        var blockRows = blocks.ToArray();
        var audioRows = audio.ToArray();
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
            var status = hourBlocks.Length == 0 ? "SEM PROGRAMAÇÃO" :
                pending > 0 ? "CONFERIR" : "PROGRAMADO";
            slots.Add(new HourTimelineSlot(at, until,
                $"{at:dd/MM HH}:00–{until:HH}:00",
                hourBlocks.Count(x => x.Source == "GRADE"),
                hourBlocks.Count(x => x.Source == "MAPA"),
                hourAudio.Length, pending, status, hourAudio));
        }
        return slots;
    }
}
