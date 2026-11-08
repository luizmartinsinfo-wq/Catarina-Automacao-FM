using Catarina.Native.Models;

namespace Catarina.Native.Services;

public sealed record ForecastItem(string Id, string EstimatedAt, string Duration);

// Advisory display only: never drives the audio scheduler or changes its queue.
public static class QueueTimeForecast
{
    public static IReadOnlyList<ForecastItem> Estimate(IEnumerable<QueueEntry> items,
        DateTime now, TimeSpan? playingRemaining,
        Func<QueueEntry, TimeSpan?> readDuration, bool activeLoop = false)
    {
        var start = now + (playingRemaining ?? TimeSpan.Zero);
        var reliable = !activeLoop;
        var waitingForPlay = false;
        var result = new List<ForecastItem>();
        foreach (var item in items)
        {
            if (!item.Enabled)
            {
                result.Add(new ForecastItem(item.Id, "IGNORADO", "—"));
                continue;
            }
            // A scheduled block cannot run before its TXT timestamp; the
            // previous version predicted early starts for future breaks.
            if (!string.IsNullOrWhiteSpace(item.BlockKey) &&
                HardClockQueuePolicy.TryReadTime(item.BlockKey, out var scheduled))
            {
                if (reliable && !waitingForPlay && start < scheduled)
                    start = scheduled;
                if (ChronologicalSchedulePolicy.Check(item, now) == ScheduledEntryState.Expired ||
                    (reliable && !waitingForPlay && item.ValidUntil is { } deadline && start >= deadline))
                {
                    result.Add(new ForecastItem(item.Id, "VENCIDO", "—"));
                    continue;
                }
            }
            if (item.IsPauseCommand)
            {
                result.Add(new ForecastItem(item.Id,
                    reliable ? start.ToString("HH:mm:ss") : "A CONFIRMAR", "PAUSA"));
                waitingForPlay = true;
                reliable = false;
                continue;
            }
            var length = readDuration(item);
            result.Add(new ForecastItem(item.Id,
                waitingForPlay ? "APÓS PLAY" : reliable ? start.ToString("HH:mm:ss") : "A CONFIRMAR",
                length is null ? "—" : $"{(int)length.Value.TotalMinutes:00}:{length.Value.Seconds:00}"));
            if (length is null || item.Loop) reliable = false;
            else if (reliable) start += length.Value;
        }
        return result;
    }
}
