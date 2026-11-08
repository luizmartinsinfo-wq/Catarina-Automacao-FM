using Catarina.Native.Models;

namespace Catarina.Native.Services;

public sealed record QueueRecoveryResult(IReadOnlyList<QueueEntry> Items, int Discarded);

public static class StartupQueueRecovery
{
    // Ao reabrir, nao recuperar nenhum bloco TXT cujo horario de inicio
    // tenha passado. Nem mesmo uma tolerancia de 30 minutos e permitida.
    // Audios manuais, sem BlockKey, continuam independentes do relogio TXT.
    public static QueueRecoveryResult Filter(IEnumerable<QueueEntry> saved, DateTime now,
        TimeSpan? maximumAge = null)
    {
        if (maximumAge is { } allowance && allowance < TimeSpan.Zero)
            throw new ArgumentOutOfRangeException(nameof(maximumAge));
        var ready = new List<QueueEntry>();
        var discarded = 0;
        foreach (var item in saved)
        {
            if (item.IsHardSchedule)
            {
                // Eight seconds is a START deadline, not a new 30-minute
                // lease after a restart. Hard-clock audio cannot begin late.
                if (HardClockQueuePolicy.TryReadTime(item.BlockKey, out var hardAt) &&
                    HardDeadlinePolicy.Check(hardAt, now) == HardDeadlineState.OnTime)
                    ready.Add(item);
                else discarded++;
                continue;
            }
            if (string.IsNullOrWhiteSpace(item.BlockKey))
            {
                ready.Add(item);
                continue;
            }
            if (HardClockQueuePolicy.TryReadTime(item.BlockKey, out var scheduled) &&
                scheduled >= now)
            {
                ready.Add(item);
                continue;
            }
            discarded++;
        }
        return new QueueRecoveryResult(ChronologicalSchedulePolicy.NormalizeRestoredQueue(ready), discarded);
    }
}
