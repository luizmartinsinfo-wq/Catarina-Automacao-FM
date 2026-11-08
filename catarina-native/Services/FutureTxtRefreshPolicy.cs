using System.Security.Cryptography;
using System.Text;
using Catarina.Native.Models;

namespace Catarina.Native.Services;

// Re-reading the TXT must not leave obsolete commercials or music waiting
// for their scheduled time. Never touches an audio already started on air.
public static class FutureTxtRefreshPolicy
{
    public static string Fingerprint(PlannedTxtBlock block)
    {
        var content = $"{block.Source}\n{block.SourceFile}\n{block.ScheduledAt:O}\n" +
            $"{block.Codes.Trim()}\n{block.Program.Trim()}\n{block.HardStart}";
        return Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(content)));
    }

    public static IReadOnlyList<string> ObsoleteFutureBlocks(
        IReadOnlyList<QueueEntry> queue, IReadOnlyList<PlannedTxtBlock> official,
        IReadOnlyList<string> sourceErrors, DateTime now)
    {
        var plans = official.GroupBy(ManualBatchPreparationPlanner.Key,
                StringComparer.OrdinalIgnoreCase)
            .ToDictionary(group => group.Key, group => group.Last(),
                StringComparer.OrdinalIgnoreCase);
        var result = new List<string>();
        foreach (var group in queue.Where(q => !string.IsNullOrWhiteSpace(q.BlockKey))
                     .GroupBy(q => q.BlockKey, StringComparer.OrdinalIgnoreCase))
        {
            var key = group.Key;
            if (group.Any(q => q.IsHardSchedule) ||
                !HardClockQueuePolicy.TryReadTime(key, out var scheduled) ||
                scheduled <= now || scheduled > now.AddHours(4)) continue;
            var source = key.StartsWith("MAPA|", StringComparison.OrdinalIgnoreCase) ? "MAPA" :
                key.StartsWith("GRADE|", StringComparison.OrdinalIgnoreCase) ? "GRADE" : "";
            if (source.Length == 0 || sourceErrors.Any(error =>
                    error.StartsWith(source + ":", StringComparison.OrdinalIgnoreCase))) continue;
            // Missing means deleted or moved; changed means edited since
            // preparation. Do not purge a source with a TXT read error.
            if (!plans.TryGetValue(key, out var expected) ||
                group.Any(q => !string.Equals(q.PlanFingerprint,
                    Fingerprint(expected), StringComparison.Ordinal)))
                result.Add(key);
        }
        return result;
    }
}
