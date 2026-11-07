using System.IO;
using System.Text.Json;
using System.Text.RegularExpressions;
using Catarina.Native.Models;

namespace Catarina.Native.Services;

public sealed record CatalogCode(string Code, string Title, string Kind, string Path, string Source);
public sealed record CodePreview(string Summary, string Details, int Missing, int Alternatives);
public sealed record BlockPreparation(IReadOnlyList<QueueEntry> Items, string Error)
{
    public bool IsReady => Error.Length == 0 && Items.Count > 0;
}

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

    public BlockPreparation PrepareTestBlock(PlannedTxtBlock block, bool allowHardStart = false,
        string clockFolder = "", IReadOnlyDictionary<string, string>? generatedTts = null)
    {
        if (block.HardStart && !allowHardStart)
            return new BlockPreparation([], "Bloco com horário rígido (!HH:MM): aguarde a implementação do agendador.");

        var key = $"{block.Source}|{block.ScheduledAt:yyyy-MM-ddTHH:mm}|{block.SourceFile}";
        var label = $"{block.Source} {block.Start}";
        var entries = new List<QueueEntry>();
        var problems = new List<string>();
        foreach (var code in Regex.Split(block.Codes, @"[\s,;|]+")
                     .Where(x => x.Length > 0).Select(x => x.Trim().ToUpperInvariant()))
        {
            if (code.StartsWith("@TTS_", StringComparison.OrdinalIgnoreCase))
            {
                if (generatedTts is null || !generatedTts.TryGetValue(code, out var file) || !File.Exists(file))
                    problems.Add($"{code}: áudio TTS ainda não foi preparado.");
                else
                    entries.Add(new QueueEntry
                    {
                        Code = code, Title = "LOCUÇÃO TTS · " + code,
                        Kind = "Locução", Path = file,
                        BlockKey = key, BlockLabel = label
                    });
                continue;
            }
            if (code is "+HC" or "@HC" or "HC")
            {
                if (!Directory.Exists(clockFolder))
                    problems.Add("+HC: selecione a pasta com arquivos HHmm.mp3 ou HHmm.wav.");
                else
                    entries.Add(new QueueEntry
                    {
                        Code = "+HC", Title = "HORA CERTA · no momento da execução",
                        Kind = "clock", ClockFolder = clockFolder,
                        BlockKey = key, BlockLabel = label
                    });
                continue;
            }
            if (IsDynamicCode(code))
            {
                problems.Add($"{code}: comando dinâmico ainda não preparado para reprodução.");
                continue;
            }
            if (!_codes.TryGetValue(code, out var candidates) || candidates.Count == 0)
            {
                problems.Add($"{code}: código não encontrado.");
                continue;
            }
            var distinctPaths = candidates.Select(x => x.Path)
                .Distinct(StringComparer.OrdinalIgnoreCase).ToArray();
            if (distinctPaths.Length != 1)
            {
                problems.Add($"{code}: {candidates.Count} versões. Escolha e rodízio ainda não configurados.");
                continue;
            }
            var chosen = candidates[0];
            if (chosen.Source is not ("Áudio" or "Código anterior") ||
                !Path.IsPathFullyQualified(chosen.Path) ||
                !File.Exists(chosen.Path) ||
                !new[] { ".mp3", ".wav" }.Contains(Path.GetExtension(chosen.Path), StringComparer.OrdinalIgnoreCase))
            {
                problems.Add($"{code}: não é um MP3/WAV disponível no cadastro.");
                continue;
            }
            if (block.Source == "MAPA" && chosen.Kind.Equals("music", StringComparison.OrdinalIgnoreCase))
            {
                problems.Add($"{code}: música não pode entrar em bloco comercial.");
                continue;
            }
            if (block.Source == "GRADE" && chosen.Kind.Equals("commercial", StringComparison.OrdinalIgnoreCase))
            {
                problems.Add($"{code}: comercial não pode entrar em bloco musical.");
                continue;
            }
            entries.Add(new QueueEntry
            {
                Code = code,
                Title = chosen.Title,
                Kind = chosen.Kind,
                Path = chosen.Path,
                BlockKey = key,
                BlockLabel = label
            });
        }
        return problems.Count > 0
            ? new BlockPreparation([], string.Join(Environment.NewLine, problems))
            : entries.Count == 0
                ? new BlockPreparation([], "Bloco sem áudios reproduzíveis.")
                : new BlockPreparation(entries, "");
    }

    private static bool IsDynamicCode(string code) => code.TrimStart('@', '+') is
        "MUSICA" or "VINHETA" or "HC" or "PAUSA" or "REFRAO" or "TTS" or "LEITURA";
}
