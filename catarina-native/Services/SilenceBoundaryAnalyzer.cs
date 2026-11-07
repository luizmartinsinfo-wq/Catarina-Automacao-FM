using System.Collections.Concurrent;
using System.IO;
using NAudio.Wave;
using NAudio.Wave.SampleProviders;

namespace Catarina.Native.Services;

// Inspects only the beginning/end of a file, never changes the original MP3.
// Computation is isolated from playback and limited to two background workers.
public static class SilenceBoundaryAnalyzer
{
    private const float AudibleThreshold = 0.004f; // ~ -48 dBFS
    private static readonly SemaphoreSlim Slots = new(2);
    private static readonly ConcurrentDictionary<string, SilenceEdges> Cache =
        new(StringComparer.OrdinalIgnoreCase);
    private static readonly ConcurrentDictionary<string, byte> Pending =
        new(StringComparer.OrdinalIgnoreCase);

    public static void WarmUp(string path)
    {
        if (string.IsNullOrWhiteSpace(path) || Cache.ContainsKey(path) ||
            !Pending.TryAdd(path, 0)) return;

        _ = Task.Run(async () =>
        {
            await Slots.WaitAsync();
            try
            {
                if (File.Exists(path)) Cache[path] = Analyze(path);
            }
            catch (Exception) { /* Unreadable tracks are handled by the playout engine. */ }
            finally
            {
                Pending.TryRemove(path, out _);
                Slots.Release();
            }
        });
    }

    public static SilenceEdges Get(string path)
    {
        if (!Cache.TryGetValue(path, out var result)) return default;
        try
        {
            if (File.GetLastWriteTimeUtc(path) == result.LastModifiedUtc &&
                new FileInfo(path).Length == result.FileLength)
                return result;
        }
        catch (IOException) { /* File was moved/removed. */ }
        Cache.TryRemove(path, out _);
        WarmUp(path);
        return default;
    }

    private static SilenceEdges Analyze(string path)
    {
        var info = new FileInfo(path);
        using var reader = new AudioFileReader(path);
        var samples = (ISampleProvider)reader;
        var seconds = reader.TotalTime.TotalSeconds;
        var sampleRate = reader.WaveFormat.SampleRate;
        var channels = reader.WaveFormat.Channels;
        if (seconds < 1 || sampleRate <= 0 || channels <= 0)
            return new SilenceEdges(0, 0, info.LastWriteTimeUtc, info.Length);

        var buffer = new float[4096 * channels];
        var headEnd = Math.Min(5, seconds / 2);
        double firstSound = -1;
        long processedFrames = 0;
        while ((double)processedFrames / sampleRate < headEnd)
        {
            var count = samples.Read(buffer, 0, buffer.Length);
            if (count == 0) break;
            for (var i = 0; i < count; i += channels)
            {
                if (Audible(buffer, i, Math.Min(channels, count - i)))
                {
                    firstSound = (processedFrames + i / channels) / (double)sampleRate;
                    break;
                }
            }
            if (firstSound >= 0) break;
            processedFrames += count / channels;
        }

        var tailStart = Math.Max(0, seconds - 6);
        reader.CurrentTime = TimeSpan.FromSeconds(tailStart);
        var tailCursor = reader.CurrentTime.TotalSeconds;
        var lastSound = -1d;
        while (true)
        {
            var count = samples.Read(buffer, 0, buffer.Length);
            if (count == 0) break;
            for (var i = 0; i < count; i += channels)
            {
                if (Audible(buffer, i, Math.Min(channels, count - i)))
                    lastSound = tailCursor + i / (double)(sampleRate * channels);
            }
            tailCursor += count / (double)(sampleRate * channels);
        }

        // A completely quiet file is never trimmed automatically.
        var head = firstSound < 0 ? 0 : Math.Clamp(firstSound - 0.10, 0, 3);
        var tail = lastSound < 0 ? 0 : Math.Clamp(seconds - lastSound - 0.10, 0, 3);
        return new SilenceEdges(head, tail, info.LastWriteTimeUtc, info.Length);
    }

    private static bool Audible(float[] samples, int start, int count)
    {
        for (var c = 0; c < count; c++)
            if (Math.Abs(samples[start + c]) >= AudibleThreshold) return true;
        return false;
    }
}

public readonly record struct SilenceEdges(
    double HeadSeconds, double TailSeconds, DateTime LastModifiedUtc, long FileLength);
