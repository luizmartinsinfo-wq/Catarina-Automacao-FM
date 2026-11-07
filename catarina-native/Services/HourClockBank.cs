using System.IO;

namespace Catarina.Native.Services;

// A file is picked at playback time, not when the queue is composed.
public static class HourClockBank
{
    public static string? Resolve(string folder, DateTime at)
    {
        if (!Directory.Exists(folder)) return null;
        var code = at.ToString("HHmm");
        foreach (var ext in new[] { ".mp3", ".wav" })
        {
            var path = Path.Combine(folder, code + ext);
            if (File.Exists(path)) return path;
        }
        return Directory.EnumerateFiles(folder).FirstOrDefault(file =>
            Path.GetFileNameWithoutExtension(file).Equals(code, StringComparison.OrdinalIgnoreCase) &&
            (Path.GetExtension(file).Equals(".mp3", StringComparison.OrdinalIgnoreCase) ||
             Path.GetExtension(file).Equals(".wav", StringComparison.OrdinalIgnoreCase)));
    }
}
