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
    public static string FilePath => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CatarinaNative", "prototipo.json");

    public static PrototypeState Load()
    {
        if (!File.Exists(FilePath)) return new PrototypeState();
        return JsonSerializer.Deserialize<PrototypeState>(File.ReadAllText(FilePath))
               ?? new PrototypeState();
    }

    public static void Save(PrototypeState state)
    {
        var directory = Path.GetDirectoryName(FilePath)!;
        Directory.CreateDirectory(directory);
        var temporary = FilePath + ".tmp";
        var json = JsonSerializer.Serialize(state, new JsonSerializerOptions { WriteIndented = true });
        File.WriteAllText(temporary, json);
        File.Move(temporary, FilePath, overwrite: true);
    }
}
