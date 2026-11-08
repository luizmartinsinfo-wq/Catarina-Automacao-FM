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
    // Diagnostic-only projection: preserve each successfully resolved audio
    // even when another code makes the entire block unsafe to enqueue.
    public IReadOnlyList<QueueEntry?> PreviewItems { get; init; } = [];
    public IReadOnlyDictionary<int, string> PreviewErrors { get; init; } =
        new Dictionary<int, string>();
}

// Reads the existing cadastro.json as a snapshot. No migrations, writes or
// changes to the currently running R4P47 installation are performed.
public sealed class LegacyCatalogReader
{
    private readonly Dictionary<string, List<CatalogCode>> _codes =
        new(StringComparer.OrdinalIgnoreCase);
    private readonly Dictionary<string, CatalogCode> _tracksById =
        new(StringComparer.OrdinalIgnoreCase);
    private readonly Dictionary<string, CommercialGroup> _commercialGroups =
        new(StringComparer.OrdinalIgnoreCase);
    private readonly Dictionary<string, List<CatalogCode>> _folderCodes =
        new(StringComparer.OrdinalIgnoreCase);
    private readonly List<CatalogCode> _automaticMusic = [];
    private readonly List<CatalogCode> _automaticVinhetas = [];

    public int RegisteredCodes => _codes.Count;

