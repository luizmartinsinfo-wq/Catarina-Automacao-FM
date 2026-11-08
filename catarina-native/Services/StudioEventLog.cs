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
        _ = Task.Run(() => Append(eventName, details));
    }

    // Em uma falha fatal a tarefa assíncrona pode não conseguir gravar antes
    // do fechamento. Esse caminho grava de forma síncrona e sem lançar erro.
    public static void WriteCrash(string eventName, Exception error) =>
        Append(eventName, error.ToString());

    private static void Append(string eventName, string? details)
    {
        try
        {
            lock (Sync)
            {
                Directory.CreateDirectory(LogFolder);
                var path = Path.Combine(LogFolder, DateTime.Now.ToString("yyyy-MM-dd") + ".log");
                var value = details is null ? eventName : eventName + " | " +
                    details.Replace('\r', ' ').Replace('\n', ' ');
                File.AppendAllText(path, $"{DateTime.Now:HH:mm:ss.fff} | {value}{Environment.NewLine}");
            }
        }
        catch { /* log nunca pode impedir a reprodução */ }
    }
}
