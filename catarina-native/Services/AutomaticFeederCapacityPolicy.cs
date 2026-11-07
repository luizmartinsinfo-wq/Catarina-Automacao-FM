namespace Catarina.Native.Services;

public enum AutomaticFeederCapacityStatus
{
    Ready,
    Empty,
    PermanentlyOversized,
    WaitForSpace
}

// A full block must fit before any potentially billable TTS work starts.
// A temporarily full queue is an ordering barrier: do not jump to a later
// shorter block just because it would fit the remaining space.
public static class AutomaticFeederCapacityPolicy
{
    public static AutomaticFeederCapacityStatus Check(string codes, int queued,
        int maxQueue = 12)
    {
        if (queued < 0) throw new ArgumentOutOfRangeException(nameof(queued));
        if (maxQueue < 1) throw new ArgumentOutOfRangeException(nameof(maxQueue));

        var expected = BlockPreparationCapacity.ExpectedItems(codes);
        if (expected == 0) return AutomaticFeederCapacityStatus.Empty;
        if (expected > maxQueue) return AutomaticFeederCapacityStatus.PermanentlyOversized;
        if (queued + expected > maxQueue) return AutomaticFeederCapacityStatus.WaitForSpace;
        return AutomaticFeederCapacityStatus.Ready;
    }
}
