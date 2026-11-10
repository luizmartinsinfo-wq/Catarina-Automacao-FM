using System.IO;
using System.Text.Json;
using NAudio.Wave;

namespace Catarina.Native.Services;

public static class IntelligentAudioAnalysisStore
{
    private static readonly object Sync = new();
    private static string FileName => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "Catarina.Automacao.Nativo", "audio-intelligence-profiles.json");

    public static void Save(string path, IntelligentAudioAnalysis analysis)
    {
        lock (Sync)
        {
            var all = LoadCore();
            all[Normalize(path)] = analysis;
            Directory.CreateDirectory(Path.GetDirectoryName(FileName)!);
            var tmp = FileName + ".tmp";
            File.WriteAllText(tmp, JsonSerializer.Serialize(all,
                new JsonSerializerOptions { WriteIndented = true }));
            File.Move(tmp, FileName, true);
        }
    }

    public static IntelligentAudioAnalysis? Get(string path)
    {
        lock (Sync)
        {
            var all = LoadCore();
            return all.TryGetValue(Normalize(path), out var value) ? value : null;
        }
    }

    public static bool IsFresh(string path)
    {
        try
        {
            var file = new FileInfo(path);
            if (!file.Exists) return false;
            var current = Get(path);
            return current is not null &&
                   current.AnalyzerVersion == IntelligentAudioAnalysis.CurrentAnalyzerVersion &&
                   current.SourceLength == file.Length &&
                   current.SourceLastWriteUtcTicks == file.LastWriteTimeUtc.Ticks;
        }
        catch { return false; }
    }

    private static Dictionary<string, IntelligentAudioAnalysis> LoadCore()
    {
        try
        {
            if (!File.Exists(FileName))
                return new(StringComparer.OrdinalIgnoreCase);
            var parsed = JsonSerializer.Deserialize<Dictionary<string, IntelligentAudioAnalysis>>(
                File.ReadAllText(FileName));
            return parsed is null
                ? new(StringComparer.OrdinalIgnoreCase)
                : new(parsed, StringComparer.OrdinalIgnoreCase);
        }
        catch
        {
            return new(StringComparer.OrdinalIgnoreCase);
        }
    }

    private static string Normalize(string path)
    {
        try { return Path.GetFullPath(path); }
        catch { return path; }
    }
}

public static class IntelligentAudioAnalyzer
{
    private sealed record Envelope(double Duration, double FrameSeconds,
        double[] Energy, double[] Flux, double Peak, double Rms);

    public static IntelligentAudioAnalysis Analyze(string path)
    {
        if (!File.Exists(path))
            throw new FileNotFoundException("Áudio não encontrado.", path);

        var file = new FileInfo(path);
        var envelope = ReadEnvelope(path);
        if (envelope.Energy.Length < 8 || envelope.Duration <= 0)
            throw new InvalidDataException("Áudio curto ou inválido para análise.");

        var useful = DetectUsefulBounds(envelope);
        var bpm = DetectBpm(envelope);
        var chorus = DetectChorus(envelope, useful.Start, useful.End);
        var intro = DetectIntro(envelope, useful.Start, useful.End);
        var outro = DetectOutro(envelope, useful.Start, useful.End);
        var transition = DetectTransition(envelope, useful.Start, useful.End);

        var averageEnergy = envelope.Energy.Length == 0 ? 0 : envelope.Energy.Average();
        var energyScore = Math.Clamp(averageEnergy /
            Math.Max(0.001, Percentile(envelope.Energy, 0.95)), 0, 1);

        return new IntelligentAudioAnalysis
        {
            AnalyzerVersion = IntelligentAudioAnalysis.CurrentAnalyzerVersion,
            AnalyzedAtUtc = DateTime.UtcNow,
            SourceLastWriteUtcTicks = file.LastWriteTimeUtc.Ticks,
            SourceLength = file.Length,
            DurationSeconds = envelope.Duration,
            UsefulStartSeconds = useful.Start,
            UsefulEndSeconds = useful.End,
            ChorusStartSeconds = chorus.Start,
            ChorusEndSeconds = chorus.End,
            IntroEndSeconds = intro.Confidence >= 0.55 ? intro.Start : 0,
            OutroStartSeconds = outro.Confidence >= 0.55 ? outro.Start : 0,
            TransitionStartSeconds = transition.Start,
            Bpm = bpm.Bpm,
            Energy = Math.Round(energyScore * 100, 1),
            PeakDbfs = ToDbfs(envelope.Peak),
            RmsDbfs = ToDbfs(envelope.Rms),
            ChorusConfidence = Math.Round(chorus.Confidence * 100, 1),
            IntroConfidence = Math.Round(intro.Confidence * 100, 1),
            OutroConfidence = Math.Round(outro.Confidence * 100, 1),
            TransitionConfidence = Math.Round(transition.Confidence * 100, 1),
            TransitionHint = transition.Hint
        };
    }

