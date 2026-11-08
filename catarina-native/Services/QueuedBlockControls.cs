using Catarina.Native.Models;

namespace Catarina.Native.Services;

public static class QueuedBlockControls
{
    // Mutates only the explicitly selected prepared block, never a different
    // time/source or the item already playing on the air deck.
    public static int SetEnabled(IList<QueueEntry> queue, string blockKey, bool enabled)
    {
        if (string.IsNullOrWhiteSpace(blockKey)) return 0;
        var count = 0;
        foreach (var item in queue)
        {
            if (!string.Equals(item.BlockKey, blockKey,
                    StringComparison.OrdinalIgnoreCase)) continue;
            item.Enabled = enabled;
            count++;
        }
        return count;
    }

    public static bool ShouldEnable(IEnumerable<QueueEntry> queue, string blockKey) =>
        !queue.Any(item => string.Equals(item.BlockKey, blockKey,
            StringComparison.OrdinalIgnoreCase) && item.Enabled);
}
