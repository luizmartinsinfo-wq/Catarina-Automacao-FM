using System.Buffers.Binary;
using System.Security.Cryptography;
using System.Text;

namespace Catarina.Native.Services;

// A folder slot is frozen by day, hour and position. Re-reading a TXT or
// opening the preview must not silently replace the selected audio.
public static class StableCatalogPicker
{
    public static CatalogCode? Choose(IEnumerable<CatalogCode> source,
        PlannedTxtBlock block, int position, ISet<string> alreadyUsed)
    {
        var pool = source.Where(x => !string.IsNullOrWhiteSpace(x.Path))
            .GroupBy(x => x.Path, StringComparer.OrdinalIgnoreCase)
            .Select(x => x.First())
            .OrderBy(x => x.Path, StringComparer.OrdinalIgnoreCase).ToArray();
        if (pool.Length == 0) return null;
        var seed = $"{block.Source}|{block.ScheduledAt:yyyy-MM-ddTHH:mm}|" +
            $"{block.SourceFile}|{position}|{block.Codes}";
        var digest = SHA256.HashData(Encoding.UTF8.GetBytes(seed));
        var start = (int)(BinaryPrimitives.ReadUInt32BigEndian(digest) % (uint)pool.Length);
        for (var offset = 0; offset < pool.Length; offset++)
        {
            var candidate = pool[(start + offset) % pool.Length];
            if (!alreadyUsed.Contains(candidate.Path))
            {
                alreadyUsed.Add(candidate.Path);
                return candidate;
            }
        }
        var repeated = pool[start];
        alreadyUsed.Add(repeated.Path);
        return repeated;
    }
}
