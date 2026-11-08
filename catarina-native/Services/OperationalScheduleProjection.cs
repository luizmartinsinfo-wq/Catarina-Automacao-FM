using Catarina.Native.Models;

namespace Catarina.Native.Services;

// One continuous operational playlist: the current AR item is the highlighted
// row of the same sequence as all future GRADE/MAPA audio. The playback engine
// may buffer only a few MP3s internally; that is not a second user playlist.
// This projection never schedules, moves, or plays audio on its own.
public sealed record OperationalScheduleRow(string Key, string Order, string Time,
    string Source, string Block, string Code, string Title, string State, string FileName,
    QueueEntry? QueuedItem, PlannedAudioRow? PlannedItem)
{
    public bool StartsNewBlock { get; init; }
    public string BlockHeader { get; init; } = "";
    public bool IsNextAudio { get; init; }
    public string BlockType => QueuedItem?.IsPauseCommand == true ? "PAUSA" :
        Source == "MAPA" ? "COMERCIAL" :
        Source == "GRADE" ? "MUSICAL" : "AVULSO";
    public string SelectionCaption => QueuedItem is null
        ? PlannedItem?.Block.OperatorConflict == true ? "⚠ CONFLITO COM TXT · EDIÇÃO BLOQUEADA"
        : PlannedItem?.Block.IsOperatorEdited == true ? "✓ SELECIONADO · ALTERAÇÃO LOCAL APLICADA"
        : "✓ SELECIONADO · BLOCO FUTURO (EDITÁVEL)"
        : "✓ SELECIONADO · PONTO DE INSERÇÃO NA FILA";
    // These properties describe the existing air/24h projection. They never
    // create a second queue and never change the playback scheduler.
    public bool CanEditQueue => QueuedItem is not null &&
        State is ("NA FILA" or "DESATIVADO");
    public bool CanEditFuture => QueuedItem is null && PlannedItem is { } plan &&
        !plan.Block.OperatorConflict && plan.ScheduledAt > DateTime.Now.AddSeconds(30);
    public bool CanPreview => QueuedItem?.IsPauseCommand != true && !string.IsNullOrWhiteSpace(
        QueuedItem?.Path ?? PlannedItem?.AudioPath);
    public string DisplayTime => State == "NO AR" ? "AGORA" :
        Time.Contains(' ') ? Time[(Time.LastIndexOf(' ') + 1)..] : Time;
    public string DisplayTimeDetail => Time.Contains(' ') ?
        Time[..Time.LastIndexOf(' ')] : Order;
    public string DisplayState => QueuedItem?.IsPauseCommand == true
        ? IsNextAudio ? "Ⅱ PRÓXIMA · AGUARDA PLAY" : "Ⅱ PAUSA PROGRAMADA"
        : IsNextAudio ? "⏭ PRÓXIMO NA FILA" : State switch
    {
        "NO AR" => "● TOCANDO AGORA",
        "NA FILA" => "▶ NA FILA",
        "PROGRAMADO" => "◷ PROGRAMADO",
        "ARQUIVO AUSENTE" => "⚠ ARQUIVO NÃO ENCONTRADO",
        "COMANDO DINÂMICO" => "✧ COMANDO DINÂMICO",
        "DESATIVADO" => "○ DESATIVADO",
        "CONFLITO TXT" => "⚠ CONFLITO COM TXT ORIGINAL",
        _ => State
    };
    public string DisplayKind => QueuedItem?.IsPauseCommand == true ? "Ⅱ" :
        Source == "MAPA" ? "▣" :
        (QueuedItem?.Kind.Contains("vinheta", StringComparison.OrdinalIgnoreCase) == true ||
         Code.StartsWith("VHT", StringComparison.OrdinalIgnoreCase)) ? "▤" : "♫";
    public string Subtitle => $"{Source}  ·  {Code}  ·  {Block}";
}

public static class OperationalSelectionPolicy
{
    // A projecao da grade gera novos objetos a cada leitura do GRADE/MAPA.
    // Selecao por referencia perde o item; a chave permanece estavel.
    public static OperationalScheduleRow? FindByKey(
        IEnumerable<OperationalScheduleRow>? rows, string? selectedKey)
    {
        if (string.IsNullOrWhiteSpace(selectedKey) || rows is null) return null;
        var snapshot = rows as IReadOnlyList<OperationalScheduleRow> ?? rows.ToArray();
        var exact = snapshot.FirstOrDefault(row => string.Equals(row.Key, selectedKey,
            StringComparison.OrdinalIgnoreCase));
        if (exact is not null) return exact;
        // FILA -> AR altera o prefixo quando o mesmo audio inicia no ar.
        if (selectedKey.StartsWith("FILA|", StringComparison.OrdinalIgnoreCase) ||
            selectedKey.StartsWith("AR|", StringComparison.OrdinalIgnoreCase))
        {
            var id = selectedKey[(selectedKey.IndexOf('|') + 1)..];
            return snapshot.FirstOrDefault(row => row.QueuedItem is not null &&
                string.Equals(row.QueuedItem.Id, id, StringComparison.OrdinalIgnoreCase));
        }
        // O bloco futuro pode ser carregado na fila sem deixar de ser o
        // item escolhido anteriormente pelo operador.
        if (selectedKey.StartsWith("TXT|", StringComparison.OrdinalIgnoreCase))
            return snapshot.FirstOrDefault(row => row.PlannedItem is { } planned &&
                string.Equals("TXT|" + TimelineExecutionProjection.RowKey(planned),
                    selectedKey, StringComparison.OrdinalIgnoreCase));
        return null;
    }
}

