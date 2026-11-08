using System.IO;
using System.Text.Json;

namespace Catarina.Native.Services;

public sealed record NativeMixerSettings
{
    public double GradeVolume { get; init; } = 100;
    public double ButtonsVolume { get; init; } = 100;
    public bool MuteAir { get; init; }
    public bool MuteGrade { get; init; }
    public bool MuteButtons { get; init; }
    public bool MuteCue { get; init; }
    public bool MuteAux { get; init; }
    public int ButtonColumns { get; init; } = 1;
    public string ButtonsDeviceId { get; init; } = "";
    public double GradePanelShare { get; init; } = 40;
    public double AcervoPanelShare { get; init; } = 32;
    public double MixerPanelShare { get; init; } = 13;
    public double ButtonsPanelShare { get; init; } = 15;
    public double CommandsPanelShare { get; init; } = 11;
    // JSON antigo (3 paineis) nao possui versao: migrar sem apagar preferencias.
    public int PanelLayoutVersion { get; init; }
    public bool PanelLayoutLocked { get; init; }
}

public static class NativeMixerSettingsStore
{
    private static readonly string FileName = System.IO.Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "Catarina.Automacao.Nativo", "studio-mixer.json");

    public static NativeMixerSettings Load()
    {
        try
        {
            if (!File.Exists(FileName)) return new NativeMixerSettings();
            return JsonSerializer.Deserialize<NativeMixerSettings>(File.ReadAllText(FileName))
                ?? new NativeMixerSettings();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException)
        {
            return new NativeMixerSettings();
        }
    }

    public static void Save(NativeMixerSettings settings)
    {
        Directory.CreateDirectory(System.IO.Path.GetDirectoryName(FileName)!);
        var temporary = FileName + ".tmp";
        File.WriteAllText(temporary, JsonSerializer.Serialize(settings));
        File.Move(temporary, FileName, true);
    }
}
