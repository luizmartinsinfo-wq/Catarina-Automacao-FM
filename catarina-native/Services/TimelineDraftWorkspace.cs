using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

public sealed record TimelineDraftToken(int Position, string Code);
public sealed record TimelineDraftSnapshot(string Key, string OriginalCodes, string[] Codes);

// A separate in-memory draft: no TXT writes, no AR/queue references.
// Each block has an independent undo stack, preserving edits while the
// operator switches between hours and commercial/music blocks.
public sealed class TimelineDraftWorkspace
{
    private sealed class State(PlannedTxtBlock original)
    {
        public PlannedTxtBlock Original { get; } = original;
        public List<string> Codes { get; set; } = PlanDraftEditor.Tokens(original).ToList();
        public Stack<string[]> Undo { get; } = new();
    }

    private readonly Dictionary<string, State> _blocks =
        new(StringComparer.OrdinalIgnoreCase);
    private readonly Dictionary<string, TimelineDraftSnapshot> _restored =
        new(StringComparer.OrdinalIgnoreCase);

    public int EditedBlockCount => _blocks.Values.Count(Changed) + _restored.Count;

    public void Restore(IEnumerable<TimelineDraftSnapshot> snapshots)
    {
        _blocks.Clear();
        _restored.Clear();
        foreach (var item in snapshots)
        {
            if (_restored.Count >= 2000) break;
            if (string.IsNullOrWhiteSpace(item.Key) || item.Key.Length > 512 ||
                item.OriginalCodes is null || item.OriginalCodes.Length > 32768 ||
                item.Codes is null ||
                item.Codes.Length > 500 || item.Codes.Any(code =>
                    string.IsNullOrWhiteSpace(code) || code.Length > 256)) continue;
            if (!item.Codes.SequenceEqual(PlanDraftEditor.Tokens(
                    new PlannedTxtBlock(DateTime.MinValue, "00:00", item.OriginalCodes,
                        "", "", false))))
                _restored[item.Key] = item;
        }
    }

    public IReadOnlyList<TimelineDraftSnapshot> Snapshot()
    {
        var result = new Dictionary<string, TimelineDraftSnapshot>(_restored,
            StringComparer.OrdinalIgnoreCase);
        foreach (var (key, state) in _blocks)
        {
            if (Changed(state)) result[key] = new TimelineDraftSnapshot(key,
                state.Original.Codes, state.Codes.ToArray());
            else result.Remove(key);
        }
        return result.Values.OrderBy(item => item.Key, StringComparer.OrdinalIgnoreCase).ToArray();
    }

    public bool IsStale(PlannedTxtBlock block) =>
        _blocks.TryGetValue(ManualBatchPreparationPlanner.Key(block), out var state)
            ? !string.Equals(state.Original.Codes, block.Codes, StringComparison.Ordinal)
            : _restored.TryGetValue(ManualBatchPreparationPlanner.Key(block), out var pending) &&
              !string.Equals(pending.OriginalCodes, block.Codes, StringComparison.Ordinal);

    public bool IsChanged(PlannedTxtBlock block) =>
        _blocks.TryGetValue(ManualBatchPreparationPlanner.Key(block), out var state)
            ? Changed(state) : _restored.ContainsKey(ManualBatchPreparationPlanner.Key(block));

    public IReadOnlyList<TimelineDraftToken> Items(PlannedTxtBlock block)
    {
        var state = Open(block);
        return state.Codes.Select((code, i) => new TimelineDraftToken(i + 1, code)).ToArray();
    }

    public bool Move(PlannedTxtBlock block, int from, int to)
    {
        var state = Open(block);
        if (from < 0 || from >= state.Codes.Count || to < 0 || to >= state.Codes.Count || from == to)
            return false;
        SaveUndo(state);
        var code = state.Codes[from];
        state.Codes.RemoveAt(from);
        state.Codes.Insert(to, code);
        return true;
    }

    public bool Remove(PlannedTxtBlock block, int index)
    {
        var state = Open(block);
        if (index < 0 || index >= state.Codes.Count) return false;
        SaveUndo(state);
        state.Codes.RemoveAt(index);
        return true;
    }

    public int InsertCodes(PlannedTxtBlock block, int afterIndex, string input)
    {
        var state = Open(block);
        var codes = Regex.Split((input ?? "").Trim(), @"[\s,;|]+")
            .Where(code => code.Length > 0).ToArray();
        if (codes.Length == 0 || codes.Length > 40 ||
            codes.Any(code => code.Length > 100 ||
                !Regex.IsMatch(code, @"^[\p{L}\p{N}_+@./\\-]+$")))
            throw new FormatException("Informe de 1 a 40 códigos válidos, separados por espaço.");
        if (afterIndex < -1 || afterIndex >= state.Codes.Count)
            throw new ArgumentOutOfRangeException(nameof(afterIndex));
        if (state.Codes.Count + codes.Length > 500)
            throw new InvalidOperationException("Rascunho limitado a 500 códigos por bloco.");
        SaveUndo(state);
        var insertAt = afterIndex < 0 ? state.Codes.Count : afterIndex + 1;
        state.Codes.InsertRange(insertAt, codes);
        return insertAt;
    }

    public bool Undo(PlannedTxtBlock block)
    {
        var state = Open(block);
        if (!state.Undo.TryPop(out var previous)) return false;
        state.Codes = previous.ToList();
        return true;
    }

    public void Reset(PlannedTxtBlock block)
    {
        var key = ManualBatchPreparationPlanner.Key(block);
        _blocks.Remove(key);
        _restored.Remove(key);
    }

    public string CopyBlockLine(PlannedTxtBlock block)
    {
        if (IsStale(block))
            throw new InvalidOperationException("O TXT original mudou. Descarte o rascunho e releia o bloco.");
        var codes = Open(block).Codes;
        if (codes.Count == 0)
            throw new InvalidOperationException("Bloco vazio. Confira antes de copiar a sequência.");
        return $"{(block.HardStart ? "!" : "")}{block.Start} {string.Join(" ", codes)}";
    }

    private State Open(PlannedTxtBlock block)
    {
        var key = ManualBatchPreparationPlanner.Key(block);
        if (_blocks.TryGetValue(key, out var state)) return state;
        if (_restored.Remove(key, out var saved))
            state = new State(block with { Codes = saved.OriginalCodes })
            {
                Codes = saved.Codes.ToList()
            };
        else state = new State(block);
        _blocks.Add(key, state);
        return state;
    }

    private static void SaveUndo(State state)
    {
        state.Undo.Push(state.Codes.ToArray());
        // Avoid retaining unbounded editing history in a long-running studio.
        if (state.Undo.Count > 40)
        {
            var history = state.Undo.Take(40).Reverse().ToArray();
            state.Undo.Clear();
            foreach (var snapshot in history) state.Undo.Push(snapshot);
        }
    }

    private static bool Changed(State state) =>
        !state.Codes.SequenceEqual(PlanDraftEditor.Tokens(state.Original));
}
