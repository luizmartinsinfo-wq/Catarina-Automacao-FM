using Catarina.Native.Models;

namespace Catarina.Native.Services;

// Visual status only. No calls to the playback engine: the program timeline
// observes the real AR/queue instead of becoming a second playback authority.
public static class TimelineExecutionProjection
{
    public static string RowKey(PlannedAudioRow row) =>
        $"{ManualBatchPreparationPlanner.Key(row.Block)}|{row.Position}";

    // Codes and paths are both checked when known. Repeated codes are assigned
    // in their original order, one matching row per queue item.
    public static PlannedAudioRow? Match(QueueEntry entry,
        IEnumerable<PlannedAudioRow> rows, ISet<string>? excluded = null)
    {
        if (string.IsNullOrWhiteSpace(entry.BlockKey)) return null;
        return rows.FirstOrDefault(row =>
            !string.Equals(row.Code, "—", StringComparison.Ordinal) &&
            string.Equals(ManualBatchPreparationPlanner.Key(row.Block), entry.BlockKey,
                StringComparison.OrdinalIgnoreCase) &&
            (string.IsNullOrWhiteSpace(entry.Code) ||
                string.Equals(row.Code, entry.Code, StringComparison.OrdinalIgnoreCase)) &&
            (string.IsNullOrWhiteSpace(entry.Path) || string.IsNullOrWhiteSpace(row.AudioPath) ||
                string.Equals(row.AudioPath, entry.Path, StringComparison.OrdinalIgnoreCase)) &&
            (excluded is null || !excluded.Contains(RowKey(row))));
    }

    public static void Apply(IReadOnlyList<PlannedAudioRow> rows,
        QueueEntry? onAir, IReadOnlyList<QueueEntry> queue,
        ISet<string>? startedKeys = null, string? activeKey = null)
    {
        var started = startedKeys ?? new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var row in rows)
        {
            row.ExecutionState = row.Status switch
            {
                "PENDENTE" or "SEM CADASTRO" => "ARQUIVO AUSENTE",
                "DINÂMICO" => "COMANDO DINÂMICO",
                _ => started.Contains(RowKey(row)) ? "JÁ TOCADO" : "PROGRAMADO"
            };
        }

        var used = new HashSet<string>(started, StringComparer.OrdinalIgnoreCase);
        // A current record is already in startedKeys, so use its exact active
        // row key rather than accidentally matching the next duplicate.
        var active = activeKey is null ? Match(onAir ?? new QueueEntry(), rows) :
            rows.FirstOrDefault(row => RowKey(row) == activeKey);
        if (active is not null && onAir is not null)
        {
            active.ExecutionState = "TOCANDO AGORA";
            used.Add(RowKey(active));
        }
        foreach (var entry in queue)
        {
            var row = Match(entry, rows, used);
            if (row is null) continue;
            // An unresolved item must never appear as ready for broadcast.
            if (row.Status is "PENDENTE" or "SEM CADASTRO") continue;
            row.ExecutionState = entry.Enabled ? "NA FILA" : "DESATIVADO";
            used.Add(RowKey(row));
        }
    }
}
