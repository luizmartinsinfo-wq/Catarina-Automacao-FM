namespace Catarina.PlaylistCoreV2;

/// <summary>
/// DTO mapped from the existing ReadOnlyTxtPlanReader.PlannedTxtBlock.
/// Keep the production parser in place; this bridge doesn't rewrite its grammar.
/// </summary>
public sealed record LegacyTxtRow(DateTime ScheduledAt, string Codes, bool HardStart);

/// <summary>
/// Translates one complete calendar date for one resolved TXT source file.
/// Never infer a file deletion from a failed/read-partial source query.
/// </summary>
public static class LegacyTxtAdapter
{
    public static PlaylistState ImportVerifiedDay(PlaylistStore store, ScheduleSource source,
        string resolvedSourceFile, DateOnly day, IReadOnlyList<LegacyTxtRow> rows,
        bool sourceWasReadSuccessfully)
    {
        if (!sourceWasReadSuccessfully)
            throw new IOException("GRADE/MAPA source unavailable; existing playlist left untouched");
        if (string.IsNullOrWhiteSpace(resolvedSourceFile))
            throw new ArgumentException("Source file cannot be inferred for an empty day");
        var path = resolvedSourceFile.Trim().Replace('\\', '/').ToUpperInvariant();
        var known = new List<TxtBlock>();
        foreach (var row in rows)
        {
            if (DateOnly.FromDateTime(row.ScheduledAt) != day)
                throw new ArgumentException("TXT data contains an incomplete or wrong calendar day");
            var key = BlockId.Create(day, TimeOnly.FromDateTime(row.ScheduledAt), source, path);
            // Match the real PlanDraftEditor.Tokens grammar: whitespace,
            // commas, semicolons and vertical bars delimit separate codes.
            // PAUSA is an explicit instruction, never a fake audio filename.
            var items = System.Text.RegularExpressions.Regex.Split(row.Codes.Trim(), @"[\s,;|]+")
                .Where(code => code.Length != 0)
                .Select(code => new SourceItem(
                    code.Equals("@PAUSA", StringComparison.OrdinalIgnoreCase)
                        ? PlaylistKind.Pause : PlaylistKind.Audio, code)).ToArray();
            known.Add(new TxtBlock(key, row.HardStart, items));
        }
        if (known.Select(x=>x.Id).Distinct().Count() != known.Count)
            throw new ArgumentException("TXT contains duplicated nominal block time");
        return store.ImportSourceDay(source, path, day, known);
    }
}