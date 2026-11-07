namespace Catarina.Native.Services;

// The hard-clock prewarmer may try again after a temporary API outage, but
// must never launch requests every second or retry indefinitely.
public sealed class TtsPrewarmTracker
{
    private sealed record Attempt(DateTime LastStartedAt, int Failures, bool Ready);
    private readonly Dictionary<string, Attempt> _items = new(StringComparer.OrdinalIgnoreCase);

    public bool CanStart(string key, DateTime now)
    {
        if (!_items.TryGetValue(key, out var state)) return true;
        return !state.Ready && state.Failures < 2 &&
            now >= state.LastStartedAt.AddSeconds(20);
    }

    public void Started(string key, DateTime now)
    {
        _items.TryGetValue(key, out var state);
        _items[key] = new Attempt(now, state?.Failures ?? 0, false);
    }

    public void Completed(string key, bool success)
    {
        if (!_items.TryGetValue(key, out var state)) return;
        _items[key] = state with
        {
            Ready = success,
            Failures = state.Failures + (success ? 0 : 1)
        };
    }

    public void Prune(DateTime now)
    {
        foreach (var key in _items.Where(x => x.Value.LastStartedAt < now.AddDays(-2))
                     .Select(x => x.Key).ToArray()) _items.Remove(key);
    }
}