    private static Envelope ReadEnvelope(string path)
    {
        using var reader = new AudioFileReader(path);
        var duration = Math.Max(0.05, reader.TotalTime.TotalSeconds);
        var sampleRate = Math.Max(8000, reader.WaveFormat.SampleRate);
        var channels = Math.Max(1, reader.WaveFormat.Channels);
        const double frameSeconds = 0.05;
        var samplesPerFrame = Math.Max(channels,
            (int)Math.Round(sampleRate * frameSeconds) * channels);

        var energies = new List<double>();
        var buffer = new float[Math.Max(4096, samplesPerFrame * 2)];
        double frameSquares = 0;
        int frameSamples = 0;
        double totalSquares = 0;
        long totalSamples = 0;
        double peak = 0;
        int read;
        int throttle = 0;

        while ((read = reader.Read(buffer.AsSpan())) > 0)
        {
            for (var i = 0; i < read; i++)
            {
                var sample = float.IsFinite(buffer[i]) ? buffer[i] : 0;
                var abs = Math.Abs(sample);
                if (abs > peak) peak = abs;
                var sq = sample * sample;
                frameSquares += sq;
                totalSquares += sq;
                frameSamples++;
                totalSamples++;

                if (frameSamples >= samplesPerFrame)
                {
                    energies.Add(Math.Sqrt(frameSquares / Math.Max(1, frameSamples)));
                    frameSquares = 0;
                    frameSamples = 0;
                    if (++throttle % 20 == 0) Thread.Sleep(1);
                }
            }
        }

        if (frameSamples > 0)
            energies.Add(Math.Sqrt(frameSquares / Math.Max(1, frameSamples)));

        var energy = energies.Select(x => double.IsFinite(x) ? x : 0).ToArray();
        if (energy.Length == 0) energy = [0];

        var flux = new double[energy.Length];
        for (var i = 1; i < energy.Length; i++)
            flux[i] = Math.Max(0, energy[i] - energy[i - 1]);

        var rms = totalSamples > 0 ? Math.Sqrt(totalSquares / totalSamples) : 0;
        return new Envelope(duration, frameSeconds, energy, flux, peak, rms);
    }

    private static (double Start, double End) DetectUsefulBounds(Envelope env)
    {
        var max = Math.Max(0.000001, env.Energy.Max());
        var p70 = Percentile(env.Energy, 0.70);
        var threshold = Math.Max(max * 0.025, p70 * 0.10);
        var consecutive = Math.Max(2, (int)Math.Round(0.20 / env.FrameSeconds));

        var start = 0;
        for (var i = 0; i < env.Energy.Length - consecutive; i++)
        {
            var ok = true;
            for (var j = 0; j < consecutive; j++)
                if (env.Energy[i + j] < threshold) { ok = false; break; }
            if (ok) { start = i; break; }
        }

        var end = env.Energy.Length - 1;
        for (var i = env.Energy.Length - consecutive - 1; i >= 0; i--)
        {
            var ok = true;
            for (var j = 0; j < consecutive; j++)
                if (env.Energy[i + j] < threshold) { ok = false; break; }
            if (ok) { end = Math.Min(env.Energy.Length - 1, i + consecutive); break; }
        }

        var startSec = Math.Clamp(start * env.FrameSeconds, 0, env.Duration);
        var endSec = Math.Clamp(end * env.FrameSeconds, startSec + 0.05, env.Duration);
        return (startSec, endSec);
    }

