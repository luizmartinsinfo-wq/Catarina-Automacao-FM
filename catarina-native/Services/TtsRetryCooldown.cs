namespace Catarina.Native.Services;

// A failing automatic TXT block should not flood the voice provider every
// time the feeder polls the folder. The operator can still retry manually.
public sealed class TtsRetryCooldown
{
    private sealed record Failure(int Count, DateTime TryAfter);
    private readonly Dictionary<string, Failure> _failures = new(StringComparer.OrdinalIgnoreCase);

    public bool CanTry(string key, DateTime now) =>
        !_failures.TryGetValue(key, out var state) || now >= state.TryAfter;

    public TimeSpan Failed(string key, DateTime now)
    {
        _failures.TryGetValue(key, out var previous);
        var count = Math.Min((previous?.Count ?? 0) + 1, 5);
        var cooldown = TimeSpan.FromSeconds(Math.Min(30 * (1 << (count - 1)), 300));
        _failures[key] = new Failure(count, now + cooldown);
        return cooldown;
    }

    public void Succeeded(string key) => _failures.Remove(key);
}
