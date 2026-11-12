namespace Catarina.Native.Services;

/// <summary>
/// Reapplies a single operator action to the most recent saved block.
/// A stale WPF row must never resurrect a previously deleted item or
/// accidentally target a different occurrence of a repeated code.
/// Unresolvable ambiguity is rejected rather than silently changing the grade.
/// </summary>
public static class FutureEditRebase
{
    public sealed record Result(string[] Codes, string[] Paths);

    private sealed record Token(string Code, string Path);

    public static bool TryApply(IReadOnlyList<string> displayedCodes,
        IReadOnlyList<string>? displayedPaths,
        IReadOnlyList<string> requestedCodes,
        IReadOnlyList<string>? requestedPaths,
        IReadOnlyList<string> latestCodes,
        IReadOnlyList<string>? latestPaths,
        out Result result)
    {
        var old = Zip(displayedCodes, displayedPaths);
        var requested = Zip(requestedCodes, requestedPaths);
        var current = Zip(latestCodes, latestPaths).ToList();
        result = new Result(latestCodes.ToArray(), Normalize(latestPaths, latestCodes.Count));
        if (SequenceEqual(old, current))
        {
            result = Make(requested);
            return true;
        }
        // A user explicitly removed the entire block: do not merge new items
        // from an unrelated concurrent editor or stale playlist behind its back.
        if (requested.Count == 0 && old.Count > 0) return false;

        if (requested.Count == old.Count - 1)
        {
            var removedAt = Enumerable.Range(0, old.Count).Where(i =>
                SequenceEqual(Without(old, i), requested)).ToArray();
            if (removedAt.Length == 0) return false;
            var candidates = removedAt.Select(i => old[i]).Distinct().ToArray();
            if (candidates.Length != 1) return false;
            var index = FindUnique(current, candidates[0]);
            if (index < 0) return false;
            current.RemoveAt(index);
            result = Make(current);
            return true;
        }
        if (requested.Count == old.Count + 1)
        {
            var addedAt = Enumerable.Range(0, requested.Count).Where(i =>
                SequenceEqual(Without(requested, i), old)).ToArray();
            if (addedAt.Length == 0) return false;
            var additions = addedAt.Select(i => requested[i]).Distinct().ToArray();
            if (additions.Length != 1) return false;
            var index = addedAt[0];
            var insertionIndex = FindInsertionIndex(current, old, index);
            if (insertionIndex < 0) return false;
            current.Insert(insertionIndex, additions[0]);
            result = Make(current);
            return true;
        }
        if (requested.Count == old.Count)
        {
            var possibilities = new List<(Token Moving, Token? Before, Token? After)>();
            for (var from = 0; from < old.Count; from++)
            for (var to = 0; to < old.Count; to++)
            {
                if (from == to) continue;
                var permutation = old.ToList();
                var moved = permutation[from];
                permutation.RemoveAt(from);
                permutation.Insert(to, moved);
                if (!SequenceEqual(permutation, requested)) continue;
                var candidate = (moved,
                    to + 1 < permutation.Count ? permutation[to + 1] : null,
                    to > 0 ? permutation[to - 1] : null);
                if (!possibilities.Contains(candidate)) possibilities.Add(candidate);
            }
            if (possibilities.Count != 1) return false;
            var action = possibilities[0];
            var source = FindUnique(current, action.Moving);
            if (source < 0) return false;
            current.RemoveAt(source);
            var position = action.Before is { } next ? FindUnique(current, next) : -1;
            if (position < 0 && action.After is { } previous)
            {
                var previousIndex = FindUnique(current, previous);
                if (previousIndex >= 0) position = previousIndex + 1;
            }
            if (position < 0) return false;
            current.Insert(position, action.Moving);
            result = Make(current);
            return true;
        }
        // Draft/replacement with multiple edits requires a refreshed snapshot;
        // the system must not overwrite a more recent operator transaction.
        return false;
    }

    private static int FindInsertionIndex(IReadOnlyList<Token> current,
        IReadOnlyList<Token> old, int position)
    {
        if (position < old.Count)
        {
            var right = FindUnique(current, old[position]);
            if (right >= 0) return right;
        }
        if (position > 0)
        {
            var left = FindUnique(current, old[position - 1]);
            if (left >= 0) return left + 1;
        }
        return old.Count == 0 && current.Count == 0 ? 0 : -1;
    }
    private static int FindUnique(IReadOnlyList<Token> list, Token value)
    {
        var index = -1;
        for (var i = 0; i < list.Count; i++)
        {
            if (list[i] != value) continue;
            if (index >= 0) return -1;
            index = i;
        }
        return index;
    }
    private static List<Token> Without(IReadOnlyList<Token> input, int at)
    {
        var output = input.ToList(); output.RemoveAt(at); return output;
    }
    private static bool SequenceEqual(IReadOnlyList<Token> a, IReadOnlyList<Token> b) =>
        a.Count == b.Count && !a.Where((x, i) => x != b[i]).Any();
    private static List<Token> Zip(IReadOnlyList<string> codes, IReadOnlyList<string>? paths)
    {
        var normalized = Normalize(paths, codes.Count);
        return codes.Select((code, i) => new Token(code, normalized[i])).ToList();
    }
    private static string[] Normalize(IReadOnlyList<string>? paths, int count) =>
        Enumerable.Range(0, count).Select(i => paths is not null && i < paths.Count
            ? paths[i] ?? "" : "").ToArray();
    private static Result Make(IReadOnlyList<Token> items) =>
        new(items.Select(x => x.Code).ToArray(), items.Select(x => x.Path).ToArray());
}