    private static (double Bpm, double Confidence) DetectBpm(Envelope env)
    {
        var source = env.Flux;
        if (source.Length < 60) return (0, 0);
        var mean = source.Average();
        var centered = source.Select(x => Math.Max(0, x - mean)).ToArray();
        var frameRate = 1d / env.FrameSeconds;
        var minLag = Math.Max(1, (int)Math.Floor(frameRate * 60d / 190d));
        var maxLag = Math.Min(centered.Length / 2,
            Math.Max(minLag + 1, (int)Math.Ceiling(frameRate * 60d / 60d)));

        double best = 0;
        var bestLag = 0;
        for (var lag = minLag; lag <= maxLag; lag++)
        {
            double sum = 0, normA = 0, normB = 0;
            for (var i = lag; i < centered.Length; i++)
            {
                var a = centered[i];
                var b = centered[i - lag];
                sum += a * b;
                normA += a * a;
                normB += b * b;
            }
            var score = sum / Math.Sqrt(Math.Max(1e-12, normA * normB));
            if (score > best) { best = score; bestLag = lag; }
        }

        if (bestLag <= 0 || best < 0.08) return (0, best);
        var bpm = 60d * frameRate / bestLag;
        while (bpm < 70) bpm *= 2;
        while (bpm > 180) bpm /= 2;
        return (Math.Round(bpm, 1), Math.Clamp(best, 0, 1));
    }

    private static (double Start, double End, double Confidence) DetectChorus(
        Envelope env, double usefulStart, double usefulEnd)
    {
        var coarse = Downsample(env.Energy, env.FrameSeconds, 0.25);
        if (coarse.Length < 80)
        {
            var fallback = Math.Clamp(usefulStart + (usefulEnd - usefulStart) * 0.35,
                usefulStart, usefulEnd);
            return (fallback, Math.Min(usefulEnd, fallback + 18), 0.15);
        }

        const double coarseFrame = 0.25;
        var windowSeconds = Math.Clamp((usefulEnd - usefulStart) * 0.09, 10, 22);
        var window = Math.Max(20, (int)Math.Round(windowSeconds / coarseFrame));
        var step = Math.Max(2, (int)Math.Round(1.0 / coarseFrame));
        var first = Math.Max(0, (int)Math.Round((usefulStart + 8) / coarseFrame));
        var last = Math.Min(coarse.Length - window - 1,
            (int)Math.Round((usefulEnd - windowSeconds) / coarseFrame));
        if (last <= first)
        {
            var fallback = Math.Clamp(usefulStart + (usefulEnd - usefulStart) * 0.35,
                usefulStart, usefulEnd);
            return (fallback, Math.Min(usefulEnd, fallback + 18), 0.12);
        }

        var global95 = Math.Max(1e-9, Percentile(coarse, 0.95));
        double bestScore = double.MinValue;
        var bestStart = first;
        double bestSimilarity = 0;

        for (var a = first; a <= last; a += step)
        {
            var energyA = Mean(coarse, a, window);
            var normalizedEnergy = Math.Clamp(energyA / global95, 0, 1.4);
            double strongestSimilarity = 0;
            var repetitions = 0;
            for (var b = a + Math.Max(window, (int)(16 / coarseFrame)); b <= last; b += step)
            {
                var similarity = CosineSimilarity(coarse, a, b, window);
                strongestSimilarity = Math.Max(strongestSimilarity, similarity);
                if (similarity >= 0.86) repetitions++;
            }

            var position = a * coarseFrame;
            var earlyPenalty = position < usefulStart + 10 ? 0.75 : 1.0;
            var score = (strongestSimilarity * 0.62 +
                         Math.Min(1, repetitions / 2d) * 0.18 +
                         Math.Min(1, normalizedEnergy) * 0.20) * earlyPenalty;
            if (score > bestScore)
            {
                bestScore = score;
                bestStart = a;
                bestSimilarity = strongestSimilarity;
            }
        }

        var startSec = Math.Clamp(bestStart * coarseFrame, usefulStart, usefulEnd);
        var endSec = Math.Min(usefulEnd, startSec + windowSeconds);
        var confidence = Math.Clamp(
            0.55 * bestSimilarity +
            0.45 * Math.Clamp((bestScore - 0.45) / 0.55, 0, 1), 0, 1);
        return (startSec, endSec, confidence);
    }

