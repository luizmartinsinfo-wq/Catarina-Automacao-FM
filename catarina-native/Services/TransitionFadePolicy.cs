namespace Catarina.Native.Services;

public static class TransitionFadePolicy
{
    // The musical crossfade must not swallow short audio clips.
    // Vinhetas have their own dry transition policy with constant gain.
    public static double Duration(double requestedSeconds, double incomingRemainingSeconds)
    {
        if (!double.IsFinite(requestedSeconds) || !double.IsFinite(incomingRemainingSeconds))
            return 0;
        if (requestedSeconds <= 0 || incomingRemainingSeconds <= 0) return 0;
        return Math.Min(requestedSeconds, Math.Max(0.05, incomingRemainingSeconds / 2));
    }
}
