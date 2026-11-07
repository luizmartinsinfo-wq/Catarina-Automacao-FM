namespace Catarina.Native.Services;

public static class QueueReorder
{
    // Moves an item after another pending item, or to the end when afterId
    // is null. No currently playing item is present in this pending list.
    public static bool MoveAfter<T>(List<T> items, string sourceId, string? afterId,
        Func<T, string> getId)
    {
        var from = items.FindIndex(item => getId(item) == sourceId);
        if (from < 0 || sourceId == afterId) return false;
        if (afterId is not null && !items.Any(item => getId(item) == afterId)) return false;
        var entry = items[from];
        items.RemoveAt(from);
        var target = afterId is null ? items.Count - 1 :
            items.FindIndex(item => getId(item) == afterId);
        items.Insert(target + 1, entry);
        return true;
    }
}
