namespace Catarina.Native.Services;

public sealed record IntelligentAudioAnalysis
{
    public const int CurrentAnalyzerVersion = 2;
    public int AnalyzerVersion { get; init; } = CurrentAnalyzerVersion;
    public DateTime AnalyzedAtUtc { get; init; } = DateTime.UtcNow;
    public long SourceLastWriteUtcTicks { get; init; }
    public long SourceLength { get; init; }
    public double DurationSeconds { get; init; }
    public double UsefulStartSeconds { get; init; }
    public double UsefulEndSeconds { get; init; }
    public double ChorusStartSeconds { get; init; }
    public double ChorusEndSeconds { get; init; }
    public double IntroEndSeconds { get; init; }
    public double OutroStartSeconds { get; init; }
    public double TransitionStartSeconds { get; init; }
    public double Bpm { get; init; }
    public double Energy { get; init; }
    public double PeakDbfs { get; init; }
    public double RmsDbfs { get; init; }
    public double ChorusConfidence { get; init; }
    public double IntroConfidence { get; init; }
    public double OutroConfidence { get; init; }
    public double TransitionConfidence { get; init; }
    public string TransitionHint { get; init; } = "";
}
