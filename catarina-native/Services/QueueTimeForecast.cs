using Catarina.Native.Models;

namespace Catarina.Native.Services;

public sealed record ForecastItem(string Id, string EstimatedAt, string Duration);

// A forecast is advisory: it does not drive the audio clock or change the queue.
public static class QueueTimeForecast
{
    public static IReadOnlyList<ForecastItem> Estimate(IEnumerable<QueueEntry> items,
        DateTime now, TimeSpan? playingRemaining,
        Func<QueueEntry, TimeSpan?> readDuration, bool activeLoop = false)
    {
        var start = now + (playingRemaining ?? TimeSpan.Zero);
        var reliable = !activeLoop;
        var result = new List<ForecastItem>();
        foreach (var item in items)
        {
            if (!item.Enabled)
            {
                result.Add(new ForecastItem(item.Id, "IGNORADO", "—"));
                continue;
            }
            var length = readDuration(item);
            result.Add(new ForecastItem(item.Id,
                reliable ? start.ToString("HH:mm:ss") : "A CONFIRMAR",
                length is null ? "—" : $"{(int)length.Value.TotalMinutes:00}:{length.Value.Seconds:00}"));
            if (length is null || item.Loop) reliable = false;
            else if (reliable) start += length.Value;
        }
        return result;
    }
}
