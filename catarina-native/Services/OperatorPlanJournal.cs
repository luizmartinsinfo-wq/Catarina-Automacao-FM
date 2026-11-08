using System.IO;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

// Operator changes live beside the native settings, never in GRADE/MAPA TXT.
// Each civil-day block is pinned to its original line and folder: a change in
// Maker/Mapa is a visible conflict, never a silent overwrite or a guessed merge.
public sealed record OperatorPlanChange(string Key, string SourcePath,
    string OriginalCodes, bool OriginalHardStart, string[] Codes, DateTime SavedUtc);

public sealed record OperatorPlanJournalFile(int Version, OperatorPlanChange[] Changes);

public sealed class OperatorPlanJournal
{
    private readonly object _gate = new();
    private readonly Dictionary<string, OperatorPlanChange> _edits =
        new(StringComparer.OrdinalIgnoreCase);
    private readonly string _file;
    public bool IsReadOnly { get; private set; }
    public string LoadError { get; private set; } = "";

    public static string DefaultFile => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CatarinaNative", "grade-operador-v28.json");

    public OperatorPlanJournal(string? file = null)
    {
        _file = file ?? DefaultFile;
        Load();
    }

    public int Count { get { lock (_gate) return _edits.Count; } }

    public static string SourcePath(PlannedTxtBlock block, string gradeFolder, string mapFolder)
    {
        var folder = block.Source == "MAPA" ? mapFolder : gradeFolder;
        if (string.IsNullOrWhiteSpace(folder) ||
            Path.GetFileName(block.SourceFile) != block.SourceFile)
            throw new InvalidOperationException("Origem TXT não está configurada corretamente.");
        return Path.GetFullPath(Path.Combine(folder, block.SourceFile));
    }

    public PlannedTxtBlock Apply(PlannedTxtBlock original, string gradeFolder, string mapFolder)
    {
        var key = ManualBatchPreparationPlanner.Key(original);
        OperatorPlanChange? change;
        lock (_gate) _edits.TryGetValue(key, out change);
        if (change is null) return original;
        var sameSource = false;
        try { sameSource = string.Equals(change.SourcePath,
            SourcePath(original, gradeFolder, mapFolder), StringComparison.OrdinalIgnoreCase); }
        catch (InvalidOperationException) { /* Preserve as an explicit conflict. */ }
        if (!sameSource || change.OriginalHardStart != original.HardStart ||
            !string.Equals(change.OriginalCodes, original.Codes, StringComparison.Ordinal))
            return original with { OperatorConflict = true, OriginalCodes = original.Codes };
        return original with
        {
            Codes = string.Join(" ", change.Codes),
            OriginalCodes = original.Codes,
            IsOperatorEdited = true
        };
    }

    public bool HasChange(PlannedTxtBlock block)
    {
        lock (_gate) return _edits.ContainsKey(ManualBatchPreparationPlanner.Key(block));
    }

