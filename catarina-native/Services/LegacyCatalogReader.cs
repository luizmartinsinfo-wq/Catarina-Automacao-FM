using System.IO;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

public sealed record CatalogCode(string Code, string Title, string Kind, string Path, string Source);
public sealed record CodePreview(string Summary, string Details, int Missing, int Alternatives);

// Reads the existing cadastro.json as a snapshot. No migrations, writes or
// changes to the currently running R4P47 installation are performed.
public sealed class LegacyCatalogReader
{
    private readonly Dictionary<string, List<CatalogCode>> _codes =
        new(StringComparer.OrdinalIgnoreCase);

    public int RegisteredCodes => _codes.Count;

    public static string DefaultFile => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
        "CatarinaAutomacao", "cadastro.json");

    public static LegacyCatalogReader Load(string file)
    {
        if (!File.Exists(file)) throw new FileNotFoundException("Cadastro não encontrado", file);
        using var json = JsonDocument.Parse(File.ReadAllText(file));
        if (json.RootElement.ValueKind != JsonValueKind.Object)
            throw new FormatException("cadastro.json não contém um objeto válido.");
        var reader = new LegacyCatalogReader();
        reader.AddEntries(json.RootElement, "tracks", "code", "Áudio");
        reader.AddEntries(json.RootElement, "tracks", "legacyCode", "Código anterior");
        reader.AddEntries(json.RootElement, "audioFolders", "code", "Pasta sorteável");
        reader.AddEntries(json.RootElement, "speechCommands", "code", "Comando TTS");
        reader.AddEntries(json.RootElement, "smartScripts", "code", "Roteiro inteligente");
        reader.AddEntries(json.RootElement, "commercialGroups", "code", "Grupo comercial");
        return reader;
    }

    private void AddEntries(JsonElement root, string listName, string codeName, string source)
    {
        if (!root.TryGetProperty(listName, out var list) || list.ValueKind != JsonValueKind.Array)
            return;
        foreach (var item in list.EnumerateArray())
        {
            if (item.ValueKind != JsonValueKind.Object) continue;
            var code = GetText(item, codeName).Trim().ToUpperInvariant();
            if (code.Length == 0) continue;
            var title = GetText(item, "title");
            if (title.Length == 0) title = GetText(item, "name");
            if (title.Length == 0) title = code;
            var entry = new CatalogCode(code, title, GetText(item, "kind"),
                GetText(item, "path"), source);
            if (!_codes.TryGetValue(code, out var candidates))
            {
                candidates = [];
                _codes[code] = candidates;
            }
            if (!candidates.Any(x => x.Path.Equals(entry.Path, StringComparison.OrdinalIgnoreCase) &&
                                     x.Title.Equals(entry.Title, StringComparison.OrdinalIgnoreCase)))
                candidates.Add(entry);
        }
    }

    private static string GetText(JsonElement item, string key) =>
        item.TryGetProperty(key, out var element) && element.ValueKind == JsonValueKind.String
            ? element.GetString() ?? "" : "";

    public CodePreview Resolve(string rawCodes)
    {
        var tokens = Regex.Split(rawCodes, @"[\s,;|]+")
            .Where(x => x.Length > 0).Select(x => x.Trim().ToUpperInvariant()).ToArray();
        var lines = new List<string>();
        var missing = 0;
        var alternatives = 0;
        var found = 0;
        foreach (var code in tokens)
        {
            if (_codes.TryGetValue(code, out var candidates))
            {
                found++;
                if (candidates.Count > 1) alternatives++;
                var descriptions = candidates.Take(4).Select(x =>
                    $"{x.Title} ({x.Source}{(x.Path.Length > 0 && !File.Exists(x.Path) ? ", arquivo indisponível" : "")})");
                lines.Add($"{code}: {string.Join("; ", descriptions)}" +
                    (candidates.Count > 4 ? $"; +{candidates.Count - 4} alternativa(s)" : ""));
            }
            else if (IsDynamicCode(code))
            {
                lines.Add($"{code}: comando dinâmico (resolução futura no motor)");
            }
            else
            {
                missing++;
                lines.Add($"{code}: NÃO ENCONTRADO no cadastro selecionado");
            }
        }
        var summary = $"{found} código(s) encontrados";
        if (alternatives > 0) summary += $" · {alternatives} com alternativas";
        if (missing > 0) summary += $" · {missing} ausente(s)";
        if (tokens.Length == 0) summary = "Bloco sem códigos";
        return new CodePreview(summary, string.Join(Environment.NewLine, lines), missing, alternatives);
    }

    private static bool IsDynamicCode(string code) => code.TrimStart('@', '+') is
        "MUSICA" or "VINHETA" or "HC" or "PAUSA" or "REFRAO" or "TTS" or "LEITURA";
}
