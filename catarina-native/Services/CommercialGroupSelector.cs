using System.Security.Cryptography;
using System.Text;

namespace Catarina.Native.Services;

public sealed record CommercialGroupItem(string TrackId, string ReadingCode,
    bool Enabled, string From, string Until);
public sealed record CommercialGroup(string Code, string Name, bool Enabled,
    string From, string Until, IReadOnlyList<CommercialGroupItem> Items);

public static class CommercialGroupSelector
{
    public static bool Active(bool enabled, string from, string until, DateTime when)
    {
        if (!enabled) return false;
        var day = when.ToString("yyyy-MM-dd", System.Globalization.CultureInfo.InvariantCulture);
        return (string.IsNullOrWhiteSpace(from) || string.CompareOrdinal(day, from) >= 0) &&
               (string.IsNullOrWhiteSpace(until) || string.CompareOrdinal(day, until) <= 0);
    }

    public static IReadOnlyList<CommercialGroupItem> Eligible(CommercialGroup group, DateTime when) =>
        !Active(group.Enabled, group.From, group.Until, when) ? [] :
        group.Items.Where(x => Active(x.Enabled, x.From, x.Until, when)).ToArray();

    // Same slot chooses the same take after restart, but adjacent slots rotate.
    // A code with multiple ads is never considered an ambiguous catalog entry.
    public static int RotationIndex(string code, DateTime at, int count)
    {
        if (count <= 0) throw new ArgumentOutOfRangeException(nameof(count));
        var slot = (long)(at - DateTime.UnixEpoch).TotalMinutes;
        var hashed = SHA256.HashData(Encoding.UTF8.GetBytes(code.ToUpperInvariant()));
        var phase = BitConverter.ToUInt32(hashed, 0) % (uint)count;
        return (int)((phase + (ulong)Math.Abs(slot)) % (ulong)count);
    }
}
