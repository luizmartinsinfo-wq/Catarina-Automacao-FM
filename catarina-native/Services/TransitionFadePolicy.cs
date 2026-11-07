namespace Catarina.Native.Services;

public static class TransitionFadePolicy
{
    // Short IDs/vinhetas must become audible before they finish. A full
    // two-second fade would otherwise leave most of a one-second clip muted.
    public static double Duration(double requestedSeconds, double incomingRemainingSeconds)
    {
        if (!double.IsFinite(requestedSeconds) || !double.IsFinite(incomingRemainingSeconds))
            return 0;
        if (requestedSeconds <= 0 || incomingRemainingSeconds <= 0) return 0;
        return Math.Min(requestedSeconds, Math.Max(0.05, incomingRemainingSeconds / 2));
    }
}
