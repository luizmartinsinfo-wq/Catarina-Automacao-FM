using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

public sealed record PlannedAudioRow(DateTime ScheduledAt, string Time, string Origin,
    string BlockLabel, string Code, string Description, string Status, int Position,
    PlannedTxtBlock Block);

// Flatten a day plan without adding anything to the on-air queue.
// A pending reference is visible instead of hiding the rest of the day.
public static class PlannedAudioProjection
{
    public static IReadOnlyList<PlannedAudioRow> Create(IEnumerable<PlannedTxtBlock> blocks,
        Func<string, CodePreview>? resolve = null,
        Func<PlannedTxtBlock, BlockPreparation>? prepare = null)
    {
        var result = new List<PlannedAudioRow>();
        foreach (var block in blocks.OrderBy(x => x.ScheduledAt)
                     .ThenBy(x => x.Source == "MAPA" ? 0 : 1))
        {
            var codes = Regex.Split(block.Codes.Trim(), @"[\s,;|]+")
                .Where(x => !string.IsNullOrWhiteSpace(x)).ToArray();
            // A read-only selection shows the real song/jingle the slot would
            // play, not just a placeholder such as VHT or MUSIC.
            var prepared = prepare?.Invoke(block);
            var selection = prepared is { IsReady: true } && prepared.Items.Count == codes.Length
                ? prepared.Items : null;
            if (codes.Length == 0)
            {
                result.Add(new PlannedAudioRow(block.ScheduledAt, block.Start,
                    block.Source, block.HardStart ? "RÍGIDO" : "NORMAL", "—",
                    "Bloco sem códigos", "PENDENTE", 0, block));
                continue;
            }
            for (var i = 0; i < codes.Length; i++)
            {
                var code = codes[i];
                var detail = resolve?.Invoke(code);
                var info = detail?.Details ?? "Cadastro não vinculado";
                var status = detail is null ? "SEM CADASTRO" : detail.Missing > 0 ||
                    info.Contains("arquivo indisponível", StringComparison.OrdinalIgnoreCase)
                    ? "PENDENTE" : info.Contains("comando dinâmico", StringComparison.OrdinalIgnoreCase)
                    ? "DINÂMICO" : "CADASTRADO";
                var colon = info.IndexOf(':');
                var description = colon >= 0 ? info[(colon + 1)..].Trim() : info;
                if (selection is not null)
                {
                    description = selection[i].Title;
                    status = "SELECIONADO";
                }
                result.Add(new PlannedAudioRow(block.ScheduledAt, i == 0 ? block.Start : "·",
                    block.Source, i == 0 ? (block.HardStart ? "RÍGIDO" : "NORMAL") : "·",
                    code, description, status, i + 1, block));
            }
        }
        return result;
    }
}
