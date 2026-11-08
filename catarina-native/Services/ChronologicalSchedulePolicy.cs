using Catarina.Native.Models;

namespace Catarina.Native.Services;

public enum ScheduledEntryState { Manual, Early, Ready, Expired }

// A horario do TXT e a ancora da faixa: MAPA precede GRADE quando empatam.
// A janela fecha no proximo horario distinto. Blocos vencidos nao migram
// silenciosamente para outro horario, inclusive apos reinicializacao.
public static class ChronologicalSchedulePolicy
{
    public static IReadOnlyList<PlannedTxtBlock> InOrder(IEnumerable<PlannedTxtBlock> blocks) =>
        blocks.OrderBy(b => b.ScheduledAt)
            .ThenBy(b => b.Source.Equals("MAPA", StringComparison.OrdinalIgnoreCase) ? 0 : 1)
            .ToArray();

    public static DateTime Expiration(PlannedTxtBlock block,
        IReadOnlyList<PlannedTxtBlock> orderedBlocks) =>
        orderedBlocks.Where(b => b.ScheduledAt > block.ScheduledAt)
            .Select(b => b.ScheduledAt).DefaultIfEmpty(block.ScheduledAt.AddHours(1)).Min();

    public static ScheduledEntryState Check(QueueEntry item, DateTime now)
    {
        if (string.IsNullOrWhiteSpace(item.BlockKey)) return ScheduledEntryState.Manual;
        if (!HardClockQueuePolicy.TryReadTime(item.BlockKey, out var at))
            return ScheduledEntryState.Expired; // never broadcast corrupted automation key
        if (now < at) return ScheduledEntryState.Early;
        // The first audio must respect the existing eight-second hard-clock
        // deadline. Once a block has started, its following spots are handled
        // by the playback engine's existing hard-clock context.
        if (item.IsHardSchedule) return ScheduledEntryState.Ready;
        if (now >= (item.ValidUntil ?? at.AddMinutes(15)))
            return ScheduledEntryState.Expired;
        return ScheduledEntryState.Ready;
    }

    public static int CompareBlockKeys(string left, string right)
    {
        if (!HardClockQueuePolicy.TryReadTime(left, out var a) ||
            !HardClockQueuePolicy.TryReadTime(right, out var b)) return 0;
        var time = a.CompareTo(b);
        if (time != 0) return time;
        var leftPriority = left.StartsWith("MAPA|", StringComparison.OrdinalIgnoreCase) ? 0 : 1;
        var rightPriority = right.StartsWith("MAPA|", StringComparison.OrdinalIgnoreCase) ? 0 : 1;
        return leftPriority.CompareTo(rightPriority);
    }

    public static int InsertBeforeLaterBlock(IReadOnlyList<QueueEntry> queue, string incomingKey)
    {
        for (var i = 0; i < queue.Count; i++)
            if (!string.IsNullOrWhiteSpace(queue[i].BlockKey) &&
                CompareBlockKeys(queue[i].BlockKey, incomingKey) > 0)
                return i;
        return queue.Count;
    }

    public static bool IsChronological(IEnumerable<QueueEntry> queue)
    {
        string? previous = null;
        foreach (var entry in queue)
        {
            if (string.IsNullOrWhiteSpace(entry.BlockKey)) continue;
            if (previous is not null && CompareBlockKeys(previous, entry.BlockKey) > 0)
                return false;
            previous = entry.BlockKey;
        }
        return true;
    }

    public static IReadOnlyList<QueueEntry> NormalizeRestoredQueue(IReadOnlyList<QueueEntry> queue)
    {
        var automatic = queue.Where(item => !string.IsNullOrWhiteSpace(item.BlockKey))
            .OrderBy(item => item, Comparer<QueueEntry>.Create((a, b) =>
                CompareBlockKeys(a.BlockKey, b.BlockKey))).ToArray();
        var cursor = 0;
        return queue.Select(item => string.IsNullOrWhiteSpace(item.BlockKey)
            ? item : automatic[cursor++]).ToArray();
    }
}
