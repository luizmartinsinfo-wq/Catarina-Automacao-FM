using System.IO;
using NAudio.Wave;

namespace Catarina.Editor.Refrao.Services;

public sealed record PeakGainAnalysis
{
    public double PeakLinear { get; init; }
    public double PeakPercent => Math.Clamp(PeakLinear * 100d, 0, 999);
    public double PeakDbfs => PeakLinear <= 0 ? double.NegativeInfinity : 20d * Math.Log10(PeakLinear);
    public double TargetPeakPercent { get; init; } = 99.9;
    public double SuggestedGainDb { get; init; }
    public double SuggestedGainLinear => Math.Pow(10d, SuggestedGainDb / 20d);
    public double PredictedPeakPercent =>
        Math.Clamp(PeakLinear * SuggestedGainLinear * 100d, 0, 999);
}

public static class PeakGainAnalyzer
{
    public static PeakGainAnalysis Analyze(string path, double targetPeakPercent = 99.9)
    {
        if (!File.Exists(path))
            throw new FileNotFoundException("Áudio não encontrado.", path);

        targetPeakPercent = Math.Clamp(
            double.IsFinite(targetPeakPercent) ? targetPeakPercent : 99.9,
            1, 100);

        using var reader = new AudioFileReader(path);
        var buffer = new float[16384];
        double peak = 0;
        int read;

        while ((read = reader.Read(buffer.AsSpan())) > 0)
        {
            for (var i = 0; i < read; i++)
            {
                var sample = buffer[i];
                if (!float.IsFinite(sample)) continue;
                var abs = Math.Abs((double)sample);
                if (abs > peak) peak = abs;
            }
        }

        var target = targetPeakPercent / 100d;
        double gainDb;

        if (peak <= 1e-9)
        {
            gainDb = 0;
        }
        else
        {
            var factor = target / peak;
            gainDb = 20d * Math.Log10(Math.Max(1e-9, factor));
        }

        // Evita ganho extremo em arquivos quase silenciosos/corrompidos.
        gainDb = Math.Clamp(gainDb, -24, 24);

        return new PeakGainAnalysis
        {
            PeakLinear = peak,
            TargetPeakPercent = targetPeakPercent,
            SuggestedGainDb = gainDb
        };
    }

    public static double MaxSafeGainDb(double peakLinear, double targetPeakPercent)
    {
        if (!double.IsFinite(peakLinear) || peakLinear <= 1e-9) return 0;
        var target = Math.Clamp(targetPeakPercent, 1, 100) / 100d;
        return Math.Clamp(20d * Math.Log10(target / peakLinear), -24, 24);
    }
}
