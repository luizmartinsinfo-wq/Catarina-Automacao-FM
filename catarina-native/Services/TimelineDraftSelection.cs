namespace Catarina.Native.Services;

// Locate an original audio inside a revised (possibly reordered) block.
// Duplicate codes are disambiguated by proximity to the source position.
public static class TimelineDraftSelection
{
    public static int Match(IReadOnlyList<TimelineDraftToken> draft, string code,
        int originalPosition)
    {
        if (draft.Count == 0) return -1;
        var preferred = Math.Clamp(originalPosition - 1, 0, draft.Count - 1);
        if (string.Equals(draft[preferred].Code, code, StringComparison.OrdinalIgnoreCase))
            return preferred;
        var match = draft.Select((item, index) => new { item.Code, Index = index })
            .Where(item => string.Equals(item.Code, code, StringComparison.OrdinalIgnoreCase))
            .OrderBy(item => Math.Abs(item.Index - preferred))
            .ThenBy(item => item.Index)
            .FirstOrDefault();
        return match?.Index ?? preferred;
    }
}