    public static string DefaultFile => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
        "CatarinaAutomacao", "cadastro.json");

    public static LegacyCatalogReader Load(string file, string mapFolder = "",
        string libraryFolder = "")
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
        reader.ReadCommercialGroups(json.RootElement);
        reader.DiscoverCommercialAudio(json.RootElement, mapFolder, libraryFolder);
        reader.DiscoverAutomaticAudio(json.RootElement, mapFolder, libraryFolder);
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
            if (code.Length == 0 && listName != "tracks") continue;
            var title = GetText(item, "title");
            if (title.Length == 0) title = GetText(item, "name");
            if (title.Length == 0) title = code;
            var entry = new CatalogCode(code, title, GetText(item, "kind"),
                GetText(item, "path"), source);
            if (listName == "tracks" && codeName == "code" && GetText(item, "id") is { Length: > 0 } id)
                _tracksById[id] = entry;
            if (code.Length == 0) continue;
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

    private void ReadCommercialGroups(JsonElement root)
    {
        if (!root.TryGetProperty("commercialGroups", out var groups) ||
            groups.ValueKind != JsonValueKind.Array) return;
        foreach (var group in groups.EnumerateArray())
        {
            if (group.ValueKind != JsonValueKind.Object) continue;
            var code = GetText(group, "code").Trim().ToUpperInvariant();
            if (!Regex.IsMatch(code, @"^C\d{3}$")) continue;
            var items = new List<CommercialGroupItem>();
            if (group.TryGetProperty("items", out var entries) && entries.ValueKind == JsonValueKind.Array)
                foreach (var item in entries.EnumerateArray())
                {
                    if (item.ValueKind != JsonValueKind.Object) continue;
                    items.Add(new CommercialGroupItem(GetText(item, "trackId"),
                        GetText(item, "readingCode"), GetBoolean(item, "enabled"),
                        GetText(item, "from"), GetText(item, "until")));
                }
            _commercialGroups[code] = new CommercialGroup(code, GetText(group, "name"),
                GetBoolean(group, "enabled"), GetText(group, "from"),
                GetText(group, "until"), items);
        }
    }

    private void DiscoverCommercialAudio(JsonElement root, string mapFolder,
        string libraryFolder)
    {
        var roots = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        if (!string.IsNullOrWhiteSpace(mapFolder) && Directory.Exists(mapFolder))
            roots.Add(Path.GetDirectoryName(Path.GetFullPath(mapFolder)) ?? mapFolder);
        var directCommercialFolders = new List<string>();
        if (!string.IsNullOrWhiteSpace(libraryFolder) && Directory.Exists(libraryFolder))
        {
            // The TXT folder and the music/audio library may live on different
            // disks. Search only recognizable commercial subfolders next to
            // the user-selected library, never the entire drive or music pool.
            var selected = Path.TrimEndingDirectorySeparator(Path.GetFullPath(libraryFolder));
            roots.Add(selected);
            var parent = Path.GetDirectoryName(selected);
            if (!string.IsNullOrWhiteSpace(parent)) roots.Add(parent);
            if (new[] { "COMERCIAIS", "SPOTS", "JINGLES" }.Contains(
                    Path.GetFileName(selected), StringComparer.OrdinalIgnoreCase))
                directCommercialFolders.Add(selected);
        }
        if (root.TryGetProperty("settings", out var settings) &&
            settings.ValueKind == JsonValueKind.Object)
        {
            var mediaRoot = GetText(settings, "mediaRoot");
            if (Directory.Exists(mediaRoot)) roots.Add(mediaRoot);
        }
        // The existing station may use user-selected shortcuts outside its
        // main media directory. These are read-only catalog roots, not paths
        // that the native prototype may move or rewrite.
        var customCommercialRoots = OperatorAudioRoots(root, "commercial");
        // A file such as C053-A_SPOT.mp3 is both a version of C053 and an
        // explicitly addressable C053-A code in the station's MAPA. Do not
        // silently collapse the explicit variant into the base code only.
        var codePattern = new Regex(@"^(C\d{3})(?:-([A-Z0-9]))?(?:[_\s.\-]|$)",
            RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);
        var searchFolders = roots.SelectMany(rootDir => new[] {
                "COMERCIAIS", "SPOTS", "JINGLES", "Audios/Comerciais",
                "Audios/Comerciais/Spots", "Audios/Comerciais/Jingles"
            }.Select(folderName => Path.Combine(rootDir, folderName.Replace('/', Path.DirectorySeparatorChar))))
            .Concat(customCommercialRoots)
            .Concat(directCommercialFolders)
            .Distinct(StringComparer.OrdinalIgnoreCase);
        foreach (var folder in searchFolders)
        {
            if (!Directory.Exists(folder)) continue;
            try
            {
                foreach (var path in Directory.EnumerateFiles(folder, "*", SearchOption.AllDirectories)
                             .Take(10000))
                {
                    if (Path.GetExtension(path) is not (".mp3" or ".wav" or ".MP3" or ".WAV"))
                        continue;
                    var match = codePattern.Match(Path.GetFileName(path));
                    if (!match.Success) continue;
                    var baseCode = match.Groups[1].Value.ToUpperInvariant();
                    var explicitCode = match.Groups[2].Success
                        ? baseCode + "-" + match.Groups[2].Value.ToUpperInvariant() : baseCode;
                    foreach (var code in new[] { baseCode, explicitCode }.Distinct(
                                 StringComparer.OrdinalIgnoreCase))
                    {
                        if (!_codes.TryGetValue(code, out var candidates))
                            _codes[code] = candidates = [];
                        if (!candidates.Any(x => x.Path.Equals(path, StringComparison.OrdinalIgnoreCase)))
                            candidates.Add(new CatalogCode(code, Path.GetFileNameWithoutExtension(path),
                                "commercial", path, "Arquivo comercial"));
                    }
                }
            }
            catch (IOException) { /* An inaccessible folder must not stop the studio. */ }
            catch (UnauthorizedAccessException) { /* Preserve existing permissions. */ }
        }
    }

    private static bool AudioExists(string path) =>
        Path.IsPathFullyQualified(path) && File.Exists(path) &&
        (Path.GetExtension(path).Equals(".mp3", StringComparison.OrdinalIgnoreCase) ||
         Path.GetExtension(path).Equals(".wav", StringComparison.OrdinalIgnoreCase));

    private void AddAutomaticFile(string file, string kind)
    {
        if (!AudioExists(file)) return;
        var pool = kind.Equals("music", StringComparison.OrdinalIgnoreCase)
            ? _automaticMusic : kind.Equals("jingle", StringComparison.OrdinalIgnoreCase)
                ? _automaticVinhetas : null;
        if (pool is null || pool.Any(x => x.Path.Equals(file, StringComparison.OrdinalIgnoreCase))) return;
        pool.Add(new CatalogCode("", Path.GetFileNameWithoutExtension(file), kind, file, "Acervo de áudio"));
    }

    private static IEnumerable<string> FolderAudio(string folder, bool recursive)
    {
        if (!Directory.Exists(folder)) yield break;
        // A configured disk or LAN folder may contain many items: cap inspection.
        IEnumerator<string>? files = null;
        try
        {
            files = Directory.EnumerateFiles(folder, "*", recursive
                ? SearchOption.AllDirectories : SearchOption.TopDirectoryOnly)
                .Take(10000).GetEnumerator();
            while (true)
            {
                string current;
                try
                {
                    if (!files.MoveNext()) break;
                    current = files.Current;
                }
                catch (IOException) { break; }
                catch (UnauthorizedAccessException) { break; }
                yield return current;
            }
        }
        finally { files?.Dispose(); }
    }

    private static IReadOnlyList<string> OperatorAudioRoots(JsonElement root, string kind)
    {
        if (!root.TryGetProperty("roots", out var roots) || roots.ValueKind != JsonValueKind.Array)
            return [];
        var result = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var shortcut in roots.EnumerateArray())
        {
            if (shortcut.ValueKind != JsonValueKind.Object ||
                !GetText(shortcut, "kind").Equals(kind, StringComparison.OrdinalIgnoreCase)) continue;
            var path = GetText(shortcut, "path");
            if (!Path.IsPathFullyQualified(path) || !Directory.Exists(path)) continue;
            var folderName = Path.GetFileName(Path.TrimEndingDirectorySeparator(path));
            // GRADE and MAPA are TXT sources, not audio pools. The old Go
            // catalog marks GRADE as kind=music, so kind alone is insufficient.
            if (folderName.Equals("GRADE", StringComparison.OrdinalIgnoreCase) ||
                folderName.Equals("MAPA", StringComparison.OrdinalIgnoreCase) ||
                folderName.Equals("EXPORTACOES", StringComparison.OrdinalIgnoreCase) ||
                GetText(shortcut, "name").Contains("TXT", StringComparison.OrdinalIgnoreCase)) continue;
            result.Add(path);
        }
        return result.ToArray();
    }

    // The original Go planner resolves VHT and MUSICA through the music/jingle
    // pools, not through a concrete code. The station also uses MUSIC as an
    // alias and may have folder codes in audioFolders. Select actual files now.
    private void DiscoverAutomaticAudio(JsonElement root, string mapFolder, string libraryFolder)
    {
        if (root.TryGetProperty("tracks", out var tracks) && tracks.ValueKind == JsonValueKind.Array)
        {
            foreach (var track in tracks.EnumerateArray())
            {
                if (track.ValueKind != JsonValueKind.Object) continue;
                AddAutomaticFile(GetText(track, "path"), GetText(track, "kind"));
            }
        }
        if (root.TryGetProperty("audioFolders", out var folders) &&
            folders.ValueKind == JsonValueKind.Array)
        {
            foreach (var folder in folders.EnumerateArray())
            {
                if (folder.ValueKind != JsonValueKind.Object) continue;
                var code = GetText(folder, "code").Trim().ToUpperInvariant();
                var path = GetText(folder, "path");
                var kind = GetText(folder, "kind");
                if (!Path.IsPathFullyQualified(path) || !Directory.Exists(path)) continue;
                var members = new List<CatalogCode>();
                foreach (var file in FolderAudio(path, GetBoolean(folder, "recursive")))
                {
                    if (!AudioExists(file)) continue;
                    AddAutomaticFile(file, kind);
                    members.Add(new CatalogCode(code, Path.GetFileNameWithoutExtension(file), kind,
                        file, "Pasta sorteável"));
                }
                if (code.Length > 0)
                {
                    if (!_folderCodes.TryGetValue(code, out var found)) _folderCodes[code] = found = [];
                    found.AddRange(members);
                }
            }
        }
        var mediaRoots = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        if (!string.IsNullOrWhiteSpace(mapFolder) && Directory.Exists(mapFolder))
        {
            var parent = Path.GetDirectoryName(Path.GetFullPath(mapFolder));
            if (parent is not null) mediaRoots.Add(parent);
        }
        if (root.TryGetProperty("settings", out var settings) &&
            settings.ValueKind == JsonValueKind.Object)
        {
            var mediaRoot = GetText(settings, "mediaRoot");
            if (Directory.Exists(mediaRoot)) mediaRoots.Add(mediaRoot);
        }
        if (Directory.Exists(libraryFolder))
        {
            // The selected acervo is explicitly a music library in the studio.
            foreach (var file in FolderAudio(libraryFolder, false)) AddAutomaticFile(file, "music");
            var parent = Path.GetDirectoryName(Path.GetFullPath(libraryFolder));
            if (parent is not null) mediaRoots.Add(parent);
        }
        foreach (var folder in OperatorAudioRoots(root, "music"))
            foreach (var file in FolderAudio(folder, true)) AddAutomaticFile(file, "music");
        foreach (var folder in OperatorAudioRoots(root, "jingle"))
            foreach (var file in FolderAudio(folder, true)) AddAutomaticFile(file, "jingle");
        foreach (var mediaRoot in mediaRoots)
        {
            foreach (var folderName in new[] { "MUSICAS", "MÚSICAS", "Audios/Musicas" })
                foreach (var file in FolderAudio(Path.Combine(mediaRoot,
                             folderName.Replace('/', Path.DirectorySeparatorChar)), true))
                    AddAutomaticFile(file, "music");
            foreach (var folderName in new[] {
                "VINHETAS", "VINHETAS_CANTADAS", "VINHETAS_FALADAS",
                "VINHETAS_INSTITUCIONAIS", "Vinhetas Cantadas",
                "Audios/Vinhetas", "Audios/Chamadas", "CHAMADAS", "CARIMBOS" })
                foreach (var file in FolderAudio(Path.Combine(mediaRoot,
                             folderName.Replace('/', Path.DirectorySeparatorChar)), true))
                    AddAutomaticFile(file, "jingle");
        }
    }

    private static bool GetBoolean(JsonElement item, string key) =>
        item.TryGetProperty(key, out var value) && value.ValueKind == JsonValueKind.True;

    private static string GetText(JsonElement item, string key) =>
        item.TryGetProperty(key, out var element) && element.ValueKind == JsonValueKind.String
            ? element.GetString() ?? "" : "";

    private static string AutomaticAliasKind(string code) => code switch
    {
        "MUSIC" or "MUSICA" or "@MUSICA" => "music",
        "VHT" or "VINHETA" or "@VINHETA" => "jingle",
        _ => ""
    };

    private IReadOnlyList<CatalogCode>? AutomaticCandidates(string code)
    {
        if (_codes.TryGetValue(code, out var concrete) && concrete.Any(x =>
            (x.Source is "Áudio" or "Código anterior") && AudioExists(x.Path)))
            return null; // Explicit code always takes priority over a shorthand.
        if (_folderCodes.TryGetValue(code, out var files)) return files;
        return AutomaticAliasKind(code) switch
        {
            "music" => _automaticMusic,
            "jingle" => _automaticVinhetas,
            _ => null
        };
    }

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
            if (_commercialGroups.TryGetValue(code, out var group))
            {
                found++;
                lines.Add($"{code}: grupo comercial {group.Name} ({group.Items.Count} versão(ões); validade por data)");
            }
            else if (AutomaticCandidates(code) is { } autoFiles)
            {
                if (autoFiles.Count == 0)
                {
                    missing++;
                    lines.Add($"{code}: pasta ou categoria sem arquivos MP3/WAV disponíveis");
                }
                else
                {
                    found++;
                    lines.Add($"{code}: seleção automática de {autoFiles.Count} áudio(s) disponíveis; " +
                        "arquivo definido por bloco e horário");
                }
            }
            else if (_codes.TryGetValue(code, out var candidates))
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
        var previewItems = new List<QueueEntry?>();
        var previewErrors = new Dictionary<int, string>();
        void AddItem(int position, QueueEntry entry)
        {
            entries.Add(entry);
            previewItems[position] = entry;
        }
        void AddProblem(int position, string error)
        {
            problems.Add(error);
            previewErrors[position] = error;
        }
        var usedInBlock = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var tokenPosition = 0;
        foreach (var code in Regex.Split(block.Codes, @"[\s,;|]+")
                     .Where(x => x.Length > 0).Select(x => x.Trim().ToUpperInvariant()))
        {
            var position = tokenPosition++;
            previewItems.Add(null);
            if (code.StartsWith("@TTS_", StringComparison.OrdinalIgnoreCase))
            {
                if (generatedTts is null || !generatedTts.TryGetValue(code, out var file) || !File.Exists(file))
                    AddProblem(position, $"{code}: áudio TTS ainda não foi preparado.");
                else
                    AddItem(position, new QueueEntry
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
                    AddProblem(position, "+HC: selecione a pasta com arquivos HHmm.mp3 ou HHmm.wav.");
                else
                    AddItem(position, new QueueEntry
                    {
                        Code = "+HC", Title = "HORA CERTA · no momento da execução",
                        Kind = "clock", ClockFolder = clockFolder,
                        BlockKey = key, BlockLabel = label
                    });
                continue;
            }
            if (AutomaticCandidates(code) is { } automatic)
            {
                var selected = StableCatalogPicker.Choose(automatic, block, position, usedInBlock);
                if (selected is null || !AudioExists(selected.Path))
                {
                    AddProblem(position, $"{code}: nenhuma música/vinheta MP3/WAV disponível na pasta cadastrada.");
                    continue;
                }
                if (block.Source == "MAPA" && selected.Kind.Equals("music", StringComparison.OrdinalIgnoreCase))
                {
                    AddProblem(position, $"{code}: música não pode entrar no MAPA comercial.");
                    continue;
                }
                if (block.Source == "GRADE" && selected.Kind.Equals("commercial", StringComparison.OrdinalIgnoreCase))
                {
                    AddProblem(position, $"{code}: comercial não pode entrar na GRADE musical.");
                    continue;
                }
                AddItem(position, new QueueEntry { Code = code, Title = selected.Title,
                    Kind = selected.Kind, Path = selected.Path, BlockKey = key, BlockLabel = label });
                continue;
            }
            if (IsDynamicCode(code))
            {
                AddProblem(position, $"{code}: comando dinâmico ainda não preparado para reprodução.");
                continue;
            }
            if (block.Source == "MAPA" && _commercialGroups.TryGetValue(code, out var group))
            {
                var eligible = CommercialGroupSelector.Eligible(group, block.ScheduledAt)
                    .Where(x => !string.IsNullOrWhiteSpace(x.TrackId) &&
                                _tracksById.TryGetValue(x.TrackId, out var registered) &&
                                registered.Kind.Equals("commercial", StringComparison.OrdinalIgnoreCase) &&
                                Path.IsPathFullyQualified(registered.Path) &&
                                new[] { ".mp3", ".wav" }.Contains(Path.GetExtension(registered.Path),
                                    StringComparer.OrdinalIgnoreCase) &&
                                File.Exists(registered.Path))
                    .Select(x => _tracksById[x.TrackId]).ToArray();
                if (eligible.Length == 0)
                {
                    AddProblem(position, $"{code}: grupo sem comerciais MP3/WAV ativos e disponíveis nesta data.");
                    continue;
                }
                var choice = eligible[CommercialGroupSelector.RotationIndex(code, block.ScheduledAt,
                    eligible.Length)];
                AddItem(position, new QueueEntry { Code = code, Title = choice.Title,
                    Kind = "commercial", Path = choice.Path, BlockKey = key, BlockLabel = label });
                continue;
            }
            if (!_codes.TryGetValue(code, out var candidates) || candidates.Count == 0)
            {
                AddProblem(position, $"{code}: código não encontrado.");
                continue;
            }
            var playable = candidates.Where(x =>
                    (x.Source is "Áudio" or "Código anterior" or "Arquivo comercial") &&
                    AudioExists(x.Path))
                .GroupBy(x => x.Path, StringComparer.OrdinalIgnoreCase)
                .Select(x => x.First())
                .OrderBy(x => x.Path, StringComparer.OrdinalIgnoreCase).ToArray();
            if (block.Source == "MAPA" && Regex.IsMatch(code, @"^C\d{3}(?:-[A-Z0-9])?$") &&
                playable.Any(x => x.Kind.Equals("commercial", StringComparison.OrdinalIgnoreCase)))
                playable = playable.Where(x => x.Kind.Equals("commercial",
                    StringComparison.OrdinalIgnoreCase)).ToArray();
            if (playable.Length == 0)
            {
                AddProblem(position, $"{code}: não é um MP3/WAV disponível no cadastro.");
                continue;
            }
            var canRotate = block.Source == "MAPA" &&
                Regex.IsMatch(code, @"^C\d{3}(?:-[A-Z0-9])?$") &&
                playable.All(x => x.Kind.Equals("commercial", StringComparison.OrdinalIgnoreCase));
            // Stale cadastro paths may coexist with a real Cxxx file detected
            // in COMERCIAIS. Ignore the unavailable path, but don't collapse
            // genuinely ambiguous arbitrary codes into a guessed audio.
            var allPaths = candidates.Select(x => x.Path)
                .Distinct(StringComparer.OrdinalIgnoreCase).Count();
            if (allPaths > 1 && !canRotate)
            {
                AddProblem(position, $"{code}: {candidates.Count} versões. Escolha e rodízio ainda não configurados.");
                continue;
            }
            var chosen = canRotate && playable.Length > 1
                ? playable[CommercialGroupSelector.RotationIndex(code, block.ScheduledAt,
                    playable.Length)] : playable[0];
            if (block.Source == "MAPA" && chosen.Kind.Equals("music", StringComparison.OrdinalIgnoreCase))
            {
                AddProblem(position, $"{code}: música não pode entrar em bloco comercial.");
                continue;
            }
            if (block.Source == "GRADE" && chosen.Kind.Equals("commercial", StringComparison.OrdinalIgnoreCase))
            {
                AddProblem(position, $"{code}: comercial não pode entrar em bloco musical.");
                continue;
            }
            AddItem(position, new QueueEntry
            {
                Code = code,
                Title = chosen.Title,
                Kind = chosen.Kind,
                Path = chosen.Path,
                BlockKey = key,
                BlockLabel = label
            });
        }
        var result = problems.Count > 0
            ? new BlockPreparation([], string.Join(Environment.NewLine, problems))
            : entries.Count == 0
                ? new BlockPreparation([], "Bloco sem áudios reproduzíveis.")
                : new BlockPreparation(entries, "");
        return result with { PreviewItems = previewItems, PreviewErrors = previewErrors };
    }

    // Validate files, commercial validity and unsupported commands before paying
    // for an AI voice. The TTS commands themselves are intentionally ignored.
    public string StaticCodesError(PlannedTxtBlock block, string clockFolder = "")
    {
        var nonTts = Regex.Split(block.Codes, @"[\s,;|]+")
            .Where(x => x.Length > 0 && !x.StartsWith("@TTS_", StringComparison.OrdinalIgnoreCase))
            .ToArray();
        if (nonTts.Length == 0) return "";
        var check = PrepareTestBlock(block with { Codes = string.Join(" ", nonTts) },
            allowHardStart: true, clockFolder: clockFolder);
        return check.IsReady ? "" : check.Error;
    }

    private static bool IsDynamicCode(string code) => code.TrimStart('@', '+') is
        "MUSICA" or "VINHETA" or "HC" or "PAUSA" or "REFRAO" or "TTS" or "LEITURA";
}
