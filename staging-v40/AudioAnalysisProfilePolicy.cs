namespace Catarina.Native.Services;

public static class AudioAnalysisProfilePolicy
{
    public static bool IsManualProtected(AudioCueProfile profile)
    {
        if (profile is null) return false;
        if (profile.MarkerOrigin.Equals("MANUAL", StringComparison.OrdinalIgnoreCase))
            return true;
        if (profile.MarkerOrigin.Equals("AUTO", StringComparison.OrdinalIgnoreCase))
            return false;

        // Perfis antigos não tinham MarkerOrigin. Se já contêm decisões reais,
        // trate-os como manuais para nunca apagar trabalho do operador.
        return profile.PlayStartSeconds > 0.01 ||
               profile.TransitionInStartSeconds > 0.01 ||
               profile.TransitionStartSeconds > 0.01 ||
               profile.EndAtSeconds > 0.01 ||
               profile.ChorusStartSeconds > 0.01 ||
               profile.ChorusEndSeconds > 0.01 ||
               profile.IntroEndSeconds > 0.01 ||
               profile.OutroStartSeconds > 0.01 ||
               profile.FadeOutStartSeconds > 0.01 ||
               profile.FadeEndSeconds > 0.01 ||
               Math.Abs(profile.GainDb) > 0.01 ||
               profile.MixMode.Equals("MANUAL", StringComparison.OrdinalIgnoreCase);
    }

    public static AudioCueProfile BuildAutoProfile(
        IntelligentAudioAnalysis analysis, string? purpose, AudioCueProfile existing)
    {
        var normalizedPurpose = (purpose ?? "").Trim();
        var music = normalizedPurpose.Equals("Música", StringComparison.OrdinalIgnoreCase) ||
                    normalizedPurpose.Equals("Music", StringComparison.OrdinalIgnoreCase);
        var structureScores = new[]
        {
            analysis.ChorusConfidence,
            analysis.TransitionConfidence,
            analysis.IntroConfidence,
            analysis.OutroConfidence
        }.Where(x => x > 0).ToArray();
        var confidence = music && structureScores.Length > 0
            ? Math.Clamp(structureScores.Average(), 0, 100)
            : Math.Clamp(analysis.TransitionConfidence, 0, 100);

        var overlap = music
            ? Math.Clamp(analysis.UsefulEndSeconds - analysis.TransitionStartSeconds, 0.1, 8.0)
            : existing.OverlapSeconds;

        var validated = (existing with
        {
            PlayStartSeconds = analysis.UsefulStartSeconds,
            EndAtSeconds = analysis.UsefulEndSeconds,
            TransitionInStartSeconds = music ? analysis.UsefulStartSeconds : 0,
            TransitionStartSeconds = music && analysis.TransitionConfidence >= 65\n                ? analysis.TransitionStartSeconds : 0,
            ChorusStartSeconds = music && analysis.ChorusConfidence >= 60\n                ? analysis.ChorusStartSeconds : 0,
            ChorusEndSeconds = music && analysis.ChorusConfidence >= 60\n                ? analysis.ChorusEndSeconds : 0,
            IntroEndSeconds = music && analysis.IntroConfidence >= 55
                ? analysis.IntroEndSeconds : 0,
            OutroStartSeconds = music && analysis.OutroConfidence >= 55
                ? analysis.OutroStartSeconds : 0,
            FadeOutStartSeconds = 0,
            FadeEndSeconds = 0,
            MixMode = "AUTO",
            OverlapSeconds = overlap,
            MarkerOrigin = "AUTO",
            AnalysisConfidence = confidence,
            AnalyzerVersion = analysis.AnalyzerVersion,
            AnalyzedAtUtc = analysis.AnalyzedAtUtc
        }).Validated(analysis.DurationSeconds);

        // Para conteúdos não musicais, zero significa "sem marcador explícito".
        // Assim a política por finalidade (vinheta seca, comercial, locução etc.)
        // continua governando a transição.
        return music ? validated : validated with
        {
            TransitionInStartSeconds = 0,
            TransitionStartSeconds = 0,
            ChorusStartSeconds = 0,
            ChorusEndSeconds = 0
        };
    }
}
