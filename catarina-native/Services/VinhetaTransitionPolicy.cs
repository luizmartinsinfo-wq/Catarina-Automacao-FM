using Catarina.Native.Models;

namespace Catarina.Native.Services;

public enum TransitionStyle
{
    Crossfade,
    VinhetaEntering,
    VinhetaLeaving,
    VinhetaToVinheta
}

public readonly record struct TransitionGains(float Incoming, float Outgoing);

// Vinhetas are station IDs, not musical beds: they must stay at their
// original gain from the first sample through the final sample.
public static class VinhetaTransitionPolicy
{
    public const double DryOverlapSeconds = 0.4;

    public static bool IsVinheta(QueueEntry? item)
    {
        if (item is null) return false;
        var kind = item.Kind.Trim();
        if (kind.Equals("vinheta", StringComparison.OrdinalIgnoreCase) ||
            kind.Equals("vinhetas", StringComparison.OrdinalIgnoreCase) ||
            kind.Equals("vht", StringComparison.OrdinalIgnoreCase)) return true;
        var path = item.Path.Replace('/', '\\');
        var segments = path.Split('\\', StringSplitOptions.RemoveEmptyEntries);
        if (segments.Any(segment => segment.Equals("Vinhetas", StringComparison.OrdinalIgnoreCase) ||
            segment.Equals("Vinheta", StringComparison.OrdinalIgnoreCase) ||
            segment.Equals("Vinhetas Cantadas", StringComparison.OrdinalIgnoreCase) ||
            segment.StartsWith("VINHETAS_", StringComparison.OrdinalIgnoreCase))) return true;
        var name = System.IO.Path.GetFileNameWithoutExtension(item.Path);
        return name.StartsWith("VINHETA_", StringComparison.OrdinalIgnoreCase) ||
            name.StartsWith("VINHETA ", StringComparison.OrdinalIgnoreCase) ||
            name.StartsWith("VHT_", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("VHT", StringComparison.OrdinalIgnoreCase);
    }

    public static TransitionStyle Style(QueueEntry? outgoing, QueueEntry? incoming) =>
        (IsVinheta(outgoing), IsVinheta(incoming)) switch
        {
            (true, true) => TransitionStyle.VinhetaToVinheta,
            (true, false) => TransitionStyle.VinhetaLeaving,
            (false, true) => TransitionStyle.VinhetaEntering,
            _ => TransitionStyle.Crossfade
        };

    public static double TriggerSeconds(TransitionStyle style, double crossfadeSeconds) =>
        style == TransitionStyle.Crossfade ? Math.Clamp(crossfadeSeconds, 0, 6) :
        style == TransitionStyle.VinhetaToVinheta ? 0.12 : DryOverlapSeconds;

    public static TransitionGains Gains(TransitionStyle style, float progress) =>
        style switch
        {
            TransitionStyle.VinhetaEntering => new(1f, 1f - progress),
            TransitionStyle.VinhetaLeaving => new(progress, 1f),
            TransitionStyle.VinhetaToVinheta => new(1f, 1f),
            _ => new(progress, 1f - progress)
        };
}
