using System.IO;
using System.Text.Json;

namespace Catarina.Native.Services;

public sealed record TimelineDraftEnvelope(int Version, TimelineDraftSnapshot[] Blocks);

public static class TimelineDraftStore
{
    public static string DefaultFile => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CatarinaNative", "rascunhos_24h.json");

    public static bool UsedBackup { get; private set; }

    public static IReadOnlyList<TimelineDraftSnapshot> Load(string? path = null)
    {
        path ??= DefaultFile;
        UsedBackup = false;
        foreach (var candidate in new[] { path, path + ".bak" })
        {
            if (!File.Exists(candidate)) continue;
            try
            {
                if (new FileInfo(candidate).Length > 2_000_000)
                    throw new InvalidDataException("Rascunho excede o limite permitido.");
                var envelope = JsonSerializer.Deserialize<TimelineDraftEnvelope>(File.ReadAllText(candidate));
                if (envelope?.Version != 1 || envelope.Blocks is null)
                    throw new InvalidDataException("Formato de rascunho incompatível.");
                UsedBackup = candidate != path;
                return envelope.Blocks;
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
                JsonException or InvalidDataException)
            {
                // A damaged primary file can be recovered from its last backup.
            }
        }
        return [];
    }

    public static void Save(IEnumerable<TimelineDraftSnapshot> drafts, string? path = null)
    {
        path ??= DefaultFile;
        var directory = Path.GetDirectoryName(Path.GetFullPath(path))!;
        Directory.CreateDirectory(directory);
        var temp = Path.Combine(directory, ".rascunhos-" + Guid.NewGuid().ToString("N") + ".tmp");
        try
        {
            var json = JsonSerializer.Serialize(new TimelineDraftEnvelope(1, drafts.ToArray()));
            using (var file = new FileStream(temp, FileMode.CreateNew, FileAccess.Write,
                       FileShare.None, 4096, FileOptions.WriteThrough))
            using (var writer = new StreamWriter(file, new System.Text.UTF8Encoding(false)))
            {
                writer.Write(json);
                writer.Flush();
                file.Flush(true);
            }
            if (File.Exists(path))
                File.Replace(temp, path, path + ".bak", ignoreMetadataErrors: true);
            else File.Move(temp, path);
        }
        finally
        {
            if (File.Exists(temp)) File.Delete(temp);
        }
    }
}