    public void Commit(PlannedTxtBlock visibleBlock, IReadOnlyList<string> codes,
        PlannedTxtBlock latestOriginal, string gradeFolder, string mapFolder)
    {
        if (codes.Count > 250 || codes.Any(code => string.IsNullOrWhiteSpace(code) ||
            code.Length > 100 || !Regex.IsMatch(code, @"^[\p{L}\p{N}_+@./\\-]+$")))
            throw new FormatException("A alteração contém códigos inválidos ou mais de 250 itens.");
        var key = ManualBatchPreparationPlanner.Key(visibleBlock);
        if (!string.Equals(key, ManualBatchPreparationPlanner.Key(latestOriginal),
                StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException("O bloco TXT mudou de posição. Atualize a programação.");
        var source = SourcePath(visibleBlock, gradeFolder, mapFolder);
        var baseCodes = visibleBlock.IsOperatorEdited
            ? visibleBlock.OriginalCodes : visibleBlock.Codes;
        if (visibleBlock.OperatorConflict ||
            latestOriginal.HardStart != visibleBlock.HardStart ||
            !string.Equals(latestOriginal.Codes, baseCodes, StringComparison.Ordinal))
            throw new InvalidOperationException("O Catarina Grade/Mapa alterou este bloco. " +
                "Descarte a alteração local ou confira o TXT antes de prosseguir.");

        lock (_gate)
        {
            EnsureWritable();
            if (_edits.TryGetValue(key, out var earlier) &&
                (!string.Equals(earlier.SourcePath, source,
                    StringComparison.OrdinalIgnoreCase) ||
                 earlier.OriginalHardStart != visibleBlock.HardStart ||
                 !string.Equals(earlier.OriginalCodes, baseCodes, StringComparison.Ordinal)))
                throw new InvalidOperationException("Conflito com uma alteração local anterior.");
            var previous = new Dictionary<string, OperatorPlanChange>(_edits,
                StringComparer.OrdinalIgnoreCase);
            if (string.Equals(baseCodes.Trim(), string.Join(" ", codes),
                    StringComparison.Ordinal)) _edits.Remove(key);
            else _edits[key] = new OperatorPlanChange(key, source, baseCodes,
                visibleBlock.HardStart, codes.ToArray(), DateTime.UtcNow);
            try { SaveLocked(); }
            catch { Restore(previous); throw; }
        }
    }

    public void Reset(PlannedTxtBlock block)
    {
        lock (_gate)
        {
            EnsureWritable();
            var key = ManualBatchPreparationPlanner.Key(block);
            if (!_edits.ContainsKey(key)) return;
            var previous = new Dictionary<string, OperatorPlanChange>(_edits,
                StringComparer.OrdinalIgnoreCase);
            _edits.Remove(key);
            try { SaveLocked(); }
            catch { Restore(previous); throw; }
        }
    }

    private void Load()
    {
        if (!File.Exists(_file)) return;
        try
        {
            if (new FileInfo(_file).Length > 2_000_000)
                throw new InvalidDataException("Arquivo de alterações excede 2 MB.");
            var state = JsonSerializer.Deserialize<OperatorPlanJournalFile>(File.ReadAllText(_file));
            if (state is null || state.Version != 1 || state.Changes is null ||
                state.Changes.Length > 2000) throw new InvalidDataException("Formato inválido.");
            foreach (var item in state.Changes)
            {
                if (item.Key.Length > 512 || !Path.IsPathFullyQualified(item.SourcePath) ||
                    item.OriginalCodes.Length > 32768 || item.Codes.Length > 250 ||
                    item.Codes.Any(code => string.IsNullOrWhiteSpace(code) || code.Length > 100) ||
                    !_edits.TryAdd(item.Key, item))
                    throw new InvalidDataException("Registro de alteração inválido.");
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
            JsonException or InvalidDataException or ArgumentException or NullReferenceException)
        {
            _edits.Clear();
            IsReadOnly = true; // Never overwrite an unreadable operator journal.
            LoadError = "Alterações locais preservadas; leitura bloqueada: " + ex.Message;
        }
    }

    private void EnsureWritable()
    {
        if (IsReadOnly) throw new InvalidOperationException(LoadError);
    }

    private void Restore(Dictionary<string, OperatorPlanChange> previous)
    {
        _edits.Clear();
        foreach (var pair in previous) _edits.Add(pair.Key, pair.Value);
    }

    private void SaveLocked()
    {
        var folder = Path.GetDirectoryName(Path.GetFullPath(_file))!;
        Directory.CreateDirectory(folder);
        var temp = Path.Combine(folder, ".grade-operador-" + Guid.NewGuid().ToString("N") + ".tmp");
        try
        {
            var json = JsonSerializer.Serialize(new OperatorPlanJournalFile(1,
                _edits.Values.OrderBy(x => x.Key).ToArray()));
            using (var stream = new FileStream(temp, FileMode.CreateNew, FileAccess.Write,
                       FileShare.None, 4096, FileOptions.WriteThrough))
            using (var writer = new StreamWriter(stream, new System.Text.UTF8Encoding(false)))
            {
                writer.Write(json);
                writer.Flush();
                stream.Flush(true);
            }
            if (File.Exists(_file)) File.Replace(temp, _file, _file + ".bak", true);
            else File.Move(temp, _file);
        }
        finally { if (File.Exists(temp)) File.Delete(temp); }
    }
}
