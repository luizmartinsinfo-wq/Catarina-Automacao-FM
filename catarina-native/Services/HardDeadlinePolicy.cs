namespace Catarina.Native.Services;

public enum HardDeadlineState
{
    Early,
    OnTime,
    Missed
}

// A hard-time commercial must not start outside its allowed boundary,
// including when asynchronous preparation returns after that boundary.
public static class HardDeadlinePolicy
{
    public static HardDeadlineState Check(DateTime scheduled, DateTime now,
        TimeSpan? maxDelay = null)
    {
        var allowed = maxDelay ?? TimeSpan.FromSeconds(8);
        if (allowed < TimeSpan.Zero) throw new ArgumentOutOfRangeException(nameof(maxDelay));
        if (now < scheduled) return HardDeadlineState.Early;
        if (now - scheduled > allowed) return HardDeadlineState.Missed;
        return HardDeadlineState.OnTime;
    }
}