    private static (double Start, double Confidence) DetectIntro(
        Envelope env, double usefulStart, double usefulEnd)
    {
        var startSec = Math.Min(usefulEnd, usefulStart + 2.0);
        var endSec = Math.Min(usefulEnd - 6.0, usefulStart + 35.0);
        if (endSec <= startSec + 2) return (0, 0);

        var start = Math.Clamp((int)Math.Round(startSec / env.FrameSeconds), 1, env.Energy.Length - 2);
        var end = Math.Clamp((int)Math.Round(endSec / env.FrameSeconds), start, env.Energy.Length - 2);
        var window = Math.Max(2, (int)Math.Round(1.5 / env.FrameSeconds));
        var flux95 = Math.Max(1e-9, Percentile(env.Flux, 0.95));
        var energyMedian = Math.Max(1e-9, Percentile(env.Energy, 0.50));

        double bestScore = 0;
        var best = start;
        for (var i = start; i <= end; i++)
        {
            var prevStart = Math.Max(0, i - window);
            var prevLen = Math.Max(1, i - prevStart);
            var nextLen = Math.Max(1, Math.Min(window, env.Energy.Length - i));
            var prev = Mean(env.Energy, prevStart, prevLen);
            var next = Mean(env.Energy, i, nextLen);
            var rise = Math.Clamp((next - prev) / energyMedian, 0, 1);
            var onset = Math.Clamp(env.Flux[i] / flux95, 0, 1);
            var score = onset * 0.58 + rise * 0.42;

            // Evita marcar um ataque isolado muito cedo como fim de intro.
            var secondsFromStart = i * env.FrameSeconds - usefulStart;
            if (secondsFromStart < 4) score *= 0.75;

            if (score > bestScore)
            {
                bestScore = score;
                best = i;
            }
        }

        var confidence = Math.Clamp((bestScore - 0.28) / 0.62, 0, 0.92);
        return (Math.Clamp(best * env.FrameSeconds, usefulStart, usefulEnd), confidence);
    }

    private static (double Start, double Confidence) DetectOutro(
        Envelope env, double usefulStart, double usefulEnd)
    {
        var tailWindowSeconds = Math.Clamp((usefulEnd - usefulStart) * 0.22, 12, 36);
        var startSec = Math.Max(usefulStart + 8, usefulEnd - tailWindowSeconds);
        var endSec = Math.Max(startSec, usefulEnd - 2.5);
        if (endSec <= startSec + 1) return (0, 0);

        var start = Math.Clamp((int)Math.Round(startSec / env.FrameSeconds), 1, env.Energy.Length - 2);
        var end = Math.Clamp((int)Math.Round(endSec / env.FrameSeconds), start, env.Energy.Length - 2);
        var window = Math.Max(2, (int)Math.Round(1.5 / env.FrameSeconds));
        var globalMedian = Math.Max(1e-9, Percentile(env.Energy, 0.50));

        double bestScore = 0;
        var best = start;
        for (var i = start; i <= end; i++)
        {
            var prevStart = Math.Max(0, i - window);
            var prevLen = Math.Max(1, i - prevStart);
            var nextLen = Math.Max(1, Math.Min(window, env.Energy.Length - i));
            var prev = Mean(env.Energy, prevStart, prevLen);
            var next = Mean(env.Energy, i, nextLen);
            var decline = Math.Clamp((prev - next) / Math.Max(1e-9, prev), 0, 1);
            var quietAfter = Math.Clamp(1.0 - next / globalMedian, 0, 1);
            var lateWeight = Math.Clamp((i * env.FrameSeconds - startSec) /
                Math.Max(1, endSec - startSec), 0.35, 1.0);
            var score = (decline * 0.70 + quietAfter * 0.30) * lateWeight;

            if (score > bestScore)
            {
                bestScore = score;
                best = i;
            }
        }

        var confidence = Math.Clamp((bestScore - 0.22) / 0.58, 0, 0.90);
        return (Math.Clamp(best * env.FrameSeconds, usefulStart, usefulEnd), confidence);
    }

