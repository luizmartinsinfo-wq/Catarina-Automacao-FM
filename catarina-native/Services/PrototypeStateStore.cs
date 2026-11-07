using System.IO;
using System.Text.Json;
using Catarina.Native.Models;

namespace Catarina.Native.Services;

// Isolado: nunca altera as pastas ou o cadastro.json da automação atual.
public sealed class PrototypeState
{
    public string LibraryFolder { get; set; } = "";
    public string TxtGradeFolder { get; set; } = "";
    public string TxtMapFolder { get; set; } = "";
    public string LegacyCatalogFile { get; set; } = "";
    public string HourClockFolder { get; set; } = "";
    public string? AirDeviceId { get; set; }
    public string? CueDeviceId { get; set; }
    public string? AuxiliaryDeviceId { get; set; }
    public float AirVolume { get; set; } = 1f;
    public float CueVolume { get; set; } = 1f;
    public float AuxiliaryVolume { get; set; } = 1f;
    public double CrossfadeSeconds { get; set; } = 2;
    public bool SkipSilence { get; set; }
    public bool AutoTxtEnabled { get; set; } // Always opt-in on first launch.
    public bool HardScheduleEnabled { get; set; } // Experimental clock execution, opt-in.
    public bool AutomaticTtsEnabled { get; set; } // API calls require explicit opt-in.
    public bool AutoContinueEnabled { get; set; } // Only after an operator presses PLAY.
    public List<string> PreparedBlockKeys { get; set; } = [];
    public List<QueueEntry> Queue { get; set; } = [];
}

public static class PrototypeStateStore
{
    public static bool LastLoadUsedBackup { get; private set; }
    public static bool LastLoadUnrecoverable { get; private set; }

    public static string FilePath => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CatarinaNative", "prototipo.json");

    public static PrototypeState Load() => LoadFrom(FilePath);

    // If a crash or disk error leaves the primary JSON unreadable, use the
    // last verified checkpoint instead of losing the studio configuration.
    public static PrototypeState LoadFrom(string path)
    {
        LastLoadUsedBackup = false;
        LastLoadUnrecoverable = false;
        if (TryLoad(path, out var current)) return current!;
        if (TryLoad(path + ".bak", out var previous))
        {
            LastLoadUsedBackup = true;
            return previous!;
        }
        LastLoadUnrecoverable = File.Exists(path) || File.Exists(path + ".bak");
        return new PrototypeState();
    }

    private static bool TryLoad(string path, out PrototypeState? state)
    {
        state = null;
        if (!File.Exists(path)) return false;
        try
        {
            state = JsonSerializer.Deserialize<PrototypeState>(File.ReadAllText(path));
            return state is not null;
        }
        catch (IOException) { return false; }
        catch (UnauthorizedAccessException) { return false; }
        catch (JsonException) { return false; }
    }

    public static void Save(PrototypeState state) => SaveTo(state, FilePath);

    public static void SaveTo(PrototypeState state, string path)
    {
        var directory = Path.GetDirectoryName(path)!;
        Directory.CreateDirectory(directory);
        var temporary = path + ".tmp";
        var json = JsonSerializer.Serialize(state, new JsonSerializerOptions { WriteIndented = true });
        File.WriteAllText(temporary, json);
        // Only replace the backup with a previously valid snapshot. This
        // prevents an already corrupt primary file from poisoning recovery.
        if (TryLoad(path, out _)) File.Copy(path, path + ".bak", overwrite: true);
        File.Move(temporary, path, overwrite: true);
    }
}