public static class OperationalScheduleProjection
{
    public static IReadOnlyList<OperationalScheduleRow> Create(QueueEntry? onAir,
        IReadOnlyList<QueueEntry> queued, IReadOnlyList<PlannedAudioRow> planned,
        ISet<string>? alreadyStarted = null, string? activePlannedKey = null)
    {
        var rows = new List<OperationalScheduleRow>();
        var matched = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var started = alreadyStarted ?? new HashSet<string>(StringComparer.OrdinalIgnoreCase);

        if (onAir is not null)
        {
            var currentPlan = activePlannedKey is null
                ? TimelineExecutionProjection.Match(onAir, planned, matched)
                : planned.FirstOrDefault(row => string.Equals(
                    TimelineExecutionProjection.RowKey(row), activePlannedKey,
                    StringComparison.OrdinalIgnoreCase)) ??
                  TimelineExecutionProjection.Match(onAir, planned, matched);
            if (currentPlan is not null)
                matched.Add(TimelineExecutionProjection.RowKey(currentPlan));
            rows.Add(Actual("AR|" + onAir.Id, "▶", "AGORA", onAir,
                currentPlan, "NO AR"));
        }

        for (var i = 0; i < queued.Count; i++)
        {
            var item = queued[i];
            var plan = TimelineExecutionProjection.Match(item, planned, matched);
            if (plan is not null) matched.Add(TimelineExecutionProjection.RowKey(plan));
            rows.Add(Actual("FILA|" + item.Id, (i + 1).ToString("00"),
                item.EstimatedAtLabel, item, plan,
                item.Enabled ? "NA FILA" : "DESATIVADO"));
        }

        foreach (var item in planned)
        {
            var key = TimelineExecutionProjection.RowKey(item);
            if (matched.Contains(key) || started.Contains(key)) continue;
            var state = item.Block.OperatorConflict ? "CONFLITO TXT" : item.Status switch
            {
                "PENDENTE" or "SEM CADASTRO" => "ARQUIVO AUSENTE",
                "DINÂMICO" => "COMANDO DINÂMICO",
                _ => "PROGRAMADO"
            };
            rows.Add(new OperationalScheduleRow("TXT|" + key, "·",
                item.ScheduledAt.ToString("dd/MM HH:mm"), item.Origin,
                item.Block.HardStart ? "RÍGIDO" : "NORMAL", item.Code,
                item.Description, state, item.AudioFileName, null, item));
        }
        // Labels are purely visual. The on-air engine and its midnight sequence
        // are never changed by grouping the existing operational rows.
        var nextPlayableIndex = rows.FindIndex(row => row.State == "NA FILA" &&
            row.QueuedItem?.Enabled == true);
        string? previousGroup = null;
        for (var i = 0; i < rows.Count; i++)
        {
            var row = rows[i];
            var group = row.PlannedItem is { } plannedRow
                ? $"{plannedRow.Origin}|{plannedRow.Block.ScheduledAt:O}|{plannedRow.Block.Start}"
                : !string.IsNullOrWhiteSpace(row.QueuedItem?.BlockKey)
                    ? row.QueuedItem.BlockKey : $"{row.Source}|{row.Key}";
            var isNew = !string.Equals(previousGroup, group, StringComparison.OrdinalIgnoreCase);
            rows[i] = row with
            {
                StartsNewBlock = isNew,
                IsNextAudio = i == nextPlayableIndex,
                BlockHeader = $"{row.Source}  ·  BLOCO {row.BlockType}  ·  " +
                    (row.PlannedItem is { } plan ? plan.Block.ScheduledAt.ToString("HH:mm") :
                        row.State == "NO AR" ? "NO AR" : row.DisplayTime) +
                    (row.Block == "RÍGIDO" ? "  ·  HORÁRIO EXATO" : "") +
                    (row.PlannedItem?.Block.IsOperatorEdited == true ? "  ·  EDIÇÃO LOCAL" : "") +
                    (row.PlannedItem?.Block.OperatorConflict == true ? "  ·  CONFLITO TXT" : "")
            };
            previousGroup = group;
        }
        return rows;
    }

    private static OperationalScheduleRow Actual(string key, string order,
        string fallbackTime, QueueEntry item, PlannedAudioRow? plan, string state)
    {
        var time = string.IsNullOrWhiteSpace(fallbackTime) || fallbackTime == "—"
            ? plan?.ScheduledAt.ToString("dd/MM HH:mm") ?? "—" : fallbackTime;
        var source = item.IsPauseCommand ? "PAUSA" : (plan?.Origin ?? (item.BlockKey?.StartsWith("MAPA|",
            StringComparison.OrdinalIgnoreCase) == true ? "MAPA" :
            item.BlockKey?.StartsWith("GRADE|", StringComparison.OrdinalIgnoreCase) == true
                ? "GRADE" : "MANUAL"));
        var block = plan is not null
            ? plan.Block.HardStart ? "RÍGIDO" : "NORMAL"
            : string.IsNullOrWhiteSpace(item.BlockLabel) ? "AVULSO" : item.BlockLabel;
        return new OperationalScheduleRow(key, order, time, source, block,
            item.Code, item.Title, state, System.IO.Path.GetFileName(item.Path ?? ""),
            item, plan);
    }
}
