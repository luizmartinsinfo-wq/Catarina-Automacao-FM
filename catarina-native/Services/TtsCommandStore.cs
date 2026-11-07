using System.IO;
using System.Collections.Concurrent;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

public sealed record TtsCommand(string Code, string Name, string Provider,
    string Model, string Voice, string Instruction, string Text);

public static class TtsCommandStore
{
    private static readonly SemaphoreSlim GenerationGate = new(1, 1);
    private static readonly ConcurrentDictionary<string, string> SessionKeys = new(StringComparer.OrdinalIgnoreCase);
    private static string StateFile => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CatarinaNative", "tts-commands.json");

    public static void SetSessionKey(string provider, string key)
    {
        if (!string.IsNullOrWhiteSpace(key)) SessionKeys[provider] = key;
    }

    public static string MakeCode(string title)
    {
        var slug = Regex.Replace(title.Trim().ToUpperInvariant().Normalize(System.Text.NormalizationForm.FormD),
            @"[^A-Z0-9]+", "_").Trim('_');
        if (slug.Length == 0) slug = "LOCUCAO";
        return "@TTS_" + slug[..Math.Min(35, slug.Length)];
    }

    public static IReadOnlyDictionary<string, TtsCommand> Load()
    {
        try
        {
            if (!File.Exists(StateFile)) return new Dictionary<string, TtsCommand>();
            return (JsonSerializer.Deserialize<List<TtsCommand>>(File.ReadAllText(StateFile)) ?? [])
                .GroupBy(x => x.Code, StringComparer.OrdinalIgnoreCase)
                .ToDictionary(x => x.Key, x => x.Last(), StringComparer.OrdinalIgnoreCase);
        }
        catch { return new Dictionary<string, TtsCommand>(); }
    }

    public static void Save(TtsCommand command)
    {
        var all = Load().Values.ToDictionary(x => x.Code, StringComparer.OrdinalIgnoreCase);
        all[command.Code] = command;
        Directory.CreateDirectory(Path.GetDirectoryName(StateFile)!);
        var tmp = StateFile + ".tmp";
        File.WriteAllText(tmp, JsonSerializer.Serialize(all.Values.OrderBy(x => x.Code).ToArray(),
            new JsonSerializerOptions { WriteIndented = true }));
        File.Move(tmp, StateFile, true);
    }

    public static async Task<IReadOnlyDictionary<string, string>> PrepareCodesAsync(
        string rawCodes, bool permitApiCalls, PlannedTxtBlock? block = null)
    {
        var commands = Load();
        var resolved = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (var code in Regex.Split(rawCodes, @"[\s,;|]+")
                     .Where(x => x.StartsWith("@TTS_", StringComparison.OrdinalIgnoreCase))
                     .Distinct(StringComparer.OrdinalIgnoreCase))
        {
            if (!commands.TryGetValue(code, out var preset))
                throw new InvalidDataException($"{code}: comando TTS não cadastrado.");
            await GenerationGate.WaitAsync();
            try
            {
                string? preparedFingerprint = null;
                if (block is not null)
                {
                    var identity = $"{block.Source}|{block.ScheduledAt:O}|{block.SourceFile}|{code}";
                    var signature = string.Join("\u001f", preset.Provider, preset.Model,
                        preset.Voice, preset.Instruction, preset.Text);
                    preparedFingerprint = TtsPreparedAudioIndex.Fingerprint(identity, signature);
                    var already = TtsPreparedAudioIndex.Find(preparedFingerprint,
                        preset.Provider == "ElevenLabs");
                    if (already is not null)
                    {
                        resolved[code] = already;
                        continue;
                    }
                }
                var key = permitApiCalls && SessionKeys.TryGetValue(preset.Provider, out var value) ? value : "";
                var spoken = TtsTemplateResolver.Resolve(preset.Text, block, DateTime.Now);
                var direction = TtsTemplateResolver.Resolve(preset.Instruction, block, DateTime.Now);
                var result = await TtsGateway.GenerateAsync(preset.Provider, key, preset.Model,
                    preset.Voice, direction, spoken);
                resolved[code] = result.Path;
                if (preparedFingerprint is not null)
                {
                    try { TtsPreparedAudioIndex.Remember(preparedFingerprint, result.Path); }
                    catch (IOException) { /* the generated audio remains valid without the index */ }
                    catch (UnauthorizedAccessException) { /* keep playing from the fresh cache */ }
                }
            }
            catch (Exception ex)
            {
                throw new InvalidOperationException($"{code}: áudio não preparado. {ex.Message}", ex);
            }
            finally { GenerationGate.Release(); }
        }
        return resolved;
    }
}
