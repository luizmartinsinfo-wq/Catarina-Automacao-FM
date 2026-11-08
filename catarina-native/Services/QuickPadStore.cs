using System.IO;
using System.Text.Json;
using Catarina.Native.Models;

namespace Catarina.Native.Services;

public sealed record QuickPadSetting(string Id, string Name, string Path,
    bool Loop, string Shortcut, string Color);

public static class QuickPadStore
{
    private static readonly JsonSerializerOptions JsonOptions = new() { WriteIndented = true };
    public static string FileName => System.IO.Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "Catarina.Automacao.Nativo", "quick-pads.json");

    public static IReadOnlyList<QuickPadSetting> Load()
    {
        foreach (var path in new[] { FileName, FileName + ".bak" })
        {
            try
            {
                if (!File.Exists(path)) continue;
                return JsonSerializer.Deserialize<List<QuickPadSetting>>(
                    File.ReadAllText(path), JsonOptions) ?? [];
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or JsonException)
            {
                // A partially written JSON should not prevent opening Studio.
            }
        }
        return [];
    }

    public static void Save(IEnumerable<QuickPadSlot> pads)
    {
        var file = FileName;
        var folder = System.IO.Path.GetDirectoryName(file)!;
        Directory.CreateDirectory(folder);
        var settings = pads.Select(pad => new QuickPadSetting(pad.Id, pad.Name,
            pad.Path, pad.Loop, pad.Shortcut, pad.Color)).ToArray();
        var temporary = file + ".tmp";
        File.WriteAllText(temporary, JsonSerializer.Serialize(settings, JsonOptions));
        if (File.Exists(file)) File.Copy(file, file + ".bak", true);
        File.Move(temporary, file, true);
    }
}
