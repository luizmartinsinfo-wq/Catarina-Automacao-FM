using System.Text;
using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

// A draft never modifies the live schedule. It can be exported to a new, dated TXT.
public sealed class PlanDraftEditor
{
    private readonly List<PlannedTxtBlock> _blocks;
    public IReadOnlyList<PlannedTxtBlock> Blocks => _blocks;

    public PlanDraftEditor(IEnumerable<PlannedTxtBlock> blocks) =>
        _blocks = blocks.OrderBy(x => x.ScheduledAt)
            .ThenBy(x => x.Source == "MAPA" ? 0 : 1).ToList();

    public static IReadOnlyList<string> Tokens(PlannedTxtBlock block) =>
        Regex.Split(block.Codes.Trim(), @"[\s,;|]+")
            .Where(x => !string.IsNullOrWhiteSpace(x)).ToArray();

    public PlannedTxtBlock ReplaceCodes(PlannedTxtBlock block, IEnumerable<string> codes)
    {
        var list = codes.Select(x => x.Trim()).Where(x => x.Length > 0).ToArray();
        foreach (var code in list)
        {
            if (!Regex.IsMatch(code, @"^[\p{L}\p{N}_+@./\\-]+$"))
                throw new FormatException($"Código inválido: {code}");
        }
        var index = _blocks.IndexOf(block);
        if (index < 0) throw new InvalidOperationException("Bloco não encontrado no rascunho.");
        var updated = block with { Codes = string.Join(" ", list), Resolution = "Alterado no rascunho",
            ResolutionDetails = "Confira o cadastro antes de salvar a grade." };
        _blocks[index] = updated;
        return updated;
    }

    public static string ExportDay(IEnumerable<PlannedTxtBlock> blocks, DateTime day, string source)
    {
        var selected = blocks.Where(x => x.ScheduledAt.Date == day.Date &&
            x.Source.Equals(source, StringComparison.OrdinalIgnoreCase))
            .OrderBy(x => x.ScheduledAt).ToArray();
        if (selected.Length == 0) throw new InvalidOperationException("Não há blocos dessa origem e data.");
        var result = new StringBuilder();
        result.AppendLine($"# Rascunho {source} para {day:dd/MM/yyyy}; revise antes de publicar.");
        result.AppendLine("[TODOS]");
        foreach (var block in selected)
        {
            if (block.Codes.Contains('#') || block.Program.Contains('\n') || block.Program.Contains('\r'))
                throw new FormatException("Caracteres inválidos no bloco.");
            var at = block.ScheduledAt.ToString("HH:mm");
            var prefix = block.HardStart ? "!" : "";
            var comment = string.IsNullOrWhiteSpace(block.Program) ? "" : " # PROGRAMA: " + block.Program;
            result.AppendLine($"{prefix}{at} {block.Codes}{comment}".TrimEnd());
        }
        return result.ToString();
    }
}
