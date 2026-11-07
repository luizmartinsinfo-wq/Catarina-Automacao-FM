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
            // Keep selected filenames visible for the healthy positions of a
            // partially invalid block; never imply the whole block is ready.
            var prepared = prepare?.Invoke(block);
            var selection = prepared?.PreviewItems.Count == codes.Length
                ? prepared.PreviewItems : null;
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
                if (selection?[i] is { } selected)
                {
                    description = selected.Title;
                    status = prepared?.IsReady == true ? "SELECIONADO" : "RESOLVIDO";
                }
                else if (prepared is not null && prepared.PreviewErrors.TryGetValue(i, out var error))
                {
                    description = error;
                    status = "PENDENTE";
                }
                result.Add(new PlannedAudioRow(block.ScheduledAt, i == 0 ? block.Start : "·",
                    block.Source, i == 0 ? (block.HardStart ? "RÍGIDO" : "NORMAL") : "·",
                    code, description, status, i + 1, block));
            }
        }
        return result;
    }
}
