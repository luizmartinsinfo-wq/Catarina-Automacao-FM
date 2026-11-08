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
    // Wake the reader as soon as playback leaves little audio ahead. This
    // complements the 12-second polling timer: a short vinheta or an edited
    // queue should not wait a full cycle before the next TXT read begins.
    public static bool ShouldRefill(int queued, int watermark = 3, int maxQueue = 12)
    {
        if (queued < 0) throw new ArgumentOutOfRangeException(nameof(queued));
        if (maxQueue < 1) throw new ArgumentOutOfRangeException(nameof(maxQueue));
        if (watermark < 0 || watermark >= maxQueue)
            throw new ArgumentOutOfRangeException(nameof(watermark));
        return queued <= watermark;
    }

    public static AutomaticFeederCapacityStatus Check(string codes, int queued,
        int maxQueue = 12) => Check(BlockPreparationCapacity.ExpectedItems(codes), queued, maxQueue);

    // The real queue must fit, not unresolved TXT placeholders. When the
    // catalog has already confirmed which MP3/WAV files exist, callers may
    // reserve only those playable items plus any TTS slots still to generate.
    public static AutomaticFeederCapacityStatus Check(int expected, int queued,
        int maxQueue = 12)
    {
        if (queued < 0) throw new ArgumentOutOfRangeException(nameof(queued));
        if (expected < 0) throw new ArgumentOutOfRangeException(nameof(expected));
        if (maxQueue < 1) throw new ArgumentOutOfRangeException(nameof(maxQueue));

        if (expected == 0) return AutomaticFeederCapacityStatus.Empty;
        if (expected > maxQueue) return AutomaticFeederCapacityStatus.PermanentlyOversized;
        if (queued + expected > maxQueue) return AutomaticFeederCapacityStatus.WaitForSpace;
        return AutomaticFeederCapacityStatus.Ready;
    }
}
