using System.IO;

namespace Catarina.Native.Services;

public sealed record PlanFolderSelection(string Grade, string Mapa);

public static class PlanFolderDiscovery
{
    // Inspect only explicit station roots. Never search entire drives or alter files.
    public static PlanFolderSelection Find(IEnumerable<string?> roots)
    {
        var grade = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var mapa = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var root in roots.Where(x => !string.IsNullOrWhiteSpace(x)).Distinct(
                     StringComparer.OrdinalIgnoreCase))
        {
            if (!Directory.Exists(root)) continue;
            var g = Path.Combine(root!, "GRADE");
            var m = Path.Combine(root!, "MAPA");
            if (ContainsTxt(g)) grade.Add(Path.GetFullPath(g));
            if (ContainsTxt(m)) mapa.Add(Path.GetFullPath(m));
        }
        // An ambiguous result must be selected by the operator.
        return new PlanFolderSelection(grade.Count == 1 ? grade.Single() : "",
            mapa.Count == 1 ? mapa.Single() : "");
    }

    private static bool ContainsTxt(string folder)
    {
        if (!Directory.Exists(folder)) return false;
        try
        {
            return Directory.EnumerateFiles(folder).Any(path =>
                Path.GetExtension(path).Equals(".txt", StringComparison.OrdinalIgnoreCase));
        }
        catch (IOException) { return false; }
        catch (UnauthorizedAccessException) { return false; }
    }
}
