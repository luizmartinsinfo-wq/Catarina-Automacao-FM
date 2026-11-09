namespace Catarina.Editor.Refrao.Services;

public sealed record SmartTransitionRecommendation
{
    public double OverlapSeconds { get; init; }
    public double StartNextAtSeconds { get; init; }
    public string Style { get; init; } = "Crossfade";
    public string Reason { get; init; } = "";
    public double Confidence { get; init; }
}

public static class SmartTransitionAdvisor
{
    public static SmartTransitionRecommendation Recommend(
        IntelligentAudioAnalysis current,
        IntelligentAudioAnalysis next,
        string currentKind = "Música",
        string nextKind = "Música",
        AudioCueProfile? nextProfile = null)
    {
        currentKind = currentKind?.Trim() ?? "";
        nextKind = nextKind?.Trim() ?? "";
        var nextMixIn = Math.Max(0, nextProfile?.TransitionInStartSeconds ?? 0);

        if (IsDryType(nextKind))
        {
            return new SmartTransitionRecommendation
            {
                OverlapSeconds = 0.20,
                StartNextAtSeconds = nextMixIn,
                Style = "Seca",
                Reason = "Próximo item é vinheta/jingle/chamada: entrada curta e seca.",
                Confidence = 0.95
            };
        }

        if (currentKind.Equals("Trilha", StringComparison.OrdinalIgnoreCase))
        {
            return new SmartTransitionRecommendation
            {
                OverlapSeconds = 0.35,
                StartNextAtSeconds = nextMixIn,
                Style = "Saída de trilha",
                Reason = "Trilha em loop: interromper no comando e entrar no próximo item sem crossfade longo.",
                Confidence = 0.90
            };
        }

        var currentBpm = current.Bpm;
        var nextBpm = next.Bpm;
        var bpmKnown = currentBpm > 0 && nextBpm > 0;
        var bpmDelta = bpmKnown ? Math.Abs(currentBpm - nextBpm) : 99;

        var baseOverlap = current.TransitionHint.Contains("queda", StringComparison.OrdinalIgnoreCase)
            ? 2.2 : 1.4;

        if (bpmKnown)
        {
            if (bpmDelta <= 3) baseOverlap += 0.8;
            else if (bpmDelta <= 7) baseOverlap += 0.4;
            else if (bpmDelta >= 18) baseOverlap -= 0.5;
        }

        var energyDelta = Math.Abs(current.Energy - next.Energy);
        if (energyDelta > 35) baseOverlap -= 0.35;
        else if (energyDelta < 12) baseOverlap += 0.25;

        var overlap = Math.Clamp(baseOverlap, 0.45, 3.5);
        var confidence = 0.55;
        if (bpmKnown) confidence += bpmDelta <= 7 ? 0.20 : 0.08;
        if (current.TransitionConfidence >= 65) confidence += 0.12;
        if (energyDelta < 25) confidence += 0.08;

        var style = overlap < 0.8 ? "Corte suave"
            : overlap > 2.7 ? "Crossfade musical"
            : "Crossfade curto";

        var reason = bpmKnown
            ? $"BPM {currentBpm:0.0} → {nextBpm:0.0}, diferença {bpmDelta:0.0}; " +
              $"energia {current.Energy:0}% → {next.Energy:0}%."
            : $"BPM incompleto; decisão baseada em energia e comportamento do final. " +
              $"Energia {current.Energy:0}% → {next.Energy:0}%.";

        return new SmartTransitionRecommendation
        {
            OverlapSeconds = Math.Round(overlap, 2),
            StartNextAtSeconds = nextMixIn,
            Style = style,
            Reason = reason,
            Confidence = Math.Round(Math.Clamp(confidence, 0, 0.96), 2)
        };
    }

    private static bool IsDryType(string kind) =>
        kind.Equals("Vinheta", StringComparison.OrdinalIgnoreCase) ||
        kind.Equals("Vinheta Cantada", StringComparison.OrdinalIgnoreCase) ||
        kind.Equals("Jingle", StringComparison.OrdinalIgnoreCase) ||
        kind.Equals("Chamada", StringComparison.OrdinalIgnoreCase);
}
