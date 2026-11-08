using Catarina.Native.Models;

namespace Catarina.Native.Services;

// PLAY is the operator's explicit request to start the station schedule.
// If there are no manual queue items, configured TXT sources can be enabled
// without an extra trip to Settings. Manual programming stays manual.
public static class AutomaticStartPolicy
{
    public static bool EnableTxtOnPlay(bool alreadyEnabled, bool hasSources,
        bool planIsReadOnly, IReadOnlyList<QueueEntry> queue) =>
        !alreadyEnabled && hasSources && !planIsReadOnly &&
        queue.All(item => !string.IsNullOrWhiteSpace(item.BlockKey));
}
