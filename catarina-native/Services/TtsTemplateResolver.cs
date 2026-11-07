using System.Globalization;
using System.IO;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

// Values supplied by the operator; never guessed from weather or song titles.
public sealed class TtsVariables
{
    public string Programa { get; set; } = "";
    public string Temperatura { get; set; } = "";
    public string Minima { get; set; } = "";
    public string Maxima { get; set; } = "";
    public string Condicao { get; set; } = "";
    public string Artista { get; set; } = "";
    public string Musica { get; set; } = "";
    public string AnoLancamento { get; set; } = "";
    public string CuriosidadeMusical { get; set; } = "";
    public string ProximaMusica { get; set; } = "";
    public string UltimasMusicas { get; set; } = "";
}

public static class TtsTemplateResolver
{
    private static readonly Regex Field = new(@"\{\{\s*([^{}]+?)\s*\}\}", RegexOptions.Compiled);
    private static readonly object LiveSync = new();
    private static string _recentMusic = "";
    private static string _nextMusic = "";

    public static void SetPlaybackContext(IEnumerable<string> lastSongs, string? nextSong)
    {
        lock (LiveSync)
        {
            _recentMusic = string.Join("; ", lastSongs.Where(x => !string.IsNullOrWhiteSpace(x)).TakeLast(3));
            _nextMusic = nextSong ?? "";
        }
    }
    private static string SettingsFile => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CatarinaNative", "tts-variables.json");

    public static TtsVariables Load()
    {
        try { return File.Exists(SettingsFile)
            ? JsonSerializer.Deserialize<TtsVariables>(File.ReadAllText(SettingsFile)) ?? new()
            : new(); }
        catch { return new(); }
    }

    public static void Save(TtsVariables variables)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(SettingsFile)!);
        var temp = SettingsFile + ".tmp";
        File.WriteAllText(temp, JsonSerializer.Serialize(variables,
            new JsonSerializerOptions { WriteIndented = true }));
        File.Move(temp, SettingsFile, true);
    }

    public static string Resolve(string template, PlannedTxtBlock? block,
        DateTime now, bool strictTime = true)
    {
        var values = Load();
        string liveRecent, liveNext;
        lock (LiveSync) { liveRecent = _recentMusic; liveNext = _nextMusic; }
        var scheduled = block?.ScheduledAt ?? now;
        var fields = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            ["programa"] = string.IsNullOrWhiteSpace(block?.Program) ? values.Programa : block.Program,
            ["data"] = scheduled.ToString("dd/MM/yyyy", CultureInfo.GetCultureInfo("pt-BR")),
            ["hora"] = (block?.HardStart == true ? scheduled : now).ToString("HH:mm"),
            ["temperatura"] = values.Temperatura, ["minima"] = values.Minima,
            ["maxima"] = values.Maxima, ["condicao"] = values.Condicao,
            ["artista"] = values.Artista, ["musica"] = values.Musica,
            ["ano_lancamento"] = values.AnoLancamento,
            ["curiosidade_musical"] = values.CuriosidadeMusical,
            ["proxima_musica"] = string.IsNullOrWhiteSpace(liveNext) ? values.ProximaMusica : liveNext,
            ["ultimas_musicas"] = string.IsNullOrWhiteSpace(liveRecent) ? values.UltimasMusicas : liveRecent
        };
        var unresolved = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var output = Field.Replace(template, match =>
        {
            var name = Normalize(match.Groups[1].Value);
            if (!fields.TryGetValue(name, out var value) || string.IsNullOrWhiteSpace(value))
            {
                unresolved.Add(match.Groups[1].Value.Trim());
                return match.Value;
            }
            if ((name is "hora" or "ultimas_musicas" or "proxima_musica") &&
                strictTime && block is { HardStart: false } &&
                block.ScheduledAt - now > TimeSpan.FromMinutes(2))
            {
                unresolved.Add(name + " (bloco distante do horário de execução)");
                return match.Value;
            }
            return value;
        });
        if (unresolved.Count > 0)
            throw new InvalidDataException("Campos TTS sem dados: " + string.Join(", ", unresolved) +
                ". Preencha em Dados dinâmicos ou aguarde o horário apropriado.");
        return output;
    }

    private static string Normalize(string name)
    {
        var decomposed = name.Trim().ToLowerInvariant().Normalize(NormalizationForm.FormD);
        var sb = new StringBuilder();
        foreach (var character in decomposed)
            if (CharUnicodeInfo.GetUnicodeCategory(character) != UnicodeCategory.NonSpacingMark)
                sb.Append(character);
        return sb.ToString().Normalize(NormalizationForm.FormC).Replace(' ', '_');
    }
}
