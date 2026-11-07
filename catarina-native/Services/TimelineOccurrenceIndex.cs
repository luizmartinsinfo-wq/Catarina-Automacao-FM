namespace Catarina.Native.Services;

// Read-only index for repeated references within the projected 24-hour window.
public static class TimelineOccurrenceIndex
{
    public static IReadOnlyList<PlannedAudioRow> Find(
        IEnumerable<PlannedAudioRow> rows, string code)
    {
        if (string.IsNullOrWhiteSpace(code) || code == "—") return [];
        return rows.Where(row => string.Equals(row.Code, code,
                StringComparison.OrdinalIgnoreCase))
            .OrderBy(row => row.ScheduledAt)
            .ThenBy(row => row.Origin == "MAPA" ? 0 : 1)
            .ThenBy(row => row.Position).ToArray();
    }

    public static PlannedAudioRow? Navigate(
        IEnumerable<PlannedAudioRow> rows, string code, PlannedAudioRow? selected,
        int direction)
    {
        var matches = Find(rows, code);
        if (matches.Count == 0) return null;
        var current = -1;
        for (var i = 0; i < matches.Count; i++)
            if (ReferenceEquals(matches[i], selected)) { current = i; break; }
        if (current == -1) return direction < 0 ? matches[^1] : matches[0];
        return matches[(current + (direction < 0 ? matches.Count - 1 : 1)) % matches.Count];
    }

    public static string Report(IEnumerable<PlannedAudioRow> rows, string code)
    {
        var matches = Find(rows, code);
        var lines = new List<string>
        {
            "CATARINA NATIVO · OCORRÊNCIAS NA PROGRAMAÇÃO 24H",
            $"Código: {code} · {matches.Count} ocorrência(s)", ""
        };
        lines.AddRange(matches.Select(row =>
            $"{row.ScheduledAt:dd/MM HH:mm} | {row.Origin} | " +
            $"#{row.Position} | {row.Status} | {row.Description}"));
        return string.Join(Environment.NewLine, lines);
    }
}
