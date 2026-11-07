using System.Globalization;
using Catarina.Native.Models;

namespace Catarina.Native.Services;

// A hard clock interrupts the preceding automatic block. Entries belonging
// to earlier scheduled blocks must not return to air after the hard break.
public static class HardClockQueuePolicy
{
    public static IReadOnlyList<QueueEntry> KeepAfterCut(
        IEnumerable<QueueEntry> pending, string incomingBlockKey)
    {
        if (!TryReadTime(incomingBlockKey, out var cutTime))
            throw new ArgumentException("Horário rígido inválido.", nameof(incomingBlockKey));

        return pending.Where(item =>
            !string.IsNullOrWhiteSpace(item.BlockKey) &&
            TryReadTime(item.BlockKey, out var itemTime) &&
            itemTime > cutTime).ToArray();
    }

    private static bool TryReadTime(string key, out DateTime scheduled)
    {
        scheduled = default;
        var parts = key.Split('|');
        return parts.Length >= 3 &&
            DateTime.TryParseExact(parts[1], "yyyy-MM-ddTHH:mm",
                CultureInfo.InvariantCulture, DateTimeStyles.None, out scheduled);
    }
}