    private static (double Start, double Confidence, string Hint) DetectTransition(
        Envelope env, double usefulStart, double usefulEnd)
    {
        var from = Math.Max(usefulStart, usefulEnd - 8);
        var startIndex = Math.Clamp((int)Math.Round(from / env.FrameSeconds), 0, env.Energy.Length - 1);
        var endIndex = Math.Clamp((int)Math.Round(usefulEnd / env.FrameSeconds),
            startIndex, env.Energy.Length - 1);
        var tail = env.Energy[startIndex..(endIndex + 1)];
        var tailMedian = Percentile(tail, 0.50);
        var globalMedian = Percentile(env.Energy, 0.50);
        var threshold = Math.Max(globalMedian * 0.20, tailMedian * 0.35);
        var candidate = endIndex;

        for (var i = endIndex; i >= startIndex; i--)
        {
            if (env.Energy[i] <= threshold) candidate = i;
            else if (candidate < endIndex) break;
        }

        var candidateSec = Math.Clamp(candidate * env.FrameSeconds, usefulStart, usefulEnd);
        var fadeWindow = usefulEnd - candidateSec;
        if (fadeWindow < 0.35) candidateSec = Math.Max(usefulStart, usefulEnd - 1.6);
        else if (fadeWindow > 6) candidateSec = Math.Max(usefulStart, usefulEnd - 4);

        var decline = Math.Clamp((tailMedian - tail.Last()) / Math.Max(1e-6, tailMedian), 0, 1);
        var confidence = Math.Clamp(0.45 + decline * 0.45, 0, 0.95);
        var hint = fadeWindow >= 2.5
            ? "Final com queda de energia: overlap suave recomendado."
            : decline > 0.35
                ? "Final em queda: transição curta pode soar natural."
                : "Final forte: prefira transição curta ou entrada seca.";
        return (candidateSec, confidence, hint);
    }

    private static double[] Downsample(double[] source, double sourceFrameSeconds, double targetFrameSeconds)
    {
        var ratio = Math.Max(1, (int)Math.Round(targetFrameSeconds / sourceFrameSeconds));
        var result = new List<double>();
        for (var i = 0; i < source.Length; i += ratio)
        {
            var count = Math.Min(ratio, source.Length - i);
            double sum = 0;
            for (var j = 0; j < count; j++) sum += source[i + j];
            result.Add(sum / Math.Max(1, count));
        }
        return result.ToArray();
    }

    private static double CosineSimilarity(double[] source, int a, int b, int length)
    {
        double dot = 0, na = 0, nb = 0;
        for (var i = 0; i < length; i++)
        {
            var x = source[a + i];
            var y = source[b + i];
            dot += x * y;
            na += x * x;
            nb += y * y;
        }
        return dot / Math.Sqrt(Math.Max(1e-12, na * nb));
    }

    private static double Mean(double[] source, int start, int length)
    {
        double sum = 0;
        var count = Math.Max(1, Math.Min(length, source.Length - start));
        for (var i = 0; i < count; i++) sum += source[start + i];
        return sum / count;
    }

    private static double Percentile(double[] values, double p)
    {
        if (values.Length == 0) return 0;
        var copy = values.Where(double.IsFinite).OrderBy(x => x).ToArray();
        if (copy.Length == 0) return 0;
        var index = Math.Clamp((int)Math.Round((copy.Length - 1) * p), 0, copy.Length - 1);
        return copy[index];
    }

    private static double ToDbfs(double linear)
    {
        if (!double.IsFinite(linear) || linear <= 1e-9) return -90;
        return Math.Round(20d * Math.Log10(linear), 2);
    }
}
