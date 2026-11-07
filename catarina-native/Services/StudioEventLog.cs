using System.IO;

namespace Catarina.Native.Services;

public static class StudioEventLog
{
    private static readonly object Sync = new();
    public static string LogFolder => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CatarinaNative", "Logs");

    public static void Write(string eventName, string? details = null)
    {
        _ = Task.Run(() =>
        {
            try
            {
                lock (Sync)
                {
                    Directory.CreateDirectory(LogFolder);
                    var path = Path.Combine(LogFolder, DateTime.Now.ToString("yyyy-MM-dd") + ".log");
                    var value = details is null ? eventName : eventName + " | " + details.Replace('\n', ' ');
                    File.AppendAllText(path, $"{DateTime.Now:HH:mm:ss.fff} | {value}{Environment.NewLine}");
                }
            }
            catch { /* logging is never allowed to stop audio */ }
        });
    }
}
