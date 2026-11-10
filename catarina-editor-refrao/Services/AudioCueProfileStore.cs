using System.IO;
using System.Text.Json;

namespace Catarina.Editor.Refrao.Services;

public sealed record AudioCueProfile
{
    public double ChorusStartSeconds { get; init; }
    public double ChorusEndSeconds { get; init; }
    public double PlayStartSeconds { get; init; }
    public double TransitionInStartSeconds { get; init; }
    public double TransitionStartSeconds { get; init; }
    public double EndAtSeconds { get; init; }
    public double GainDb { get; init; }
    public double NormalizeTargetPeakPercent { get; init; } = 99.9;
    public bool AutoLevelEnabled { get; init; }
    public double AutoLevelTargetDbfs { get; init; } = -16.0;
    public double AutoLevelStrength { get; init; } = 0.85;
    public string MixMode { get; init; } = "AUTO";
    public double OverlapSeconds { get; init; } = 2.0;
    public string MarkerOrigin { get; init; } = "";
    public double AnalysisConfidence { get; init; }
    public int AnalyzerVersion { get; init; }
    public DateTime AnalyzedAtUtc { get; init; }
    public double IntroEndSeconds { get; init; }
    public double OutroStartSeconds { get; init; }
    public double FadeOutStartSeconds { get; init; }
    public double FadeEndSeconds { get; init; }

    public AudioCueProfile Validated(double totalSeconds)
    {
        totalSeconds = Math.Max(0, double.IsFinite(totalSeconds) ? totalSeconds : 0);
        var playStart = Math.Clamp(double.IsFinite(PlayStartSeconds) ? PlayStartSeconds : 0, 0, totalSeconds);
        var endAt = Math.Clamp(
            double.IsFinite(EndAtSeconds) && EndAtSeconds > 0 ? EndAtSeconds : totalSeconds,
            playStart, totalSeconds);
        var chorusStart = Math.Clamp(
            double.IsFinite(ChorusStartSeconds) ? ChorusStartSeconds : 0, 0, totalSeconds);
        var chorusEnd = Math.Clamp(
            double.IsFinite(ChorusEndSeconds) && ChorusEndSeconds > chorusStart
                ? ChorusEndSeconds
                : Math.Min(totalSeconds, chorusStart + 20),
            chorusStart, totalSeconds);
        var transitionInStart = Math.Clamp(
            double.IsFinite(TransitionInStartSeconds) ? TransitionInStartSeconds : 0,
            0, endAt);
        var transitionStart = Math.Clamp(
            double.IsFinite(TransitionStartSeconds) && TransitionStartSeconds > 0
                ? TransitionStartSeconds
                : endAt,
            playStart, endAt);
        var gainDb = Math.Clamp(double.IsFinite(GainDb) ? GainDb : 0, -24, 24);
        var normalizeTarget = NormalizeTargetPeakPercent <= 0
            ? 99.9
            : Math.Clamp(NormalizeTargetPeakPercent, 1, 100);
        var levelTarget = double.IsFinite(AutoLevelTargetDbfs)
            ? Math.Clamp(AutoLevelTargetDbfs, -24, -8)
            : -16.0;
        var levelStrength = double.IsFinite(AutoLevelStrength)
            ? Math.Clamp(AutoLevelStrength, 0, 1)
            : 0.85;
        var mixMode = string.Equals(MixMode, "MANUAL", StringComparison.OrdinalIgnoreCase)
            ? "MANUAL" : "AUTO";
        var overlap = Math.Clamp(double.IsFinite(OverlapSeconds) ? OverlapSeconds : 2.0, 0.1, 8.0);
        double OptionalMarker(double value, double min, double max) =>
            double.IsFinite(value) && value > 0 ? Math.Clamp(value, min, max) : 0;

        return this with
        {
            PlayStartSeconds = playStart,
            TransitionInStartSeconds = transitionInStart,
            TransitionStartSeconds = transitionStart,
            EndAtSeconds = endAt,
            ChorusStartSeconds = chorusStart,
            ChorusEndSeconds = chorusEnd,
            GainDb = gainDb,
            NormalizeTargetPeakPercent = normalizeTarget,
            AutoLevelTargetDbfs = levelTarget,
            AutoLevelStrength = levelStrength,
            MixMode = mixMode,
            OverlapSeconds = overlap,
            IntroEndSeconds = OptionalMarker(IntroEndSeconds, playStart, endAt),
            OutroStartSeconds = OptionalMarker(OutroStartSeconds, playStart, endAt),
            FadeOutStartSeconds = OptionalMarker(FadeOutStartSeconds, playStart, endAt),
            FadeEndSeconds = OptionalMarker(FadeEndSeconds, playStart, endAt)
        };
    }
}

public static class AudioCueProfileStore
{
    private static readonly object Sync = new();

    public static string FileName => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "Catarina.Automacao.Nativo", "audio-cue-profiles.json");

    public static AudioCueProfile Get(string path)
    {
        lock (Sync)
        {
            var all = LoadCore();
            return all.TryGetValue(Normalize(path), out var profile)
                ? profile
                : new AudioCueProfile();
        }
    }

    public static void Save(string path, AudioCueProfile profile)
    {
        lock (Sync)
        {
            var all = LoadCore();
            all[Normalize(path)] = profile;

            Directory.CreateDirectory(Path.GetDirectoryName(FileName)!);
            var temp = FileName + ".tmp";
            File.WriteAllText(temp, JsonSerializer.Serialize(all,
                new JsonSerializerOptions { WriteIndented = true }));
            File.Move(temp, FileName, true);
        }
    }

    private static Dictionary<string, AudioCueProfile> LoadCore()
    {
        try
        {
            if (!File.Exists(FileName))
                return new Dictionary<string, AudioCueProfile>(StringComparer.OrdinalIgnoreCase);

            var parsed = JsonSerializer.Deserialize<Dictionary<string, AudioCueProfile>>(
                File.ReadAllText(FileName));

            return parsed is null
                ? new Dictionary<string, AudioCueProfile>(StringComparer.OrdinalIgnoreCase)
                : new Dictionary<string, AudioCueProfile>(parsed, StringComparer.OrdinalIgnoreCase);
        }
        catch
        {
            return new Dictionary<string, AudioCueProfile>(StringComparer.OrdinalIgnoreCase);
        }
    }

    private static string Normalize(string path)
    {
        try { return Path.GetFullPath(path); }
        catch { return path; }
    }
}
