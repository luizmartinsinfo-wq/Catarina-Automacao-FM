using System.IO;

namespace Catarina.Native.Services;

// One independent WASAPI deck per active pad. Music/advertising in the AR
// engine never pauses or moves when a button is triggered or stopped.
public sealed class QuickPadPlaybackManager : IDisposable
{
    private sealed record PadPlayback(string Id, string Path, bool Loop, AudioDeck Deck);
    private readonly object _sync = new();
    private readonly Dictionary<string, PadPlayback> _active = new(StringComparer.OrdinalIgnoreCase);
    private float _volume = 1f;
    private string? _outputDeviceId;
    private bool _disposed;

    public event Action<string, bool>? PlayingChanged;

    public float Volume
    {
        get { lock (_sync) return _volume; }
        set
        {
            lock (_sync)
            {
                _volume = Math.Clamp(value, 0f, 1f);
                foreach (var playing in _active.Values) playing.Deck.Volume = _volume;
            }
        }
    }

    public string? OutputDeviceId
    {
        get { lock (_sync) return _outputDeviceId; }
        set
        {
            lock (_sync)
            {
                if (_active.Count > 0)
                    throw new InvalidOperationException("Pare os botões antes de alterar a placa de saída.");
                _outputDeviceId = value;
            }
        }
    }

    public bool IsPlaying(string id)
    {
        lock (_sync) return _active.ContainsKey(id);
    }

    public void Trigger(string id, string path, bool loop)
    {
        if (!File.Exists(path)) throw new FileNotFoundException("Áudio de botão ausente", path);
        Stop(id);
        PadPlayback playing;
        lock (_sync)
        {
            if (_disposed) throw new ObjectDisposedException(nameof(QuickPadPlaybackManager));
            var deck = new AudioDeck { OutputDeviceId = _outputDeviceId, Volume = _volume };
            playing = new PadPlayback(id, path, loop, deck);
            deck.Finished += (error, _) => OnFinished(playing, error);
            _active[id] = playing;
        }
        try
        {
            playing.Deck.Play(path);
            PlayingChanged?.Invoke(id, true);
        }
        catch
        {
            Stop(id);
            throw;
        }
    }

    private void OnFinished(PadPlayback playing, Exception? error)
    {
        var stopped = false;
        lock (_sync)
        {
            if (!_active.TryGetValue(playing.Id, out var live) ||
                !ReferenceEquals(live, playing) || _disposed) return;
            if (playing.Loop && error is null)
            {
                try
                {
                    playing.Deck.Play(playing.Path);
                    return;
                }
                catch (Exception) { /* A missing device must stop LOOP. */ }
            }
            _active.Remove(playing.Id);
            stopped = true;
        }
        if (!stopped) return;
        playing.Deck.Dispose();
        PlayingChanged?.Invoke(playing.Id, false);
    }

    public void Stop(string id)
    {
        PadPlayback? previous;
        lock (_sync)
        {
            if (!_active.Remove(id, out previous)) return;
        }
        previous.Deck.Dispose();
        PlayingChanged?.Invoke(id, false);
    }

    public void StopAll()
    {
        string[] ids;
        lock (_sync) ids = _active.Keys.ToArray();
        foreach (var id in ids) Stop(id);
    }

    public void Dispose()
    {
        StopAll();
        lock (_sync) _disposed = true;
    }
}
