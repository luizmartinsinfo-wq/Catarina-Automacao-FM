using Catarina.Native.Models;

namespace Catarina.Native.Services;

// Called again under the playback engine's queue lock. A preflight in WPF
// cannot guarantee capacity because playback and manual edits are concurrent.
public static class AtomicQueueAdmissionPolicy
{
    public const int AutomaticQueueLimit = 12;

    public static bool ValidBlock(IReadOnlyList<QueueEntry> entries, string blockKey,
        int maxQueue = AutomaticQueueLimit)
    {
        if (maxQueue <= 0) throw new ArgumentOutOfRangeException(nameof(maxQueue));
        return !string.IsNullOrWhiteSpace(blockKey) && entries.Count > 0 &&
            entries.Count <= maxQueue && entries.All(entry =>
                string.Equals(entry.BlockKey, blockKey, StringComparison.OrdinalIgnoreCase));
    }

    public static bool CanAppend(IReadOnlyList<QueueEntry> queued,
        IReadOnlyList<QueueEntry> incoming, string blockKey,
        string? currentlyPlayingBlockKey = null, int maxQueue = AutomaticQueueLimit)
    {
        if (!ValidBlock(incoming, blockKey, maxQueue)) return false;
        if (queued.Count + incoming.Count > maxQueue) return false;
        if (string.Equals(currentlyPlayingBlockKey, blockKey,
                StringComparison.OrdinalIgnoreCase)) return false;
        return !queued.Any(item => string.Equals(item.BlockKey, blockKey,
            StringComparison.OrdinalIgnoreCase));
    }
}
