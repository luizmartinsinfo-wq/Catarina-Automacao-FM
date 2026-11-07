namespace Catarina.Native.Services;

public sealed record TimelineDraftToken(int Position, string Code);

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

    public int EditedBlockCount => _blocks.Values.Count(Changed);

    public bool IsStale(PlannedTxtBlock block) =>
        _blocks.TryGetValue(ManualBatchPreparationPlanner.Key(block), out var state) &&
        !string.Equals(state.Original.Codes, block.Codes, StringComparison.Ordinal);

    public bool IsChanged(PlannedTxtBlock block) =>
        _blocks.TryGetValue(ManualBatchPreparationPlanner.Key(block), out var state) &&
        Changed(state);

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

    public bool Undo(PlannedTxtBlock block)
    {
        var state = Open(block);
        if (!state.Undo.TryPop(out var previous)) return false;
        state.Codes = previous.ToList();
        return true;
    }

    public void Reset(PlannedTxtBlock block) =>
        _blocks.Remove(ManualBatchPreparationPlanner.Key(block));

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
        state = new State(block);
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
