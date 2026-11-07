using System.IO;
using System.Text;

namespace Catarina.Native.Services;

// Produces an operator-facing comparison document, never a runnable GRADE/MAPA.
public static class TimelineDraftReview
{
    public static string Build(IEnumerable<TimelineDraftSnapshot> snapshots,
        IEnumerable<PlannedTxtBlock> currentBlocks, DateTime generatedAt)
    {
        var current = currentBlocks.GroupBy(ManualBatchPreparationPlanner.Key,
                StringComparer.OrdinalIgnoreCase)
            .ToDictionary(group => group.Key, group => group.First(),
                StringComparer.OrdinalIgnoreCase);
        var drafts = snapshots.OrderBy(item => item.Key, StringComparer.OrdinalIgnoreCase).ToArray();
        var content = new StringBuilder();
        content.AppendLine("CATARINA NATIVO · CONFERÊNCIA DE RASCUNHOS");
        content.AppendLine("SOMENTE REVISÃO · NÃO UTILIZAR COMO ARQUIVO GRADE/MAPA");
        content.AppendLine($"Gerado: {generatedAt:dd/MM/yyyy HH:mm}");
        content.AppendLine($"Blocos alterados: {drafts.Length}");
        content.AppendLine();
        foreach (var item in drafts)
        {
            var status = !current.TryGetValue(item.Key, out var block)
                ? "FORA DA JANELA ATUAL DE 24H"
                : !string.Equals(block.Codes, item.OriginalCodes, StringComparison.Ordinal)
                    ? "ATENÇÃO: TXT ORIGINAL ALTERADO"
                    : "SEM CONFLITO COM TXT";
            content.AppendLine(item.Key);
            content.AppendLine("Situação: " + status);
            content.AppendLine("Original: " + item.OriginalCodes);
            content.AppendLine("Rascunho: " + string.Join(" ", item.Codes));
            content.AppendLine();
        }
        content.AppendLine("Não importa, publica ou altera arquivos da rádio automaticamente.");
        return content.ToString();
    }

    // Never allow review exports to land inside the live GRADE/MAPA folders.
    public static bool IsSafeReviewPath(string path, params string[] protectedFolders)
    {
        if (string.IsNullOrWhiteSpace(path)) return false;
        string target;
        try { target = Path.GetFullPath(path); }
        catch (Exception ex) when (ex is ArgumentException or NotSupportedException or PathTooLongException)
        { return false; }
        if (!string.Equals(Path.GetExtension(target), ".txt", StringComparison.OrdinalIgnoreCase))
            return false;
        foreach (var folder in protectedFolders.Where(Directory.Exists))
        {
            var relative = Path.GetRelativePath(Path.GetFullPath(folder), target);
            if (relative == "." || (!Path.IsPathRooted(relative) && relative != ".." &&
                !relative.StartsWith(".." + Path.DirectorySeparatorChar, StringComparison.Ordinal)))
                return false;
        }
        return true;
    }
}
