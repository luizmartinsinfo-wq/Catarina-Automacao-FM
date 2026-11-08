namespace Catarina.Native.Services;

/// <summary>
/// Seleciona um trecho curto de pré-escuta. A R4P47 usa 20 segundos e,
/// quando não há refrão marcado, começa em 55% da região possível.
/// Nunca retorna um trecho além do fim real do arquivo.
/// </summary>
public static class ChorusPreviewPolicy
{
    public static (TimeSpan Start, TimeSpan Duration) Calculate(
        TimeSpan totalDuration, TimeSpan? requestedDuration = null)
    {
        var totalSeconds = totalDuration.TotalSeconds;
        if (!double.IsFinite(totalSeconds) || totalSeconds < 3)
            throw new ArgumentException("Áudio muito curto para pré-escutar o refrão.", nameof(totalDuration));

        var requested = requestedDuration?.TotalSeconds ?? 20d;
        if (!double.IsFinite(requested) || requested <= 0) requested = 20d;

        var seconds = Math.Min(totalSeconds, requested);
        var start = Math.Max(0, (totalSeconds - seconds) * 0.55d);
        return (TimeSpan.FromSeconds(start), TimeSpan.FromSeconds(seconds));
    }
}
